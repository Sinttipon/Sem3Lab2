// Тесты прикладного слоя ЛР-2 (без Qt): генератор, потоки запросов, измерения, CSV,
// сервис поиска, статистика цепочек хеш-таблицы. Без std-коллекций.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "Benchmark.hpp"
#include "Csv.hpp"
#include "Generator.hpp"
#include "HashTable.hpp"
#include "Hashing.hpp"
#include "Random.hpp"
#include "SearchService.hpp"
#include "Workload.hpp"

static int failures = 0;
static int checks = 0;
#define CHECK(cond)                                                                     \
    do                                                                                  \
    {                                                                                   \
        ++checks;                                                                       \
        if (!(cond))                                                                    \
        {                                                                               \
            ++failures;                                                                 \
            std::cout << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond << "\n"; \
        }                                                                               \
    } while (0)

#define CHECK_THROWS(expr, ExType)                                                                           \
    do                                                                                                       \
    {                                                                                                        \
        ++checks;                                                                                            \
        bool thrown_ = false;                                                                                \
        try                                                                                                  \
        {                                                                                                    \
            expr;                                                                                            \
        }                                                                                                    \
        catch (const ExType &)                                                                               \
        {                                                                                                    \
            thrown_ = true;                                                                                  \
        }                                                                                                    \
        if (!thrown_)                                                                                        \
        {                                                                                                    \
            ++failures;                                                                                      \
            std::cout << "FAIL " << __FILE__ << ":" << __LINE__ << "  нет исключения " #ExType ": " #expr "\n"; \
        }                                                                                                    \
    } while (0)

static std::string TempPath(const char *name)
{
    return (std::filesystem::temp_directory_path() / (std::string("lab2_app_") + name)).string();
}

static void Remove(const std::string &path) { std::remove(path.c_str()); }

// ---------- Rng ----------

static void TestRng()
{
    Rng a(42), b(42), c(43);
    bool same = true, differs = false;
    for (int i = 0; i < 100; ++i)
    {
        std::uint64_t x = a.Next(), y = b.Next(), z = c.Next();
        same = same && x == y;
        differs = differs || x != z;
    }
    CHECK(same);    // один seed, одна последовательность
    CHECK(differs); // другой seed, другая

    Rng r(1);
    bool inRange = true;
    double sum = 0;
    for (int i = 0; i < 20000; ++i)
    {
        inRange = inRange && r.NextBelow(7) < 7;
        double d = r.NextDouble();
        inRange = inRange && d >= 0.0 && d < 1.0;
        sum += d;
    }
    CHECK(inRange);
    CHECK(sum / 20000 > 0.48 && sum / 20000 < 0.52);
    CHECK(r.NextBelow(0) == 0);
    CHECK(r.NextBelow(1) == 0);
}

// ---------- Generator ----------

static void TestGenerator()
{
    PersonGenerator g1(5), g2(5);
    bool same = true, valid = true;
    for (int i = 0; i < 300; ++i)
    {
        Person a = g1.Next(), b = g2.Next();
        same = same && a == b;
        valid = valid && !a.GetFirstName().empty() && !a.GetMiddleName().empty() && !a.GetLastName().empty() &&
                a.GetBirthYear() >= 1950 && a.GetBirthYear() <= 2008;
    }
    CHECK(same);
    CHECK(valid);
}

// ---------- Workload ----------

static void TestWorkload()
{
    WorkloadSpec spec;
    spec.requests = 20000;
    spec.seed = 9;

    spec.distribution = Distribution::Uniform;
    DynamicArray<std::size_t> uniform = MakeWorkload(1000, spec);
    CHECK(uniform.GetLength() == 20000);
    bool inRange = true;
    std::size_t inHot = 0;
    for (std::size_t i = 0; i < uniform.GetLength(); ++i)
    {
        inRange = inRange && uniform[i] < 1000;
        if (uniform[i] < 200)
            ++inHot;
    }
    CHECK(inRange);
    CHECK(inHot > 3600 && inHot < 4400); // 20% записей получают около 20% запросов

    spec.distribution = Distribution::Hot;
    spec.hotShare = 0.2;
    spec.hotProbability = 0.8;
    DynamicArray<std::size_t> hot = MakeWorkload(1000, spec);
    inHot = 0;
    inRange = true;
    for (std::size_t i = 0; i < hot.GetLength(); ++i)
    {
        inRange = inRange && hot[i] < 1000;
        if (hot[i] < 200)
            ++inHot;
    }
    CHECK(inRange);
    CHECK(inHot > 15600 && inHot < 16400); // около 80% запросов на 20% записей

    CHECK(MakeWorkload(1000, spec) == hot); // тот же seed, тот же поток

    spec.seed = 10;
    CHECK(!(MakeWorkload(1000, spec) == hot));

    // граничные значения
    spec.requests = 0;
    CHECK(MakeWorkload(10, spec).GetLength() == 0);
    spec.requests = 100;
    spec.hotShare = 1.0; // все записи горячие
    DynamicArray<std::size_t> all = MakeWorkload(5, spec);
    bool ok = true;
    for (std::size_t i = 0; i < all.GetLength(); ++i)
        ok = ok && all[i] < 5;
    CHECK(ok);
    spec.hotShare = 0.001; // горячих «меньше одной» округляется до одной
    DynamicArray<std::size_t> tiny = MakeWorkload(10, spec);
    CHECK(tiny.GetLength() == 100);

    CHECK_THROWS(MakeWorkload(0, spec), InvalidArgument);
    spec.hotShare = 0.0;
    CHECK_THROWS(MakeWorkload(10, spec), InvalidArgument);
    spec.hotShare = 1.5;
    CHECK_THROWS(MakeWorkload(10, spec), InvalidArgument);
    spec.hotShare = 0.2;
    spec.hotProbability = -0.1;
    CHECK_THROWS(MakeWorkload(10, spec), InvalidArgument);
    spec.hotProbability = 1.1;
    CHECK_THROWS(MakeWorkload(10, spec), InvalidArgument);
}

// ---------- статистика цепочек хеш-таблицы ----------

static void TestChainStats()
{
    HashTable<int, int> empty(10, &HashKey<int>, 2, 2);
    auto e = empty.GetChainStats();
    CHECK(e.usedBuckets == 0 && e.longestChain == 0 && e.averageChain == 0.0);

    // Хеш всегда 0: все ключи в одной цепочке.
    HashTable<int, int> clumped(10, [](const int &) { return 0; }, 2, 2);
    for (int i = 0; i < 7; ++i)
        clumped.Add(i, i);
    auto c = clumped.GetChainStats();
    CHECK(c.usedBuckets == 1);
    CHECK(c.longestChain == 7);
    CHECK(c.averageChain == 7.0);

    // Равномерный хеш: ключи 0..9 в таблице на 100 корзин, цепочки по одному.
    HashTable<int, int> spread(100, &HashKey<int>, 2, 2);
    for (int i = 0; i < 10; ++i)
        spread.Add(i, i);
    auto s = spread.GetChainStats();
    CHECK(s.usedBuckets == 10 && s.longestChain == 1 && s.averageChain == 1.0);

    // Сумма длин цепочек всегда равна числу элементов: usedBuckets * averageChain == count.
    HashTable<int, int> many(10, &HashKey<int>, 2, 2);
    for (int i = 0; i < 1000; ++i)
        many.Add(i * 7, i);
    auto m = many.GetChainStats();
    double total = static_cast<double>(m.usedBuckets) * m.averageChain;
    CHECK(total > 999.999 && total < 1000.001);
    CHECK(m.longestChain >= 1 && static_cast<double>(m.longestChain) >= m.averageChain);
    CHECK(m.usedBuckets <= many.GetCapacity());
}

// ---------- SearchService ----------

static std::size_t CountByLastName(SearchService &s, const std::string &last)
{
    std::size_t n = 0;
    for (std::size_t i = 0; i < s.GetCount(); ++i)
        if (s.ReadDirect(i).GetLastName() == last)
            ++n;
    return n;
}

static void TestService()
{
    const std::string path = TempPath("service.bin");
    {
        SearchService s;
        CHECK(!s.IsOpen());
        CHECK(s.GetCount() == 0);
        CHECK_THROWS(s.Generate(10, 1), InvalidArgument);
        CHECK_THROWS(s.ReadDirect(0), InvalidArgument);
        bool hit = false;
        CHECK_THROWS(s.ReadPerson(0, hit), InvalidArgument);

        s.CreateFile(path);
        CHECK(s.IsOpen() && s.GetCount() == 0);
        s.Generate(2000, 7);
        CHECK(s.GetCount() == 2000);

        // поиск по фамилии совпадает с полным перебором файла
        DynamicArray<std::size_t> found = s.Find(AttributeKind::LastName, "Иванов");
        CHECK(found.GetLength() == CountByLastName(s, "Иванов"));
        CHECK(found.GetLength() > 0);
        bool allMatch = true;
        for (std::size_t i = 0; i < found.GetLength(); ++i)
            allMatch = allMatch && s.ReadDirect(found[i]).GetLastName() == "Иванов";
        CHECK(allMatch);
        CHECK(s.Find(AttributeKind::LastName, "  Иванов  ").GetLength() == found.GetLength()); // пробелы по краям
        CHECK(s.Find(AttributeKind::LastName, "Несуществующий").GetLength() == 0);
        CHECK(s.Find(AttributeKind::LastName, "").GetLength() == 0);

        // полное имя
        Person sample = s.ReadDirect(123);
        DynamicArray<std::size_t> byFull = s.Find(AttributeKind::FullName, sample.GetFullName());
        bool has123 = false;
        for (std::size_t i = 0; i < byFull.GetLength(); ++i)
            has123 = has123 || byFull[i] == 123;
        CHECK(has123);

        // составной ключ: имя + фамилия + год
        std::string key = sample.GetFirstName() + " " + sample.GetLastName() + " " + std::to_string(sample.GetBirthYear());
        DynamicArray<std::size_t> byComposite = s.Find(AttributeKind::NameLastYear, key);
        has123 = false;
        for (std::size_t i = 0; i < byComposite.GetLength(); ++i)
        {
            Person p = s.ReadDirect(byComposite[i]);
            CHECK(p.GetFirstName() == sample.GetFirstName() && p.GetLastName() == sample.GetLastName() &&
                  p.GetBirthYear() == sample.GetBirthYear());
            has123 = has123 || byComposite[i] == 123;
        }
        CHECK(has123);
        CHECK(byComposite.GetLength() <= s.Find(AttributeKind::LastName, sample.GetLastName()).GetLength());
        CHECK(s.Find(AttributeKind::NameLastYear, "Иван   Иванов    1990").GetLength() ==
              s.Find(AttributeKind::NameLastYear, "Иван Иванов 1990").GetLength()); // лишние пробелы внутри

        // возраст на год
        int year = sample.GetBirthYear() + 40;
        s.SetAgeYear(year);
        CHECK(s.GetAgeYear() == year);
        DynamicArray<std::size_t> byAge = s.Find(AttributeKind::AgeAtYear, "40");
        has123 = false;
        for (std::size_t i = 0; i < byAge.GetLength(); ++i)
        {
            CHECK(s.ReadDirect(byAge[i]).GetAge(year) == 40);
            has123 = has123 || byAge[i] == 123;
        }
        CHECK(has123);
        s.SetAgeYear(year + 1); // возраст сдвинулся
        bool still = false;
        DynamicArray<std::size_t> shifted = s.Find(AttributeKind::AgeAtYear, "41");
        for (std::size_t i = 0; i < shifted.GetLength(); ++i)
            still = still || shifted[i] == 123;
        CHECK(still);

        // ошибки ввода
        CHECK_THROWS(s.Find(AttributeKind::AgeAtYear, "сорок"), InvalidArgument);
        CHECK_THROWS(s.Find(AttributeKind::AgeAtYear, "40 лет"), InvalidArgument);
        CHECK_THROWS(s.Find(AttributeKind::AgeAtYear, ""), InvalidArgument);
        CHECK_THROWS(s.Find(AttributeKind::NameLastYear, "Иван Иванов"), InvalidArgument);
        CHECK_THROWS(s.Find(AttributeKind::NameLastYear, "Иван Иванов 1990 лишнее"), InvalidArgument);
        CHECK_THROWS(s.Find(AttributeKind::NameLastYear, "Иван Иванов год"), InvalidArgument);
        CHECK_THROWS(s.Find(AttributeKind::NameLastYear, ""), InvalidArgument);

        // добавление человека обновляет файл и индексы
        std::size_t id = s.AddPerson(Person("Тест", "Тестович", "Уникальный", 1999));
        CHECK(id == 2000 && s.GetCount() == 2001);
        DynamicArray<std::size_t> unique = s.Find(AttributeKind::LastName, "Уникальный");
        CHECK(unique.GetLength() == 1 && unique[0] == 2000);
        CHECK(s.Find(AttributeKind::NameLastYear, "Тест Уникальный 1999").GetLength() == 1);

        // информация об индексе: сумма записей по значениям равна числу людей
        std::size_t total = 0, keys = 0;
        s.ForEachIndexKey(AttributeKind::LastName, [&](const std::string &, std::size_t n) {
            total += n;
            ++keys;
        });
        CHECK(total == s.GetCount());
        IndexInfo info = s.GetIndexInfo(AttributeKind::LastName);
        CHECK(info.keyCount == keys);
        CHECK(info.keyCount > 20 && info.keyCount <= 41); // 20 мужских + 20 женских фамилий + «Уникальный»
        CHECK(info.usedBuckets >= 1 && info.usedBuckets <= info.tableCapacity);
        CHECK(info.longestChain >= 1 && static_cast<double>(info.longestChain) >= info.averageChain);
        CHECK(s.GetIndexInfo(AttributeKind::NameLastYear).keyCount > info.keyCount);

        std::size_t compositeTotal = 0;
        s.ForEachIndexKey(AttributeKind::NameLastYear, [&](const std::string &text, std::size_t n) {
            compositeTotal += n;
            CHECK(!text.empty());
        });
        CHECK(compositeTotal == s.GetCount());
    }

    // повторное открытие: индексы строятся заново и дают то же самое
    {
        SearchService s;
        s.OpenFile(path);
        CHECK(s.GetCount() == 2001);
        CHECK(s.GetLastBuildSeconds() >= 0.0);
        CHECK(s.Find(AttributeKind::LastName, "Уникальный").GetLength() == 1);
        CHECK(s.Find(AttributeKind::LastName, "Иванов").GetLength() == CountByLastName(s, "Иванов"));
        CHECK(s.RebuildIndexes() >= 0.0);
        CHECK(s.Find(AttributeKind::LastName, "Иванов").GetLength() == CountByLastName(s, "Иванов"));
    }
    Remove(path);

    {
        SearchService s;
        CHECK_THROWS(s.OpenFile(TempPath("no_such_dir") + "/x/y.bin"), StorageException);
    }

    // один seed, одни и те же люди
    const std::string pathA = TempPath("seedA.bin"), pathB = TempPath("seedB.bin");
    {
        SearchService a, b;
        a.CreateFile(pathA);
        b.CreateFile(pathB);
        a.Generate(100, 3);
        b.Generate(100, 3);
        bool same = true;
        for (std::size_t i = 0; i < 100; ++i)
            same = same && a.ReadDirect(i) == b.ReadDirect(i);
        CHECK(same);
    }
    Remove(pathA);
    Remove(pathB);
}

static void TestServiceCache()
{
    const std::string path = TempPath("cache.bin");
    SearchService s;
    s.CreateFile(path);
    s.Generate(50, 2);

    CHECK_THROWS(s.ConfigureCache(true, 0), InvalidArgument);

    s.ConfigureCache(true, 3);
    bool hit = true;
    Person p0 = s.ReadPerson(0, hit);
    CHECK(!hit); // первое чтение: промах
    Person again = s.ReadPerson(0, hit);
    CHECK(hit && again == p0);
    CHECK(s.CacheHits() == 1 && s.CacheMisses() == 1);

    s.ReadPerson(1, hit);
    s.ReadPerson(2, hit);
    CHECK(s.CacheCount() == 3);
    s.ReadPerson(3, hit); // вытеснит самую давнюю (0)
    CHECK(s.CacheCount() == 3);
    s.ReadPerson(0, hit);
    CHECK(!hit); // нулевая запись была вытеснена

    // содержимое кеша от свежей к давней
    std::size_t order[8];
    std::size_t n = 0;
    s.ForEachCached([&](const std::size_t &id, const Person &) {
        if (n < 8)
            order[n++] = id;
    });
    CHECK(n == 3);
    CHECK(order[0] == 0 && order[1] == 3 && order[2] == 2);

    // чтение мимо кеша не трогает статистику
    std::size_t hitsBefore = s.CacheHits(), missesBefore = s.CacheMisses();
    s.ReadDirect(10);
    CHECK(s.CacheHits() == hitsBefore && s.CacheMisses() == missesBefore);

    // режим без кеша: попаданий не бывает, диск читается всегда
    s.ConfigureCache(false, 3);
    CHECK(!s.IsCacheEnabled());
    std::size_t reads = s.DiskReads();
    s.ReadPerson(5, hit);
    CHECK(!hit);
    s.ReadPerson(5, hit);
    CHECK(!hit);
    CHECK(s.DiskReads() == reads + 2);

    // повторное включение очищает кеш
    s.ConfigureCache(true, 3);
    CHECK(s.CacheCount() == 0 && s.CacheHits() == 0 && s.CacheMisses() == 0);
    s.ReadPerson(1, hit);
    s.ResetCache();
    CHECK(s.CacheCount() == 0 && s.CacheHits() == 0);

    CHECK_THROWS(s.ReadPerson(50, hit), IndexOutOfRange); // нет такой записи
    Remove(path);
}

// ---------- Benchmark ----------

static void TestBenchmark()
{
    const std::string path = TempPath("bench.bin");
    PersonFile file(path, PersonFile::Mode::Create);
    PersonGenerator gen(11);
    for (int i = 0; i < 500; ++i)
        file.Append(gen.Next());

    WorkloadSpec spec;
    spec.requests = 5000;
    spec.distribution = Distribution::Hot;
    spec.seed = 4;
    DynamicArray<std::size_t> hot = MakeWorkload(500, spec);

    SlowSource source(file, 0);
    RunResult none = RunWithoutCache(source, hot);
    CHECK(none.requests == 5000);
    CHECK(none.diskReads == 5000); // без кеша каждое обращение идёт на диск
    CHECK(none.hits == 0 && none.misses == 0 && none.HitRate() == 0.0);
    CHECK(!none.cancelled && none.seconds >= 0.0);

    RunResult cached = RunWithCache(source, 100, hot);
    CHECK(cached.requests == 5000);
    CHECK(cached.hits + cached.misses == cached.requests);
    CHECK(cached.diskReads == cached.misses); // на диск ходим только при промахе
    CHECK(cached.diskReads < none.diskReads);
    CHECK(cached.checksum == none.checksum); // режимы вернули одни и те же данные
    CHECK(cached.HitRate() > 0.5);           // горячие 100 записей помещаются в кеш на 100

    // кеш не меньше хранилища: промах только при первом обращении к записи
    RunResult big = RunWithCache(source, 500, hot);
    bool seen[500] = {};
    std::size_t distinct = 0;
    for (std::size_t i = 0; i < hot.GetLength(); ++i)
        if (!seen[hot[i]])
        {
            seen[hot[i]] = true;
            ++distinct;
        }
    CHECK(big.misses == distinct);
    CHECK(big.hits == hot.GetLength() - distinct);

    // кеш на одну запись
    RunResult one = RunWithCache(source, 1, hot);
    CHECK(one.hits + one.misses == one.requests);
    CHECK(one.checksum == none.checksum);

    // пустой поток запросов
    DynamicArray<std::size_t> nothing;
    RunResult empty = RunWithCache(source, 10, nothing);
    CHECK(empty.requests == 0 && empty.diskReads == 0 && empty.HitRate() == 0.0);
    CHECK_THROWS(RunWithCache(source, 0, hot), InvalidArgument); // размер кеша 0

    // равномерный поток при том же кеше хуже горячего
    spec.distribution = Distribution::Uniform;
    DynamicArray<std::size_t> uniform = MakeWorkload(500, spec);
    RunResult uni = RunWithCache(source, 100, uniform);
    CHECK(uni.HitRate() < cached.HitRate());

    // несуществующая запись в потоке: ошибка источника доходит до вызывающего
    DynamicArray<std::size_t> bad;
    bad.Append(1);
    bad.Append(9999);
    CHECK_THROWS(RunWithCache(source, 10, bad), IndexOutOfRange);

    // сравнение
    CompareResult cmp = Compare(file, 0, 100, hot);
    CHECK(cmp.SameData());
    CHECK(cmp.withoutCache.diskReads == 5000);
    CHECK(cmp.withCache.diskReads == cmp.withCache.misses);

    // прогресс и отмена
    std::size_t calls = 0;
    RunResult cancelled = RunWithCache(source, 100, hot, [&](std::size_t done, std::size_t total) {
        ++calls;
        CHECK(total == 5000 && done <= total);
        return done < 1500;
    });
    CHECK(cancelled.cancelled);
    CHECK(cancelled.requests < 5000 && cancelled.requests >= 1500);
    CHECK(calls >= 2);

    std::size_t cmpCalls = 0;
    std::size_t lastDone = 0;
    CompareResult full = Compare(file, 0, 100, hot, [&](std::size_t done, std::size_t total) {
        ++cmpCalls;
        CHECK(total == 10000);
        CHECK(done >= lastDone);
        lastDone = done;
        return true;
    });
    CHECK(cmpCalls > 0 && !full.withCache.cancelled);

    CompareResult stopEarly = Compare(file, 0, 100, hot, [](std::size_t, std::size_t) { return false; });
    CHECK(stopEarly.withoutCache.cancelled);
    CHECK(stopEarly.withCache.requests == 0); // до второго режима дело не дошло

    // искусственная задержка: 50 чтений по 300 мкс занимают не меньше 15 мс
    DynamicArray<std::size_t> few;
    for (std::size_t i = 0; i < 50; ++i)
        few.Append(i);
    SlowSource slow(file, 300);
    RunResult slowRun = RunWithoutCache(slow, few);
    CHECK(slowRun.seconds >= 0.015);
    CHECK(slowRun.diskReads == 50);

    Remove(path);
}

static void TestSweep()
{
    const std::string path = TempPath("sweep.bin");
    PersonFile file(path, PersonFile::Mode::Create);
    PersonGenerator gen(21);
    for (int i = 0; i < 400; ++i)
        file.Append(gen.Next());

    WorkloadSpec spec;
    spec.requests = 4000;
    spec.seed = 8;
    DynamicArray<std::size_t> ids = MakeWorkload(400, spec);

    DynamicArray<std::size_t> sizes;
    const std::size_t list[] = {1, 5, 20, 50, 100, 200, 400};
    for (std::size_t s : list)
        sizes.Append(s);

    SweepResult sweep = RunSweep(file, 0, sizes, ids);
    CHECK(!sweep.cancelled);
    CHECK(sweep.points.GetLength() == sizes.GetLength());
    CHECK(sweep.baseline.diskReads == 4000);

    // LRU подчиняется свойству включения: больший кеш не даёт меньше попаданий
    bool monotone = true, sameData = true, sizesMatch = true;
    for (std::size_t i = 0; i < sweep.points.GetLength(); ++i)
    {
        sizesMatch = sizesMatch && sweep.points[i].cacheSize == sizes[i];
        sameData = sameData && sweep.points[i].result.checksum == sweep.baseline.checksum;
        if (i > 0)
            monotone = monotone && sweep.points[i].result.hits >= sweep.points[i - 1].result.hits;
    }
    CHECK(monotone);
    CHECK(sameData);
    CHECK(sizesMatch);
    CHECK(sweep.points[0].result.HitRate() < sweep.points[sweep.points.GetLength() - 1].result.HitRate());

    // отмена посреди серии
    std::size_t calls = 0;
    SweepResult stopped = RunSweep(file, 0, sizes, ids, [&](std::size_t, std::size_t total) {
        CHECK(total == 4000 * 8);
        return ++calls < 10;
    });
    CHECK(stopped.cancelled);
    CHECK(stopped.points.GetLength() < sizes.GetLength());

    // CSV: заголовок, строка «без кеша» и по строке на каждый размер
    const std::string csvPath = TempPath("sweep.csv");
    WriteSweepCsv(csvPath, sweep);
    {
        std::ifstream in(csvPath);
        std::string line;
        std::size_t lines = 0;
        std::getline(in, line);
        CHECK(line == "mode,cache_size,requests,hits,misses,hit_rate,disk_reads,seconds");
        ++lines;
        std::getline(in, line);
        CHECK(line.rfind("no_cache,0,4000,0,0,0,4000,", 0) == 0);
        ++lines;
        std::getline(in, line);
        CHECK(line.rfind("lru_cache,1,4000,", 0) == 0);
        ++lines;
        while (std::getline(in, line))
            ++lines;
        CHECK(lines == 2 + sizes.GetLength());
    }

    CompareResult cmp = Compare(file, 0, 50, ids);
    const std::string cmpPath = TempPath("cmp.csv");
    WriteCompareCsv(cmpPath, cmp, 50);
    {
        std::ifstream in(cmpPath);
        std::string header, a, b, extra;
        std::getline(in, header);
        std::getline(in, a);
        std::getline(in, b);
        CHECK(!std::getline(in, extra));
        CHECK(a.rfind("no_cache,0,4000,", 0) == 0);
        CHECK(b.rfind("lru_cache,50,4000,", 0) == 0);
    }

    CHECK_THROWS(WriteSweepCsv(TempPath("no_dir") + "/x/y.csv", sweep), StorageException);
    CHECK_THROWS(WriteCompareCsv(TempPath("no_dir") + "/x/y.csv", cmp, 50), StorageException);

    Remove(csvPath);
    Remove(cmpPath);
    Remove(path);
}

int main()
{
    TestRng();
    TestGenerator();
    TestWorkload();
    TestChainStats();
    TestService();
    TestServiceCache();
    TestBenchmark();
    TestSweep();
    std::cout << (failures ? "ПРОВАЛЕНО" : "всё прошло") << ": проверок " << checks << ", провалов " << failures << "\n";
    return failures ? 1 : 0;
}
