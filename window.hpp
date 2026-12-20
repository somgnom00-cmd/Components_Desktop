// Главное окно показывает основной склад или сохранённый файл дефицита.
#pragma once
#include "inventory.hpp"
#include <QMainWindow>

class QLabel;
class QComboBox;
class QLineEdit;
class QTableWidget;
class QPushButton;

using namespace std;

class StockWindow : public QMainWindow {
    Inventory inventory;
    FileKind current = FileKind::Main;
    QLabel *title, *feedback, *stats, *pageInfo;
    QPushButton *back, *forward, *receive, *issue, *add, *create;
    int page = 0;
    void copyPage();
    void displayPage();
    void previousPage();
    void nextPage();
    void moveStock(bool incoming);
    void receiveStock();
    void issueStock();
    QLineEdit *number, *category, *search;
    QComboBox *status, *order, *direction;
    QTableWidget* table;
    QPushButton *edit, *remove;
    void refresh();                          // Заново проверяет файл и заполняет таблицу.
    void showFile(FileKind kind);            // Снимает фильтры при переключении файла.
    void appendRow(const Component& item);    // Отображает одну прочитанную позицию.
    void addItem(bool editing);
    void createBase();
    void deleteItem();
    void updateSelection();
    string selectedKey() const;
    void perform(void (StockWindow::*action)());  // Единая обработка ошибок команд окна.
    void allItems();
    void selection();
    void exportSelection();
    void summary();
    void newItem();
    void editItem();
    void reset();
public:
    StockWindow(const filesystem::path& directory, const Key& key);
};
