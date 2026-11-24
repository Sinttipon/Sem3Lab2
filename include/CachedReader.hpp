#pragma once
#include <cstddef>
#include "Hashing.hpp"
#include "LRUCache.hpp"

template <typename TKey, typename TObject, typename TSource>
class CachedReader
{
    TSource &source;
    LRUCache<TKey, TObject> cache;
    std::size_t hits = 0;
    std::size_t misses = 0;

public:
    CachedReader(TSource &src, std::size_t cacheSize, int (*hashFunc)(const TKey &) = &HashKey<TKey>,
                 std::size_t initialBuckets = 64, double p = 2.0, double q = 2.0)
        : source(src), cache(cacheSize, initialBuckets, hashFunc, p, q) {}

    TObject Read(const TKey &key)
    {
        TObject object;
        if (cache.TryGet(key, object))
        {
            ++hits;
            return object;
        }
        object = source.Read(key); 
        ++misses;
        cache.Put(key, object);
        return object;
    }

    std::size_t GetHits() const { return hits; }
    std::size_t GetMisses() const { return misses; }
    double GetHitRate() const
    {
        std::size_t total = hits + misses;
        return total == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(total);
    }

    const LRUCache<TKey, TObject> &GetCache() const { return cache; }

    void Reset()
    {
        cache.Clear();
        hits = misses = 0;
    }
};
