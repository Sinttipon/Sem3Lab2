#pragma once
#include <cstddef>
#include <functional>
#include "DynamicArray.hpp"
#include "Hashing.hpp"
#include "HashTable.hpp"

// Индекс по одному атрибуту: IDictionary «значение атрибута -> ссылки на объекты».
// Ключ не уникален (однофамильцев может быть много), поэтому значение это список ссылок.
//
// TRef это тип ссылки на объект в основном хранилище: номер записи в файле (size_t по
// умолчанию, как PersonFile::RecordId), строковый идентификатор, указатель и т.д.
//
// Атрибут задаёт extractor. Для составного атрибута extractor возвращает Tuple,
// например (имя, фамилия, год рождения): HashKey и operator== для кортежей уже есть.
//
//   AttributeIndex<Person, Tuple<std::string, std::string, int>> byNameYear(
//       [](const Person &p) { return MakeTuple(p.GetFirstName(), p.GetLastName(), p.GetBirthYear()); });
//
// Индекс хранит только ссылки, сами объекты остаются в основном хранилище (в том числе на диске).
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

    // Добавляет в индекс объект, который в хранилище лежит по ссылке ref.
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

    // Построение по хранилищу с позиционным доступом: объекты 0..count-1 отдаёт get(i),
    // ссылкой становится сама позиция (TRef должен приводиться из size_t).
    // Подходит и для DynamicArray, и для PersonFile: get = [&](std::size_t i) { return file.Read(i); }
    template <typename Getter>
    void Build(std::size_t count, Getter get)
    {
        for (std::size_t i = 0; i < count; ++i)
            Insert(get(i), static_cast<TRef>(i));
    }

    // Построение по любому хранилищу: enumerate получает функцию visit(object, ref)
    // и должна вызвать её для каждого объекта. Так индексируют хранилища без позиций.
    template <typename Enumerator>
    void BuildFrom(Enumerator enumerate)
    {
        enumerate([this](const TObject &object, const TRef &ref) { Insert(object, ref); });
    }

    // Ссылки на объекты с таким значением атрибута; nullptr, если таких нет. Один поиск.
    const DynamicArray<TRef> *Lookup(const TKey &key) const { return table.Find(key); }

    bool Contains(const TKey &key) const { return table.ContainsKey(key); }

    std::size_t GetKeyCount() const { return table.GetCount(); }

    // Для обхода всех ключей (итератор по парам «ключ, список ссылок»).
    const HashTable<TKey, DynamicArray<TRef>> &GetTable() const { return table; }

    void Clear() { table.Clear(); }
};
