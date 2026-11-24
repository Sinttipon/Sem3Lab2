#pragma once
#include <cstddef>
#include "Exceptions.hpp"
#include "HashTable.hpp"
#include "IDictionary.hpp"
#include "LinkedList.hpp"

template <typename TKey, typename TElement>
class LRUCache : public IDictionary<TKey, TElement>
{
private:
    using KeyList = LinkedList<const TKey *>;
    using ListNode = typename KeyList::Node;

    struct Slot
    {
        TElement value;
        ListNode *usage; 
    };

    std::size_t maxCapacity;
    KeyList usageOrder;         
    HashTable<TKey, Slot> index; 

    void EvictLeastRecentlyUsed()
    {
        const TKey *lruKey = usageOrder.GetTailData();
        usageOrder.PopBack();  
        index.Remove(*lruKey); 
    }

public:
    LRUCache(std::size_t cacheCapacity, std::size_t initialBuckets, int (*hashFunc)(const TKey &), double p, double q)
        : maxCapacity(cacheCapacity),
          index(initialBuckets, hashFunc, p, q)
    {
        if (maxCapacity == 0 || maxCapacity > static_cast<std::size_t>(-1) / 2)
        {
            throw InvalidArgument("Вместимость LRU-кэша должна быть строго больше 0");
        }
    }

    LRUCache(const LRUCache &) = delete;
    LRUCache &operator=(const LRUCache &) = delete;

    std::size_t GetCount() const override { return usageOrder.GetLength(); }
    std::size_t GetCapacity() const override { return maxCapacity; } 
    bool ContainsKey(const TKey &key) const override { return index.ContainsKey(key); }
    TElement Get(const TKey &key) override
    {
        Slot *slot = index.Find(key);
        if (slot == nullptr)
        {
            throw KeyNotFoundException("Ошибка в LRUCache::Get : ключ не найден в LRU-кэше");
        }
        usageOrder.MoveToFront(slot->usage);
        return slot->value;
    }
    bool TryGet(const TKey &key, TElement &out)
    {
        Slot *slot = index.Find(key);
        if (slot == nullptr)
            return false;
        usageOrder.MoveToFront(slot->usage);
        out = slot->value;
        return true;
    }
    void Add(const TKey &key, const TElement &value) override { Put(key, value); }
    void Remove(const TKey &key) override
    {
        Slot *slot = index.Find(key);
        if (slot == nullptr)
        {
            throw KeyNotFoundException("Ошибка в LRUCache::Remove : ключ не найден в LRU-кэше");
        }
        usageOrder.RemoveNode(slot->usage);
        index.Remove(key);
    }
    void Clear() override
    {
        usageOrder.Clear();
        index.Clear();
    }

    std::size_t GetSize() const { return GetCount(); }
    std::size_t GetMaxCapacity() const { return GetCapacity(); }

    void Put(const TKey &key, const TElement &value)
    {
        Slot *existing = index.Find(key);
        if (existing != nullptr)
        {
            existing->value = value;
            usageOrder.MoveToFront(existing->usage);
            return;
        }

        if (usageOrder.GetLength() >= maxCapacity)
        {
            EvictLeastRecentlyUsed();
        }

        auto entry = index.Insert(key, Slot{value, nullptr});
        try
        {
            entry.element->usage = usageOrder.PushFront(entry.key);
        }
        catch (...)
        {
            index.Remove(*entry.key); 
            throw;
        }
    }

    template <typename Function>
    void ForEach(Function f) const
    {
        for (const ListNode *node = usageOrder.GetHead(); node != nullptr; node = node->next)
        {
            const TKey &key = *node->data;
            f(key, index.Find(key)->value);
        }
    }
};
