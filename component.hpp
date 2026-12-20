// Структура складской позиции и правила обработки её полей.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

using namespace std;

struct Component {
    char inv_number[24]{};
    char category[48]{};
    char model[96]{};
    char manufacturer[64]{};
    int32_t quantity{};
    int32_t min_stock{};
    int32_t price{};
    int32_t status{};
};

constexpr int32_t max_quantity = 100000;

// Удаляет крайние пробельные символы. Строка только из пробелов превращается в пустую.
string trim(const string& text);
// Проверяет input и копирует в поле ёмкости capacity, оставляя место для нулевого байта.
void setText(char* field, size_t capacity, const string& input,
             const string& fieldName);
// Проверяет все поля одной записи. При нарушении ограничений бросает InputError с названием поля.
void validate(const Component& item);
// Возвращает true только для несписанной позиции с количеством строго ниже минимума.
bool isLowStock(const Component& item);
// Возвращает стоимость остатка в копейках. Для списанной позиции стоимость равна нулю.
int64_t stockValue(const Component& item);
