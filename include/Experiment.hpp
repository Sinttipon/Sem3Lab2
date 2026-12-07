#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include "DynamicArray.hpp"
#include "Exceptions.hpp"
#include "Hashing.hpp"
#include "LRUCache.hpp"
#include "People.hpp"

class CachedPeople
{
    PeopleDb &db;
    std::unique_ptr<LRUCache<std::size_t, Person>> cache;
    std::size_t hits = 0;
    std::size_t misses = 0;

public:
    CachedPeople(PeopleDb &database, std::size_t size) : db(database) { Reset(size); }

    void Reset(std::size_t size)
    {
        cache = std::make_unique<LRUCache<std::size_t, Person>>(size, 64, &HashKey<std::size_t>, 2, 2);
        hits = 0;
        misses = 0;
    }

    Person Read(std::size_t id, bool &hit)
    {
        Person person;
        hit = cache->TryGet(id, person);
        if (hit)
        {
            ++hits;
            return person;
        }
        person = db.Read(id);
        ++misses;
        cache->Put(id, person);
        return person;
    }

    std::size_t GetHits() const { return hits; }
    std::size_t GetMisses() const { return misses; }
    double GetHitRate() const { return hits + misses == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(hits + misses); }
    const LRUCache<std::size_t, Person> &GetCache() const { return *cache; }
};

struct RunResult
{
    std::size_t cacheSize = 0;
    std::size_t requests = 0;
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t diskReads = 0;
    double seconds = 0.0;

    double HitRate() const { return hits + misses == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(hits + misses); }
};

inline DynamicArray<std::size_t> MakeRequests(std::size_t count, std::size_t records, double hotShare, double hotProbability,
                                              std::uint64_t seed)
{
    if (records == 0)
        throw InvalidArgument("в файле нет записей");
    if (!(hotShare > 0.0 && hotShare <= 1.0) || !(hotProbability >= 0.0 && hotProbability <= 1.0))
        throw InvalidArgument("доли должны быть в диапазоне от 0 до 1");

    std::size_t hot = static_cast<std::size_t>(static_cast<double>(records) * hotShare);
    if (hot == 0)
        hot = 1;

    Rng rng(seed);
    DynamicArray<std::size_t> ids;
    for (std::size_t i = 0; i < count; ++i)
    {
        if (hot == records || rng.NextDouble() < hotProbability)
            ids.Append(rng.NextBelow(hot));
        else
            ids.Append(hot + rng.NextBelow(records - hot));
    }
    return ids;
}

inline void SimulateSlowDisk(std::size_t microseconds)
{
    auto end = std::chrono::steady_clock::now() + std::chrono::microseconds(microseconds);
    while (std::chrono::steady_clock::now() < end)
    {
    }
}

inline RunResult Run(PeopleDb &db, const DynamicArray<std::size_t> &ids, std::size_t cacheSize, std::size_t delayMicroseconds)
{
    RunResult result;
    result.cacheSize = cacheSize;
    result.requests = ids.GetLength();
    const std::size_t readsBefore = db.GetDiskReads();
    auto start = std::chrono::steady_clock::now();

    if (cacheSize == 0)
    {
        for (std::size_t i = 0; i < ids.GetLength(); ++i)
        {
            SimulateSlowDisk(delayMicroseconds);
            db.Read(ids[i]);
        }
    }
    else
    {
        CachedPeople reader(db, cacheSize);
        for (std::size_t i = 0; i < ids.GetLength(); ++i)
        {
            bool hit = false;
            reader.Read(ids[i], hit);
            if (!hit)
                SimulateSlowDisk(delayMicroseconds);
        }
        result.hits = reader.GetHits();
        result.misses = reader.GetMisses();
    }

    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    result.diskReads = db.GetDiskReads() - readsBefore;
    return result;
}

inline DynamicArray<RunResult> RunSeries(PeopleDb &db, const DynamicArray<std::size_t> &ids, const DynamicArray<std::size_t> &cacheSizes,
                                         std::size_t delayMicroseconds)
{
    for (std::size_t id = 0; id < db.GetCount(); ++id)
        db.Read(id);

    DynamicArray<RunResult> results;
    results.Append(Run(db, ids, 0, delayMicroseconds));
    for (std::size_t i = 0; i < cacheSizes.GetLength(); ++i)
        results.Append(Run(db, ids, cacheSizes[i], delayMicroseconds));
    return results;
}

inline void SaveCsv(const std::string &path, const DynamicArray<RunResult> &results)
{
    std::ofstream out(path, std::ios::trunc);
    if (!out)
        throw StorageException("не удалось создать файл '" + path + "'");
    out.precision(9);
    out << "cache_size,requests,hits,misses,hit_rate,disk_reads,seconds\n";
    for (const RunResult &r : results)
        out << r.cacheSize << ',' << r.requests << ',' << r.hits << ',' << r.misses << ',' << r.HitRate() << ',' << r.diskReads << ','
            << r.seconds << '\n';
    if (!out.flush())
        throw StorageException("ошибка записи файла '" + path + "'");
}
