#pragma once
#include "HashTable.hpp"
#include "LinkedList.hpp"
#include "Exceptions.hpp"

template <typename TKey, typename TElement>
class LRUCache
{
private:
    struct CacheEntry
    {
        TKey key;
        TElement value;
        CacheEntry(const TKey &k, const TElement &v) : key(k), value(v) {}
    };

    using ListNode = typename LinkedList<CacheEntry *>::Node;

    int maxCapacity;
    LinkedList<CacheEntry *> usageOrder;
    HashTable<TKey, ListNode *> indexTable;

public:
    LRUCache(int cacheCapacity, int initialBuckets, int (*hashFunc)(TKey), double p, double q)
        : maxCapacity(cacheCapacity),
          indexTable(initialBuckets, hashFunc, p, q)
    {
        if (maxCapacity <= 0)
        {
            throw InvalidArgument("Вместимость LRU-кэша должна быть строго больше 0");
        }
        if (hashFunc == nullptr)
        {
            throw NullPointerException("Хеш-функция не может быть nullptr");
        }
    }

    ~LRUCache()
    {
        Clear();
    }

    LRUCache(const LRUCache &) = delete;
    LRUCache &operator=(const LRUCache &) = delete;

    int GetSize() const
    {
        return usageOrder.GetLength();
    }

    int GetMaxCapacity() const
    {
        return maxCapacity;
    }

    bool ContainsKey(const TKey &key) const
    {
        return indexTable.ContainsKey(key);
    }

    TElement Get(const TKey &key)
    {
        if (!indexTable.ContainsKey(key))
        {
            throw KeyNotFoundException("Запрашиваемый ключ отсутствует в LRU-кэше", "LRUCache::Get");
        }

        ListNode *node = indexTable.Get(key);
        usageOrder.MoveToFront(node);
        return node->data->value;
    }

    void Put(const TKey &key, const TElement &value)
    {
        if (indexTable.ContainsKey(key))
        {
            ListNode *node = indexTable.Get(key);
            node->data->value = value;
            usageOrder.MoveToFront(node);
            return;
        }

        if (usageOrder.GetLength() >= maxCapacity)
        {
            CacheEntry *lruEntry = usageOrder.GetTailData();
            indexTable.Remove(lruEntry->key);
            usageOrder.PopBack();
            delete lruEntry;
        }

        CacheEntry *newEntry = new CacheEntry(key, value);
        ListNode *newNode = usageOrder.PushFront(newEntry);
        indexTable.Add(key, newNode);
    }

    void Remove(const TKey &key)
    {
        if (!indexTable.ContainsKey(key))
        {
            throw KeyNotFoundException("Попытка удаления несуществующего ключа из LRU-кэша", "LRUCache::Remove");
        }

        ListNode *node = indexTable.Get(key);
        CacheEntry *entryToDelete = node->data;

        indexTable.Remove(key);
        usageOrder.RemoveNode(node);
        delete entryToDelete;
    }

    void Clear()
    {
        while (!usageOrder.IsEmpty())
        {
            CacheEntry *entry = usageOrder.GetTailData();
            usageOrder.PopBack();
            delete entry;
        }
        indexTable.Clear();
    }
};