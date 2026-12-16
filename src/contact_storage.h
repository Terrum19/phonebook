#pragma once

#include "contact.h"

class ContactStorage {
public:
    virtual ~ContactStorage() = default;

    virtual std::vector<Contact> all() const = 0;
    virtual ContactId add(const Contact& contact) = 0;
    virtual bool update(const Contact& contact) = 0;
    virtual bool remove(ContactId id) = 0;
};
