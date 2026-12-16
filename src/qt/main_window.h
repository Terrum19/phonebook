#pragma once

#include "contact.h"

#include <QMainWindow>

class PhoneBook;
class QLineEdit;
class QPushButton;
class QTableWidget;

class MainWindow final : public QMainWindow {
public:
    MainWindow(PhoneBook& book, const QString& storage);

private:
    void refresh(ContactId selected = 0);
    void openContact(Contact contact);
    void editContact();
    void removeContact();

    PhoneBook& book_;
    QString storage_;
    std::vector<Contact> visible_;
    QLineEdit* search_;
    QTableWidget* table_;
    QPushButton* edit_;
    QPushButton* remove_;
};
