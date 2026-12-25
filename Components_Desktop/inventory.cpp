#include "inventory.hpp"
#include "errors.hpp"
#include <algorithm>
#include <cstring>
#include <limits>

using namespace std;

Inventory::Inventory(const filesystem::path& directory, const Key& key) : files(directory, key) {}

NewBase Inventory::create() {
    if (dataFileExists(files.path(FileKind::Main))) throw InputError("Основной файл уже существует.");
    return NewBase(files);
}

NewBase::NewBase(const Storage& files) : writer(files.writer(FileKind::Main)) {}

void NewBase::add(const Component& item) {
    validate(item);
    if (!keys.insert(item.inv_number).second) throw InputError("Инвентарный номер уже занят.");
    writer.append(item);
}

void NewBase::finish() { writer.finish(); }

ifstream Inventory::open(FileKind kind) const { return files.open(kind); }

bool Inventory::nextMatch(istream& in, const string& number, Component& item) {
    string key = trim(number);
    while (readNext(in, item)) {
        if (key.empty() || key == item.inv_number) return true;
    }
    return false;
}

optional<Component> Inventory::find(const string& number) const {
    if (trim(number).empty()) throw InputError("Введите инвентарный номер.");
    auto in = open(FileKind::Main);
    Component item{};
    optional<Component> result;
    while (nextMatch(in, number, item)) result = item;
    return result;
}

void Inventory::add(const Component& item) {
    validate(item);
    if (find(item.inv_number)) throw InputError("Инвентарный номер уже занят.");
    auto in = open(FileKind::Main);
    auto out = files.writer(FileKind::Main);
    Component old{};
    while (readNext(in, old)) out.append(old);
    out.append(item);
    out.finish();
}

void Inventory::rewrite(const string& number, const Component* replacement) {
    auto in = open(FileKind::Main);
    auto out = files.writer(FileKind::Main);
    string key = trim(number);
    bool found = false;
    Component item{};
    while (readNext(in, item)) {
        if (key != item.inv_number) out.append(item);
        else {
            found = true;
            if (replacement) out.append(*replacement);
        }
    }
    if (!found) throw InputError("Совпадений нет.");
    out.finish();
}

void Inventory::edit(const string& number, const Component& item) {
    validate(item);
    if (trim(number) != item.inv_number) throw InputError("Инвентарный номер менять нельзя.");
    rewrite(number, &item);
}

void Inventory::moveStock(const string& number, int change) {
    auto item = find(number);
    if (!item) throw InputError("Совпадений нет.");
    if (item->status != 0) throw InputError("Позиция списана.");
    if (change == 0) throw InputError("Укажите количество.");
    if (change < -item->quantity) throw InputError("Недостаточно комплектующих на складе.");
    if (change > max_quantity - item->quantity) throw InputError("Превышен максимум 100 000 шт.");
    item->quantity += change;
    edit(number, *item);
}

void Inventory::remove(const string& number) { rewrite(number, nullptr); }

void Inventory::selectLow() const {
    auto in = open(FileKind::Main);
    auto out = files.writer(FileKind::Selection);
    Component item{};
    while (readNext(in, item)) {
        if (isLowStock(item)) out.append(item);
    }
    out.finish();
}

Summary Inventory::summary() const {
    Summary result;
    auto in = open(FileKind::Main);
    Component item{};
    while (readNext(in, item)) {
        ++result.positions;
        if (item.status == 0) result.units += item.quantity;
        auto amount = stockValue(item);
        if (amount > numeric_limits<int64_t>::max() - result.total)
            throw InputError("Общая стоимость превышает допустимый предел.");
        result.total += amount;
        if (isLowStock(item)) ++result.deficit;
    }
    return result;
}

static bool lessBy(const Component& a, const Component& b, SortField field) {
    if (field == SortField::Quantity) return a.quantity < b.quantity;
    if (field == SortField::Price) return a.price < b.price;
    return strcmp(a.inv_number, b.inv_number) < 0;
}

vector<Component> Inventory::view(SortField field, bool ascending, const string& category,
                                  optional<int> status, FileKind kind) const {
    auto in = open(kind);
    vector<Component> rows;
    Component item{};
    while (readNext(in, item)) {
        if ((category.empty() || category == item.category) && (!status || *status == item.status))
            rows.push_back(item);
    }
    stable_sort(rows.begin(), rows.end(), [field, ascending](const Component& a, const Component& b) {
        if (ascending) return lessBy(a, b, field);
        return lessBy(b, a, field);
    });
    return rows;
}

bool Inventory::exists(FileKind kind) const { return dataFileExists(files.path(kind)); }
