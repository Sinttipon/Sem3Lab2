#pragma once
#include <string>
#include <utility>

class Person
{
    std::string firstName;
    std::string middleName;
    std::string lastName;
    int birthYear;

public:
    Person() : birthYear(0) {}
    Person(std::string first, std::string middle, std::string last, int year)
        : firstName(std::move(first)), middleName(std::move(middle)), lastName(std::move(last)), birthYear(year) {}

    const std::string &GetFirstName() const { return firstName; }
    const std::string &GetMiddleName() const { return middleName; }
    const std::string &GetLastName() const { return lastName; }
    int GetBirthYear() const { return birthYear; }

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

    int GetAge(int year) const { return year - birthYear; }

    bool operator==(const Person &other) const
    {
        return firstName == other.firstName && middleName == other.middleName &&
               lastName == other.lastName && birthYear == other.birthYear;
    }
    bool operator!=(const Person &other) const { return !(*this == other); }

private:
    static std::string FirstLetter(const std::string &text)
    {
        if (text.empty())
            return "";
        unsigned char lead = static_cast<unsigned char>(text[0]);
        std::size_t len = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2
                                        : (lead >> 4) == 0xE   ? 3
                                                               : 4;
        return text.substr(0, len);
    }
};
