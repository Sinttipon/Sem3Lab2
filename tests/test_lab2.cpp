// Тесты ЛР-2: свои контейнеры, итератор хеш-таблицы, LRU против эталона, файловое хранилище,
// кеш над диском, индексы. Без std-коллекций и без внешних библиотек:
// простой счётчик проверок, код возврата != 0 при провале.
#include <climits>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "AttributeIndex.hpp"
#include "CachedReader.hpp"
#include "DynamicArray.hpp"
#include "HashTable.hpp"
#include "Hashing.hpp"
#include "LRUCache.hpp"
#include "Pair.hpp"
#include "Person.hpp"
#include "PersonFile.hpp"
#include "Tuple.hpp"

static int failures = 0;
static int checks = 0;
#define CHECK(cond)                                                                        \
    do                                                                                     \
    {                                                                                      \
        ++checks;                                                                          \
        if (!(cond))                                                                       \
        {                                                                                  \
            ++failures;                                                                    \
            std::cout << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond << "\n";    \
        }                                                                                  \
    } while (0)

#define CHECK_THROWS(expr, ExType)                                                         \
    do                                                                                     \
    {                                                                                      \
        ++checks;                                                                          \
        bool thrown_ = false;                                                              \
        try                                                                                \
        {                                                                                  \
            expr;                                                                          \
        }                                                                                  \
        catch (const ExType &)                                                             \
        {                                                                                  \
            thrown_ = true;                                                                \
        }                                                                                  \
        if (!thrown_)                                                                      \
        {                                                                                  \
            ++failures;                                                                    \
            std::cout << "FAIL " << __FILE__ << ":" << __LINE__ << "  нет исключения " #ExType ": " #expr "\n"; \
        }                                                                                  \
    } while (0)

// ---------- DynamicArray, Pair, Tuple ----------

static void TestDynamicArray()
{
    DynamicArray<int> a;
    CHECK(a.IsEmpty() && a.GetLength() == 0);
    CHECK_THROWS(a.Get(0), IndexOutOfRange);
    for (int i = 0; i < 1000; ++i)
        a.Append(i * 2);
    CHECK(a.GetLength() == 1000 && a.GetCapacity() >= 1000);
    bool ok = true;
    for (int i = 0; i < 1000; ++i)
        ok = ok && a[i] == i * 2;
    CHECK(ok);
    CHECK_THROWS(a.Get(1000), IndexOutOfRange);
    CHECK_THROWS(a.Get(-1), IndexOutOfRange);

    // Append собственного элемента при перестройке блока
    DynamicArray<int> b;
    b.Append(7);
    for (int i = 0; i < 50; ++i)
        b.Append(b[0]);
    CHECK(b.GetLength() == 51 && b[50] == 7);

    // копия независима, присваивание и перенос
    DynamicArray<int> copy(a);
    copy[0] = -1;
    CHECK(a[0] == 0 && copy[0] == -1 && copy.GetLength() == 1000);
    DynamicArray<int> assigned;
    assigned.Append(5);
    assigned = a;
    CHECK(assigned == a);
    assigned = assigned; // самоприсваивание
    CHECK(assigned == a);
    DynamicArray<int> moved(static_cast<DynamicArray<int> &&>(copy));
    CHECK(moved.GetLength() == 1000 && copy.GetLength() == 0);

    // сравнение и обход range-for
    DynamicArray<int> c;
    c.Append(1);
    c.Append(2);
    DynamicArray<int> d;
    d.Append(1);
    d.Append(2);
    CHECK(c == d);
    d.Append(3);
    CHECK(c != d);
    int sum = 0;
    for (int x : d)
        sum += x;
    CHECK(sum == 6);
    d.Clear();
    CHECK(d.IsEmpty());
    d.Append(9);
    CHECK(d[0] == 9);

    // не только int
    DynamicArray<std::string> s;
    s.Append("alpha");
    s.Append("beta");
    CHECK(s[1] == "beta");
}

static void TestPairTuple()
{
    Pair<int, std::string> p(1, "a");
    CHECK(p.first == 1 && p.second == "a");
    CHECK(p == MakePair(1, std::string("a")));
    CHECK(p != MakePair(2, std::string("a")));
    Pair<int, int> zero;
    CHECK(zero.first == 0 && zero.second == 0);

    auto t = MakeTuple(std::string("Иван"), std::string("Иванов"), 1990);
    CHECK(get<0>(t) == "Иван");
    CHECK(get<1>(t) == "Иванов");
    CHECK(get<2>(t) == 1990);
    CHECK(t == MakeTuple(std::string("Иван"), std::string("Иванов"), 1990));
    CHECK(t != MakeTuple(std::string("Иван"), std::string("Иванов"), 1991));
    CHECK(t != MakeTuple(std::string("Пётр"), std::string("Иванов"), 1990));
    auto single = MakeTuple(5);
    CHECK(get<0>(single) == 5);
    Tuple<int, int> defaulted;
    CHECK(get<0>(defaulted) == 0 && get<1>(defaulted) == 0);
    // запись через ссылку и чтение из const
    auto writable = MakeTuple(std::string("a"), 1);
    get<1>(writable) = 5;
    const auto &readOnly = writable;
    CHECK(get<1>(readOnly) == 5 && get<0>(readOnly) == "a");
    // ловушка равенства: кортежи, различающиеся ЛЮБОЙ частью, не равны (в том числе последней и первой)
    CHECK(!(MakeTuple(1, 2) == MakeTuple(9, 9)));
    CHECK(!(MakeTuple(1, 2) == MakeTuple(1, 3)));
    CHECK(!(MakeTuple(1, 2) == MakeTuple(0, 2)));
    CHECK(MakeTuple(1, 2) == MakeTuple(1, 2));
    CHECK(!(MakeTuple(7) == MakeTuple(8)));
    // та же ловушка для хеша: разные кортежи не должны все давать один код
    CHECK(HashCode(MakeTuple(1, 2)) != HashCode(MakeTuple(9, 9)));
    CHECK(HashCode(MakeTuple(7)) != HashCode(MakeTuple(8)));
    Tuple<int, int> copied = MakeTuple(3, 4);
    copied = MakeTuple(5, 6);
    CHECK(get<1>(copied) == 6);
}

// ---------- хеш-коды ----------

static void TestHashing()
{
    CHECK(HashCode(std::string("abc")) == HashCode(std::string("abc")));
    CHECK(HashCode(std::string("abc")) != HashCode(std::string("abd")));
    auto k1 = MakeTuple(std::string("Иван"), std::string("Иванов"), 1999);
    auto k2 = MakeTuple(std::string("Иван"), std::string("Иванов"), 1999);
    auto k3 = MakeTuple(std::string("Иван"), std::string("Иванов"), 2000);
    CHECK(HashCode(k1) == HashCode(k2)); // обязательное условие: равные ключи, равные коды
    CHECK(HashCode(k1) != HashCode(k3));
    CHECK(HashCode(MakeTuple(1, 2)) != HashCode(MakeTuple(2, 1))); // порядок частей важен
    CHECK(HashCode(MakePair(3, 4)) == HashCode(MakePair(3, 4)));
    CHECK(HashCode(MakePair(3, 4)) != HashCode(MakePair(4, 3)));
    HashTable<int, int> t(10, &HashKey<int>, 2, 2);
    t.Add(INT_MIN, 1);
    t.Add(INT_MAX, 2);
    CHECK(t.Get(INT_MIN) == 1 && t.Get(INT_MAX) == 2);
    // пара и кортеж как ключи таблицы
    HashTable<Pair<int, int>, int> cells(10, &HashKey<Pair<int, int>>, 2, 2);
    cells.Add(MakePair(1, 2), 12);
    cells.Add(MakePair(2, 1), 21);
    CHECK(cells.Get(MakePair(1, 2)) == 12 && cells.Get(MakePair(2, 1)) == 21);
}

// ---------- итератор ----------

using Table = HashTable<int, std::string>;

static void TestIterator()
{
    { // пустая таблица
        Table t(10, &HashKey<int>, 2, 2);
        auto it = t.GetIterator();
        CHECK(!it->HasNext());
        CHECK(!it->Next());
        CHECK(!it->Next());
        CHECK_THROWS(it->GetCurrentItem(), DataStructureException);
        Table::Item item;
        CHECK(!it->TryGetCurrentItem(item));
    }
    { // до первого Next итератор вне границ, HasNext не двигает
        Table t(10, &HashKey<int>, 2, 2);
        t.Add(1, "a");
        auto it = t.GetIterator();
        CHECK_THROWS(it->GetCurrentItem(), DataStructureException);
        CHECK(it->HasNext());
        CHECK(it->HasNext());
        CHECK_THROWS(it->GetCurrentItem(), DataStructureException);
        CHECK(it->Next());
        CHECK(it->GetCurrentItem() == MakePair(1, std::string("a")));
        CHECK(!it->HasNext());
        CHECK(!it->Next());
        CHECK_THROWS(it->GetCurrentItem(), DataStructureException);
    }
    { // каждая пара ровно один раз, в том числе при росте таблицы
        Table t(1, &HashKey<int>, 2, 1.5);
        DynamicArray<int> expected;
        for (int i = -500; i < 1500; i += 3)
        {
            t.Add(i, std::to_string(i));
            expected.Append(i);
        }
        HashTable<int, bool> seen(10, &HashKey<int>, 2, 2);
        auto it = t.GetIterator();
        std::size_t steps = 0;
        while (it->Next())
        {
            Table::Item item = it->GetCurrentItem();
            CHECK(item.second == std::to_string(item.first));
            CHECK(!seen.ContainsKey(item.first)); // без повторов
            seen.Add(item.first, true);
            Table::Item viaTry;
            CHECK(it->TryGetCurrentItem(viaTry) && viaTry == item);
            ++steps;
        }
        CHECK(steps == t.GetCount());
        CHECK(seen.GetCount() == expected.GetLength());
        for (int key : expected)
            CHECK(seen.ContainsKey(key));
    }
    { // HasNext согласован с Next
        Table t(4, &HashKey<int>, 2, 2);
        for (int i = 0; i < 40; ++i)
            t.Add(i * 7, "x");
        auto it = t.GetIterator();
        int n = 0;
        while (it->HasNext())
        {
            CHECK(it->Next());
            ++n;
        }
        CHECK(n == 40);
        CHECK(!it->Next());
    }
    { // все ключи в одной корзине
        HashTable<int, int> t(10, [](const int &) { return 0; }, 2, 2);
        for (int i = 0; i < 25; ++i)
            t.Add(i, i);
        auto it = t.GetIterator();
        int n = 0;
        while (it->Next())
            ++n;
        CHECK(n == 25);
    }
}

// ---------- LRU против эталона ----------

// Эталон: тупой, но очевидно верный LRU на массиве пар. Самая свежая запись в конце, поиск обходом.
class LruModel
{
    static constexpr std::size_t kNotFound = static_cast<std::size_t>(-1);
    DynamicArray<Pair<int, int>> items;
    std::size_t capacity;

    std::size_t Find(int key) const
    {
        for (std::size_t i = 0; i < items.GetLength(); ++i)
            if (items[i].first == key)
                return i;
        return kNotFound;
    }
    // index верный, значит длина >= 1 и GetLength() - 1 не уйдёт в минус
    void MoveToEnd(std::size_t index)
    {
        Pair<int, int> item = items[index];
        for (std::size_t i = index; i + 1 < items.GetLength(); ++i)
            items[i] = items[i + 1];
        items[items.GetLength() - 1] = item;
    }

public:
    explicit LruModel(std::size_t cap) : capacity(cap) {}
    std::size_t GetCount() const { return items.GetLength(); }
    bool Contains(int key) const { return Find(key) != kNotFound; }
    bool TryGet(int key, int &value)
    {
        std::size_t i = Find(key);
        if (i == kNotFound)
            return false;
        MoveToEnd(i);
        value = items[items.GetLength() - 1].second;
        return true;
    }
    void Put(int key, int value)
    {
        std::size_t i = Find(key);
        if (i != kNotFound)
        {
            items[i].second = value;
            MoveToEnd(i);
            return;
        }
        if (items.GetLength() >= capacity) // вытеснить самую давнюю: первую (capacity >= 1)
        {
            for (std::size_t j = 0; j + 1 < items.GetLength(); ++j)
                items[j] = items[j + 1];
            items[items.GetLength() - 1] = MakePair(key, value);
            return;
        }
        items.Append(MakePair(key, value));
    }
    bool Remove(int key)
    {
        std::size_t index = Find(key);
        if (index == kNotFound)
            return false;
        DynamicArray<Pair<int, int>> shorter;
        for (std::size_t j = 0; j < items.GetLength(); ++j)
            if (j != index)
                shorter.Append(items[j]);
        items = shorter;
        return true;
    }
    // i-я по свежести запись (0 = самая свежая), i < GetCount()
    const Pair<int, int> &ByFreshness(std::size_t i) const { return items[items.GetLength() - 1 - i]; }
};

static int HashZero(const int &) { return 0; }
static int HashMod3(const int &k) { return k % 3; }

template <typename HashFn>
static void StressLru(HashFn hash, std::size_t buckets, double p, double q, std::size_t cap, int keySpace, const char *name)
{
    LRUCache<int, int> cache(cap, buckets, hash, p, q);
    LruModel model(cap);
    unsigned seed = 2024;
    bool ok = true;
    for (int step = 0; step < 30000 && ok; ++step)
    {
        seed = seed * 1664525u + 1013904223u;
        int key = static_cast<int>((seed >> 8) % static_cast<unsigned>(keySpace));
        int op = static_cast<int>((seed >> 4) % 5);
        if (op < 2)
        {
            cache.Put(key, step);
            model.Put(key, step);
        }
        else if (op == 2)
        {
            int expectedValue = 0, gotValue = 0;
            bool expectedHit = model.TryGet(key, expectedValue);
            bool gotHit = cache.TryGet(key, gotValue);
            ok = expectedHit == gotHit && (!gotHit || expectedValue == gotValue);
        }
        else if (op == 3)
        {
            bool inModel = model.Remove(key);
            bool removed = true;
            try
            {
                cache.Remove(key);
            }
            catch (const KeyNotFoundException &)
            {
                removed = false;
            }
            ok = inModel == removed;
        }
        else
        {
            ok = cache.ContainsKey(key) == model.Contains(key);
        }
        ok = ok && cache.GetCount() == model.GetCount();
        if (ok && step % 1000 == 0) // сверяем содержимое и порядок свежести целиком
        {
            std::size_t i = 0;
            cache.ForEach([&](const int &k, const int &v)
                          {
                              if (i >= model.GetCount() || model.ByFreshness(i).first != k || model.ByFreshness(i).second != v)
                                  ok = false;
                              ++i;
                          });
            ok = ok && i == model.GetCount();
        }
    }
    CHECK(ok);
    if (!ok)
        std::cout << "  расхождение с эталоном: " << name << "\n";
}

static void TestLruAgainstModel()
{
    StressLru(&HashKey<int>, 16, 2, 2, 40, 100, "обычный хеш");
    StressLru(&HashMod3, 10, 4, 2, 40, 200, "много коллизий");
    StressLru(&HashZero, 10, 2, 2, 25, 60, "все в одной корзине");
    StressLru(&HashKey<int>, 1, 2, 1.5, 30, 80, "старт с ёмкости 1, дробный q");
    StressLru(&HashKey<int>, 10, 8, 4, 5, 20, "маленький кеш");
    StressLru(&HashKey<int>, 10, 2, 2, 1, 5, "кеш на одну запись");
}

// ---------- файловое хранилище ----------

static std::string TempPath(const char *name)
{
    // временная папка ОС: на Windows это не /tmp
    return (std::filesystem::temp_directory_path() / (std::string("lab2_test_") + name + ".bin")).string();
}

static void TestPerson()
{
    Person p("Иван", "Петрович", "Сидоров", 1990);
    CHECK(p.GetFullName() == "Иван Петрович Сидоров");
    CHECK(p.GetFIO() == "Сидоров И.П.");
    CHECK(p.GetAge(2019) == 29);
    Person noMiddle("Anna", "", "Lee", 2000);
    CHECK(noMiddle.GetFullName() == "Anna Lee");
    CHECK(noMiddle.GetFIO() == "Lee A.");
    CHECK(Person().GetFIO() == "");
}

static std::string ReadWholeFile(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    in.seekg(0, std::ios::end);
    std::string bytes(static_cast<std::size_t>(in.tellg()), '\0');
    in.seekg(0, std::ios::beg);
    in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return bytes;
}

static void TestPersonFile()
{
    std::string path = TempPath("people");
    DynamicArray<Person> source;
    source.Append(Person("Иван", "Петрович", "Сидоров", 1990));
    source.Append(Person("Anna", "", "Lee", 2000));
    source.Append(Person("", "", "", 0));
    source.Append(Person("Мария", "Ивановна", "Кузнецова", 1985));
    {
        PersonFile f(path, PersonFile::Mode::Create);
        CHECK(f.GetCount() == 0);
        for (std::size_t i = 0; i < source.GetLength(); ++i)
            CHECK(f.Append(source[i]) == i);
        CHECK(f.GetCount() == 4);
        for (int i = 3; i >= 0; --i) // произвольный порядок чтения
            CHECK(f.Read(i) == source[i]);
        CHECK(f.GetReadCount() == 4);
        CHECK_THROWS(f.Read(-1), IndexOutOfRange);
        CHECK_THROWS(f.Read(4), IndexOutOfRange);
        CHECK(f.GetReadCount() == 4); // неудачное чтение не считается
    }
    { // данные пережили закрытие файла
        PersonFile f(path, PersonFile::Mode::Open);
        CHECK(f.GetCount() == 4);
        CHECK(f.Read(0) == source[0] && f.Read(3) == source[3]);
        CHECK(f.Append(Person("Новый", "", "Человек", 2001)) == 4);
        CHECK(f.Read(4).GetLastName() == "Человек");
    }
    { // Create очищает прежнее содержимое
        PersonFile f(path, PersonFile::Mode::Create);
        CHECK(f.GetCount() == 0);
    }
    CHECK_THROWS(PersonFile("/nonexistent_dir_lab2/x.bin", PersonFile::Mode::Create), StorageException);
    CHECK_THROWS(PersonFile("/nonexistent_dir_lab2/x.bin", PersonFile::Mode::Open), StorageException);

    { // обрезанный файл: Open обязан заметить повреждение
        {
            PersonFile f(path, PersonFile::Mode::Create);
            f.Append(Person("Иван", "Петрович", "Сидоров", 1990));
        }
        std::string bytes = ReadWholeFile(path);
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size() - 3));
    }
    CHECK_THROWS(PersonFile(path, PersonFile::Mode::Open), StorageException);
    { // абсурдная длина строки
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        unsigned int huge = 0xFFFFFFF0u;
        out.write(reinterpret_cast<const char *>(&huge), sizeof(huge));
    }
    CHECK_THROWS(PersonFile(path, PersonFile::Mode::Open), StorageException);
    std::remove(path.c_str());
}

static Person MakePerson(int i)
{
    static const char *first[] = {"Иван", "Пётр", "Анна", "Мария", "Олег"};
    static const char *last[] = {"Иванов", "Петров", "Сидоров", "Кузнецов"};
    return Person(first[i % 5], "", std::string(last[(i / 5) % 4]) + std::to_string(i / 20), 1950 + i % 60);
}

static void TestCachedReader()
{
    std::string path = TempPath("cache");
    PersonFile file(path, PersonFile::Mode::Create);
    const int N = 200;
    for (int i = 0; i < N; ++i)
        file.Append(MakePerson(i));

    CachedReader<PersonFile::RecordId, Person, PersonFile> cache(file, 10);
    CHECK(cache.Read(5) == MakePerson(5));
    CHECK(cache.GetMisses() == 1 && cache.GetHits() == 0 && file.GetReadCount() == 1);
    CHECK(cache.Read(5) == MakePerson(5));
    CHECK(cache.GetMisses() == 1 && cache.GetHits() == 1 && file.GetReadCount() == 1);
    CHECK_THROWS(cache.Read(N), IndexOutOfRange);
    CHECK(cache.GetMisses() == 1); // ошибка источника не засоряет статистику и кеш
    CHECK(cache.GetCache().GetCount() == 1);

    cache.Reset();
    std::size_t diskBefore = file.GetReadCount();
    for (int i = 0; i < 10; ++i)
        cache.Read(i);
    cache.Read(0);   // 0 снова самая свежая
    cache.Read(100); // вытесняет самую давнюю: это 1
    CHECK(cache.GetCache().GetCount() == 10);
    CHECK(cache.GetCache().ContainsKey(0));
    CHECK(!cache.GetCache().ContainsKey(1));
    CHECK(file.GetReadCount() - diskBefore == 11);
    int firstKey = -1;
    cache.GetCache().ForEach([&](const int &k, const Person &)
                             {
                                 if (firstKey < 0)
                                     firstKey = k;
                             });
    CHECK(firstKey == 100);

    // «горячие» данные: 90% обращений к 8 записям
    cache.Reset();
    std::size_t diskStart = file.GetReadCount();
    unsigned seed = 12345;
    const int reads = 20000;
    for (int i = 0; i < reads; ++i)
    {
        seed = seed * 1103515245u + 12345u;
        int id = ((seed >> 16) % 10 < 9) ? static_cast<int>((seed >> 8) % 8) : static_cast<int>((seed >> 8) % N);
        CHECK(cache.Read(id) == MakePerson(id));
    }
    std::size_t diskReads = file.GetReadCount() - diskStart;
    CHECK(diskReads == cache.GetMisses());
    CHECK(cache.GetHitRate() > 0.8);
    CHECK(diskReads < reads / 5);
    std::cout << "кеш на 10 записей, 20000 чтений: попаданий " << cache.GetHits() << ", обращений к диску " << diskReads
              << ", hit rate " << cache.GetHitRate() << "\n";
    std::remove(path.c_str());
}

// ---------- индексы ----------

static void TestAttributeIndex()
{
    std::string path = TempPath("index");
    PersonFile file(path, PersonFile::Mode::Create);
    DynamicArray<Person> all;
    for (int i = 0; i < 400; ++i)
    {
        all.Append(MakePerson(i));
        file.Append(all[i]);
    }
    // явные однофамильцы и полные тёзки
    all.Append(Person("Иван", "", "Иванов0", 1950));
    file.Append(all[all.GetLength() - 1]);
    all.Append(Person("Иван", "", "Иванов0", 1950));
    file.Append(all[all.GetLength() - 1]);
    const std::size_t count = file.GetCount();

    // простой атрибут: FullName, данные читаются с диска
    AttributeIndex<Person, std::string> byName([](const Person &p) { return p.GetFullName(); });
    byName.Build(count, [&](std::size_t id) { return file.Read(id); });
    const char *names[] = {"Иван Иванов0", "Анна Сидоров3", "Олег Петров10", "Несуществующий Человек"};
    for (const char *name : names)
    {
        DynamicArray<std::size_t> expected; // эталон: полный перебор
        for (std::size_t id = 0; id < count; ++id)
            if (all[id].GetFullName() == name)
                expected.Append(id);
        const DynamicArray<std::size_t> *got = byName.Lookup(name);
        if (expected.IsEmpty())
            CHECK(got == nullptr && !byName.Contains(name));
        else
            CHECK(got != nullptr && *got == expected);
    }

    // составной атрибут (FirstName, LastName, BirthYear)
    using Triple = Tuple<std::string, std::string, int>;
    AttributeIndex<Person, Triple> byTriple(
        [](const Person &p) { return Triple(p.GetFirstName(), p.GetLastName(), p.GetBirthYear()); });
    byTriple.Build(count, [&](std::size_t id) { return all[id]; }); // источником может быть и память
    const DynamicArray<std::size_t> *twins = byTriple.Lookup(Triple("Иван", "Иванов0", 1950));
    CHECK(twins != nullptr && twins->GetLength() >= 2);
    CHECK(byTriple.Lookup(Triple("Иван", "Иванов0", 1951)) == nullptr); // отличается только годом
    if (twins != nullptr)
        for (std::size_t id : *twins)
            CHECK(all[id] == Person("Иван", "", "Иванов0", 1950));

    // составной атрибут (FullName, Age(2019)): производный атрибут, а не поле
    using NameAge = Tuple<std::string, int>;
    AttributeIndex<Person, NameAge> byNameAge([](const Person &p) { return NameAge(p.GetFullName(), p.GetAge(2019)); });
    byNameAge.Build(count, [&](std::size_t id) { return all[id]; });
    CHECK(byNameAge.Lookup(NameAge("Иван Иванов0", 69)) != nullptr);
    CHECK(byNameAge.Lookup(NameAge("Иван Иванов0", 70)) == nullptr);

    // сумма длин списков = число объектов: никого не потеряли и не продублировали
    std::size_t total = 0;
    auto it = byTriple.GetTable().GetIterator();
    while (it->Next())
        total += it->GetCurrentItem().second.GetLength();
    CHECK(total == count);
    CHECK(byTriple.GetKeyCount() <= count);

    CHECK_THROWS((AttributeIndex<Person, std::string>(nullptr)), NullPointerException);

    // индекс + кеш: ищем по атрибуту, объект берём через кеш
    CachedReader<PersonFile::RecordId, Person, PersonFile> cached(file, 16);
    for (int rep = 0; rep < 3; ++rep)
    {
        const DynamicArray<std::size_t> *ids = byName.Lookup("Иван Иванов0");
        CHECK(ids != nullptr);
        if (ids != nullptr)
            for (std::size_t id : *ids)
                CHECK(cached.Read(id).GetFullName() == "Иван Иванов0");
    }
    CHECK(cached.GetHits() > 0);
    byName.Clear();
    CHECK(byName.GetKeyCount() == 0 && byName.Lookup("Иван Иванов0") == nullptr);
    std::remove(path.c_str());
}

// ---------- ловушки беззнакового size_t ----------

static void TestUnsignedTraps()
{
    // отрицательное число, переданное как вместимость, не должно превращаться в new на 2^64 байт
    int negative = -5;
    CHECK_THROWS((HashTable<int, int>(negative, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((HashTable<int, int>(0, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((LRUCache<int, int>(negative, 10, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((LRUCache<int, int>(0, 10, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((LRUCache<int, int>(5, 0, &HashKey<int>, 2, 2)), InvalidArgument); // 0 корзин
    CHECK_THROWS((LRUCache<int, int>(5, 10, &HashKey<int>, 1.5, 2)), InvalidArgument); // p < q

    // пустой массив: нет выхода в минус при GetLength() - 1 и обращения к data[0]
    DynamicArray<int> empty;
    CHECK(empty.GetLength() == 0 && empty.IsEmpty());
    CHECK_THROWS(empty.Get(0), IndexOutOfRange);
    CHECK_THROWS(empty.Get(static_cast<std::size_t>(-1)), IndexOutOfRange);
    int visited = 0;
    for (int x : empty)
    {
        (void)x;
        ++visited;
    }
    CHECK(visited == 0);
    empty.Append(1);
    empty.Clear();
    CHECK_THROWS(empty.Get(0), IndexOutOfRange); // после Clear старые данные недоступны

    // пустой кеш и пустая таблица
    LRUCache<int, int> cache(3, 10, &HashKey<int>, 2, 2);
    int value = 0;
    CHECK(cache.GetCount() == 0 && !cache.TryGet(1, value));
    CHECK_THROWS(cache.Get(1), KeyNotFoundException);
    CHECK_THROWS(cache.Remove(1), KeyNotFoundException);
    cache.Clear();
    CHECK(cache.GetCount() == 0);

    // сжатие до минимума и повторный рост: нет «-1» в расчёте границы сжатия
    HashTable<int, int> t(10, &HashKey<int>, 4, 2);
    for (int i = 0; i < 500; ++i)
        t.Add(i, i);
    for (int i = 0; i < 500; ++i)
        t.Remove(i);
    CHECK(t.GetCount() == 0 && t.GetCapacity() >= 1);
    for (int i = 0; i < 50; ++i)
        t.Add(i, i);
    bool intact = true;
    for (int i = 0; i < 50; ++i)
        intact = intact && t.Get(i) == i;
    CHECK(intact);

    // номер записи вне файла и «отрицательный» номер
    std::string path = TempPath("traps");
    PersonFile file(path, PersonFile::Mode::Create);
    CHECK_THROWS(file.Read(0), IndexOutOfRange); // файл пуст
    file.Append(Person("А", "", "Б", 1));
    CHECK_THROWS(file.Read(static_cast<std::size_t>(-1)), IndexOutOfRange);
    CHECK(file.Read(0).GetLastName() == "Б");
    std::remove(path.c_str());
}

// ---------- ключи не только int ----------

// Источник, который ищет объект по значению атрибута (а не по позиции в файле):
// индекс подсказывает позицию, затем читаем запись с диска.
template <typename TKey>
class IndexedSource
{
    PersonFile &file;
    const AttributeIndex<Person, TKey> &index;

public:
    IndexedSource(PersonFile &f, const AttributeIndex<Person, TKey> &idx) : file(f), index(idx) {}
    Person Read(const TKey &key)
    {
        const DynamicArray<std::size_t> *ids = index.Lookup(key);
        if (ids == nullptr)
            throw KeyNotFoundException("IndexedSource::Read : нет такого ключа");
        return file.Read((*ids)[0]);
    }
};

static void TestGenericKeys()
{
    std::string path = TempPath("keys");
    PersonFile file(path, PersonFile::Mode::Create);
    DynamicArray<Person> all;
    for (int i = 0; i < 100; ++i) // полные имена в MakePerson уникальны
    {
        all.Append(MakePerson(i));
        file.Append(all[i]);
    }

    // --- кеш с ключом-строкой ---
    AttributeIndex<Person, std::string> byName([](const Person &p) { return p.GetFullName(); });
    byName.Build(file.GetCount(), [&](std::size_t id) { return all[id]; });
    IndexedSource<std::string> nameSource(file, byName);
    CachedReader<std::string, Person, IndexedSource<std::string>> nameCache(nameSource, 5);

    std::size_t diskBefore = file.GetReadCount();
    CHECK(nameCache.Read(all[3].GetFullName()) == all[3]);
    CHECK(nameCache.Read(all[3].GetFullName()) == all[3]);
    CHECK(nameCache.GetMisses() == 1 && nameCache.GetHits() == 1);
    CHECK(file.GetReadCount() - diskBefore == 1); // второй раз диск не трогали
    CHECK_THROWS(nameCache.Read("Нет Такого"), KeyNotFoundException);
    CHECK(nameCache.GetMisses() == 1 && nameCache.GetCache().GetCount() == 1); // ошибка не засоряет кеш
    for (int i = 10; i < 15; ++i) // 5 новых имён вытесняют самое давнее (all[3])
        CHECK(nameCache.Read(all[i].GetFullName()) == all[i]);
    CHECK(nameCache.GetCache().GetCount() == 5);
    CHECK(!nameCache.GetCache().ContainsKey(all[3].GetFullName()));
    CHECK(nameCache.GetCache().ContainsKey(all[14].GetFullName()));

    // --- кеш с составным ключом (Tuple) ---
    using Triple = Tuple<std::string, std::string, int>;
    AttributeIndex<Person, Triple> byTriple(
        [](const Person &p) { return Triple(p.GetFirstName(), p.GetLastName(), p.GetBirthYear()); });
    byTriple.Build(file.GetCount(), [&](std::size_t id) { return all[id]; });
    IndexedSource<Triple> tripleSource(file, byTriple);
    CachedReader<Triple, Person, IndexedSource<Triple>> tripleCache(tripleSource, 3);
    Triple key(all[7].GetFirstName(), all[7].GetLastName(), all[7].GetBirthYear());
    CHECK(tripleCache.Read(key) == all[7]);
    CHECK(tripleCache.Read(key) == all[7]);
    CHECK(tripleCache.GetHits() == 1 && tripleCache.GetMisses() == 1);
    CHECK_THROWS(tripleCache.Read(Triple("Иван", "Иванов", 1)), KeyNotFoundException);

    // --- свой тип ссылки в индексе: по году рождения находим ПОЛНЫЕ ИМЕНА, а не номера ---
    AttributeIndex<Person, int, std::string> yearToNames([](const Person &p) { return p.GetBirthYear(); });
    yearToNames.BuildFrom([&](auto visit)
                          {
                              for (std::size_t i = 0; i < all.GetLength(); ++i)
                                  visit(all[i], all[i].GetFullName());
                          });
    for (int year : {1950, 1977, 2005})
    {
        DynamicArray<std::string> expected;
        for (std::size_t i = 0; i < all.GetLength(); ++i)
            if (all[i].GetBirthYear() == year)
                expected.Append(all[i].GetFullName());
        const DynamicArray<std::string> *got = yearToNames.Lookup(year);
        if (expected.IsEmpty())
            CHECK(got == nullptr);
        else
            CHECK(got != nullptr && *got == expected);
    }
    // тип адреса записи задан в одном месте
    PersonFile::RecordId firstId = file.Append(Person("Тест", "", "Адрес", 2000));
    CHECK(firstId == 100);
    std::remove(path.c_str());
}

int main()
{
    TestDynamicArray();
    TestPairTuple();
    TestHashing();
    TestIterator();
    TestLruAgainstModel();
    TestPerson();
    TestPersonFile();
    TestCachedReader();
    TestAttributeIndex();
    TestGenericKeys();
    TestUnsignedTraps();
    std::cout << (failures ? "ПРОВАЛЕНО" : "всё прошло") << ": проверок " << checks << ", провалов " << failures << "\n";
    return failures ? 1 : 0;
}
