#pragma once
#include <stdexcept>
#include "Exceptions.hpp"

template <typename TKey, typename TElement>
class HashTable
{
private:
    struct HashNode
    {
        TKey key;
        TElement element;
        HashNode *next;
        HashNode(const TKey &k, const TElement &el) : key(k), element(el), next(nullptr) {}
    };

    int capacity;
    int count;
    double pFactor;
    double qFactor;

    HashNode **buckets;
    int (*hashCodeFunc)(TKey);

    int GetIndex(const TKey &key) const
    {
        int hash = hashCodeFunc(key);
        return (hash >= 0 ? hash : -hash) % capacity;
    }

    void Rehash(int newCapacity)
    {
        int oldCapacity = capacity;
        HashNode **oldBuckets = buckets;

        capacity = newCapacity;
        count = 0;
        buckets = new HashNode *[capacity];
        for (int i = 0; i < capacity; ++i)
        {
            buckets[i] = nullptr;
        }

        for (int i = 0; i < oldCapacity; ++i)
        {
            HashNode *current = oldBuckets[i];
            while (current != nullptr)
            {
                Add(current->key, current->element);
                HashNode *toDelete = current;
                current = current->next;
                delete toDelete;
            }
        }
        delete[] oldBuckets;
    }

public:
    HashTable(int initialCapacity, int (*hashFunc)(TKey), double p, double q)
        : capacity(initialCapacity), count(0), hashCodeFunc(hashFunc), pFactor(p), qFactor(q)
    {
        if (capacity <= 0)
        {
            throw InvalidArgument("Начальная емкость хеш-таблицы должна быть строго больше 0");
        }

        if (p < 0 || q <= 1.0)
        {
            throw InvalidArgument("Некорректные коэффициенты рехеширования: требуется p >= 0, q > 1.0");
        }

        buckets = new HashNode *[capacity];
        for (int i = 0; i < capacity; ++i)
        {
            buckets[i] = nullptr;
        }
    }

    ~HashTable()
    {
        Clear();
        delete[] buckets;
    }

    int GetCount() const { return count; }
    int GetCapacity() const { return capacity; }

    bool ContainsKey(const TKey &key) const
    {
        int index = GetIndex(key);
        HashNode *current = buckets[index];
        while (current != nullptr)
        {
            if (current->key == key)
                return true;
            current = current->next;
        }
        return false;
    }

    TElement Get(const TKey &key) const
    {
        int index = GetIndex(key);
        HashNode *current = buckets[index];
        while (current != nullptr)
        {
            if (current->key == key)
                return current->element;
            current = current->next;
        }
        throw KeyNotFoundException("Ключ отсутствует в хеш-таблице", "HashTable::Get");
    }

    void Add(const TKey &key, const TElement &element)
    {
        if (count >= capacity)
        {
            Rehash(static_cast<int>(capacity * qFactor));
        }

        int index = GetIndex(key);
        HashNode *current = buckets[index];

        while (current != nullptr)
        {
            if (current->key == key)
            {
                current->element = element;
                return;
            }
            current = current->next;
        }

        HashNode *newNode = new HashNode(key, element);
        newNode->next = buckets[index];
        buckets[index] = newNode;
        count++;
    }

    void Remove(const TKey &key)
    {
        int index = GetIndex(key);
        HashNode *current = buckets[index];
        HashNode *prev = nullptr;

        while (current != nullptr)
        {
            if (current->key == key)
            {
                if (prev == nullptr)
                {
                    buckets[index] = current->next;
                }
                else
                {
                    prev->next = current->next;
                }
                delete current;
                count--;

                if (count <= capacity * pFactor && capacity > 10)
                {
                    int newCap = static_cast<int>(capacity / qFactor);
                    if (newCap < 10)
                        newCap = 10;
                    Rehash(newCap);
                }
                return;
            }
            prev = current;
            current = current->next;
        }

        throw KeyNotFoundException("Попытка удаления несуществующего ключа", "HashTable::Remove");
    }

    void Clear()
    {
        for (int i = 0; i < capacity; ++i)
        {
            HashNode *current = buckets[i];
            while (current != nullptr)
            {
                HashNode *toDelete = current;
                current = current->next;
                delete toDelete;
            }
            buckets[i] = nullptr;
        }
        count = 0;
    }
};