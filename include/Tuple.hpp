#pragma once
#include <cstddef>
#include <type_traits>

// Кортеж из любого числа значений разных типов (замена std::tuple).
// Нужен для составных ключей индекса: (имя, фамилия, год рождения) и т.п.
//
// Устройство: Tuple<A, B, C> хранит значение A и наследуется от Tuple<B, C>,
// тот хранит B и наследуется от Tuple<C>, и так до пустого Tuple<>.
// Каждое звено знает только свой тип, поэтому типы элементов могут быть любыми.
//
//   auto key = MakeTuple(std::string("Иван"), std::string("Иванов"), 1990);
//   get<2>(key)          // 1990
//   get<2>(key) = 1991;  // изменение через ссылку
//
// Что нужно ключу хеш-таблицы: создание из значений, копирование, operator== и HashCode
// (см. Hashing.hpp).
//
// ВАЖНО: у пустого Tuple<> нет operator== и нет хеша намеренно. Каждый кортеж приводится
// к своей пустой базе, и будь у неё эти операции, забытый operator== в кортеже молча
// превратился бы в «все кортежи равны», а забытый хеш в «у всех хеш 0».
// Без них эта ошибка становится ошибкой компиляции.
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

    // Остальные элементы. Базовый класс и есть этот хвост.
    const Tuple<Tail...> &GetTail() const { return *this; }

    bool operator==(const Tuple &other) const
    {
        if (!(value == other.value))
            return false;
        if constexpr (sizeof...(Tail) > 0)
            return GetTail() == other.GetTail(); // == хвостового кортежа
        else
            return true; // хвоста нет, всё сравнили
    }
    bool operator!=(const Tuple &other) const { return !(*this == other); }
};

// Тип и «звено» элемента с номером Index. Считается при компиляции.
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

// Доступ по номеру: get<0>(t), get<1>(t) ... Номер задаётся при компиляции, потому что
// от него зависит тип результата.
template <std::size_t Index, typename... Types>
typename TupleElement<Index, Tuple<Types...>>::type &get(Tuple<Types...> &tuple)
{
    using TargetBase = typename TupleElement<Index, Tuple<Types...>>::TupleBase;
    return static_cast<TargetBase &>(tuple).GetValue();
}

// Версия для const: ключи в таблице и индексе всегда константные.
template <std::size_t Index, typename... Types>
const typename TupleElement<Index, Tuple<Types...>>::type &get(const Tuple<Types...> &tuple)
{
    using TargetBase = typename TupleElement<Index, Tuple<Types...>>::TupleBase;
    return static_cast<const TargetBase &>(tuple).GetValue();
}

// Тип кортежа выводится по аргументам. decay превращает "abc" (char[4]) в const char*,
// поэтому строки лучше передавать как std::string явно.
template <typename... Ts>
Tuple<std::decay_t<Ts>...> MakeTuple(const Ts &...values)
{
    return Tuple<std::decay_t<Ts>...>(values...);
}
