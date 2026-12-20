// Контрольный пример и автоматические проверки функций К01–К12.
#include "account.hpp"
#include "inventory.hpp"
#include "errors.hpp"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <unistd.h>

using namespace std;
namespace fs = filesystem;

// Проверяет условие теста. При расхождении прерывает сценарий с указанным сообщением.
static void check(bool condition, const string& message) {
    if (!condition) throw runtime_error(message);
}

// Выполняет проверяемое действие и требует исключение с ожидаемым фрагментом текста.
template<class Action>
static void rejects(Action action, const string& expected) {
    try { action(); }
    catch (const exception& error) {
        check(string(error.what()).find(expected) != string::npos, error.what());
        return;
    }
    throw runtime_error("Ожидалась ошибка: " + expected);
}

// Читает байты тестового файла целиком для побайтового сравнения до и после операции.
static string bytes(const fs::path& file) {
    ifstream in(file, ios::binary);
    check(bool(in), "Ошибка чтения тестового файла.");
    return string(istreambuf_iterator<char>(in), {});
}

// Записывает контрольную последовательность в тестовый файл, в том числе для имитации повреждения.
static void put(const fs::path& file, const string& data) {
    ofstream out(file, ios::binary | ios::trunc);
    out.write(data.data(), data.size());
    check(bool(out), "Ошибка подготовки тестового файла.");
}

// Проверяет рабочие и ошибочные сценарии на трёх позициях в переданном временном каталоге.
static void scenario(const fs::path& dir) {
    DirectoryLock lock(dir);
    rejects([&]{ DirectoryLock secondWindow(dir); }, "уже открыт");
    const auto main = dir / "components.bin";
    const auto second = dir / "low_stock.bin";
    check(!accountExists(dir), "Учётная запись уже существует.");
    rejects([&]{ registerUser(dir,"klad","12345678","87654321"); }, "Пароли не совпадают");
    rejects([&]{ registerUser(dir,"klad","кот","кот"); }, "8 символов");
    auto key = registerUser(dir,"klad","контроль123","контроль123");
    check(accountExists(dir) && bytes(dir / "account.bin").find("контроль123") == string::npos, "Формат учётной записи");
    cout << "К01 — создание учётной записи\n";
    check(sameKey(key, signIn(dir,"klad","контроль123")), "Не удалось войти.");
    rejects([&]{ signIn(dir,"klad","wrong"); }, "Неверный логин или пароль.");
    rejects([&]{ signIn(dir,"wrong","контроль123"); }, "Неверный логин или пароль.");
    cout << "К02 — вход\n";

    Component a{"SSD-01","SSD","MX500","Crucial",2,3,450000,0};
    Component b{"RAM-02","ОЗУ","ValueRAM","Kingston",5,5,120000,0};
    Component c{"SSD-03","SSD","870 EVO","Samsung",2,9,60000,1};
    Inventory db(dir,key);
    auto base = db.create();
    base.add(a); base.add(b); base.add(c);
    base.finish();
    const string initial = bytes(main);
    check(initial.size() == 32 + 3 * 248, "Размер файла");
    rejects([&]{ db.create(); }, "уже существует");
    cout << "К03 — создание основного файла\n";
    size_t count = 0;
    auto input = db.open(FileKind::Main);
    Component item{};
    while (readNext(input, item)) ++count;
    check(count == 3, "Просмотр базы");
    fs::create_directory(dir / "empty");
    Inventory empty(dir / "empty",key);
    empty.create().finish();
    input = empty.open(FileKind::Main);
    check(!readNext(input, item), "Ожидалась пустая база");
    cout << "К04 — чтение обычного и пустого файлов\n";
    Component extra{"CPU-04","Процессор","Ryzen","AMD",1,1,100,0};
    db.add(extra);
    rejects([&]{ db.add(extra); }, "уже занят");
    extra.quantity = 7; db.edit(extra.inv_number,extra);
    check(db.find(extra.inv_number)->quantity == 7, "Изменение записи");
    rejects([&]{ db.edit("RAM-02",extra); }, "менять нельзя");
    db.remove(extra.inv_number);
    check(bytes(main) == initial, "Посторонние записи изменились");
    rejects([&]{ db.remove("XX"); }, "Совпадений нет.");
    cout << "К05 — добавление, исправление, удаление\n";
    check(db.find("  SSD-01  ").has_value() && !db.find("ssd-01") && !db.find("XX"), "Поиск");
    input = db.open(FileKind::Main);
    count = 0;
    while (Inventory::nextMatch(input, "", item)) ++count;
    check(count == 3,"Пустой поиск");
    cout << "К06 — поиск по ключу\n";
    db.selectLow(); check(bytes(main) == initial, "Отбор изменил исходный файл");
    cout << "К07 — формирование отбора\n";
    Inventory reopened(dir,key);
    count = 0;
    input = reopened.open(FileKind::Selection);
    while (readNext(input, item)) {
        check(string(item.inv_number) == "SSD-01","Лишняя позиция в отборе");
        ++count;
    }
    check(count == 1, "Ожидалась одна дефицитная позиция");
    cout << "К08 — повторное открытие отбора\n";
    auto rows = db.view(SortField::Quantity,false,"",nullopt);
    check(rows.size() == 3 && string(rows[0].inv_number) == "RAM-02" &&
          string(rows[1].inv_number) == "SSD-01" && string(rows[2].inv_number) == "SSD-03", "Устойчивость сортировки");
    rows = db.view(SortField::Price,true,"SSD",0);
    check(rows.size() == 1 && string(rows[0].inv_number) == "SSD-01", "Фильтр");
    check(bytes(main) == initial,"Представление изменило базу");
    cout << "К09 — сортировка и фильтрация\n";
    fs::remove(second);
    rejects([&]{ db.open(FileKind::Selection); }, "Файл отсутствует");
    db.selectLow();
    string selection = bytes(second);
    put(second,initial);
    rejects([&]{ db.open(FileKind::Selection); }, "Нарушена целостность файла");
    put(second, selection);
    string damaged = initial; damaged.back() ^= 1; put(main,damaged);
    rejects([&]{ db.find("SSD-01"); }, "Нарушена целостность файла");
    rejects([&]{ db.remove("SSD-01"); }, "Нарушена целостность файла");
    rejects([&]{ db.selectLow(); }, "Нарушена целостность файла");
    check(bytes(main) == damaged && bytes(second) == selection,"Повреждение не изолировано");
    put(main,"abc"); rejects([&]{db.open(FileKind::Main);},"Неверный формат");
    put(main,initial);
    if (geteuid() != 0) {
        fs::permissions(main,fs::perms::none);
        rejects([&]{db.open(FileKind::Main);},"Нет прав");
        fs::permissions(main,fs::perms::owner_all);
    }
    cout << "К10 — ошибки файлов и проверка целостности\n";
    Inventory next(dir,signIn(dir,"klad","контроль123"));
    check(next.find("RAM-02")->quantity == 5,"Данные после входа");
    cout << "К11 — повторный вход и сохранность данных\n";
    // 2 × 450000 + 5 × 120000 = 1500000 копеек. Списанный SSD-03 даёт 0.
    auto sum = next.summary();
    check(sum.total == 1500000 && sum.deficit == 1,"Сводка по складу");
    check(empty.summary().total == 0 && empty.summary().deficit == 0,"Сводка по пустому складу");
    check(sum.positions == 3 && sum.units == 7, "Количество действующих единиц");
    cout << "К12 — стоимость и дефицит\n";

    db.moveStock("SSD-01", 1);
    check(db.summary().deficit == 0 && db.summary().total == 1950000, "Приход");
    check(bytes(second) == selection, "Изменён сохранённый отбор");
    rejects([&]{db.moveStock("SSD-01", -4);}, "Недостаточно");
    rejects([&]{db.moveStock("SSD-01", INT32_MAX);}, "Превышен");
    rejects([&]{db.moveStock("SSD-03", 1);}, "списана");
    db.moveStock("SSD-01", -1);
    check(bytes(main) == initial, "Выдача и приход затронули другие записи");

    // У слишком большого файла проверяется размер до перебора содержимого.
    fs::remove(second);
    fs::create_symlink(main, second);
    rejects([&]{db.selectLow();}, "обычный файл");
    check(bytes(main) == initial, "Основной файл изменён через ссылку");
    fs::remove(second);
    put(second, selection);
    fs::resize_file(second, 32 + 248 * (maxRecords + 1));
    rejects([&]{db.open(FileKind::Selection);}, "слишком большой");
    put(second, selection);

    for (int i = 0; i < 5; ++i)
        rejects([&]{signIn(dir,"klad","ошибка");}, "Неверный логин или пароль");
    check(loginWait(dir) > 0, "Нет паузы после пяти ошибок");
    rejects([&]{signIn(dir,"klad","контроль123");}, "Слишком много попыток");
    put(dir / "attempts.txt", "5 1\n");  // Время паузы уже истекло.
    check(sameKey(key, signIn(dir,"klad","контроль123")), "Вход после паузы");
    check(!fs::exists(dir / "attempts.txt"), "Счётчик не сброшен");
    cout << "Проверки движения товара, блокировки и ограничений прошли.\n";
}

// Создаёт отдельный каталог для каждого запуска, выполняет сценарий и возвращает код результата.
int main() {
    char pattern[] = "/tmp/components-tests-XXXXXX";
    if (!mkdtemp(pattern)) return 1;
    int result = 0;
    try { scenario(pattern); }
    catch (const exception& error) { cerr << "Проверка не пройдена: " << error.what() << '\n'; result = 1; }
    fs::remove_all(pattern);
    return result;
}
