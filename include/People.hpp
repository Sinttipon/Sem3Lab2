#pragma once
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <utility>
#include "DynamicArray.hpp"
#include "Exceptions.hpp"
#include "HashTable.hpp"
#include "Hashing.hpp"

class Person
{
    std::string firstName;
    std::string middleName;
    std::string lastName;
    int birthYear = 0;

    static std::string FirstLetter(const std::string &text)
    {
        if (text.empty())
            return "";
        unsigned char lead = static_cast<unsigned char>(text[0]);
        std::size_t length = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : 4;
        return text.substr(0, length);
    }

public:
    Person() = default;
    Person(std::string first, std::string middle, std::string last, int year)
        : firstName(std::move(first)), middleName(std::move(middle)), lastName(std::move(last)), birthYear(year) {}

    const std::string &GetFirstName() const { return firstName; }
    const std::string &GetMiddleName() const { return middleName; }
    const std::string &GetLastName() const { return lastName; }
    int GetBirthYear() const { return birthYear; }
    int GetAge(int year) const { return year - birthYear; }

    std::string GetFullName() const
    {
        std::string full = firstName;
        if (!middleName.empty())
            full += " " + middleName;
        return full + " " + lastName;
    }

    std::string GetFIO() const
    {
        std::string fio = lastName;
        if (!firstName.empty())
            fio += " " + FirstLetter(firstName) + ".";
        if (!middleName.empty())
            fio += FirstLetter(middleName) + ".";
        return fio;
    }

    bool operator==(const Person &other) const
    {
        return firstName == other.firstName && middleName == other.middleName && lastName == other.lastName &&
               birthYear == other.birthYear;
    }
    bool operator!=(const Person &other) const { return !(*this == other); }
};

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

    std::size_t NextBelow(std::size_t bound) { return bound == 0 ? 0 : static_cast<std::size_t>(Next() % bound); }
    double NextDouble() { return static_cast<double>(Next() >> 11) / 9007199254740992.0; }
};

inline Person RandomPerson(Rng &rng)
{
    static const char *maleFirst[] = {"Иван", "Пётр", "Алексей", "Дмитрий", "Сергей", "Андрей", "Михаил", "Олег"};
    static const char *maleMiddle[] = {"Иванович", "Петрович", "Алексеевич", "Сергеевич", "Андреевич", "Михайлович"};
    static const char *maleLast[] = {"Иванов", "Петров", "Сидоров", "Смирнов", "Кузнецов", "Попов", "Волков", "Козлов"};
    static const char *femaleFirst[] = {"Анна", "Мария", "Елена", "Ольга", "Наталья", "Ирина", "Дарья", "Алиса"};
    static const char *femaleMiddle[] = {"Ивановна", "Петровна", "Алексеевна", "Сергеевна", "Андреевна", "Михайловна"};
    static const char *femaleLast[] = {"Иванова", "Петрова", "Сидорова", "Смирнова", "Кузнецова", "Попова", "Волкова", "Козлова"};

    int year = 1950 + static_cast<int>(rng.NextBelow(59));
    if (rng.NextBelow(2) == 0)
        return Person(maleFirst[rng.NextBelow(8)], maleMiddle[rng.NextBelow(6)], maleLast[rng.NextBelow(8)], year);
    return Person(femaleFirst[rng.NextBelow(8)], femaleMiddle[rng.NextBelow(6)], femaleLast[rng.NextBelow(8)], year);
}

class PeopleDb
{
    static constexpr std::uint32_t kMaxStringLength = 1u << 20;

    std::fstream file;
    DynamicArray<std::streamoff> offsets;
    HashTable<std::string, DynamicArray<std::size_t>> byLastName;
    std::size_t diskReads = 0;

    void WriteString(const std::string &text)
    {
        std::uint32_t length = static_cast<std::uint32_t>(text.size());
        file.write(reinterpret_cast<const char *>(&length), sizeof(length));
        file.write(text.data(), static_cast<std::streamsize>(length));
    }

    std::string ReadString()
    {
        std::uint32_t length = 0;
        file.read(reinterpret_cast<char *>(&length), sizeof(length));
        if (!file || length > kMaxStringLength)
            throw StorageException("файл повреждён");
        std::string text(length, '\0');
        file.read(text.data(), static_cast<std::streamsize>(length));
        if (!file)
            throw StorageException("файл обрезан");
        return text;
    }

    Person ReadRecord()
    {
        std::string first = ReadString();
        std::string middle = ReadString();
        std::string last = ReadString();
        std::int32_t year = 0;
        file.read(reinterpret_cast<char *>(&year), sizeof(year));
        if (!file)
            throw StorageException("файл обрезан");
        return Person(first, middle, last, year);
    }

    void AddToIndex(const Person &person, std::size_t id)
    {
        if (DynamicArray<std::size_t> *ids = byLastName.Find(person.GetLastName()))
        {
            ids->Append(id);
            return;
        }
        DynamicArray<std::size_t> ids;
        ids.Append(id);
        byLastName.Add(person.GetLastName(), ids);
    }

    void OpenFile(const std::string &path, bool create)
    {
        if (file.is_open())
            file.close();
        file.clear();
        offsets.Clear();
        byLastName.Clear();
        diskReads = 0;

        std::ios::openmode mode = std::ios::in | std::ios::out | std::ios::binary;
        if (create)
            mode |= std::ios::trunc;
        file.open(path, mode);
        if (!file.is_open())
            throw StorageException("не удалось открыть файл '" + path + "'");
        if (create)
            return;

        file.seekg(0, std::ios::end);
        std::streamoff size = file.tellg();
        file.seekg(0, std::ios::beg);
        try
        {
            while (file.tellg() < size)
            {
                offsets.Append(file.tellg());
                AddToIndex(ReadRecord(), offsets.GetLength() - 1);
            }
        }
        catch (...)
        {
            file.close();
            offsets.Clear();
            byLastName.Clear();
            throw;
        }
    }

public:
    PeopleDb() : byLastName(16, &HashKey<std::string>, 2, 2) {}

    void Create(const std::string &path) { OpenFile(path, true); }
    void Open(const std::string &path) { OpenFile(path, false); }

    bool IsOpen() const { return file.is_open(); }
    std::size_t GetCount() const { return offsets.GetLength(); }
    std::size_t GetDiskReads() const { return diskReads; }

    std::size_t Add(const Person &person)
    {
        if (!IsOpen())
            throw InvalidArgument("файл не открыт");
        file.clear();
        file.seekp(0, std::ios::end);
        std::streamoff start = file.tellp();
        WriteString(person.GetFirstName());
        WriteString(person.GetMiddleName());
        WriteString(person.GetLastName());
        std::int32_t year = person.GetBirthYear();
        file.write(reinterpret_cast<const char *>(&year), sizeof(year));
        file.flush();
        if (!file)
            throw StorageException("ошибка записи в файл");
        offsets.Append(start);
        AddToIndex(person, offsets.GetLength() - 1);
        return offsets.GetLength() - 1;
    }

    Person Read(std::size_t id)
    {
        if (id >= GetCount())
            throw IndexOutOfRange(id, GetCount(), "PeopleDb::Read");
        file.clear();
        file.seekg(offsets[id]);
        ++diskReads;
        return ReadRecord();
    }

    const DynamicArray<std::size_t> *FindByLastName(const std::string &lastName) const { return byLastName.Find(lastName); }

    const HashTable<std::string, DynamicArray<std::size_t>> &GetIndex() const { return byLastName; }
};
