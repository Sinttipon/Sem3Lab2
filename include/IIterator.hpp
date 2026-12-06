#pragma once

// Итератор по спецификации лабы.
//
// Договорённость о положении: свежесозданный итератор стоит ПЕРЕД первым элементом.
// Чтобы прочитать первый элемент, нужно один раз вызвать Next().
//
//   auto it = table.GetIterator();
//   while (it->Next())
//       use(it->GetCurrentItem());
//
// HasNext() только заглядывает вперёд и итератор не двигает.
// Изменение коллекции (Add/Remove/Clear) во время обхода делает итератор недействительным.
template <typename TElement>
class IIterator
{
public:
    virtual ~IIterator() = default;

    // Текущий элемент. Бросает исключение, если итератор вне границ коллекции
    // (ещё не вызывали Next или обход закончен).
    virtual TElement GetCurrentItem() const = 0;

    // Есть ли элемент после текущей позиции.
    virtual bool HasNext() const = 0;

    // Перейти к следующему элементу. false, если элементов больше нет.
    virtual bool Next() = 0;

    // Безопасное чтение: true и значение в element, либо false (element не меняется).
    virtual bool TryGetCurrentItem(TElement &element) const = 0;
};
