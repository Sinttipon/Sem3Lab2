#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

inline int HashCode(int value) { return value; }

inline int HashCode(std::size_t value)
{
    std::uint64_t wide = static_cast<std::uint64_t>(value);
    return static_cast<int>(static_cast<std::uint32_t>(wide ^ (wide >> 32)));
}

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

template <typename TKey>
int HashKey(const TKey &key)
{
    return HashCode(key);
}
