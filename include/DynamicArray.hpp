#pragma once
#include <cstddef>
#include "Exceptions.hpp"

template <typename T>
class DynamicArray
{
    T *data;
    std::size_t length;
    std::size_t capacity;

    void Reserve(std::size_t newCapacity)
    {
        T *block = new T[newCapacity];
        try
        {
            for (std::size_t i = 0; i < length; ++i)
                block[i] = data[i];
        }
        catch (...)
        {
            delete[] block;
            throw;
        }
        delete[] data;
        data = block;
        capacity = newCapacity;
    }

    void CheckIndex(std::size_t index, const char *where) const
    {
        if (index >= length)
            throw IndexOutOfRange(index, length, where);
    }

public:
    DynamicArray() : data(nullptr), length(0), capacity(0) {}

    DynamicArray(const DynamicArray &other) : data(nullptr), length(0), capacity(0)
    {
        if (other.length > 0)
        {
            Reserve(other.length);
            for (std::size_t i = 0; i < other.length; ++i)
                data[i] = other.data[i];
            length = other.length;
        }
    }

    DynamicArray(DynamicArray &&other) noexcept : data(other.data), length(other.length), capacity(other.capacity)
    {
        other.data = nullptr;
        other.length = 0;
        other.capacity = 0;
    }

    DynamicArray &operator=(DynamicArray other) noexcept
    {
        Swap(other);
        return *this;
    }

    ~DynamicArray() { delete[] data; }

    void Swap(DynamicArray &other) noexcept
    {
        T *d = data;
        data = other.data;
        other.data = d;
        std::size_t l = length;
        length = other.length;
        other.length = l;
        std::size_t c = capacity;
        capacity = other.capacity;
        other.capacity = c;
    }

    std::size_t GetLength() const { return length; }
    std::size_t GetCapacity() const { return capacity; }
    bool IsEmpty() const { return length == 0; }

    void Append(const T &value)
    {
        T copy = value;
        if (length == capacity)
            Reserve(capacity == 0 ? 4 : capacity * 2);
        data[length++] = copy;
    }

    T &Get(std::size_t index)
    {
        CheckIndex(index, "DynamicArray::Get");
        return data[index];
    }
    const T &Get(std::size_t index) const
    {
        CheckIndex(index, "DynamicArray::Get");
        return data[index];
    }
    T &operator[](std::size_t index) { return Get(index); }
    const T &operator[](std::size_t index) const { return Get(index); }

    void Clear() { length = 0; }

    bool operator==(const DynamicArray &other) const
    {
        if (length != other.length)
            return false;
        for (std::size_t i = 0; i < length; ++i)
            if (!(data[i] == other.data[i]))
                return false;
        return true;
    }
    bool operator!=(const DynamicArray &other) const { return !(*this == other); }

    T *begin() { return data; }
    T *end() { return data + length; }
    const T *begin() const { return data; }
    const T *end() const { return data + length; }
};
