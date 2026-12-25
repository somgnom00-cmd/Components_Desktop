#include "dialogs.hpp"
#include "window.hpp"
#include "errors.hpp"
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QInputDialog>
#include <QClipboard>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

using namespace std;

static void check(bool ok, const char* message) {
    if (!ok) { cerr << "Ошибка проверки окна: " << message << '\n'; exit(1); }
}

template<class T>
static T* field(QWidget* parent, const char* id) {
    check(parent != nullptr, "окно не открылось");
    auto result = parent->findChild<T*>(id); check(result, id);
    return result;
}

static QWidget* modal() {
    auto w = QApplication::activeModalWidget();
    check(w, "нет диалогового окна"); return w;
}

static void choose(const QString& text) {
    auto box = qobject_cast<QMessageBox*>(modal());
    check(box, "ожидался запрос подтверждения");
    for (auto button : box->buttons()) {
        if (button->text() == text) { button->click(); return; }
    }
    check(false, "нет нужной кнопки");
}

static void click(QWidget* w, const char* id) {
    auto button = field<QPushButton>(w, id); check(button->isEnabled(), id); button->click();
}

static void fillNewItem(const char* number, int quantity) {
    auto w = modal();
    field<QLineEdit>(w, "number")->setText(number);
    field<QLineEdit>(w, "category")->setText("SSD");
    field<QLineEdit>(w, "model")->setText("MX500");
    field<QLineEdit>(w, "maker")->setText("Crucial");
    field<QSpinBox>(w, "quantity")->setValue(quantity);
    field<QSpinBox>(w, "minimum")->setValue(3);
    field<QSpinBox>(w, "price")->setValue(450000);
    click(w, "submit");
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QTemporaryDir dir;
    check(dir.isValid(), "не создан временный каталог");
    filesystem::path path = dir.path().toStdString();
    QTimer::singleShot(0, [] {
        auto w = modal();
        field<QLineEdit>(w, "login")->setText("klad");
        field<QLineEdit>(w, "password")->setText("test-password");
        field<QLineEdit>(w, "repeat")->setText("different");
        click(w, "submit");
        check(field<QLabel>(w, "error")->text().contains("Пароли не совпадают"), "подтверждение пароля");
        field<QLineEdit>(w, "repeat")->setText("test-password"); click(w, "submit");
    });
    auto first = loginDialog(path); check(first.has_value(), "регистрация");
    QTimer::singleShot(0, [] {
        auto w = modal();
        field<QLineEdit>(w, "login")->setText("klad");
        field<QLineEdit>(w, "password")->setText("wrong"); click(w, "submit");
        check(field<QLabel>(w, "error")->text().contains("Неверный логин или пароль"), "ошибка входа");
        field<QLineEdit>(w, "password")->setText("test-password"); click(w, "submit");
    });
    auto key = loginDialog(path); check(key && sameKey(key->key, first->key), "повторный вход");

    QTimer::singleShot(0, [] {
        auto w = modal();
        click(w, "switchMode");
        check(field<QLineEdit>(w,"repeat")->isVisible(), "поле подтверждения");
        field<QLineEdit>(w,"login")->setText("second");
        field<QLineEdit>(w,"password")->setText("new-password");
        field<QLineEdit>(w,"repeat")->setText("new-password");
        click(w, "submit");
    });
    auto second = loginDialog(path);
    check(second && second->directory!=path, "новый склад");
    QTimer::singleShot(0, [] {
        auto w = modal();
        click(w, "switchMode");
        click(w, "switchMode");
        field<QLineEdit>(w,"login")->setText("second");
        field<QLineEdit>(w,"password")->setText("new-password");
        click(w, "submit");
    });
    auto reopened = loginDialog(path);
    check(reopened && reopened->directory==second->directory, "повторный вход второго");
    StockWindow window(path, key->key); window.show(); app.processEvents();
    auto table = field<QTableWidget>(&window, "stock");
    QTimer::singleShot(0, [] { choose("Отмена"); });
    click(&window, "create"); check(!filesystem::exists(path / "components.bin"), "отмена создания");
    QTimer::singleShot(0, [] { choose("Создать пустую базу"); });
    click(&window, "create");
    check(table->rowCount() == 0 && field<QLabel>(&window,"feedback")->text() == "Файл пуст.", "пустая база");
    QTimer::singleShot(0, [] { fillNewItem("SSD-01", 2); }); click(&window, "add");
    QTimer::singleShot(0, [] { fillNewItem("SSD-02", 5); }); click(&window, "add");
    check(table->rowCount() == 2, "добавление");
    check(table->item(0,8)->text() == "1 шт.", "объём закупки");
    QTimer::singleShot(0, [] {
        fillNewItem("SSD-01", 4);
        auto dialog = modal();
        check(field<QLabel>(dialog, "error")->text().contains("уже занят"), "сообщение о дубликате");
        check(field<QLineEdit>(dialog, "model")->text() == "MX500", "потеря введённых полей");
        dialog->close();
    });
    click(&window, "add");
    table->selectRow(0);
    QTimer::singleShot(0, [] {
        auto dialog = qobject_cast<QInputDialog*>(modal());
        check(dialog && dialog->intMaximum() == 99998, "граница прихода");
        dialog->setIntValue(2); dialog->accept();
    });
    click(&window, "receive");
    check(table->item(0,4)->text()=="4" && table->item(0,8)->text()=="—", "приход");
    table->selectRow(0);
    QTimer::singleShot(0, [] {
        auto dialog = qobject_cast<QInputDialog*>(modal());
        check(dialog && dialog->intMaximum() == 4, "граница выдачи");
        dialog->setIntValue(2); dialog->accept();
    });
    click(&window, "issue");
    check(table->item(0,4)->text()=="2", "выдача");
    field<QLineEdit>(&window, "search")->setText("rUCi");
    click(&window, "find");
    check(table->rowCount() == 2, "поиск по части производителя");
    field<QLineEdit>(&window, "search")->setText("mx5");
    field<QLineEdit>(&window, "query")->setText("ssd-01"); click(&window, "find");
    check(table->rowCount() == 0, "регистр номера");
    field<QLineEdit>(&window, "query")->setText("SSD-01"); click(&window, "find");
    check(table->rowCount() == 1, "поиск");
    click(&window, "copy");
    auto text = QApplication::clipboard()->text();
    check(text.contains("SSD-01") && !text.contains("SSD-02"), "копирование отфильтрованных строк");
    click(&window, "reset"); table->selectRow(0);
    QTimer::singleShot(0, [] {
        auto w = modal();
        check(field<QLineEdit>(w,"number")->isReadOnly(), "ключ защищён от правки");
        check(field<QLineEdit>(w,"model")->text() == "MX500", "прежние значения");
        field<QSpinBox>(w, "quantity")->setValue(1); click(w, "submit");
    });
    click(&window, "edit");
    check(table->item(0,4)->text() == "1", "изменение одного поля");
    field<QComboBox>(&window,"filterStatus")->setCurrentIndex(2);
    check(table->rowCount() == 0, "фильтр статуса");
    click(&window,"reset");
    click(&window, "export"); click(&window, "all"); click(&window, "selection");
    field<QComboBox>(&window,"sort")->setCurrentIndex(2);
    check(table->rowCount() == 1 && table->item(0,0)->text() == "SSD-01", "сохранённый отбор");
    table->selectRow(0); check(!field<QPushButton>(&window,"edit")->isEnabled(), "отбор только для чтения");
    QTimer::singleShot(0, [] {
        auto box = qobject_cast<QMessageBox*>(modal());
        check(box && box->text().simplified().remove(" ").contains("27000,00") && box->text().contains("дефицитом: 1"), "расчёт сводки");
        box->accept();
    });
    click(&window, "summary"); click(&window, "all"); table->selectRow(0);
    QTimer::singleShot(0, [] { choose("Отмена"); }); click(&window, "delete");
    check(table->rowCount() == 2, "отмена удаления");
    QTimer::singleShot(0, [] { choose("Удалить"); }); click(&window, "delete");
    check(table->rowCount() == 1 && table->item(0,0)->text() == "SSD-02", "удаление");
    QTemporaryDir big;
    Inventory db(big.path().toStdString(), key->key);
    auto base = db.create();
    for (int i = 0; i < 101; ++i) {
        Component item{"N","ОЗУ","ValueRAM","Kingston",i,3,200,0};
        setText(item.inv_number, sizeof(item.inv_number), to_string(i), "Номер");
        base.add(item);
    }
    base.finish();
    StockWindow list(big.path().toStdString(), key->key);
    list.show();
    auto grid = field<QTableWidget>(&list, "stock");
    check(grid->rowCount() == 100, "первая страница");
    click(&list, "forward");
    check(grid->rowCount() == 1 && grid->verticalHeaderItem(0)->text() == "101", "вторая страница");
    field<QComboBox>(&list, "sort")->setCurrentIndex(2);
    check(grid->rowCount() == 100 && grid->item(0,0)->text() == "0", "возврат к началу");
    field<QLineEdit>(&list, "search")->setText("несуществующая модель"); click(&list, "find");
    check(grid->rowCount() == 0, "фильтр модели");
    for (int i = 0; i < 5; ++i) {
        try { signIn(path, "klad", "неверно"); }
        catch (const InputError&) {}
    }
    QTimer::singleShot(0, [] {
        auto w = modal();
        check(!field<QPushButton>(w, "submit")->isEnabled(), "пауза после ошибок входа");
        w->close();
    });
    check(!loginDialog(path), "отмена во время паузы");
    cout << "Графические проверки входа, форм и команд склада прошли.\n";
}
