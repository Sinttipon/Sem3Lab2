#pragma once
#include <cstddef>
#include "Person.hpp"
#include "Random.hpp"

// Генерация людей для экспериментов. Наборы имён маленькие нарочно: так появляются
// однофамильцы и тёзки, и индекс возвращает несколько записей на одно значение.
// Статические массивы строк не являются коллекциями стандартной библиотеки.
class PersonGenerator
{
    static constexpr int kFirstYear = 1950;
    static constexpr int kLastYear = 2008;

    template <std::size_t N>
    static const char *Pick(Rng &rng, const char *(&names)[N])
    {
        return names[rng.NextBelow(N)];
    }

    Rng rng;

public:
    explicit PersonGenerator(std::uint64_t seed) : rng(seed) {}

    Person Next()
    {
        static const char *maleFirst[] = {"Иван", "Пётр", "Алексей", "Дмитрий", "Сергей", "Андрей", "Михаил",
                                          "Николай", "Владимир", "Егор", "Артём", "Максим", "Олег", "Кирилл"};
        static const char *malePatronymic[] = {"Иванович", "Петрович", "Алексеевич", "Дмитриевич", "Сергеевич",
                                               "Андреевич", "Михайлович", "Николаевич", "Владимирович"};
        static const char *maleLast[] = {"Иванов", "Петров", "Сидоров", "Смирнов", "Кузнецов", "Попов",
                                         "Васильев", "Соколов", "Михайлов", "Новиков", "Фёдоров", "Морозов",
                                         "Волков", "Алексеев", "Лебедев", "Семёнов", "Егоров", "Павлов",
                                         "Козлов", "Степанов"};
        static const char *femaleFirst[] = {"Анна", "Мария", "Елена", "Ольга", "Наталья", "Татьяна", "Ирина",
                                            "Светлана", "Екатерина", "Юлия", "Дарья", "Алиса"};
        static const char *femalePatronymic[] = {"Ивановна", "Петровна", "Алексеевна", "Дмитриевна",
                                                 "Сергеевна", "Андреевна", "Михайловна", "Николаевна"};
        static const char *femaleLast[] = {"Иванова", "Петрова", "Сидорова", "Смирнова", "Кузнецова", "Попова",
                                           "Васильева", "Соколова", "Михайлова", "Новикова", "Фёдорова",
                                           "Морозова", "Волкова", "Алексеева", "Лебедева", "Семёнова",
                                           "Егорова", "Павлова", "Козлова", "Степанова"};

        bool female = rng.NextBelow(2) == 1;
        int year = kFirstYear + static_cast<int>(rng.NextBelow(kLastYear - kFirstYear + 1));
        if (female)
            return Person(Pick(rng, femaleFirst), Pick(rng, femalePatronymic), Pick(rng, femaleLast), year);
        return Person(Pick(rng, maleFirst), Pick(rng, malePatronymic), Pick(rng, maleLast), year);
    }
};
