#include "contact.h"

#include <stdexcept>

const char* phoneTypeName(PhoneType type)
{
    switch (type) {
    case PhoneType::Work: return "Рабочий";
    case PhoneType::Home: return "Домашний";
    case PhoneType::Official: return "Служебный";
    }
    throw std::invalid_argument("Неизвестный тип номера");
}

const char* fieldName(Field field)
{
    switch (field) {
    case Field::FirstName: return "Имя";
    case Field::LastName: return "Фамилия";
    case Field::Patronymic: return "Отчество";
    case Field::Address: return "Адрес";
    case Field::BirthDate: return "Дата рождения";
    case Field::Email: return "Email";
    case Field::Work: return phoneTypeName(PhoneType::Work);
    case Field::Home: return phoneTypeName(PhoneType::Home);
    case Field::Official: return phoneTypeName(PhoneType::Official);
    }
    throw std::invalid_argument("Неизвестное поле");
}

std::string fieldText(const Contact& contact, Field field)
{
    PhoneType type{};
    switch (field) {
    case Field::FirstName: return contact.firstName;
    case Field::LastName: return contact.lastName;
    case Field::Patronymic: return contact.patronymic;
    case Field::Address: return contact.address;
    case Field::BirthDate: return contact.birthDate;
    case Field::Email: return contact.email;
    case Field::Work: type = PhoneType::Work; break;
    case Field::Home: type = PhoneType::Home; break;
    case Field::Official: type = PhoneType::Official; break;
    }
    std::string numbers;
    for (const auto& phone : contact.phones) {
        if (phone.type == type) {
            if (!numbers.empty()) {
                numbers += ", ";
            }
            numbers += phone.number;
        }
    }
    return numbers;
}
