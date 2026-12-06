#pragma once
#include <algorithm>
#include <cstddef>
#include <memory>
#include "Exceptions.hpp"
#include "IDictionary.hpp"
#include "IIterator.hpp"
#include "Pair.hpp"

// Хеш-таблица с цепочками коллизий и автоматической перестройкой.
//
// Перестройка по правилам лабы (p >= q > 1):
//  - если число элементов достигло вместимости (n == c), таблица расширяется в q раз;
//  - если n <= c / p, таблица сжимается в q раз (но не меньше kMinCapacity).
//
// Важно: при перестройке узлы НЕ пересоздаются, а перевешиваются в новые корзины.
// Поэтому адреса узлов (а значит и указатели, которые возвращают Insert и Find)
// остаются верными до тех пор, пока этот ключ не удалён (Remove) и таблица не очищена (Clear).
template <typename TKey, typename TElement>
class HashTable : public IDictionary<TKey, TElement>
{
public:
    using HashFunc = int (*)(const TKey &);

    // Элемент обхода: копия пары «ключ, значение».
    using Item = Pair<TKey, TElement>;

    // Указатели на ключ и значение внутри узла таблицы.
    struct Entry
    {
        const TKey *key;
        TElement *element;
    };

private:
    struct HashNode
    {
        TKey key;
        TElement element;
        HashNode *next;
        HashNode(const TKey &k, const TElement &el) : key(k), element(el), next(nullptr) {}
    };

    static constexpr std::size_t kMinCapacity = 10;
    // Отрицательное число, переданное как вместимость, становится огромным size_t.
    // Такие значения отсекаем с понятной ошибкой, а не падением в new.
    static constexpr std::size_t kMaxCapacity = static_cast<std::size_t>(-1) / 2;

    // порядок полей совпадает с порядком в списке инициализации конструктора
    std::size_t capacity;
    std::size_t count;
    double pFactor;
    double qFactor;
    HashNode **buckets;
    HashFunc hashCodeFunc;

    std::size_t GetIndex(const TKey &key) const
    {
        // через unsigned: у отрицательного хеша, в том числе INT_MIN, нет «минус хеша» в int
        unsigned int hash = static_cast<unsigned int>(hashCodeFunc(key));
        return static_cast<std::size_t>(hash) % capacity;
    }

    HashNode *FindNode(const TKey &key) const
    {
        for (HashNode *current = buckets[GetIndex(key)]; current != nullptr; current = current->next)
        {
            if (current->key == key)
                return current;
        }
        return nullptr;
    }

    // Новый массив корзин выделяется первым: если new бросит исключение, таблица не изменена.
    void Rehash(std::size_t newCapacity)
    {
        HashNode **newBuckets = new HashNode *[newCapacity]();
        HashNode **oldBuckets = buckets;
        const std::size_t oldCapacity = capacity;

        buckets = newBuckets;
        capacity = newCapacity;

        for (std::size_t i = 0; i < oldCapacity; ++i)
        {
            HashNode *current = oldBuckets[i];
            while (current != nullptr)
            {
                HashNode *next = current->next;
                std::size_t index = GetIndex(current->key);
                current->next = buckets[index];
                buckets[index] = current;
                current = next;
            }
        }
        delete[] oldBuckets;
    }

    void GrowIfFull()
    {
        if (count < capacity)
            return;
        // max(capacity + 1, ...): дробный q (например 1.5 при ёмкости 1) не должен давать нулевой рост
        std::size_t grown = std::max(capacity + 1, static_cast<std::size_t>(static_cast<double>(capacity) * qFactor));
        Rehash(grown);
    }

    void ShrinkIfSparse()
    {
        if (capacity <= kMinCapacity || static_cast<double>(count) > static_cast<double>(capacity) / pFactor)
            return;
        std::size_t shrunk = std::max({kMinCapacity, static_cast<std::size_t>(static_cast<double>(capacity) / qFactor), count + 1});
        if (shrunk < capacity)
            Rehash(shrunk);
    }

public:
    HashTable(std::size_t initialCapacity, HashFunc hashFunc, double p, double q)
        : capacity(initialCapacity), count(0), pFactor(p), qFactor(q), buckets(nullptr), hashCodeFunc(hashFunc)
    {
        if (capacity == 0 || capacity > kMaxCapacity)
            throw InvalidArgument("Начальная емкость хеш-таблицы должна быть строго больше 0 (и не отрицательной)");
        if (hashFunc == nullptr)
            throw NullPointerException("Хеш-функция не может быть nullptr");
        if (q <= 1.0 || p < q)
            throw InvalidArgument("Некорректные коэффициенты рехеширования: требуется p >= q > 1");

        buckets = new HashNode *[capacity]();
    }

    ~HashTable() override
    {
        Clear();
        delete[] buckets;
    }

    // Таблица владеет узлами через сырые указатели: копирование дало бы двойное удаление.
    HashTable(const HashTable &) = delete;
    HashTable &operator=(const HashTable &) = delete;

    // Итератор по парам (порядок обхода: по корзинам, внутри корзины по цепочке; он не связан
    // с порядком добавления). Действителен, пока таблица не изменяется.
    class Iterator : public IIterator<Item>
    {
        const HashTable *table;
        std::size_t nextBucket; // с какой корзины продолжать поиск (0 до начала, capacity после конца)
        const HashNode *node;   // nullptr, пока стоим вне элементов

        // Следующая позиция после (nb, n). Не меняет состояние итератора.
        bool Step(std::size_t &nb, const HashNode *&n) const
        {
            if (n != nullptr && n->next != nullptr)
            {
                n = n->next;
                return true;
            }
            for (std::size_t i = nb; i < table->capacity; ++i)
            {
                if (table->buckets[i] != nullptr)
                {
                    n = table->buckets[i];
                    nb = i + 1;
                    return true;
                }
            }
            return false;
        }

    public:
        explicit Iterator(const HashTable *t) : table(t), nextBucket(0), node(nullptr) {}

        Item GetCurrentItem() const override
        {
            if (node == nullptr)
                throw DataStructureException("Ошибка в HashTable::Iterator::GetCurrentItem : итератор вне границ коллекции");
            return Item(node->key, node->element);
        }

        bool HasNext() const override
        {
            std::size_t nb = nextBucket;
            const HashNode *n = node;
            return Step(nb, n);
        }

        bool Next() override
        {
            if (Step(nextBucket, node))
                return true;
            nextBucket = table->capacity; // конец: повторные Next() остаются false
            node = nullptr;
            return false;
        }

        bool TryGetCurrentItem(Item &element) const override
        {
            if (node == nullptr)
                return false;
            element = Item(node->key, node->element);
            return true;
        }
    };

    std::unique_ptr<IIterator<Item>> GetIterator() const { return std::make_unique<Iterator>(this); }

    std::size_t GetCount() const override { return count; }
    std::size_t GetCapacity() const override { return capacity; }

    // Качество распределения ключей по корзинам: сколько корзин занято, самая длинная
    // цепочка и средняя длина цепочки среди занятых корзин. Обход всей таблицы, O(c + n).
    struct ChainStats
    {
        std::size_t usedBuckets = 0;
        std::size_t longestChain = 0;
        double averageChain = 0.0;
    };

    ChainStats GetChainStats() const
    {
        ChainStats stats;
        for (std::size_t i = 0; i < capacity; ++i)
        {
            std::size_t length = 0;
            for (const HashNode *node = buckets[i]; node != nullptr; node = node->next)
                ++length;
            if (length == 0)
                continue;
            ++stats.usedBuckets;
            stats.longestChain = std::max(stats.longestChain, length);
        }
        if (stats.usedBuckets > 0)
            stats.averageChain = static_cast<double>(count) / static_cast<double>(stats.usedBuckets);
        return stats;
    }

    bool ContainsKey(const TKey &key) const override { return FindNode(key) != nullptr; }

    // Один поиск вместо ContainsKey + Get. nullptr, если ключа нет.
    TElement *Find(const TKey &key)
    {
        HashNode *node = FindNode(key);
        return node ? &node->element : nullptr;
    }

    const TElement *Find(const TKey &key) const
    {
        const HashNode *node = FindNode(key);
        return node ? &node->element : nullptr;
    }

    TElement Get(const TKey &key) override
    {
        const HashNode *node = FindNode(key);
        if (node == nullptr)
            throw KeyNotFoundException("Ошибка в HashTable::Get : ключ не найден в таблице");
        return node->element;
    }

    // Добавляет пару или обновляет значение существующего ключа.
    // Возвращает указатели на сохранённые ключ и значение.
    Entry Insert(const TKey &key, const TElement &element)
    {
        HashNode *existing = FindNode(key);
        if (existing != nullptr)
        {
            existing->element = element;
            return {&existing->key, &existing->element};
        }

        GrowIfFull(); // только для нового ключа: обновление не должно раздувать таблицу
        HashNode *node = new HashNode(key, element); // если new бросит, таблица остаётся целой
        std::size_t index = GetIndex(key);
        node->next = buckets[index];
        buckets[index] = node;
        ++count;
        return {&node->key, &node->element};
    }

    void Add(const TKey &key, const TElement &element) override { Insert(key, element); }

    // key может быть ссылкой на ключ внутри удаляемого узла: после delete он не используется.
    void Remove(const TKey &key) override
    {
        std::size_t index = GetIndex(key);
        HashNode *prev = nullptr;
        HashNode *current = buckets[index];
        while (current != nullptr && !(current->key == key))
        {
            prev = current;
            current = current->next;
        }
        if (current == nullptr)
            throw KeyNotFoundException("Ошибка в HashTable::Remove : ключ не найден в таблице");

        if (prev == nullptr)
            buckets[index] = current->next;
        else
            prev->next = current->next;
        delete current;
        --count;

        ShrinkIfSparse();
    }

    void Clear() override
    {
        for (std::size_t i = 0; i < capacity; ++i)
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
