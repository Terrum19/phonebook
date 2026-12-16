#include "phone_book.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <unicode/coll.h>
#include <unicode/regex.h>
#include <unicode/uchar.h>

namespace {

icu::UnicodeString unicode(std::string_view value)
{
    return icu::UnicodeString::fromUTF8(icu::StringPiece(value.data(), value.size()));
}

std::string utf8(const icu::UnicodeString& value)
{
    std::string result;
    return value.toUTF8String(result);
}

std::unique_ptr<icu::RegexPattern> compile(const char* expression)
{
    UErrorCode status = U_ZERO_ERROR;
    std::unique_ptr<icu::RegexPattern> pattern(icu::RegexPattern::compile(unicode(expression), 0, status));
    if (U_FAILURE(status)) {
        throw std::logic_error(std::string("Ошибка регулярного выражения: ") + u_errorName(status));
    }
    return pattern;
}

std::unique_ptr<icu::RegexMatcher> matcher(const icu::RegexPattern& pattern, const icu::UnicodeString& value)
{
    UErrorCode status = U_ZERO_ERROR;
    std::unique_ptr<icu::RegexMatcher> result(pattern.matcher(value, status));
    if (U_FAILURE(status)) {
        throw std::runtime_error(u_errorName(status));
    }
    return result;
}

bool matches(const icu::RegexPattern& pattern, std::string_view value)
{
    const auto text = unicode(value);
    UErrorCode status = U_ZERO_ERROR;
    const bool matched = matcher(pattern, text)->matches(status);
    if (U_FAILURE(status)) {
        throw std::runtime_error(u_errorName(status));
    }
    return matched;
}

std::string trim(std::string_view value)
{
    const auto text = unicode(value);
    if (utf8(text) != value) {
        throw std::invalid_argument("Ожидается текст в UTF-8");
    }
    int start = 0;
    int end = text.length();
    while (start < end && u_isUWhiteSpace(text.char32At(start))) {
        start = text.moveIndex32(start, 1);
    }
    while (end > start) {
        const int previous = text.moveIndex32(end, -1);
        if (!u_isUWhiteSpace(text.char32At(previous))) {
            break;
        }
        end = previous;
    }
    return utf8(text.tempSubStringBetween(start, end));
}

void checkName(std::string& value, Field field, bool required)
{
    static const auto pattern = compile(R"(\p{L}(?:[\p{L}\p{Nd} -]*[\p{L}\p{Nd}])?)");
    value = trim(value);
    if ((required || !value.empty()) && !matches(*pattern, value)) {
        throw std::invalid_argument(std::string(fieldName(field)) +
            ": нужна буква в начале, затем допустимы буквы, цифры, пробелы и дефисы."
            " В конце нужна буква или цифра.");
    }
}

std::string normalizedDate(std::string_view value)
{
    using namespace std::chrono;
    std::string date = trim(value);
    if (date.empty()) {
        return date;
    }

    static const auto iso = compile(R"(([0-9]{4})-([0-9]{1,2})-([0-9]{1,2}))");
    static const auto local = compile(R"(([0-9]{1,2})\.([0-9]{1,2})\.([0-9]{4}))");
    const auto text = unicode(date);
    auto parts = matcher(*iso, text);
    UErrorCode status = U_ZERO_ERROR;
    const bool yearFirst = parts->matches(status);
    if (!yearFirst) {
        parts = matcher(*local, text);
        if (!parts->matches(status)) {
            throw std::invalid_argument("Дата рождения: введите ГГГГ-ММ-ДД или ДД.ММ.ГГГГ");
        }
    }
    const auto y = std::stoi(utf8(parts->group(yearFirst ? 1 : 3, status)));
    const auto m = std::stoi(utf8(parts->group(2, status)));
    const auto d = std::stoi(utf8(parts->group(yearFirst ? 3 : 1, status)));
    const year_month_day birthday{year{y}, month{static_cast<unsigned>(m)}, day{static_cast<unsigned>(d)}};

    const auto now = std::time(nullptr);
    std::tm today{};
    if (!localtime_r(&now, &today)) {
        throw std::runtime_error("Не удалось определить текущую дату");
    }
    const year_month_day current{year{today.tm_year + 1900}, month{static_cast<unsigned>(today.tm_mon + 1)},
                                 day{static_cast<unsigned>(today.tm_mday)}};
    if (y == 0 || !birthday.ok() || birthday >= current) {
        throw std::invalid_argument("Дата рождения должна существовать и быть раньше сегодняшней");
    }
    std::ostringstream result;
    result << std::setfill('0') << std::setw(4) << y << '-' << std::setw(2) << m << '-' << std::setw(2) << d;
    return result.str();
}

void validate(Contact& contact)
{
    checkName(contact.firstName, Field::FirstName, true);
    checkName(contact.lastName, Field::LastName, true);
    checkName(contact.patronymic, Field::Patronymic, false);

    static const auto addressPattern = compile(R"([^\p{Cc}]*)");
    contact.address = trim(contact.address);
    if (!matches(*addressPattern, contact.address)) {
        throw std::invalid_argument("В адресе недопустимы управляющие символы");
    }
    contact.birthDate = normalizedDate(contact.birthDate);

    static const auto emailPattern = compile(R"([A-Za-z0-9]+@[A-Za-z0-9]+(?:\.[A-Za-z0-9]+)*)");
    contact.email = trim(contact.email);
    if (const auto separator = contact.email.find('@'); separator != std::string::npos) {
        const std::string_view email = contact.email;
        contact.email = trim(email.substr(0, separator)) + "@" + trim(email.substr(separator + 1));
    }
    if (!matches(*emailPattern, contact.email)) {
        throw std::invalid_argument("Email: введите адрес вида user@example.ru");
    }

    if (contact.phones.empty()) {
        throw std::invalid_argument("Нужен хотя бы один номер");
    }
    static const auto phonePattern = compile(R"((?:\+7|8)(?:[0-9]{10}|\([0-9]{3}\)(?:[0-9]{7}|[0-9]{3}-[0-9]{2}-[0-9]{2})))");
    for (auto& phone : contact.phones) {
        phoneTypeName(phone.type);
        phone.number = trim(phone.number);
        if (!matches(*phonePattern, phone.number)) {
            throw std::invalid_argument("Неверный номер «" + phone.number + "». Пример +7(812)123-45-67");
        }
    }
}

std::vector<icu::UnicodeString> searchWords(std::string_view search)
{
    static const auto words = compile(R"(\S+)");
    const auto text = unicode(search);
    auto parts = matcher(*words, text);
    std::vector<icu::UnicodeString> result;
    UErrorCode status = U_ZERO_ERROR;
    while (parts->find(status)) {
        result.push_back(parts->group(status).foldCase());
    }
    return result;
}

std::string digits(std::string_view text)
{
    std::string result;
    for (const char ch : text) {
        if (ch >= '0' && ch <= '9') {
            result += ch;
        }
    }
    return result;
}

bool includesWords(const Contact& contact, const std::vector<icu::UnicodeString>& words)
{
    icu::UnicodeString searchable;
    for (const auto field : contactFields) {
        searchable.append(unicode(fieldText(contact, field))).append('\n');
    }
    for (const auto& phone : contact.phones) {
        searchable.append(unicode(digits(phone.number))).append('\n');
    }
    searchable.foldCase();
    return std::ranges::all_of(words, [&](const auto& word) { return searchable.indexOf(word) >= 0; });
}

} // namespace

PhoneBook::PhoneBook(ContactStorage& storage) : storage_(storage) {}

ContactId PhoneBook::add(Contact contact)
{
    validate(contact);
    return storage_.add(contact);
}

bool PhoneBook::update(Contact contact)
{
    validate(contact);
    return storage_.update(contact);
}

bool PhoneBook::remove(ContactId id)
{
    return storage_.remove(id);
}

std::optional<Contact> PhoneBook::find(ContactId id) const
{
    auto contacts = storage_.all();
    auto found = std::ranges::find(contacts, id, &Contact::id);
    if (found == contacts.end()) {
        return std::nullopt;
    }
    return std::move(*found);
}

std::vector<Contact> PhoneBook::list(std::string_view search, Field sortBy, bool descending) const
{
    auto contacts = storage_.all();
    const auto words = searchWords(search);
    if (!words.empty()) {
        std::erase_if(contacts, [&](const Contact& contact) { return !includesWords(contact, words); });
    }

    UErrorCode status = U_ZERO_ERROR;
    std::unique_ptr<icu::Collator> collator(icu::Collator::createInstance(icu::Locale("ru"), status));
    if (U_FAILURE(status)) {
        throw std::runtime_error(u_errorName(status));
    }
    collator->setStrength(icu::Collator::SECONDARY);
    std::ranges::sort(contacts, [&](const Contact& left, const Contact& right) {
        const auto first = fieldText(left, sortBy);
        const auto second = fieldText(right, sortBy);
        const auto order = collator->compareUTF8(first, second, status);
        if (U_FAILURE(status)) {
            throw std::runtime_error(u_errorName(status));
        }
        if (order == UCOL_EQUAL) {
            return left.id < right.id;
        }
        return descending ? order == UCOL_GREATER : order == UCOL_LESS;
    });
    return contacts;
}
