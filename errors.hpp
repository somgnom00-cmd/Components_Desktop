#pragma once

#include <exception>
#include <stdexcept>

using namespace std;

class InputError : public runtime_error {
public:
    using runtime_error::runtime_error;
};

class FileError : public runtime_error {
public:
    using runtime_error::runtime_error;
};

class Cancelled : public exception {
public:
    const char* what() const noexcept override {
        return "Операция отменена.";
    }
};
