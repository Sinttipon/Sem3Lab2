#pragma once
#include <cstddef>
#include <exception>
#include <sstream>
#include <string>

// Базовый интерфейс исключений проекта. Наследует std::exception, поэтому
// catch (const std::exception &) в main их тоже ловит.
class IException : public std::exception
{
public:
    ~IException() override = default;
    const char *what() const noexcept override = 0;
};

class DataStructureException : public IException
{
    std::string message;

public:
    DataStructureException(const std::string &msg) : message(msg) {}
    const char *what() const noexcept override { return message.c_str(); }
};

class IndexOutOfRange : public DataStructureException
{
    std::size_t m_index;
    std::size_t m_size;

public:
    IndexOutOfRange(std::size_t index, std::size_t size, const std::string &context)
        : DataStructureException(buildMessage(index, size, context)), m_index(index), m_size(size) {}

    std::size_t getIndex() const noexcept { return m_index; }
    std::size_t getSize() const noexcept { return m_size; }

private:
    static std::string buildMessage(std::size_t index, std::size_t size, const std::string &context)
    {
        std::ostringstream oss;
        oss << "Ошибка в " << context << " : индекс " << index << " вне доступного диапазона значений [0, " << (size == 0 ? 0 : size - 1) << " ]";
        return oss.str();
    }
};

class OutOfRangeException : public IndexOutOfRange
{
public:
    OutOfRangeException(std::size_t index, std::size_t size, const std::string &context) : IndexOutOfRange(index, size, context) {}
    OutOfRangeException(const std::string &msg) : IndexOutOfRange(0, 0, msg) {}
};

class EmptyStructureException : public DataStructureException
{
public:
    EmptyStructureException(const std::string &context) : DataStructureException("Ошибка в " + context + " : структура пуста") {}
};

// Два конструктора:
//  - (keyStr, context): keyStr это текстовое представление ключа, например "42";
//  - (msg): готовое сообщение. Для шаблонов, где ключ нельзя превратить в строку, используйте его.
class KeyNotFoundException : public DataStructureException
{
public:
    KeyNotFoundException(const std::string &keyStr, const std::string &context)
        : DataStructureException("Ошибка в " + context + " : ключ '" + keyStr + "' не найден в таблице") {}
    KeyNotFoundException(const std::string &msg) : DataStructureException(msg) {}
};

class InvalidArgument : public DataStructureException
{
public:
    InvalidArgument(const std::string &msg) : DataStructureException("Ошибка аргумента: " + msg) {}
};

class NullPointerException : public DataStructureException
{
public:
    NullPointerException(const std::string &msg) : DataStructureException("Ошибка нулевого указателя: " + msg) {}
};

// Ошибки работы с файлом (не открылся, повреждён, обрезан).
class StorageException : public DataStructureException
{
public:
    StorageException(const std::string &msg) : DataStructureException("Ошибка хранилища: " + msg) {}
};
