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
