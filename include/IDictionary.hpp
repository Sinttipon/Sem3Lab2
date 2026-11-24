#pragma once
#include <cstddef>

// Абстрактный контракт словаря (ассоциативная память) «ключ -> значение».
// Реализации: HashTable (хеш-таблица) и LRUCache (кеш с вытеснением).
//
// Get не объявлен const намеренно: в LRU-кеше успешное чтение меняет порядок свежести.
template <typename TKey, typename TElement>
class IDictionary
{
public:
    virtual ~IDictionary() = default;

    virtual std::size_t GetCount() const = 0;    // сколько элементов хранится сейчас
    virtual std::size_t GetCapacity() const = 0; // вместимость (у кеша это N, у таблицы число корзин)

    virtual bool ContainsKey(const TKey &key) const = 0;
    virtual TElement Get(const TKey &key) = 0; // бросает KeyNotFoundException, если ключа нет
    virtual void Add(const TKey &key, const TElement &element) = 0; // существующий ключ обновляется
    virtual void Remove(const TKey &key) = 0;                       // бросает KeyNotFoundException
    virtual void Clear() = 0;
};
