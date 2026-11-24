#pragma once
#include <cstddef>
#include <cstdint>
#include "DynamicArray.hpp"
#include "Exceptions.hpp"
#include "Random.hpp"

// Поток обращений к записям хранилища (номера записей в порядке запросов).
//
//  Uniform: каждая запись равновероятна. Кешу почти нечего запоминать.
//  Hot:     доля hotProbability запросов приходится на «горячие» записи, то есть на первые
//           hotShare * N записей, остальные запросы идут на остальные («холодные») записи.
//           Пример: hotShare = 0.2, hotProbability = 0.8 даёт «80% запросов на 20% записей».
//           Внутри каждой группы записи равновероятны.
enum class Distribution
{
    Uniform,
    Hot
};

struct WorkloadSpec
{
    std::size_t requests = 10000;
    Distribution distribution = Distribution::Hot;
    double hotShare = 0.2;
    double hotProbability = 0.8;
    std::uint64_t seed = 1;
};

inline DynamicArray<std::size_t> MakeWorkload(std::size_t recordCount, const WorkloadSpec &spec)
{
    if (recordCount == 0)
        throw InvalidArgument("Нельзя построить поток запросов: в хранилище нет записей");
    if (!(spec.hotShare > 0.0 && spec.hotShare <= 1.0))
        throw InvalidArgument("Доля горячих записей должна быть в диапазоне (0; 1]");
    if (!(spec.hotProbability >= 0.0 && spec.hotProbability <= 1.0))
        throw InvalidArgument("Вероятность попадания в горячие записи должна быть в диапазоне [0; 1]");

    std::size_t hotCount = static_cast<std::size_t>(static_cast<double>(recordCount) * spec.hotShare);
    if (hotCount == 0)
        hotCount = 1;

    Rng rng(spec.seed);
    DynamicArray<std::size_t> ids;
    for (std::size_t i = 0; i < spec.requests; ++i)
    {
        if (spec.distribution == Distribution::Uniform)
        {
            ids.Append(rng.NextBelow(recordCount));
        }
        else if (hotCount == recordCount || rng.NextDouble() < spec.hotProbability)
        {
            ids.Append(rng.NextBelow(hotCount));
        }
        else
        {
            ids.Append(hotCount + rng.NextBelow(recordCount - hotCount));
        }
    }
    return ids;
}
