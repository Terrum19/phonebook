#pragma once

#include "contact.h"

#include <QDialog>

class PhoneBook;
class QLineEdit;
class QTableWidget;

class ContactDialog final : public QDialog {
public:
    ContactDialog(PhoneBook& book, Contact contact, QWidget* parent);

    ContactId contactId() const { return id_; }

private:
    void addPhone(PhoneType type, const std::string& number);
    void accept() override;

    PhoneBook& book_;
    ContactId id_;
    QLineEdit* firstName_;
    QLineEdit* lastName_;
    QLineEdit* patronymic_;
    QLineEdit* address_;
    QLineEdit* birthDate_;
    QLineEdit* email_;
    QTableWidget* phones_;
};
