#include <climits>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "DynamicArray.hpp"
#include "Experiment.hpp"
#include "HashTable.hpp"
#include "Hashing.hpp"
#include "LRUCache.hpp"
#include "Pair.hpp"
#include "People.hpp"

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

    DynamicArray<int> b;
    b.Append(7);
    for (int i = 0; i < 50; ++i)
        b.Append(b[0]);
    CHECK(b.GetLength() == 51 && b[50] == 7);

    DynamicArray<int> copy(a);
    copy[0] = -1;
    CHECK(a[0] == 0 && copy[0] == -1 && copy.GetLength() == 1000);
    DynamicArray<int> assigned;
    assigned.Append(5);
    assigned = a;
    CHECK(assigned == a);
    assigned = assigned;
    CHECK(assigned == a);
    DynamicArray<int> moved(static_cast<DynamicArray<int> &&>(copy));
    CHECK(moved.GetLength() == 1000 && copy.GetLength() == 0);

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

    DynamicArray<std::string> s;
    s.Append("alpha");
    s.Append("beta");
    CHECK(s[1] == "beta");
}

static void TestPair()
{
    Pair<int, std::string> p(1, "a");
    CHECK(p.first == 1 && p.second == "a");
    CHECK(p == MakePair(1, std::string("a")));
    CHECK(p != MakePair(2, std::string("a")));
    Pair<int, int> zero;
    CHECK(zero.first == 0 && zero.second == 0);
}

static void TestHashing()
{
    CHECK(HashCode(std::string("abc")) == HashCode(std::string("abc")));
    CHECK(HashCode(std::string("abc")) != HashCode(std::string("abd")));
    CHECK(HashCode(MakePair(3, 4)) == HashCode(MakePair(3, 4)));
    CHECK(HashCode(MakePair(3, 4)) != HashCode(MakePair(4, 3)));
    HashTable<int, int> t(10, &HashKey<int>, 2, 2);
    t.Add(INT_MIN, 1);
    t.Add(INT_MAX, 2);
    CHECK(t.Get(INT_MIN) == 1 && t.Get(INT_MAX) == 2);
    HashTable<Pair<int, int>, int> cells(10, &HashKey<Pair<int, int>>, 2, 2);
    cells.Add(MakePair(1, 2), 12);
    cells.Add(MakePair(2, 1), 21);
    CHECK(cells.Get(MakePair(1, 2)) == 12 && cells.Get(MakePair(2, 1)) == 21);
}

using Table = HashTable<int, std::string>;

static void TestIterator()
{
    {
        Table t(10, &HashKey<int>, 2, 2);
        auto it = t.GetIterator();
        CHECK(!it->HasNext());
        CHECK(!it->Next());
        CHECK(!it->Next());
        CHECK_THROWS(it->GetCurrentItem(), DataStructureException);
        Table::Item item;
        CHECK(!it->TryGetCurrentItem(item));
    }
    {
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
    {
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
            CHECK(!seen.ContainsKey(item.first));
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
    {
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
    {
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
        if (items.GetLength() >= capacity)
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
        if (ok && step % 1000 == 0)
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

static void TestUnsignedTraps()
{
    int negative = -5;
    CHECK_THROWS((HashTable<int, int>(negative, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((HashTable<int, int>(0, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((LRUCache<int, int>(negative, 10, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((LRUCache<int, int>(0, 10, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((LRUCache<int, int>(5, 0, &HashKey<int>, 2, 2)), InvalidArgument);
    CHECK_THROWS((LRUCache<int, int>(5, 10, &HashKey<int>, 1.5, 2)), InvalidArgument);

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
    CHECK_THROWS(empty.Get(0), IndexOutOfRange);

    LRUCache<int, int> cache(3, 10, &HashKey<int>, 2, 2);
    int value = 0;
    CHECK(cache.GetCount() == 0 && !cache.TryGet(1, value));
    CHECK_THROWS(cache.Get(1), KeyNotFoundException);
    CHECK_THROWS(cache.Remove(1), KeyNotFoundException);
    cache.Clear();
    CHECK(cache.GetCount() == 0);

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

}

static std::string TempPath(const char *name)
{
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

static void TestPeopleDb()
{
    std::string path = TempPath("db");
    DynamicArray<Person> all;
    {
        PeopleDb db;
        CHECK(!db.IsOpen());
        CHECK_THROWS(db.Add(Person("А", "", "Б", 1)), InvalidArgument);
        db.Create(path);
        CHECK(db.IsOpen() && db.GetCount() == 0);
        CHECK_THROWS(db.Read(0), IndexOutOfRange);
        Rng rng(7);
        for (int i = 0; i < 300; ++i)
        {
            all.Append(RandomPerson(rng));
            CHECK(db.Add(all[i]) == static_cast<std::size_t>(i));
        }
        CHECK(db.Read(0) == all[0] && db.Read(299) == all[299]);
        CHECK(db.GetDiskReads() == 2);
    }

    PeopleDb db;
    db.Open(path);
    CHECK(db.GetCount() == 300 && db.GetDiskReads() == 0);
    bool same = true;
    for (std::size_t i = 0; i < all.GetLength(); ++i)
        same = same && db.Read(i) == all[i];
    CHECK(same);

    const DynamicArray<std::size_t> *ivanov = db.FindByLastName("Иванов");
    std::size_t expected = 0;
    for (std::size_t i = 0; i < all.GetLength(); ++i)
        if (all[i].GetLastName() == "Иванов")
            ++expected;
    CHECK(ivanov != nullptr && ivanov->GetLength() == expected);
    bool matches = true;
    for (std::size_t i = 0; ivanov && i < ivanov->GetLength(); ++i)
        matches = matches && all[(*ivanov)[i]].GetLastName() == "Иванов";
    CHECK(matches);
    CHECK(db.FindByLastName("Нетакой") == nullptr);

    std::size_t id = db.Add(Person("Тест", "", "Уникальный", 2000));
    CHECK(id == 300);
    CHECK(db.FindByLastName("Уникальный") != nullptr && (*db.FindByLastName("Уникальный"))[0] == 300);

    db.Create(path);
    CHECK(db.GetCount() == 0 && db.FindByLastName("Иванов") == nullptr);
    std::remove(path.c_str());

    PeopleDb missing;
    CHECK_THROWS(missing.Open(TempPath("does_not_exist")), StorageException);
}

static void TestCachedPeople()
{
    std::string path = TempPath("cache");
    PeopleDb db;
    db.Create(path);
    Rng rng(3);
    for (int i = 0; i < 50; ++i)
        db.Add(RandomPerson(rng));

    CachedPeople reader(db, 3);
    bool hit = true;
    Person first = reader.Read(5, hit);
    CHECK(!hit && first == db.Read(5));
    std::size_t reads = db.GetDiskReads();
    CHECK(reader.Read(5, hit) == first && hit);
    CHECK(db.GetDiskReads() == reads);
    reader.Read(6, hit);
    reader.Read(7, hit);
    reader.Read(5, hit);
    reader.Read(8, hit);
    CHECK(reader.GetCache().ContainsKey(5) && !reader.GetCache().ContainsKey(6));
    CHECK(reader.GetCache().GetCount() == 3);
    CHECK(reader.GetHits() == 2 && reader.GetMisses() == 4);
    CHECK_THROWS(reader.Read(1000, hit), IndexOutOfRange);
    CHECK(reader.GetCache().GetCount() == 3);
    reader.Reset(10);
    CHECK(reader.GetCache().GetCount() == 0 && reader.GetHits() == 0 && reader.GetCache().GetCapacity() == 10);
    CHECK_THROWS(reader.Reset(0), InvalidArgument);
    CHECK(reader.GetCache().GetCapacity() == 10);
    std::remove(path.c_str());
}

static void TestExperiment()
{
    CHECK_THROWS(MakeRequests(10, 0, 0.2, 0.8, 1), InvalidArgument);
    CHECK_THROWS(MakeRequests(10, 100, 0.0, 0.8, 1), InvalidArgument);
    CHECK_THROWS(MakeRequests(10, 100, 0.2, 1.5, 1), InvalidArgument);

    DynamicArray<std::size_t> a = MakeRequests(5000, 100, 0.2, 0.8, 1);
    DynamicArray<std::size_t> b = MakeRequests(5000, 100, 0.2, 0.8, 1);
    CHECK(a == b && a.GetLength() == 5000);
    std::size_t hot = 0;
    bool inRange = true;
    for (std::size_t id : a)
    {
        inRange = inRange && id < 100;
        if (id < 20)
            ++hot;
    }
    CHECK(inRange && hot > 3600 && hot < 4400);
    DynamicArray<std::size_t> all = MakeRequests(100, 10, 1.0, 0.0, 2);
    bool allInRange = true;
    for (std::size_t id : all)
        allInRange = allInRange && id < 10;
    CHECK(allInRange);

    std::string path = TempPath("experiment");
    PeopleDb db;
    db.Create(path);
    Rng rng(5);
    for (int i = 0; i < 200; ++i)
        db.Add(RandomPerson(rng));

    DynamicArray<std::size_t> sizes;
    sizes.Append(10);
    sizes.Append(50);
    sizes.Append(200);
    DynamicArray<std::size_t> requests = MakeRequests(4000, 200, 0.2, 0.8, 9);
    DynamicArray<RunResult> results = RunSeries(db, requests, sizes, 0);
    CHECK(results.GetLength() == 4);
    CHECK(results[0].cacheSize == 0 && results[0].diskReads == 4000 && results[0].hits == 0);
    CHECK(results[1].hits + results[1].misses == 4000 && results[1].diskReads == results[1].misses);
    CHECK(results[1].HitRate() < results[2].HitRate() && results[2].HitRate() < results[3].HitRate());
    CHECK(results[3].misses <= 200);

    std::string csv = TempPath("experiment_csv");
    SaveCsv(csv, results);
    std::ifstream in(csv);
    std::string line;
    int lines = 0;
    while (std::getline(in, line))
        ++lines;
    CHECK(lines == 5);
    in.close();
    std::remove(csv.c_str());
    std::remove(path.c_str());
}

int main()
{
    TestDynamicArray();
    TestPair();
    TestHashing();
    TestIterator();
    TestLruAgainstModel();
    TestUnsignedTraps();
    TestPerson();
    TestPeopleDb();
    TestCachedPeople();
    TestExperiment();
    std::cout << (failures ? "ПРОВАЛЕНО" : "всё прошло") << ": проверок " << checks << ", провалов " << failures << "\n";
    return failures ? 1 : 0;
}
