#pragma once

#include "contact_storage.h"

#include <filesystem>

class FileStorage final : public ContactStorage {
public:
    explicit FileStorage(std::filesystem::path path);

    std::vector<Contact> all() const override;
    ContactId add(const Contact& contact) override;
    bool update(const Contact& contact) override;
    bool remove(ContactId id) override;

private:
    struct Contents {
        ContactId nextId = 1;
        std::vector<Contact> contacts;
    };

    Contents read() const;
    void write(const Contents& contents) const;

    std::filesystem::path path_;
};
