#pragma once

#include "contact_storage.h"

#include <optional>
#include <string_view>

class PhoneBook {
public:
    explicit PhoneBook(ContactStorage& storage);

    ContactId add(Contact contact);
    bool update(Contact contact);
    bool remove(ContactId id);
    std::optional<Contact> find(ContactId id) const;

    std::vector<Contact> list(std::string_view search = {}, Field sortBy = Field::LastName,
                              bool descending = false) const;

private:
    ContactStorage& storage_;
};
