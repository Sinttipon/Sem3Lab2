#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include "DynamicArray.hpp"
#include "Exceptions.hpp"
#include "Person.hpp"

class PersonFile
{
public:
    using RecordId = std::size_t; 
    enum class Mode
    {
        Create, 
        Open  
    };

private:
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
