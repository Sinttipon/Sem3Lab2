#pragma once
#include <fstream>
#include <iomanip>
#include <string>
#include "Benchmark.hpp"
#include "Exceptions.hpp"

// Выгрузка результатов измерений в CSV (разделитель запятая, дробная часть через точку:
// так файл читают pandas, Google Таблицы, gnuplot; в русском Excel используйте импорт данных).
//
// Столбцы: mode, cache_size, requests, hits, misses, hit_rate, disk_reads, seconds.
// В режиме «без кеша» cache_size равен 0, hits и misses равны 0.

namespace csv_detail
{
inline void WriteHeader(std::ofstream &out)
{
    out << "mode,cache_size,requests,hits,misses,hit_rate,disk_reads,seconds\n";
}

inline void WriteRow(std::ofstream &out, const char *mode, std::size_t cacheSize, const RunResult &r)
{
    out << mode << ',' << cacheSize << ',' << r.requests << ',' << r.hits << ',' << r.misses << ',' << r.HitRate()
        << ',' << r.diskReads << ',' << r.seconds << '\n';
}

inline std::ofstream Open(const std::string &path)
{
    std::ofstream out(path, std::ios::trunc);
    if (!out)
        throw StorageException("не удалось создать CSV-файл '" + path + "'");
    out << std::setprecision(9);
    return out;
}

inline void Finish(std::ofstream &out, const std::string &path)
{
    out.flush();
    if (!out)
        throw StorageException("ошибка записи CSV-файла '" + path + "'");
}
} // namespace csv_detail

inline void WriteCompareCsv(const std::string &path, const CompareResult &result, std::size_t cacheSize)
{
    std::ofstream out = csv_detail::Open(path);
    csv_detail::WriteHeader(out);
    csv_detail::WriteRow(out, "no_cache", 0, result.withoutCache);
    csv_detail::WriteRow(out, "lru_cache", cacheSize, result.withCache);
    csv_detail::Finish(out, path);
}

inline void WriteSweepCsv(const std::string &path, const SweepResult &sweep)
{
    std::ofstream out = csv_detail::Open(path);
    csv_detail::WriteHeader(out);
    csv_detail::WriteRow(out, "no_cache", 0, sweep.baseline);
    for (std::size_t i = 0; i < sweep.points.GetLength(); ++i)
        csv_detail::WriteRow(out, "lru_cache", sweep.points[i].cacheSize, sweep.points[i].result);
    csv_detail::Finish(out, path);
}
