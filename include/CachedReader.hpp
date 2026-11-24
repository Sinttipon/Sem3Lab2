#pragma once
#include <cstddef>
#include "Hashing.hpp"
#include "LRUCache.hpp"

// Кеширующий слой над медленным источником. Ключ любого типа TKey: номер записи,
// строка, составной ключ (Tuple) и так далее.
//
// Требования:
//  - TSource имеет метод TObject Read(const TKey &key) и бросает исключение, если объекта нет;
//  - для TKey есть HashCode (см. Hashing.hpp) и operator==, либо передана своя хеш-функция;
//  - TObject имеет конструктор по умолчанию.
//
// Сначала смотрим в LRU-кеш (хеш-таблица, O(1)), и только при промахе идём в источник
// и кладём результат в кеш. Вытеснение самой давней записи делает сам LRUCache.
//
//   CachedReader<int, Person, PersonFile> byPosition(file, 100);
//   CachedReader<std::string, Person, NameSource> byName(source, 100);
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
        object = source.Read(key); // если источник бросит исключение, кеш и статистика не меняются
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

    // Содержимое кеша для просмотра (от самой свежей записи к самой давней).
    const LRUCache<TKey, TObject> &GetCache() const { return cache; }

    void Reset()
    {
        cache.Clear();
        hits = misses = 0;
    }
};
