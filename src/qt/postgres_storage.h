#pragma once

#include "contact_storage.h"

#include <QSqlDatabase>

class PostgresStorage final : public ContactStorage {
public:
    PostgresStorage(const QString& host, int port, const QString& database, const QString& user,
                    const QString& password);
    ~PostgresStorage() override;

    PostgresStorage(const PostgresStorage&) = delete;
    PostgresStorage& operator=(const PostgresStorage&) = delete;

    std::vector<Contact> all() const override;
    ContactId add(const Contact& contact) override;
    bool update(const Contact& contact) override;
    bool remove(ContactId id) override;

private:
    void createTables();
    void close();

    QSqlDatabase database_;
};
