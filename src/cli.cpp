#include "file_storage.h"
#include "phone_book.h"

#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

struct EndOfInput {};

std::string readLine(std::string_view prompt)
{
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) {
        throw EndOfInput{};
    }
    return line;
}

ContactId readId()
{
    const auto text = readLine("ID контакта: ");
    ContactId id{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    if (error != std::errc{} || end != text.data() + text.size() || id <= 0) {
        throw std::invalid_argument("Введите целый положительный ID");
    }
    return id;
}

void readField(Field field, std::string& value, bool editing, bool optional = false)
{
    std::string prompt = fieldName(field);
    if (field == Field::BirthDate) {
        prompt += " (ГГГГ-ММ-ДД или ДД.ММ.ГГГГ)";
    }
    if (editing) {
        prompt += " [" + value + "]";
    }
    auto entered = readLine(prompt + ": ");
    if (editing && entered.empty()) {
        return;
    }
    value = editing && optional && entered == "-" ? std::string{} : std::move(entered);
}

Contact readContact(Contact contact = {})
{
    const bool editing = contact.id != 0;
    if (editing) {
        std::cout << "Enter сохраняет прежнее значение, «-» очищает необязательное поле.\n";
    }
    readField(Field::FirstName, contact.firstName, editing);
    readField(Field::LastName, contact.lastName, editing);
    readField(Field::Patronymic, contact.patronymic, editing, true);
    readField(Field::Address, contact.address, editing, true);
    readField(Field::BirthDate, contact.birthDate, editing, true);
    readField(Field::Email, contact.email, editing);

    if (editing) {
        std::cout << "Текущие номера:\n";
        for (const auto& phone : contact.phones) {
            std::cout << "  " << phoneTypeName(phone.type) << " " << phone.number << '\n';
        }
        if (readLine("Заменить список номеров? (1 — да, Enter — оставить): ") != "1") {
            return contact;
        }
        contact.phones.clear();
    }

    std::cout << "Типы номера: 1 — рабочий, 2 — домашний, 3 — служебный.\n";
    while (true) {
        const auto type = readLine("Тип номера (Enter — закончить): ");
        if (type.empty()) {
            return contact;
        }
        if (type != "1" && type != "2" && type != "3") {
            std::cout << "Выберите 1, 2 или 3.\n";
            continue;
        }
        contact.phones.push_back({static_cast<PhoneType>(type.front() - '0'), readLine("Номер: ")});
    }
}

void showContacts(const PhoneBook& book)
{
    const auto search = readLine("Поиск по словам (Enter — все контакты): ");
    for (std::size_t i = 0; i < contactFields.size(); ++i) {
        std::cout << i + 1 << " — " << fieldName(contactFields[i]) << '\n';
    }
    const auto choice = readLine("Поле сортировки (Enter — фамилия): ");
    Field field = Field::LastName;
    if (!choice.empty()) {
        if (choice.size() != 1 || choice.front() < '1' || choice.front() > '9') {
            throw std::invalid_argument("Выберите поле от 1 до 9");
        }
        field = contactFields.at(choice.front() - '1');
    }
    const bool descending = readLine("Порядок (1 — убывание, Enter — возрастание): ") == "1";

    const auto contacts = book.list(search, field, descending);
    if (contacts.empty()) {
        std::cout << "Контакты не найдены.\n";
    }
    for (const auto& contact : contacts) {
        std::cout << "\nID " << contact.id << '\n';
        for (const auto column : contactFields) {
            const auto value = fieldText(contact, column);
            if (!value.empty()) {
                std::cout << fieldName(column) << ": " << value << '\n';
            }
        }
    }
}

void run(PhoneBook& book)
{
    while (true) {
        std::cout << "\n1 — добавить, 2 — изменить, 3 — удалить, 4 — показать, 0 — выход\n";
        try {
            const auto action = readLine("> ");
            if (action == "0") {
                return;
            }
            if (action == "1") {
                const auto id = book.add(readContact());
                std::cout << "Добавлен контакт " << id << ".\n";
            } else if (action == "2") {
                const auto contact = book.find(readId());
                std::cout << (contact && book.update(readContact(*contact)) ? "Контакт изменён.\n"
                                                                           : "Контакт не найден.\n");
            } else if (action == "3") {
                const auto id = readId();
                if (readLine("Удалить контакт? (1 — да, Enter — отмена): ") == "1") {
                    std::cout << (book.remove(id) ? "Контакт удалён.\n" : "Контакт не найден.\n");
                }
            } else if (action == "4") {
                showContacts(book);
            } else {
                std::cout << "Выберите действие от 0 до 4.\n";
            }
        } catch (const std::exception& error) {
            std::cerr << "Ошибка: " << error.what() << '\n';
        }
    }
}

} // namespace

int main(int argc, char** argv)
{
    if (argc > 2 || (argc == 2 && std::string_view(argv[1]) == "--help")) {
        std::cout << "Использование: phonebook-cli [файл контактов]\n";
        return argc > 2 ? 1 : 0;
    }
    try {
        FileStorage storage(argc == 2 ? argv[1] : "contacts.txt");
        PhoneBook book(storage);
        run(book);
    } catch (const EndOfInput&) {
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
