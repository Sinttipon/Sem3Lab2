#pragma once
#include <cstddef>
#include <type_traits>

template <typename... Types>
class Tuple;

template <>
class Tuple<>
{
};

template <typename Head, typename... Tail>
class Tuple<Head, Tail...> : public Tuple<Tail...>
{
    Head value;

public:
    Tuple() : Tuple<Tail...>(), value() {}
    Tuple(const Head &v, const Tail &...tail) : Tuple<Tail...>(tail...), value(v) {}

    Head &GetValue() { return value; }
    const Head &GetValue() const { return value; }

    const Tuple<Tail...> &GetTail() const { return *this; }

    bool operator==(const Tuple &other) const
    {
        if (!(value == other.value))
            return false;
        if constexpr (sizeof...(Tail) > 0)
            return GetTail() == other.GetTail();
        else
            return true; 
    }
    bool operator!=(const Tuple &other) const { return !(*this == other); }
};

template <std::size_t Index, typename T>
struct TupleElement;

template <typename Head, typename... Tail>
struct TupleElement<0, Tuple<Head, Tail...>>
{
    using type = Head;
    using TupleBase = Tuple<Head, Tail...>;
};

template <std::size_t Index, typename Head, typename... Tail>
struct TupleElement<Index, Tuple<Head, Tail...>>
{
    using type = typename TupleElement<Index - 1, Tuple<Tail...>>::type;
    using TupleBase = typename TupleElement<Index - 1, Tuple<Tail...>>::TupleBase;
};

template <std::size_t Index, typename... Types>
typename TupleElement<Index, Tuple<Types...>>::type &get(Tuple<Types...> &tuple)
{
    using TargetBase = typename TupleElement<Index, Tuple<Types...>>::TupleBase;
    return static_cast<TargetBase &>(tuple).GetValue();
}

template <std::size_t Index, typename... Types>
const typename TupleElement<Index, Tuple<Types...>>::type &get(const Tuple<Types...> &tuple)
{
    using TargetBase = typename TupleElement<Index, Tuple<Types...>>::TupleBase;
    return static_cast<const TargetBase &>(tuple).GetValue();
}

template <typename... Ts>
Tuple<std::decay_t<Ts>...> MakeTuple(const Ts &...values)
{
    return Tuple<std::decay_t<Ts>...>(values...);
}
