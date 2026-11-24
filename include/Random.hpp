#pragma once
#include <cstddef>
#include <cstdint>

// Детерминированный генератор псевдослучайных чисел (splitmix64).
// Один и тот же seed даёт одну и ту же последовательность на любой платформе:
// поэтому данные и потоки запросов для режимов «с кешем» и «без кеша» совпадают,
// а эксперимент можно повторить. std::mt19937 и distribution не используются:
// результат распределений в стандарте не зафиксирован и различается между компиляторами.
class Rng
{
    std::uint64_t state;

public:
    explicit Rng(std::uint64_t seed) : state(seed) {}

    std::uint64_t Next()
    {
        state += 0x9e3779b97f4a7c15ull;
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }

    // Число в диапазоне [0, bound). bound == 0 даёт 0.
    std::size_t NextBelow(std::size_t bound)
    {
        return bound == 0 ? 0 : static_cast<std::size_t>(Next() % bound);
    }

    // Число в диапазоне [0, 1).
    double NextDouble() { return static_cast<double>(Next() >> 11) / 9007199254740992.0; }
};
