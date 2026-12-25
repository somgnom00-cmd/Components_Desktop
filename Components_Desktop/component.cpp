#include "component.hpp"
#include "errors.hpp"

#include <algorithm>

using namespace std;

string trim(const string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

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

void setText(char* field, size_t capacity, const string& input,
             const string& fieldName) {
    const string value = trim(input);
    checkText(value, capacity, fieldName);
    fill_n(field, capacity, '\0');
    copy(value.begin(), value.end(), field);
}

static void checkField(const char* field, size_t capacity, const string& name) {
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

bool isLowStock(const Component& item) {
    return item.status == 0 && item.quantity < item.min_stock;
}

int64_t stockValue(const Component& item) {
    if (item.status == 1) return 0;
    return static_cast<int64_t>(item.quantity) * item.price;
}
