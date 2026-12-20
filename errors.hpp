// Ожидаемые ошибки ввода и файлов. Отмена формы обрабатывается отдельно.
#pragma once

#include <exception>
#include <stdexcept>

using namespace std;

class InputError : public runtime_error {
public:
    // Наследуем конструктор, которому передаётся понятное пользователю сообщение.
    using runtime_error::runtime_error;
};

class FileError : public runtime_error {
public:
    // Наследуем конструктор, которому передаётся понятное пользователю сообщение.
    using runtime_error::runtime_error;
};

class Cancelled : public exception {
public:
    // Возвращает единый текст для отмены в любой форме.
    const char* what() const noexcept override {
        return "Операция отменена.";
    }
};
