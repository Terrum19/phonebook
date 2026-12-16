#include "main_window.h"
#include "contact_dialog.h"
#include "phone_book.h"

#include <QHeaderView>
#include <QKeySequence>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStatusBar>
#include <QTableWidget>
#include <QVBoxLayout>

#include <exception>
#include <utility>

MainWindow::MainWindow(PhoneBook& book, const QString& storage) : book_(book), storage_(storage)
{
    setWindowTitle("Телефонный справочник");
    resize(1130, 620);

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    auto* toolbar = new QHBoxLayout;
    layout->addLayout(toolbar);
    setCentralWidget(central);

    search_ = new QLineEdit(central);
    search_->setPlaceholderText("Поиск по имени, адресу, email или телефону");
    search_->setClearButtonEnabled(true);
    toolbar->addWidget(search_, 1);
    auto* add = new QPushButton("Добавить", central);
    edit_ = new QPushButton("Изменить", central);
    remove_ = new QPushButton("Удалить", central);
    toolbar->addWidget(add);
    toolbar->addWidget(edit_);
    toolbar->addWidget(remove_);

    table_ = new QTableWidget(0, contactFields.size(), central);
    QStringList headers;
    for (const auto field : contactFields) {
        headers << QString::fromUtf8(fieldName(field));
    }
    table_->setHorizontalHeaderLabels(headers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->setWordWrap(false);
    table_->verticalHeader()->hide();

    auto* header = table_->horizontalHeader();
    header->setSectionsClickable(true);
    header->setSortIndicator(1, Qt::AscendingOrder);
    header->setSortIndicatorShown(true);
    table_->setColumnWidth(3, 170);
    table_->setColumnWidth(4, 115);
    table_->setColumnWidth(5, 145);
    for (int column = 6; column < 9; ++column) {
        table_->setColumnWidth(column, 125);
    }
    header->setStretchLastSection(true);
    layout->addWidget(table_);

    connect(add, &QPushButton::clicked, this, [this] { openContact({}); });
    connect(edit_, &QPushButton::clicked, this, &MainWindow::editContact);
    connect(remove_, &QPushButton::clicked, this, &MainWindow::removeContact);
    connect(table_, &QTableWidget::cellDoubleClicked, this, &MainWindow::editContact);
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] {
        const bool selected = !table_->selectedItems().empty();
        edit_->setEnabled(selected);
        remove_->setEnabled(selected);
    });
    connect(search_, &QLineEdit::textChanged, this, [this] { refresh(); });
    connect(header, &QHeaderView::sortIndicatorChanged, this, [this] { refresh(); });
    new QShortcut(QKeySequence::New, this, [this] { openContact({}); });
    auto* deleteKey = new QShortcut(QKeySequence::Delete, table_, [this] { removeContact(); });
    deleteKey->setContext(Qt::WidgetShortcut);

    edit_->setEnabled(false);
    remove_->setEnabled(false);
    refresh();
    search_->setFocus();
}

void MainWindow::refresh(ContactId selected)
{
    auto* header = table_->horizontalHeader();
    const auto field = contactFields.at(header->sortIndicatorSection());
    const bool descending = header->sortIndicatorOrder() == Qt::DescendingOrder;
    if (!selected && !table_->selectedItems().empty()) {
        selected = visible_.at(table_->currentRow()).id;
    }

    try {
        visible_ = book_.list(search_->text().toStdString(), field, descending);
    } catch (const std::exception& error) {
        statusBar()->showMessage(QString::fromUtf8(error.what()));
        return;
    }
    table_->clearSelection();
    table_->clearContents();
    table_->setRowCount(static_cast<int>(visible_.size()));
    for (int row = 0; row < table_->rowCount(); ++row) {
        const auto& contact = visible_.at(row);
        for (int column = 0; column < table_->columnCount(); ++column) {
            const auto value = QString::fromStdString(fieldText(contact, contactFields.at(column)));
            auto* item = new QTableWidgetItem(value);
            item->setToolTip(value.toHtmlEscaped());
            table_->setItem(row, column, item);
        }
        if (contact.id == selected) {
            table_->setCurrentCell(row, 0);
        }
    }
    statusBar()->showMessage(QString("Контактов: %1  ·  %2").arg(visible_.size()).arg(storage_));
}

void MainWindow::openContact(Contact contact)
{
    ContactDialog dialog(book_, std::move(contact), this);
    if (dialog.exec() == QDialog::Accepted) {
        refresh(dialog.contactId());
    }
}

void MainWindow::editContact()
{
    if (!table_->selectedItems().empty()) {
        openContact(visible_.at(table_->currentRow()));
    }
}

void MainWindow::removeContact()
{
    if (table_->selectedItems().empty()) {
        return;
    }
    const auto& contact = visible_.at(table_->currentRow());
    const auto name = QString::fromStdString(contact.firstName + " " + contact.lastName);
    QMessageBox confirm(QMessageBox::Question, "Удаление контакта", "Удалить контакт «" + name + "»?",
                        QMessageBox::Yes | QMessageBox::No, this);
    confirm.button(QMessageBox::Yes)->setText("Удалить");
    confirm.button(QMessageBox::No)->setText("Отмена");
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) {
        return;
    }

    try {
        if (!book_.remove(contact.id)) {
            QMessageBox::information(this, "Контакт не найден", "Запись уже удалена.");
        }
        refresh();
    } catch (const std::exception& error) {
        QMessageBox::warning(this, "Не удалось удалить", QString::fromUtf8(error.what()));
    }
}
