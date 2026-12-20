// Реестр обрабатывает по одной позиции. Массив всех строк нужен только для экранной сортировки.
#include "inventory.hpp"
#include "errors.hpp"
#include <algorithm>
#include <cstring>
#include <limits>

using namespace std;

// Связывает реестр с файлами каталога и ключом, полученным после входа.
Inventory::Inventory(const filesystem::path& directory, const Key& key) : files(directory, key) {}

// Отказывает при наличии базы. Иначе возвращает объект, в который меню вводит новые записи.
NewBase Inventory::create() {
    if (dataFileExists(files.path(FileKind::Main))) throw InputError("Основной файл уже существует.");
    return NewBase(files);
}

// Открывает временный файл для самой первой версии базы.
NewBase::NewBase(const Storage& files) : writer(files.writer(FileKind::Main)) {}

// Проверяет поля и уникальность номера. В памяти остаются только ключи, записи уходят на диск.
void NewBase::add(const Component& item) {
    validate(item);
    if (!keys.insert(item.inv_number).second) throw InputError("Инвентарный номер уже занят.");
    writer.append(item);
}

// После подтверждения пользователя дописывает заголовок и сохраняет новую базу.
void NewBase::finish() { writer.finish(); }

// Открывает проверенную базу или отбор. Ошибки проверки передаются вызывающему коду.
ifstream Inventory::open(FileKind kind) const { return files.open(kind); }

// Продолжает поиск с текущего места. Возвращает найденную запись через item, а в конце — false.
bool Inventory::nextMatch(istream& in, const string& number, Component& item) {
    string key = trim(number);
    while (readNext(in, item)) {
        if (key.empty() || key == item.inv_number) return true;
    }
    return false;
}

// Для изменения и удаления нужен конкретный номер. При поиске отсутствующего возвращает nullopt.
optional<Component> Inventory::find(const string& number) const {
    if (trim(number).empty()) throw InputError("Введите инвентарный номер.");
    auto in = open(FileKind::Main);
    Component item{};
    optional<Component> result;
    // Доходим до конца, чтобы обнаружить ошибку формата даже после найденной позиции.
    while (nextMatch(in, number, item)) result = item;
    return result;
}

// Добавляет позицию после предыдущих записей. До commit основной файл остаётся прежним.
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

// При совпадении ключа пишет замену либо пропускает запись. Остальные позиции копирует по одной.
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
    // Если номера нет, выбрасываем исключение до finish. Временная копия будет удалена.
    if (!found) throw InputError("Совпадений нет.");
    out.finish();
}

// Принимает исправленные поля. Проверяет ключ до открытия временного файла.
void Inventory::edit(const string& number, const Component& item) {
    validate(item);
    if (trim(number) != item.inv_number) throw InputError("Инвентарный номер менять нельзя.");
    rewrite(number, &item);
}

// Изменяем только количество. Для списанной позиции движение запрещено.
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

// Для удаления общему алгоритму не требуется запись-замена.
void Inventory::remove(const string& number) { rewrite(number, nullptr); }

// Основную базу открывает на чтение. Во второй файл копирует только несписанные дефицитные позиции.
void Inventory::selectLow() const {
    auto in = open(FileKind::Main);
    auto out = files.writer(FileKind::Selection);
    Component item{};
    while (readNext(in, item)) {
        if (isLowStock(item)) out.append(item);
    }
    out.finish();
}

// Считает итог по основному файлу. Перед сложением проверяет остаток диапазона int64_t.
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

// Сравнивает выбранное поле. При равенстве возвращает false, как требует stable_sort.
static bool lessBy(const Component& a, const Component& b, SortField field) {
    if (field == SortField::Quantity) return a.quantity < b.quantity;
    if (field == SortField::Price) return a.price < b.price;
    return strcmp(a.inv_number, b.inv_number) < 0;
}

// Сохраняет в вектор только строки для показа. Порядок записей в файле не меняется.
vector<Component> Inventory::view(SortField field, bool ascending, const string& category,
                                  optional<int> status, FileKind kind) const {
    auto in = open(kind);
    vector<Component> rows;
    Component item{};
    while (readNext(in, item)) {
        if ((category.empty() || category == item.category) && (!status || *status == item.status))
            rows.push_back(item);
    }
    // Для убывания меняем аргументы местами. Равные записи сохранят исходный порядок.
    stable_sort(rows.begin(), rows.end(), [field, ascending](const Component& a, const Component& b) {
        if (ascending) return lessBy(a, b, field);
        return lessBy(b, a, field);
    });
    return rows;
}

// Интерфейс различает первый запуск без базы и существующий пустой файл.
bool Inventory::exists(FileKind kind) const { return dataFileExists(files.path(kind)); }
