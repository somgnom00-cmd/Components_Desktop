// Прикладные операции склада. За файловый формат отвечает Storage.
#pragma once

#include "storage.hpp"
#include <optional>
#include <set>
#include <vector>

using namespace std;

enum class SortField { Number, Quantity, Price };
struct Summary {
    int64_t total = 0;
    size_t deficit = 0;
    size_t positions = 0;
    int64_t units = 0;
};

class NewBase {
    RecordWriter writer;
    set<string> keys;
public:
    // Начинает запись новой базы во временный файл.
    explicit NewBase(const Storage& files);
    // Принимает одну позицию. Дублирующийся номер вызывает InputError.
    void add(const Component& item);
    // Публикует все введённые записи после согласия пользователя.
    void finish();
};

class Inventory {
    Storage files;
    // Переписывает файл. Нулевой указатель означает удаление выбранной записи.
    void rewrite(const string& number, const Component* replacement);
public:
    // Связывает реестр с рабочим каталогом и ключом текущего пользователя.
    Inventory(const filesystem::path& directory, const Key& key);
    // Готовит ввод новой базы. Повторное создание вызывает InputError.
    NewBase create();
    // Проверяет, создавалась ли база или сохранённый отбор.
    bool exists(FileKind kind) const;
    // Возвращает проверенный поток для последовательного просмотра.
    ifstream open(FileKind kind) const;
    // Читает до следующего совпадения. Пустой ключ разрешает любую запись.
    static bool nextMatch(istream& in, const string& number, Component& item);
    // Ищет один точный номер. При отсутствии возвращает пустой optional.
    optional<Component> find(const string& number) const;
    // Добавляет в конец новую позицию, отклоняет дубликат.
    void add(const Component& item);
    // Заменяет поля выбранной записи. Смена ключа запрещена.
    void edit(const string& number, const Component& item);
    // Положительное изменение означает приход, отрицательное — выдачу.
    void moveStock(const string& number, int change);
    // Удаляет выбранный номер. При отсутствии бросает InputError.
    void remove(const string& number);
    // Сохраняет дефицитные позиции в отдельном файле.
    void selectLow() const;
    // Возвращает стоимость в копейках и количество дефицитных позиций.
    Summary summary() const;
    // Возвращает отсортированные строки для экрана с выбранными категорией и статусом.
    vector<Component> view(SortField field, bool ascending, const string& category,
                           optional<int> status, FileKind kind = FileKind::Main) const;
};
