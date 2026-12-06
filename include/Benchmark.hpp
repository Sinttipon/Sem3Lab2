#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include "CachedReader.hpp"
#include "DynamicArray.hpp"
#include "Person.hpp"
#include "PersonFile.hpp"

// Измерение: одни и те же запросы к одному и тому же хранилищу в режимах «без кеша» и «с кешем».
//
// Файловый кеш операционной системы делает чтение с диска очень быстрым (микросекунды),
// и выигрыш программного кеша по времени на малых файлах почти не виден. Поэтому есть
// SlowSource: он добавляет к каждому настоящему чтению заданную задержку, имитируя
// медленный диск (сеть, HDD). С нулевой задержкой измеряется честное чтение файла.
// Число обращений к источнику (diskReads) от задержки не зависит.

// Источник записей с искусственной задержкой на каждое чтение.
class SlowSource
{
    PersonFile &file;
    std::chrono::microseconds delay;
    std::size_t reads = 0;

public:
    SlowSource(PersonFile &source, std::size_t delayMicroseconds)
        : file(source), delay(static_cast<std::chrono::microseconds::rep>(delayMicroseconds)) {}

    Person Read(std::size_t id)
    {
        ++reads;
        if (delay.count() > 0)
        {
            // Активное ожидание: sleep_for слишком грубый для микросекундных задержек.
            auto end = std::chrono::steady_clock::now() + delay;
            while (std::chrono::steady_clock::now() < end)
            {
            }
        }
        return file.Read(id);
    }

    std::size_t GetReadCount() const { return reads; }
};

struct RunResult
{
    std::size_t requests = 0;  // сколько запросов выполнено
    std::size_t hits = 0;      // попаданий в кеш (без кеша всегда 0)
    std::size_t misses = 0;    // промахов кеша (без кеша не считаются)
    std::size_t diskReads = 0; // настоящих обращений к источнику
    double seconds = 0.0;      // время выполнения
    std::uint64_t checksum = 0; // свёртка прочитанных записей: у режимов на одних данных совпадает
    bool cancelled = false;    // прервано пользователем

    double HitRate() const
    {
        std::size_t total = hits + misses;
        return total == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(total);
    }
};

// Прогресс: (выполнено, всего). Вернуть false значит прервать измерение.
using Progress = std::function<bool(std::size_t, std::size_t)>;

namespace benchmark_detail
{
inline std::uint64_t Fold(std::uint64_t sum, const Person &p)
{
    return sum * 1099511628211ull + static_cast<std::uint64_t>(p.GetBirthYear()) * 31u + p.GetLastName().size();
}

constexpr std::size_t kProgressStep = 512;
} // namespace benchmark_detail

// Режим «без кеша»: каждое обращение читает запись из источника.
inline RunResult RunWithoutCache(SlowSource &source, const DynamicArray<std::size_t> &ids, const Progress &progress = nullptr)
{
    RunResult result;
    const std::size_t readsBefore = source.GetReadCount();
    auto start = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < ids.GetLength(); ++i)
    {
        result.checksum = benchmark_detail::Fold(result.checksum, source.Read(ids[i]));
        ++result.requests;
        if (progress && result.requests % benchmark_detail::kProgressStep == 0 && !progress(result.requests, ids.GetLength()))
        {
            result.cancelled = true;
            break;
        }
    }
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    result.diskReads = source.GetReadCount() - readsBefore;
    return result;
}

// Режим «с кешем»: LRU-кеш вместимости cacheSize перед источником.
inline RunResult RunWithCache(SlowSource &source, std::size_t cacheSize, const DynamicArray<std::size_t> &ids,
                              const Progress &progress = nullptr)
{
    RunResult result;
    CachedReader<std::size_t, Person, SlowSource> reader(source, cacheSize);
    const std::size_t readsBefore = source.GetReadCount();
    auto start = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < ids.GetLength(); ++i)
    {
        result.checksum = benchmark_detail::Fold(result.checksum, reader.Read(ids[i]));
        ++result.requests;
        if (progress && result.requests % benchmark_detail::kProgressStep == 0 && !progress(result.requests, ids.GetLength()))
        {
            result.cancelled = true;
            break;
        }
    }
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    result.hits = reader.GetHits();
    result.misses = reader.GetMisses();
    result.diskReads = source.GetReadCount() - readsBefore;
    return result;
}

// Один раз читает файл целиком, чтобы кеш операционной системы был прогрет к обоим замерам:
// иначе режим, который идёт первым, платил бы за «холодный» файл.
inline void WarmUp(PersonFile &file)
{
    for (std::size_t i = 0; i < file.GetCount(); ++i)
        file.Read(i);
}

struct CompareResult
{
    RunResult withoutCache;
    RunResult withCache;

    // Режимы обязаны вернуть одни и те же данные на одном потоке запросов.
    bool SameData() const { return withoutCache.checksum == withCache.checksum; }
};

inline CompareResult Compare(PersonFile &file, std::size_t delayMicroseconds, std::size_t cacheSize,
                             const DynamicArray<std::size_t> &ids, const Progress &progress = nullptr)
{
    WarmUp(file);
    SlowSource source(file, delayMicroseconds);
    CompareResult result;
    const std::size_t total = ids.GetLength() * 2;
    result.withoutCache = RunWithoutCache(source, ids, [&](std::size_t done, std::size_t) { return !progress || progress(done, total); });
    if (result.withoutCache.cancelled)
        return result;
    const std::size_t base = ids.GetLength();
    result.withCache = RunWithCache(source, cacheSize, ids, [&](std::size_t done, std::size_t) { return !progress || progress(base + done, total); });
    return result;
}

// Точка серии: размер кеша и результат прогона.
struct SweepPoint
{
    std::size_t cacheSize = 0;
    RunResult result;
};

struct SweepResult
{
    RunResult baseline;               // «без кеша» на тех же запросах
    DynamicArray<SweepPoint> points; // по одной точке на каждый размер кеша
    bool cancelled = false;
};

// Серия: тот же поток запросов, кеш разных размеров. Плюс прогон без кеша для сравнения.
inline SweepResult RunSweep(PersonFile &file, std::size_t delayMicroseconds, const DynamicArray<std::size_t> &cacheSizes,
                            const DynamicArray<std::size_t> &ids, const Progress &progress = nullptr)
{
    WarmUp(file);
    SlowSource source(file, delayMicroseconds);
    SweepResult sweep;
    const std::size_t runs = cacheSizes.GetLength() + 1;
    const std::size_t total = ids.GetLength() * runs;

    sweep.baseline = RunWithoutCache(source, ids, [&](std::size_t done, std::size_t) { return !progress || progress(done, total); });
    if (sweep.baseline.cancelled)
    {
        sweep.cancelled = true;
        return sweep;
    }
    for (std::size_t k = 0; k < cacheSizes.GetLength(); ++k)
    {
        const std::size_t base = ids.GetLength() * (k + 1);
        SweepPoint point;
        point.cacheSize = cacheSizes[k];
        point.result = RunWithCache(source, point.cacheSize, ids,
                                    [&](std::size_t done, std::size_t) { return !progress || progress(base + done, total); });
        sweep.points.Append(point);
        if (point.result.cancelled)
        {
            sweep.cancelled = true;
            break;
        }
    }
    return sweep;
}
