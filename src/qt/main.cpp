#include "file_storage.h"
#include "main_window.h"
#include "phone_book.h"
#include "postgres_storage.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QMessageBox>

#include <exception>
#include <memory>
#include <stdexcept>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("phonebook");

    QCommandLineParser options;
    options.setApplicationDescription("Телефонный справочник");
    options.addHelpOption();
    const QCommandLineOption file("file", "Путь к файлу контактов", "путь", "contacts.txt");
    const QCommandLineOption postgres("postgres", "Использовать PostgreSQL");
    options.addOption(file);
    options.addOption(postgres);
    options.process(app);
    if (!options.positionalArguments().empty() || (options.isSet(postgres) && options.isSet(file))) {
        options.showHelp(1);
    }

    try {
        std::unique_ptr<ContactStorage> storage;
        QString label;
        if (options.isSet(postgres)) {
            bool validPort = false;
            const int port = qEnvironmentVariable("PGPORT", "5432").toInt(&validPort);
            if (!validPort || port < 1 || port > 65535) {
                throw std::invalid_argument("PGPORT должен быть числом от 1 до 65535");
            }
            storage = std::make_unique<PostgresStorage>(qEnvironmentVariable("PGHOST", "localhost"), port,
                qEnvironmentVariable("PGDATABASE", "phonebook"),
                qEnvironmentVariable("PGUSER", qEnvironmentVariable("USER")), qEnvironmentVariable("PGPASSWORD"));
            label = "PostgreSQL";
        } else {
            const auto path = options.value(file);
            storage = std::make_unique<FileStorage>(path.toStdString());
            label = path;
        }
        PhoneBook book(*storage);
        MainWindow window(book, label);
        window.show();
        return app.exec();
    } catch (const std::exception& error) {
        QMessageBox::critical(nullptr, "Не удалось открыть справочник", QString::fromUtf8(error.what()));
        return 1;
    }
}
