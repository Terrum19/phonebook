#include "file_storage.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace {

class FileLock {
public:
    explicit FileLock(const std::filesystem::path& path)
    {
        fd_ = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        if (fd_ == -1) {
            throw std::runtime_error("Не удалось открыть файл блокировки " + path.string());
        }
        if (flock(fd_, LOCK_EX) == -1) {
            close(fd_);
            throw std::runtime_error("Не удалось заблокировать файл " + path.string());
        }
    }

    ~FileLock() { close(fd_); }
    FileLock(const FileLock&) = delete;
    FileLock& operator=(const FileLock&) = delete;

private:
    int fd_;
};

bool atEnd(std::istream& line)
{
    line >> std::ws;
    return line.eof();
}

} // namespace

FileStorage::FileStorage(std::filesystem::path path) : path_(std::move(path)) {}

std::vector<Contact> FileStorage::all() const
{
    // Замена файла одним rename даёт читателю целый снимок.
    return read().contacts;
}

ContactId FileStorage::add(const Contact& contact)
{
    const FileLock lock(path_.string() + ".lock");
    auto contents = read();
    if (contents.nextId == std::numeric_limits<ContactId>::max()) {
        throw std::runtime_error("Закончились идентификаторы контактов");
    }
    auto& saved = contents.contacts.emplace_back(contact);
    saved.id = contents.nextId++;
    write(contents);
    return saved.id;
}

bool FileStorage::update(const Contact& contact)
{
    const FileLock lock(path_.string() + ".lock");
    auto contents = read();
    auto found = std::ranges::find(contents.contacts, contact.id, &Contact::id);
    if (found == contents.contacts.end()) {
        return false;
    }
    *found = contact;
    write(contents);
    return true;
}

bool FileStorage::remove(ContactId id)
{
    const FileLock lock(path_.string() + ".lock");
    auto contents = read();
    const auto found = std::ranges::find(contents.contacts, id, &Contact::id);
    if (found == contents.contacts.end()) {
        return false;
    }
    contents.contacts.erase(found);
    write(contents);
    return true;
}

FileStorage::Contents FileStorage::read() const
{
    Contents contents;
    if (!std::filesystem::exists(path_)) {
        return contents;
    }
    std::ifstream input(path_);
    if (!input) {
        throw std::runtime_error("Не удалось открыть " + path_.string());
    }

    const std::string damaged = "Повреждён файл " + path_.string();
    std::string line;
    std::getline(input, line);
    std::istringstream header(line);
    std::string format;
    int version;
    if (!(header >> format >> version >> contents.nextId) || !atEnd(header) ||
        format != "phonebook" || version != 1 || contents.nextId < 1) {
        throw std::runtime_error(damaged);
    }

    ContactId previousId = 0;
    while (std::getline(input, line)) {
        std::istringstream record(line);
        Contact contact;
        if (!(record >> contact.id >> std::quoted(contact.firstName) >> std::quoted(contact.lastName)
              >> std::quoted(contact.patronymic) >> std::quoted(contact.address)
              >> std::quoted(contact.birthDate) >> std::quoted(contact.email)) ||
            contact.id <= previousId || contact.id >= contents.nextId) {
            throw std::runtime_error(damaged);
        }
        previousId = contact.id;
        while (!atEnd(record)) {
            int type;
            std::string number;
            if (!(record >> type >> std::quoted(number)) ||
                type < static_cast<int>(PhoneType::Work) || type > static_cast<int>(PhoneType::Official)) {
                throw std::runtime_error(damaged);
            }
            contact.phones.push_back({static_cast<PhoneType>(type), std::move(number)});
        }
        if (contact.phones.empty()) {
            throw std::runtime_error(damaged);
        }
        contents.contacts.push_back(std::move(contact));
    }
    if (input.bad() || !input.eof()) {
        throw std::runtime_error("Ошибка чтения файла " + path_.string());
    }
    return contents;
}

void FileStorage::write(const Contents& contents) const
{
    auto temporary = path_.string() + ".XXXXXX";
    const int fd = mkstemp(temporary.data());
    if (fd == -1) {
        throw std::runtime_error("Не удалось создать временный файл рядом с " + path_.string());
    }
    close(fd);
    try {
        std::ofstream output(temporary);
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output << "phonebook 1 " << contents.nextId << '\n';
        for (const auto& contact : contents.contacts) {
            output << contact.id << ' ' << std::quoted(contact.firstName)
                   << ' ' << std::quoted(contact.lastName) << ' ' << std::quoted(contact.patronymic)
                   << ' ' << std::quoted(contact.address) << ' ' << std::quoted(contact.birthDate)
                   << ' ' << std::quoted(contact.email);
            for (const auto& phone : contact.phones) {
                output << ' ' << static_cast<int>(phone.type) << ' ' << std::quoted(phone.number);
            }
            output << '\n';
        }
        output.close();
        std::filesystem::rename(temporary, path_);
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
}
