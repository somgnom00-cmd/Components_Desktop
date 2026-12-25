#include <ctime>
#include "profiles.hpp"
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

static void check(bool condition, const string& message) {
    if (!condition) throw runtime_error(message);
}

template<class Action>
static void rejects(Action action, const string& expected) {
    try { action(); }
    catch (const exception& error) {
        check(string(error.what()).find(expected) != string::npos, error.what());
        return;
    }
    throw runtime_error("Ожидалась ошибка: " + expected);
}

static string bytes(const fs::path& file) {
    ifstream in(file, ios::binary);
    check(bool(in), "Ошибка чтения тестового файла.");
    return string(istreambuf_iterator<char>(in), {});
}

static void put(const fs::path& file, const string& data) {
    ofstream out(file, ios::binary | ios::trunc);
    out.write(data.data(), data.size());
    check(bool(out), "Ошибка подготовки тестового файла.");
}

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
    auto old = openProfile(dir, "klad", "контроль123");
    check(old.directory == dir && sameKey(old.key,key), "Совместимость со старым складом");
    rejects([&]{ createProfile(dir," klad ","12345678","12345678"); }, "занят");
    rejects([&]{ createProfile(dir,"второй","12345678","ошибка"); }, "не совпадают");
    auto other = createProfile(dir,"второй","12345678","12345678");
    check(other.directory.parent_path()==dir && !sameKey(other.key,key), "Разделение профилей");
    rejects([&]{ createProfile(dir,"второй","12345678","12345678"); }, "занят");
    rejects([&]{ openProfile(dir,"второй","контроль123"); }, "Неверный");
    Inventory own(other.directory, other.key);
    check(!own.exists(FileKind::Main) && !own.exists(FileKind::Selection), "Чужой склад");
    auto fresh = own.create();
    fresh.add(a);
    fresh.finish();
    own.moveStock("SSD-01", 6);
    own.selectLow();
    auto again = openProfile(dir," второй ","12345678");
    Inventory secondStock(again.directory,again.key);
    check(secondStock.summary().units==8 && db.summary().units==7, "Смешались остатки");
    check(bytes(main)==initial && !fs::exists(second), "Изменился исходный склад");
    auto third = createProfile(dir,"../третий","12345678","12345678");
    check(third.directory.parent_path()==dir && third.directory!=other.directory, "Путь склада");
    put(other.directory/"attempts.txt","5 "+to_string(time(nullptr)));
    check(profileWait(dir,"второй")>0 && profileWait(dir,"klad")==0, "Общая блокировка");
    cout << "Раздельные склады и повторный вход проверены.\n";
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
    put(dir / "attempts.txt", "5 1\n");
    check(sameKey(key, signIn(dir,"klad","контроль123")), "Вход после паузы");
    check(!fs::exists(dir / "attempts.txt"), "Счётчик не сброшен");
    cout << "Проверки движения товара, блокировки и ограничений прошли.\n";
}

int main() {
    char pattern[] = "/tmp/components-tests-XXXXXX";
    if (!mkdtemp(pattern)) return 1;
    int result = 0;
    try { scenario(pattern); }
    catch (const exception& error) { cerr << "Проверка не пройдена: " << error.what() << '\n'; result = 1; }
    fs::remove_all(pattern);
    return result;
}
