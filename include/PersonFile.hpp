#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include "DynamicArray.hpp"
#include "Exceptions.hpp"
#include "Person.hpp"

// Основное хранилище на диске: бинарный файл записей Person.
//
// Формат записи (порядок байт машинный, файл не переносится между архитектурами):
//   [uint32 длина][байты] x3  (имя, отчество, фамилия)  +  int32 год рождения.
//
// Номер записи (RecordId) это порядковый номер в файле, то есть АДРЕС, а не ключ поиска.
// Поиск по значению (имя, фамилия, ...) делает индекс, который возвращает RecordId. Смещения записей хранятся в памяти
// (8 байт на запись), поэтому Read делает один seek и читает ровно одну запись.
// Именно Read и есть «медленный» путь, который ускоряет кеш.
class PersonFile
{
public:
    using RecordId = std::size_t; // единственное место, где задан тип адреса записи

    enum class Mode
    {
        Create, // создать новый файл (существующий очищается)
        Open    // открыть существующий и восстановить таблицу смещений
    };

private:
    // Защита от повреждённого файла: строка не может быть длиннее оставшихся байт,
    // но и абсурдные значения отсекаем заранее.
    static constexpr std::uint32_t kMaxStringLength = 1u << 20;

    std::string path;
    std::fstream file;
    DynamicArray<std::streamoff> offsets;
    std::streamoff fileSize = 0;
    std::size_t readCount = 0;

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
            throw StorageException("файл '" + path + "' повреждён (длина строки)");
        std::string text(length, '\0');
        file.read(text.data(), static_cast<std::streamsize>(length));
        if (!file)
            throw StorageException("файл '" + path + "' обрезан или повреждён");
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
            throw StorageException("файл '" + path + "' обрезан или повреждён");
        return Person(first, middle, last, year);
    }

    void ScanExisting()
    {
        file.seekg(0, std::ios::end);
        fileSize = file.tellg();
        file.seekg(0, std::ios::beg);
        std::streamoff position = 0;
        while (position < fileSize)
        {
            offsets.Append(position);
            ReadRecord();
            position = file.tellg();
        }
    }

public:
    PersonFile(const std::string &filePath, Mode mode) : path(filePath)
    {
        std::ios::openmode flags = std::ios::in | std::ios::out | std::ios::binary;
        if (mode == Mode::Create)
            flags |= std::ios::trunc;
        file.open(path, flags);
        if (!file.is_open())
            throw StorageException("не удалось открыть файл '" + path + "'");
        if (mode == Mode::Open)
            ScanExisting();
    }

    PersonFile(const PersonFile &) = delete;
    PersonFile &operator=(const PersonFile &) = delete;

    std::size_t GetCount() const { return offsets.GetLength(); }
    std::size_t GetReadCount() const { return readCount; }

    // Добавляет запись в конец файла и возвращает её id.
    RecordId Append(const Person &person)
    {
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
            throw StorageException("ошибка записи в файл '" + path + "'");
        offsets.Append(start);
        fileSize = file.tellp();
        return offsets.GetLength() - 1;
    }

    // Читает запись с диска. Каждый вызов обращается к файлу.
    Person Read(RecordId id)
    {
        if (id >= GetCount())
            throw IndexOutOfRange(id, GetCount(), "PersonFile::Read");
        file.clear();
        file.seekg(offsets[id]);
        ++readCount;
        return ReadRecord();
    }
};
