#pragma once
#include <cstddef>
#include "Exceptions.hpp"
#include "HashTable.hpp"
#include "IDictionary.hpp"
#include "LinkedList.hpp"

// LRU-кеш = хеш-таблица + двусвязный список.
//
//  - Хеш-таблица владеет данными (ключ и значение) и даёт поиск по ключу за O(1) в среднем.
//  - Список хранит только порядок свежести: в узле лежит указатель на ключ внутри узла таблицы.
//    Ключ существует в единственном экземпляре.
//  - Из таблицы в список ведёт указатель Slot::usage, из списка в таблицу указатель на ключ.
//    Благодаря ему перенос в начало и вытеснение из хвоста не требуют обхода.
//
// Указатели остаются верными при перестройке таблицы: HashTable::Rehash перевешивает узлы,
// а не пересоздаёт их.
template <typename TKey, typename TElement>
class LRUCache : public IDictionary<TKey, TElement>
{
private:
    using KeyList = LinkedList<const TKey *>;
    using ListNode = typename KeyList::Node;

    struct Slot
    {
        TElement value;
        ListNode *usage; // узел списка, который отвечает за эту запись
    };

    std::size_t maxCapacity;
    KeyList usageOrder;             // голова = MRU, хвост = LRU
    HashTable<TKey, Slot> index;    // владелец данных

    void EvictLeastRecentlyUsed()
    {
        const TKey *lruKey = usageOrder.GetTailData();
        usageOrder.PopBack();  // сначала список: узел таблицы с ключом ещё жив
        index.Remove(*lruKey); // удаляет узел таблицы, на который указывал lruKey
    }

public:
    LRUCache(std::size_t cacheCapacity, std::size_t initialBuckets, int (*hashFunc)(const TKey &), double p, double q)
        : maxCapacity(cacheCapacity),
          index(initialBuckets, hashFunc, p, q)
    {
        if (maxCapacity == 0 || maxCapacity > static_cast<std::size_t>(-1) / 2) // 0 или «отрицательное»
        {
            throw InvalidArgument("Вместимость LRU-кэша должна быть строго больше 0");
        }
    }

    // Копирование запрещено (в таблице и списке указатели друг на друга).
    LRUCache(const LRUCache &) = delete;
    LRUCache &operator=(const LRUCache &) = delete;

    // --- интерфейс IDictionary ---
    std::size_t GetCount() const override { return usageOrder.GetLength(); }
    std::size_t GetCapacity() const override { return maxCapacity; } // вместимость кеша N, а не число корзин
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
    // Один поиск вместо ContainsKey + Get. При попадании запись становится самой свежей.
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

    // --- прежние имена, чтобы не ломать вызывающий код ---
    std::size_t GetSize() const { return GetCount(); }
    std::size_t GetMaxCapacity() const { return GetCapacity(); }

    // Запись по существующему ключу обновляет значение и делает запись самой свежей.
    // Новый ключ при полном кеше вытесняет самую давнюю запись.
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
            index.Remove(*entry.key); // не оставляем запись, о которой не знает список
            throw;
        }
    }

    // Обход содержимого от самой свежей записи к самой давней: f(const TKey&, const TElement&).
    // Порядок и состояние кеша не меняются.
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
