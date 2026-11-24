#pragma once
#include <cstddef>
#include <functional>
#include "DynamicArray.hpp"
#include "Hashing.hpp"
#include "HashTable.hpp"

template <typename TObject, typename TKey, typename TRef = std::size_t>
class AttributeIndex
{
public:
    using Extractor = std::function<TKey(const TObject &)>;

private:
    Extractor extract;
    HashTable<TKey, DynamicArray<TRef>> table;

public:
    explicit AttributeIndex(Extractor attribute, std::size_t initialBuckets = 16, double p = 2.0, double q = 2.0)
        : extract(std::move(attribute)), table(initialBuckets, &HashKey<TKey>, p, q)
    {
        if (!extract)
            throw NullPointerException("Функция извлечения атрибута не задана");
    }

    void Insert(const TObject &object, const TRef &ref)
    {
        TKey key = extract(object);
        if (DynamicArray<TRef> *refs = table.Find(key))
        {
            refs->Append(ref);
        }
        else
        {
            DynamicArray<TRef> fresh;
            fresh.Append(ref);
            table.Add(key, fresh);
        }
    }

    template <typename Getter>
    void Build(std::size_t count, Getter get)
    {
        for (std::size_t i = 0; i < count; ++i)
            Insert(get(i), static_cast<TRef>(i));
    }

    template <typename Enumerator>
    void BuildFrom(Enumerator enumerate)
    {
        enumerate([this](const TObject &object, const TRef &ref)
                  { Insert(object, ref); });
    }

    const DynamicArray<TRef> *Lookup(const TKey &key) const { return table.Find(key); }

    bool Contains(const TKey &key) const { return table.ContainsKey(key); }

    std::size_t GetKeyCount() const { return table.GetCount(); }

    const HashTable<TKey, DynamicArray<TRef>> &GetTable() const { return table; }

    void Clear() { table.Clear(); }
};
