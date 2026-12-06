#include <gtest/gtest.h>
#include <string>
#include <cstdio>
#include <fstream>
#include "DynamicArray.hpp"
#include "HashTable.hpp"
#include "LRUCache.hpp"
#include "AttributeIndex.hpp"
#include "CachedReader.hpp"
#include "PersonFile.hpp"
#include "Person.hpp"
#include "Tuple.hpp"
#include "Pair.hpp"
#include "Exceptions.hpp"

TEST(DynamicArrayTest, BasicOperations)
{
    DynamicArray<int> arr;
    EXPECT_TRUE(arr.IsEmpty());
    EXPECT_EQ(arr.GetLength(), 0);

    arr.Append(10);
    arr.Append(20);
    EXPECT_EQ(arr.GetLength(), 2);
    EXPECT_EQ(arr[0], 10);
    EXPECT_EQ(arr[1], 20);

    arr.Clear();
    EXPECT_TRUE(arr.IsEmpty());

    EXPECT_THROW(arr.Get(0), IndexOutOfRange);
    EXPECT_THROW(arr.Get(100), IndexOutOfRange);
}

TEST(DynamicArrayTest, CopyAndMove)
{
    DynamicArray<std::string> arr1;
    arr1.Append("A");
    arr1.Append("B");

    DynamicArray<std::string> arr2 = arr1;
    EXPECT_EQ(arr2.GetLength(), 2);
    EXPECT_EQ(arr2[0], "A");

    DynamicArray<std::string> arr3 = std::move(arr2); 
    EXPECT_EQ(arr3.GetLength(), 2);
    EXPECT_TRUE(arr2.IsEmpty()); 
}

TEST(HashTableTest, BasicOperations)
{
    HashTable<std::string, int> table(10, &HashKey<std::string>, 2.0, 2.0);
    EXPECT_EQ(table.GetCount(), 0);

    table.Add("one", 1);
    table.Add("two", 2);
    EXPECT_EQ(table.GetCount(), 2);
    EXPECT_TRUE(table.ContainsKey("one"));
    EXPECT_EQ(table.Get("one"), 1);

    table.Remove("one");
    EXPECT_FALSE(table.ContainsKey("one"));
    EXPECT_EQ(table.GetCount(), 1);

    EXPECT_THROW(table.Get("three"), KeyNotFoundException);
    EXPECT_THROW(table.Remove("three"), KeyNotFoundException);
}


TEST(HashTableTest, IteratorTest)
{
    HashTable<int, std::string> table(10, &HashKey<int>, 2.0, 2.0);
    table.Add(1, "one");
    table.Add(2, "two");

    auto it = table.GetIterator();
    EXPECT_TRUE(it->HasNext());

    int count = 0;
    while (it->Next())
    {
        auto item = it->GetCurrentItem();
        EXPECT_TRUE(item.first == 1 || item.first == 2);
        count++;
    }
    EXPECT_EQ(count, 2);
    EXPECT_FALSE(it->HasNext());
}

TEST(LRUCacheTest, EvictionAndFreshness)
{
    LRUCache<int, std::string> cache(2, 10, &HashKey<int>, 2.0, 2.0);
    cache.Put(1, "one");
    cache.Put(2, "two");

    EXPECT_EQ(cache.GetCount(), 2);

    EXPECT_EQ(cache.Get(1), "one");

    cache.Put(3, "three");
    EXPECT_TRUE(cache.ContainsKey(1));
    EXPECT_FALSE(cache.ContainsKey(2));
    EXPECT_TRUE(cache.ContainsKey(3));

    cache.Put(1, "ONE");
    EXPECT_EQ(cache.GetCount(), 2);
    EXPECT_EQ(cache.Get(1), "ONE");
}

TEST(LRUCacheTest, CapacityOne)
{
    LRUCache<int, int> cache(1, 10, &HashKey<int>, 2.0, 2.0);
    cache.Put(1, 10);
    EXPECT_TRUE(cache.ContainsKey(1));
    cache.Put(2, 20);
    EXPECT_FALSE(cache.ContainsKey(1));
    EXPECT_TRUE(cache.ContainsKey(2));
}

TEST(LRUCacheTest, InvalidCapacity)
{
    auto construct_with_zero = []()
    {
        LRUCache<int, int> cache(0, 10, &HashKey<int>, 2.0, 2.0);
    };
    EXPECT_THROW(construct_with_zero(), InvalidArgument);
}

TEST(AttributeIndexTest, SimpleAndMultipleValues)
{
    AttributeIndex<Person, std::string> index([](const Person &p)
                                              { return p.GetLastName(); });
    Person p1("Ivan", "Ivanovich", "Ivanov", 1990);
    Person p2("Petr", "Petrovich", "Petrov", 1991);
    Person p3("Sidor", "Sidorovich", "Ivanov", 1992);

    index.Insert(p1, 0);
    index.Insert(p2, 1);
    index.Insert(p3, 2);

    EXPECT_TRUE(index.Contains("Ivanov"));
    EXPECT_EQ(index.GetKeyCount(), 2);

    auto refs = index.Lookup("Ivanov");
    ASSERT_NE(refs, nullptr);
    EXPECT_EQ(refs->GetLength(), 2);

    EXPECT_FALSE(index.Contains("Nonexistent"));
    EXPECT_EQ(index.Lookup("Nonexistent"), nullptr);
}

TEST(AttributeIndexTest, CompoundKey)
{
    using KeyType = Tuple<std::string, std::string>;
    AttributeIndex<Person, KeyType> index([](const Person &p)
                                          { return MakeTuple(p.GetFirstName(), p.GetLastName()); });

    Person p1("Ivan", "Ivanovich", "Ivanov", 1990);
    Person p2("Ivan", "Petrovich", "Petrov", 1991);

    index.Insert(p1, 0);
    index.Insert(p2, 1);

    auto refs = index.Lookup(MakeTuple(std::string("Ivan"), std::string("Ivanov")));
    ASSERT_NE(refs, nullptr);
    EXPECT_EQ((*refs)[0], 0);

    EXPECT_EQ(index.Lookup(MakeTuple(std::string("Ivanov"), std::string("Ivan"))), nullptr);
}

TEST(PersonFileTest, WriteReadAndScan)
{
    std::string filename = "test_file.bin";
    Person p1("Ivan", "Ivanovich", "Ivanov", 1990);
    Person p2("Petr", "Petrovich", "Petrov", 1991);

    {
        PersonFile file(filename, PersonFile::Mode::Create);
        auto id1 = file.Append(p1);
        auto id2 = file.Append(p2);
        EXPECT_EQ(id1, 0);
        EXPECT_EQ(id2, 1);
        EXPECT_EQ(file.GetCount(), 2);
        EXPECT_EQ(file.Read(0), p1);
        EXPECT_EQ(file.Read(1), p2);
    }

    {
        PersonFile file(filename, PersonFile::Mode::Open);
        EXPECT_EQ(file.GetCount(), 2);
        EXPECT_EQ(file.Read(0), p1);
        EXPECT_EQ(file.Read(1), p2);
    }

    std::remove(filename.c_str());
}

TEST(PersonFileTest, Errors)
{
    std::string filename = "test_err.bin";
    PersonFile file(filename, PersonFile::Mode::Create);
    Person p("A", "B", "C", 2000);
    file.Append(p);

    EXPECT_THROW(file.Read(5), IndexOutOfRange);

    std::remove(filename.c_str());
}

TEST(CachedReaderTest, HitMissStatistics)
{
    std::string filename = "test_cache.bin";
    {
        PersonFile file(filename, PersonFile::Mode::Create);
        file.Append(Person("A", "B", "C", 2000));
        file.Append(Person("D", "E", "F", 2001));
    }

    PersonFile file(filename, PersonFile::Mode::Open);
    CachedReader<std::size_t, Person, PersonFile> reader(file, 2);

    EXPECT_EQ(reader.GetHits(), 0);
    EXPECT_EQ(reader.GetMisses(), 0);

    Person p0 = reader.Read(0);
    EXPECT_EQ(reader.GetMisses(), 1);
    EXPECT_EQ(reader.GetHits(), 0);

    Person p0_again = reader.Read(0);
    EXPECT_EQ(reader.GetMisses(), 1);
    EXPECT_EQ(reader.GetHits(), 1);
    EXPECT_EQ(p0, p0_again);

    std::remove(filename.c_str());
}

TEST(TupleTest, EqualityAndHashing)
{
    auto t1 = MakeTuple(std::string("Ivan"), 1990);
    auto t2 = MakeTuple(std::string("Ivan"), 1990);
    auto t3 = MakeTuple(std::string("Petr"), 1990);
    auto t4 = MakeTuple(std::string("Ivan"), 1991);

    EXPECT_EQ(t1, t2);
    EXPECT_NE(t1, t3);
    EXPECT_NE(t1, t4);

    EXPECT_EQ(HashCode(t1), HashCode(t2));
    EXPECT_NE(HashCode(t1), HashCode(t3));
    EXPECT_NE(HashCode(t1), HashCode(t4));
}