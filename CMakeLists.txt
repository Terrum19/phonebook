cmake_minimum_required(VERSION 3.20)
project(phonebook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(ICU REQUIRED COMPONENTS uc i18n)

add_library(phonebook_core
    src/contact.cpp
    src/file_storage.cpp
    src/phone_book.cpp
)
target_include_directories(phonebook_core PUBLIC src)
target_link_libraries(phonebook_core PRIVATE ICU::uc ICU::i18n)

add_executable(phonebook-cli src/cli.cpp)
target_link_libraries(phonebook-cli PRIVATE phonebook_core)

option(PHONEBOOK_BUILD_GUI "Build the Qt phonebook" ON)
if(PHONEBOOK_BUILD_GUI)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Sql)

    add_executable(phonebook
        src/qt/main.cpp
        src/qt/main_window.cpp
        src/qt/contact_dialog.cpp
        src/qt/postgres_storage.cpp
    )
    target_link_libraries(phonebook PRIVATE phonebook_core Qt6::Widgets Qt6::Sql)
endif()
