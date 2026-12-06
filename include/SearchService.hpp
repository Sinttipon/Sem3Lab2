#pragma once
#include <chrono>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include "AttributeIndex.hpp"
#include "CachedReader.hpp"
#include "DynamicArray.hpp"
#include "Exceptions.hpp"
#include "Generator.hpp"
#include "Person.hpp"
#include "PersonFile.hpp"
#include "Tuple.hpp"

// Сервис поиска: связывает файловое хранилище, индексы по атрибутам и LRU-кеш.
// Это единственный слой, который знает про все компоненты; окно (консоль или Qt) только
// вызывает его методы и показывает результат.
//
// Атрибуты индексов:
//   LastName      простой:      «Сидоров»
//   FullName      производный:  «Иван Петрович Сидоров» (как возвращает Person::GetFullName)
//   AgeAtYear     производный: возраст на заданный год, вычисляется, а не хранится
//   NameLastYear  составной:    «Иван Сидоров 1990» (Tuple из имени, фамилии и года рождения)
enum class AttributeKind
{
    LastName,
    FullName,
    AgeAtYear,
    NameLastYear
};

inline const char *AttributeTitle(AttributeKind kind)
{
    switch (kind)
    {
    case AttributeKind::LastName:
        return "Фамилия";
    case AttributeKind::FullName:
        return "Полное имя";
    case AttributeKind::AgeAtYear:
        return "Возраст на год";
    case AttributeKind::NameLastYear:
        return "Имя + фамилия + год рождения";
    }
    return "";
}

// Подсказка, как вводить значение атрибута.
inline const char *AttributeHint(AttributeKind kind)
{
    switch (kind)
    {
    case AttributeKind::LastName:
        return "Сидоров";
    case AttributeKind::FullName:
        return "Иван Петрович Сидоров";
    case AttributeKind::AgeAtYear:
        return "35";
    case AttributeKind::NameLastYear:
        return "Иван Сидоров 1990";
    }
    return "";
}

struct IndexInfo
{
    std::size_t keyCount = 0;        // различных значений атрибута
    std::size_t tableCapacity = 0;   // число корзин хеш-таблицы
    std::size_t usedBuckets = 0;     // занятых корзин
    std::size_t longestChain = 0;    // самая длинная цепочка
    double averageChain = 0.0;       // средняя длина цепочки среди занятых корзин
};

class SearchService
{
public:
    using Composite = Tuple<std::string, std::string, int>;
    static constexpr int kDefaultAgeYear = 2026;

private:
    static constexpr std::size_t kDefaultCacheSize = 100;

    std::unique_ptr<PersonFile> file;
    std::unique_ptr<CachedReader<std::size_t, Person, PersonFile>> reader;
    bool cacheEnabled = true;
    std::size_t cacheSize = kDefaultCacheSize;
    int ageYear = kDefaultAgeYear;

    AttributeIndex<Person, std::string> byLastName;
    AttributeIndex<Person, std::string> byFullName;
    AttributeIndex<Person, int> byAge;
    AttributeIndex<Person, Composite> byComposite;

    double lastBuildSeconds = 0.0;

    static double Since(std::chrono::steady_clock::time_point start)
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    }

    void RequireFile() const
    {
        if (!file)
            throw InvalidArgument("Хранилище не открыто: создайте файл или откройте существующий");
    }

    void ClearIndexes()
    {
        byLastName.Clear();
        byFullName.Clear();
        byAge.Clear();
        byComposite.Clear();
    }

    void ResetReader() { reader = std::make_unique<CachedReader<std::size_t, Person, PersonFile>>(*file, cacheSize); }

    void IndexPerson(const Person &person, std::size_t id)
    {
        byLastName.Insert(person, id);
        byFullName.Insert(person, id);
        byAge.Insert(person, id);
        byComposite.Insert(person, id);
    }

    // Разбор целого числа из строки: нецелый ввод превращается в понятную ошибку.
    static int ParseInt(const std::string &text, const char *what)
    {
        try
        {
            std::size_t used = 0;
            int value = std::stoi(text, &used);
            if (used != text.size())
                throw std::invalid_argument("tail");
            return value;
        }
        catch (const std::exception &)
        {
            throw InvalidArgument(std::string("Ожидалось целое число (") + what + "), получено: '" + text + "'");
        }
    }

    static std::string Trim(const std::string &text)
    {
        std::size_t begin = text.find_first_not_of(" \t\r\n");
        if (begin == std::string::npos)
            return "";
        std::size_t end = text.find_last_not_of(" \t\r\n");
        return text.substr(begin, end - begin + 1);
    }

    // «Иван Сидоров 1990» разбирается по пробелам: имя, фамилия, год (имя и фамилия без пробелов).
    static Composite ParseComposite(const std::string &text)
    {
        std::string parts[3];
        std::size_t count = 0;
        std::size_t pos = 0;
        while (pos < text.size())
        {
            while (pos < text.size() && text[pos] == ' ')
                ++pos;
            if (pos >= text.size())
                break;
            std::size_t end = text.find(' ', pos);
            if (end == std::string::npos)
                end = text.size();
            if (count == 3)
                throw InvalidArgument("Составной ключ: нужно ровно три слова «имя фамилия год», получено больше");
            parts[count++] = text.substr(pos, end - pos);
            pos = end;
        }
        if (count != 3)
            throw InvalidArgument("Составной ключ: нужно ровно три слова «имя фамилия год»");
        return MakeTuple(parts[0], parts[1], ParseInt(parts[2], "год рождения"));
    }

public:
    SearchService()
        : byLastName([](const Person &p) { return p.GetLastName(); }),
          byFullName([](const Person &p) { return p.GetFullName(); }),
          byAge([this](const Person &p) { return p.GetAge(ageYear); }),
          byComposite([](const Person &p) { return MakeTuple(p.GetFirstName(), p.GetLastName(), p.GetBirthYear()); })
    {
    }

    // В индексах лежит захваченный this: копировать и перемещать сервис нельзя.
    SearchService(const SearchService &) = delete;
    SearchService &operator=(const SearchService &) = delete;

    // ---------- хранилище ----------

    // Новый пустой файл (существующий с таким именем очищается).
    void CreateFile(const std::string &path)
    {
        reader.reset();
        file.reset();
        ClearIndexes();
        file = std::make_unique<PersonFile>(path, PersonFile::Mode::Create);
        ResetReader();
        lastBuildSeconds = 0.0;
    }

    // Существующий файл: индексы строятся одним проходом по записям.
    void OpenFile(const std::string &path)
    {
        reader.reset();
        file.reset();
        ClearIndexes();
        file = std::make_unique<PersonFile>(path, PersonFile::Mode::Open);
        ResetReader();
        RebuildIndexes();
    }

    bool IsOpen() const { return file != nullptr; }
    std::size_t GetCount() const { return file ? file->GetCount() : 0; }

    PersonFile &GetFile()
    {
        RequireFile();
        return *file;
    }

    // Добавляет человека в файл и во все индексы. Возвращает номер записи.
    std::size_t AddPerson(const Person &person)
    {
        RequireFile();
        std::size_t id = file->Append(person);
        IndexPerson(person, id);
        return id;
    }

    // Дописывает count сгенерированных людей. Одинаковый seed даёт одинаковых людей.
    // Возвращает время генерации вместе с индексацией, секунды.
    double Generate(std::size_t count, std::uint64_t seed)
    {
        RequireFile();
        auto start = std::chrono::steady_clock::now();
        PersonGenerator generator(seed);
        for (std::size_t i = 0; i < count; ++i)
            AddPerson(generator.Next());
        return Since(start);
    }

    // Перестраивает все индексы одним проходом по файлу. Возвращает время, секунды.
    double RebuildIndexes()
    {
        RequireFile();
        auto start = std::chrono::steady_clock::now();
        ClearIndexes();
        for (std::size_t id = 0; id < file->GetCount(); ++id)
            IndexPerson(file->Read(id), id);
        lastBuildSeconds = Since(start);
        return lastBuildSeconds;
    }

    double GetLastBuildSeconds() const { return lastBuildSeconds; }

    // Чтение записи напрямую с диска, мимо кеша: для просмотра таблицы, статистику кеша не меняет.
    Person ReadDirect(std::size_t id)
    {
        RequireFile();
        return file->Read(id);
    }

    // ---------- кеш ----------

    bool IsCacheEnabled() const { return cacheEnabled; }

    // Включает или выключает кеш и задаёт его размер. Кеш при этом очищается.
    void ConfigureCache(bool enabled, std::size_t size)
    {
        if (size == 0)
            throw InvalidArgument("Размер кеша должен быть больше 0");
        cacheEnabled = enabled;
        cacheSize = size;
        if (file)
            ResetReader();
    }

    // Читает запись по номеру: через кеш или напрямую. wasHit сообщает, было ли попадание.
    Person ReadPerson(std::size_t id, bool &wasHit)
    {
        RequireFile();
        if (!cacheEnabled)
        {
            wasHit = false;
            return file->Read(id);
        }
        const std::size_t hitsBefore = reader->GetHits();
        Person person = reader->Read(id);
        wasHit = reader->GetHits() > hitsBefore;
        return person;
    }

    std::size_t CacheHits() const { return reader ? reader->GetHits() : 0; }
    std::size_t CacheMisses() const { return reader ? reader->GetMisses() : 0; }
    double CacheHitRate() const { return reader ? reader->GetHitRate() : 0.0; }
    std::size_t CacheCount() const { return reader ? reader->GetCache().GetCount() : 0; }
    std::size_t CacheSize() const { return cacheSize; }
    std::size_t DiskReads() const { return file ? file->GetReadCount() : 0; }

    void ResetCache()
    {
        if (reader)
            reader->Reset();
    }

    // Содержимое кеша от самой свежей записи к самой давней: f(номер, человек).
    template <typename Function>
    void ForEachCached(Function f) const
    {
        if (reader)
            reader->GetCache().ForEach(f);
    }

    // ---------- индексы и поиск ----------

    int GetAgeYear() const { return ageYear; }

    // Меняет год, на который считается возраст, и перестраивает индекс возраста.
    void SetAgeYear(int year)
    {
        ageYear = year;
        byAge.Clear();
        if (!file)
            return;
        for (std::size_t id = 0; id < file->GetCount(); ++id)
            byAge.Insert(file->Read(id), id);
    }

    // Номера записей с таким значением атрибута (пусто, если таких нет).
    // Бросает InvalidArgument, если текст не соответствует виду атрибута.
    DynamicArray<std::size_t> Find(AttributeKind kind, const std::string &rawText) const
    {
        const std::string text = Trim(rawText);
        const DynamicArray<std::size_t> *found = nullptr;
        switch (kind)
        {
        case AttributeKind::LastName:
            found = byLastName.Lookup(text);
            break;
        case AttributeKind::FullName:
            found = byFullName.Lookup(text);
            break;
        case AttributeKind::AgeAtYear:
            found = byAge.Lookup(ParseInt(text, "возраст"));
            break;
        case AttributeKind::NameLastYear:
            found = byComposite.Lookup(ParseComposite(text));
            break;
        }
        return found ? *found : DynamicArray<std::size_t>();
    }

    IndexInfo GetIndexInfo(AttributeKind kind) const
    {
        switch (kind)
        {
        case AttributeKind::LastName:
            return Describe(byLastName.GetTable());
        case AttributeKind::FullName:
            return Describe(byFullName.GetTable());
        case AttributeKind::AgeAtYear:
            return Describe(byAge.GetTable());
        case AttributeKind::NameLastYear:
            return Describe(byComposite.GetTable());
        }
        return IndexInfo();
    }

    // Обход значений индекса: visit(текст значения, сколько записей). Текст — в том виде,
    // в котором его вводят при поиске. Порядок определяется хеш-таблицей.
    template <typename Function>
    void ForEachIndexKey(AttributeKind kind, Function visit) const
    {
        switch (kind)
        {
        case AttributeKind::LastName:
            Walk(byLastName.GetTable(), visit, [](const std::string &k) { return k; });
            break;
        case AttributeKind::FullName:
            Walk(byFullName.GetTable(), visit, [](const std::string &k) { return k; });
            break;
        case AttributeKind::AgeAtYear:
            Walk(byAge.GetTable(), visit, [](int k) { return std::to_string(k); });
            break;
        case AttributeKind::NameLastYear:
            Walk(byComposite.GetTable(), visit, [](const Composite &k) {
                return get<0>(k) + " " + get<1>(k) + " " + std::to_string(get<2>(k));
            });
            break;
        }
    }

private:
    template <typename Table>
    static IndexInfo Describe(const Table &table)
    {
        auto stats = table.GetChainStats();
        IndexInfo info;
        info.keyCount = table.GetCount();
        info.tableCapacity = table.GetCapacity();
        info.usedBuckets = stats.usedBuckets;
        info.longestChain = stats.longestChain;
        info.averageChain = stats.averageChain;
        return info;
    }

    template <typename Table, typename Function, typename Printer>
    static void Walk(const Table &table, Function &visit, Printer print)
    {
        auto it = table.GetIterator();
        while (it->Next())
        {
            auto item = it->GetCurrentItem();
            visit(print(item.first), item.second.GetLength());
        }
    }
};
