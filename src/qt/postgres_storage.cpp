#include "postgres_storage.h"

#include <QDate>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

#include <stdexcept>

namespace {

void check(bool success, const QSqlError& error)
{
    if (!success) {
        throw std::runtime_error(error.text().toStdString());
    }
}

class Transaction {
public:
    explicit Transaction(QSqlDatabase& database) : database_(database)
    {
        const bool ok = database_.transaction();
        check(ok, database_.lastError());
    }

    ~Transaction()
    {
        if (active_) {
            database_.rollback();
        }
    }

    void exec(QSqlQuery& query)
    {
        if (!query.exec()) {
            const auto error = query.lastError();
            active_ = !database_.rollback();
            check(false, error);
        }
    }

    void commit()
    {
        const bool committed = database_.commit();
        active_ = !committed;
        check(committed, database_.lastError());
    }

private:
    QSqlDatabase& database_;
    bool active_ = true;
};

void exec(QSqlQuery& query)
{
    const bool success = query.exec();
    check(success, query.lastError());
}

QSqlQuery prepare(QSqlDatabase database, const QString& sql)
{
    QSqlQuery query(database);
    const bool success = query.prepare(sql);
    check(success, query.lastError());
    return query;
}

void bindContact(QSqlQuery& query, const Contact& contact)
{
    query.addBindValue(QString::fromStdString(contact.firstName));
    query.addBindValue(QString::fromStdString(contact.lastName));
    query.addBindValue(QString::fromStdString(contact.patronymic));
    query.addBindValue(QString::fromStdString(contact.address));
    QVariant date(QMetaType::fromType<QDate>());
    if (!contact.birthDate.empty()) {
        date = QDate::fromString(QString::fromStdString(contact.birthDate), Qt::ISODate);
    }
    query.addBindValue(date);
    query.addBindValue(QString::fromStdString(contact.email));
}

void savePhones(QSqlDatabase database, Transaction& transaction, ContactId id,
                const std::vector<PhoneNumber>& phones)
{
    auto query = prepare(database,
        "INSERT INTO phonebook_phones (contact_id, position, type, number) VALUES (?, ?, ?, ?)");
    int position = 0;
    for (const auto& phone : phones) {
        query.bindValue(0, QVariant::fromValue<qlonglong>(id));
        query.bindValue(1, position++);
        query.bindValue(2, static_cast<int>(phone.type));
        query.bindValue(3, QString::fromStdString(phone.number));
        transaction.exec(query);
    }
}

} // namespace

PostgresStorage::PostgresStorage(const QString& host, int port, const QString& database, const QString& user,
                                 const QString& password)
{
    if (!QSqlDatabase::isDriverAvailable("QPSQL")) {
        throw std::runtime_error("Драйвер QPSQL не найден. В Ubuntu установите libqt6sql6-psql.");
    }
    database_ = QSqlDatabase::addDatabase("QPSQL", QUuid::createUuid().toString());
    try {
        database_.setHostName(host);
        database_.setPort(port);
        database_.setDatabaseName(database);
        database_.setUserName(user);
        database_.setConnectOptions("connect_timeout=5");
        const bool opened = database_.open(user, password);
        check(opened, database_.lastError());
        createTables();
    } catch (...) {
        close();
        throw;
    }
}

PostgresStorage::~PostgresStorage()
{
    close();
}

void PostgresStorage::close()
{
    const auto name = database_.connectionName();
    database_.close();
    database_ = QSqlDatabase{};
    QSqlDatabase::removeDatabase(name);
}

void PostgresStorage::createTables()
{
    Transaction transaction(database_);
    QSqlQuery query(database_);
    const bool contactsCreated = query.exec(R"(
        CREATE TABLE IF NOT EXISTS phonebook_contacts (
            id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
            first_name text NOT NULL,
            last_name text NOT NULL,
            patronymic text NOT NULL,
            address text NOT NULL,
            birth_date date,
            email text NOT NULL
        )
    )");
    check(contactsCreated, query.lastError());
    const bool phonesCreated = query.exec(R"(
        CREATE TABLE IF NOT EXISTS phonebook_phones (
            contact_id bigint NOT NULL REFERENCES phonebook_contacts(id) ON DELETE CASCADE,
            position integer NOT NULL,
            type smallint NOT NULL CHECK (type BETWEEN 1 AND 3),
            number text NOT NULL,
            PRIMARY KEY (contact_id, position)
        )
    )");
    check(phonesCreated, query.lastError());
    transaction.commit();
}

std::vector<Contact> PostgresStorage::all() const
{
    QSqlQuery query(database_);
    const bool success = query.exec(R"(
        SELECT c.id, c.first_name, c.last_name, c.patronymic, c.address, c.birth_date, c.email, p.type, p.number
        FROM phonebook_contacts c
        LEFT JOIN phonebook_phones p ON c.id = p.contact_id
        ORDER BY c.id, p.position
    )");
    check(success, query.lastError());

    std::vector<Contact> contacts;
    while (query.next()) {
        const auto id = query.value(0).toLongLong();
        if (contacts.empty() || contacts.back().id != id) {
            contacts.push_back({id, query.value(1).toString().toStdString(),
                                query.value(2).toString().toStdString(), query.value(3).toString().toStdString(),
                                query.value(4).toString().toStdString(),
                                query.value(5).toDate().toString(Qt::ISODate).toStdString(),
                                query.value(6).toString().toStdString(), {}});
        }
        if (!query.isNull(7)) {
            contacts.back().phones.push_back({static_cast<PhoneType>(query.value(7).toInt()),
                                             query.value(8).toString().toStdString()});
        }
    }
    check(!query.lastError().isValid(), query.lastError());
    return contacts;
}

ContactId PostgresStorage::add(const Contact& contact)
{
    Transaction transaction(database_);
    auto query = prepare(database_, R"(
        INSERT INTO phonebook_contacts (first_name, last_name, patronymic, address, birth_date, email)
        VALUES (?, ?, ?, ?, ?, ?) RETURNING id
    )");
    bindContact(query, contact);
    transaction.exec(query);
    if (!query.next()) {
        throw std::runtime_error("PostgreSQL не вернул идентификатор нового контакта");
    }
    const ContactId id = query.value(0).toLongLong();
    query.finish();
    savePhones(database_, transaction, id, contact.phones);
    transaction.commit();
    return id;
}

bool PostgresStorage::update(const Contact& contact)
{
    Transaction transaction(database_);
    auto query = prepare(database_, R"(
        UPDATE phonebook_contacts
        SET first_name = ?, last_name = ?, patronymic = ?, address = ?, birth_date = ?, email = ?
        WHERE id = ?
    )");
    bindContact(query, contact);
    query.addBindValue(QVariant::fromValue<qlonglong>(contact.id));
    transaction.exec(query);
    if (query.numRowsAffected() == 0) {
        return false;
    }

    auto remove = prepare(database_, "DELETE FROM phonebook_phones WHERE contact_id = ?");
    remove.addBindValue(QVariant::fromValue<qlonglong>(contact.id));
    transaction.exec(remove);
    savePhones(database_, transaction, contact.id, contact.phones);
    transaction.commit();
    return true;
}

bool PostgresStorage::remove(ContactId id)
{
    auto query = prepare(database_, "DELETE FROM phonebook_contacts WHERE id = ?");
    query.addBindValue(QVariant::fromValue<qlonglong>(id));
    exec(query);
    return query.numRowsAffected() > 0;
}
