#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

using ContactId = std::int64_t;

enum class PhoneType { Work = 1, Home, Official };

inline constexpr std::array phoneTypes{PhoneType::Work, PhoneType::Home, PhoneType::Official};

struct PhoneNumber {
    PhoneType type;
    std::string number;
};

struct Contact {
    ContactId id{};
    std::string firstName;
    std::string lastName;
    std::string patronymic;
    std::string address;
    std::string birthDate;
    std::string email;
    std::vector<PhoneNumber> phones;
};

enum class Field {
    FirstName, LastName, Patronymic, Address, BirthDate, Email, Work, Home, Official
};

inline constexpr std::array contactFields{
    Field::FirstName, Field::LastName, Field::Patronymic, Field::Address, Field::BirthDate,
    Field::Email, Field::Work, Field::Home, Field::Official
};

const char* phoneTypeName(PhoneType type);
const char* fieldName(Field field);
std::string fieldText(const Contact& contact, Field field);
