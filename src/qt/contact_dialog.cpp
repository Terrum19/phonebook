#include "contact_dialog.h"
#include "phone_book.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>

#include <exception>
#include <utility>

ContactDialog::ContactDialog(PhoneBook& book, Contact contact, QWidget* parent)
    : QDialog(parent), book_(book), id_(contact.id)
{
    setWindowTitle(id_ ? "Изменение контакта" : "Новый контакт");
    resize(550, 455);

    auto* layout = new QVBoxLayout(this);
    auto* fields = new QFormLayout;
    layout->addLayout(fields);
    firstName_ = new QLineEdit(QString::fromStdString(contact.firstName), this);
    lastName_ = new QLineEdit(QString::fromStdString(contact.lastName), this);
    patronymic_ = new QLineEdit(QString::fromStdString(contact.patronymic), this);
    address_ = new QLineEdit(QString::fromStdString(contact.address), this);
    birthDate_ = new QLineEdit(QString::fromStdString(contact.birthDate), this);
    birthDate_->setPlaceholderText("ГГГГ-ММ-ДД или ДД.ММ.ГГГГ");
    email_ = new QLineEdit(QString::fromStdString(contact.email), this);
    email_->setPlaceholderText("user@example.ru");

    fields->addRow("Имя *", firstName_);
    fields->addRow("Фамилия *", lastName_);
    fields->addRow("Отчество", patronymic_);
    fields->addRow("Адрес", address_);
    fields->addRow("Дата рождения", birthDate_);
    fields->addRow("Email *", email_);

    phones_ = new QTableWidget(0, 3, this);
    phones_->setHorizontalHeaderLabels({"Тип", "Телефон *", ""});
    phones_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    phones_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    phones_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    phones_->setColumnWidth(2, 95);
    phones_->verticalHeader()->hide();
    phones_->verticalHeader()->setDefaultSectionSize(34);
    phones_->setSelectionMode(QAbstractItemView::NoSelection);
    layout->addWidget(phones_);

    auto* add = new QPushButton("Добавить номер", this);
    add->setAutoDefault(false);
    layout->addWidget(add, 0, Qt::AlignLeft);
    connect(add, &QPushButton::clicked, this, [this] {
        addPhone(PhoneType::Work, {});
        const int row = phones_->rowCount() - 1;
        phones_->scrollTo(phones_->model()->index(row, 1));
        phones_->cellWidget(row, 1)->setFocus();
    });
    for (const auto& phone : contact.phones) {
        addPhone(phone.type, phone.number);
    }
    if (contact.phones.empty()) {
        addPhone(PhoneType::Work, {});
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Save)->setText("Сохранить");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    connect(buttons, &QDialogButtonBox::accepted, this, &ContactDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ContactDialog::reject);
    layout->addWidget(buttons);
    firstName_->setFocus();
}

void ContactDialog::addPhone(PhoneType type, const std::string& number)
{
    const auto row = phones_->rowCount();
    phones_->insertRow(row);

    auto* kind = new QComboBox(phones_);
    for (const auto option : phoneTypes) {
        kind->addItem(QString::fromUtf8(phoneTypeName(option)), static_cast<int>(option));
    }
    kind->setCurrentIndex(kind->findData(static_cast<int>(type)));
    phones_->setCellWidget(row, 0, kind);

    auto* input = new QLineEdit(QString::fromStdString(number), phones_);
    input->setPlaceholderText("+7(812)123-45-67");
    phones_->setCellWidget(row, 1, input);

    auto* remove = new QPushButton("Убрать", phones_);
    remove->setAutoDefault(false);
    phones_->setCellWidget(row, 2, remove);
    connect(remove, &QPushButton::clicked, this, [this, remove] {
        const auto index = phones_->indexAt(remove->mapTo(phones_->viewport(), remove->rect().center()));
        if (index.isValid()) {
            phones_->removeRow(index.row());
        }
    });
}

void ContactDialog::accept()
{
    Contact contact{id_, firstName_->text().toStdString(), lastName_->text().toStdString(),
                    patronymic_->text().toStdString(), address_->text().toStdString(),
                    birthDate_->text().toStdString(), email_->text().toStdString(), {}};
    for (int row = 0; row < phones_->rowCount(); ++row) {
        auto* kind = static_cast<QComboBox*>(phones_->cellWidget(row, 0));
        auto* input = static_cast<QLineEdit*>(phones_->cellWidget(row, 1));
        contact.phones.push_back({static_cast<PhoneType>(kind->currentData().toInt()),
                                  input->text().toStdString()});
    }

    try {
        if (!id_) {
            id_ = book_.add(std::move(contact));
        } else if (!book_.update(std::move(contact))) {
            QMessageBox::warning(this, "Контакт не найден", "Запись уже удалена.");
            reject();
            return;
        }
    } catch (const std::exception& error) {
        QMessageBox::warning(this, "Не удалось сохранить", QString::fromUtf8(error.what()));
        return;
    }
    QDialog::accept();
}
