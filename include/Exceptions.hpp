#pragma once
#include <cstddef>
#include <exception>
#include <string>

class DataStructureException : public std::exception
{
    std::string message;

public:
    DataStructureException(const std::string &msg) : message(msg) {}
    const char *what() const noexcept override { return message.c_str(); }
};

class IndexOutOfRange : public DataStructureException
{
public:
    IndexOutOfRange(std::size_t index, std::size_t size, const std::string &context)
        : DataStructureException("Ошибка в " + context + " : индекс " + std::to_string(index) + " вне диапазона, размер " +
                                 std::to_string(size)) {}
};

class EmptyStructureException : public DataStructureException
{
public:
    EmptyStructureException(const std::string &context) : DataStructureException("Ошибка в " + context + " : структура пуста") {}
};

class KeyNotFoundException : public DataStructureException
{
public:
    KeyNotFoundException(const std::string &msg) : DataStructureException(msg) {}
};

class InvalidArgument : public DataStructureException
{
public:
    InvalidArgument(const std::string &msg) : DataStructureException("Ошибка аргумента: " + msg) {}
};

class StorageException : public DataStructureException
{
public:
    StorageException(const std::string &msg) : DataStructureException("Ошибка хранилища: " + msg) {}
};
