#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include "Pair.hpp"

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

inline std::uint32_t CombineHash(std::uint32_t seed, std::uint32_t part)
{
    return seed ^ (part + 0x9e3779b9u + (seed << 6) + (seed >> 2));
}

template <typename A, typename B>
int HashCode(const Pair<A, B> &key)
{
    return static_cast<int>(CombineHash(static_cast<std::uint32_t>(HashCode(key.first)),
                                        static_cast<std::uint32_t>(HashCode(key.second))));
}

template <typename TKey>
int HashKey(const TKey &key)
{
    return HashCode(key);
}
