#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include "Pair.hpp"
#include "Tuple.hpp"

// Хеш-коды для ключей. Контракт из лабы: равные ключи дают равные коды.
// Результат это промежуточное целое, HashTable сама берёт его по модулю вместимости.
//
// Порядок объявления важен: HashKey ищет перегрузки обычным поиском имён,
// поэтому все HashCode должны стоять выше неё.

inline int HashCode(int value) { return value; }

// size_t (в том числе номера записей): старшая половина 64-битного значения
// подмешивается к младшей, чтобы большие номера не терялись при сведении к int.
inline int HashCode(std::size_t value)
{
    std::uint64_t wide = static_cast<std::uint64_t>(value);
    return static_cast<int>(static_cast<std::uint32_t>(wide ^ (wide >> 32)));
}

// FNV-1a по байтам строки: быстро и хорошо перемешивает.
inline int HashCode(const std::string &text)
{
    std::uint32_t hash = 2166136261u;
    for (char ch : text)
    {
        hash ^= static_cast<unsigned char>(ch);
        hash *= 16777619u;
    }
    return static_cast<int>(hash);
}

// Смешивание кодов частей составного ключа (как boost::hash_combine).
inline std::uint32_t CombineHash(std::uint32_t seed, std::uint32_t part)
{
    return seed ^ (part + 0x9e3779b9u + (seed << 6) + (seed >> 2));
}

// Составной ключ (Tuple): код первого элемента смешивается с кодом остальных (рекурсивно).
// Порядок частей важен: (1, 2) и (2, 1) дают разные коды.
// Для пустого Tuple<> хеша нет намеренно (см. Tuple.hpp): забытая перегрузка станет
// ошибкой компиляции, а не тихим «у всех ключей хеш 0».
template <typename Head, typename... Tail>
int HashCode(const Tuple<Head, Tail...> &key)
{
    std::uint32_t hash = static_cast<std::uint32_t>(HashCode(key.GetValue()));
    if constexpr (sizeof...(Tail) > 0)
        hash = CombineHash(hash, static_cast<std::uint32_t>(HashCode(key.GetTail())));
    return static_cast<int>(hash);
}

// Пара (например, индексы строки и столбца матрицы).
template <typename A, typename B>
int HashCode(const Pair<A, B> &key)
{
    return static_cast<int>(CombineHash(static_cast<std::uint32_t>(HashCode(key.first)),
                                        static_cast<std::uint32_t>(HashCode(key.second))));
}

// Именно этот указатель на функцию передаётся в HashTable / LRUCache:
//   HashTable<std::string, X> t(16, &HashKey<std::string>, 2, 2);
template <typename TKey>
int HashKey(const TKey &key)
{
    return HashCode(key);
}
