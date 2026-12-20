// Проверка полей и расчёты для одной складской позиции.
#include "component.hpp"
#include "errors.hpp"

#include <algorithm>

using namespace std;

// Удаляет крайние пробельные символы. Строка только из пробелов превращается в пустую.
string trim(const string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// Проверяет длину строки в байтах и запрещает управляющие символы, нарушающие табличный вывод.
static void checkText(const string& text, size_t capacity, const string& name) {
    if (text.empty() || text.size() >= capacity) {
        throw InputError(name + ": допустимая длина от 1 до "
                         + to_string(capacity - 1) + " байт.");
    }
    for (unsigned char ch : text) {
        if (ch < 32 || ch == 127) {
            throw InputError(name + ": управляющие символы недопустимы.");
        }
    }
}

// Проверяет input и копирует в поле ёмкости capacity, оставляя место для нулевого байта.
void setText(char* field, size_t capacity, const string& input,
             const string& fieldName) {
    const string value = trim(input);
    checkText(value, capacity, fieldName);
    fill_n(field, capacity, '\0');
    copy(value.begin(), value.end(), field);
}

// Проверяет строковое поле фиксированного размера, прежде чем обращаться с ним как со строкой.
static void checkField(const char* field, size_t capacity, const string& name) {
    // В записи с диска завершающего нуля может не оказаться.
    const char* end = find(field, field + capacity, '\0');
    if (end == field + capacity) {
        throw InputError(name + ": отсутствует конец строки.");
    }
    const string value(field, end);
    checkText(value, capacity, name);
    if (value != trim(value)) {
        throw InputError(name + ": лишние пробелы по краям.");
    }
}

// Проверяет все поля одной записи. При нарушении ограничений бросает InputError с названием поля.
void validate(const Component& item) {
    checkField(item.inv_number, sizeof(item.inv_number), "Инвентарный номер");
    checkField(item.category, sizeof(item.category), "Категория");
    checkField(item.model, sizeof(item.model), "Модель");
    checkField(item.manufacturer, sizeof(item.manufacturer), "Производитель");

    if (item.quantity < 0 || item.quantity > max_quantity)
        throw InputError("Количество должно быть от 0 до 100000.");
    if (item.min_stock < 0 || item.min_stock > max_quantity)
        throw InputError("Минимальный остаток должен быть от 0 до 100000.");
    if (item.price < 0)
        throw InputError("Цена не может быть отрицательной.");
    if (item.status != 0 && item.status != 1)
        throw InputError("Статус должен быть 0 или 1.");
}

// Возвращает true только для несписанной позиции с количеством строго ниже минимума.
bool isLowStock(const Component& item) {
    return item.status == 0 && item.quantity < item.min_stock;
}

// Возвращает стоимость остатка в копейках. Для списанной позиции стоимость равна нулю.
int64_t stockValue(const Component& item) {
    if (item.status == 1) return 0;
    // Переводим в 64 бита до умножения: результат может не поместиться в int32_t.
    return static_cast<int64_t>(item.quantity) * item.price;
}
