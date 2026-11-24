#pragma once

// Пара значений (замена std::pair). Поля открыты, как у обычной структуры.
template <typename A, typename B>
struct Pair
{
    A first;
    B second;

    Pair() : first(), second() {}
    Pair(const A &a, const B &b) : first(a), second(b) {}

    bool operator==(const Pair &other) const { return first == other.first && second == other.second; }
    bool operator!=(const Pair &other) const { return !(*this == other); }
};

template <typename A, typename B>
Pair<A, B> MakePair(const A &a, const B &b)
{
    return Pair<A, B>(a, b);
}
