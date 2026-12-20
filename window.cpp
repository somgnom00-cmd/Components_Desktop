#include "window.hpp"
#include "dialogs.hpp"
#include "errors.hpp"
#include <QLabel>
#include <QFrame>
#include <QButtonGroup>
#include <QPainter>
#include <QInputDialog>
#include <QApplication>
#include <QClipboard>
#include <QLocale>
#include <QTextDocument>
#include <QPushButton>
#include <QBoxLayout>
#include <QComboBox>
#include <QLineEdit>
#include <QTableWidget>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QMessageBox>
#include <QStatusBar>

using namespace std;

// Сумма остаётся целым числом копеек, даже если в таблице она показана в рублях.
static QString rubles(int64_t value) {
    return QString("%1,%2").arg(QLocale(QLocale::Russian).toString(static_cast<qlonglong>(value / 100)))
                           .arg(static_cast<int>(value % 100), 2, 10, QChar('0'));
}

// Значок микросхемы рисуется средствами Qt, поэтому в проекте нет внешних картинок.
static QPixmap chipIcon() {
    QPixmap image(38, 38);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#FFB357"), 2));
    for (int i : {11, 19, 27}) {
        p.drawLine(i, 2, i, 7); p.drawLine(i, 31, i, 36);
        p.drawLine(2, i, 7, i); p.drawLine(31, i, 36, i);
    }
    p.drawRoundedRect(QRectF(7, 7, 24, 24), 3, 3);
    p.fillRect(14, 14, 10, 10, QColor("#FFE1B7"));
    return image;
}

StockWindow::StockWindow(const filesystem::path& directory, const Key& key) : inventory(directory, key) {
    setWindowTitle("Учёт компьютерных комплектующих");
    resize(1180, 680);
    auto central = new QWidget;
    central->setObjectName("workspace");
    setCentralWidget(central);
    auto root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Оформление ограничено рабочей областью, чтобы не менять формы входа и ввода.
    central->setStyleSheet(R"(
        QWidget#workspace { background: #F2F5FA; }
        QWidget#workspace QTableWidget::item { padding: 0 5px; }
        QWidget#workspace QTableWidget::item:selected { background: #D7E7FF; color: #152944; }
        QWidget#workspace QLabel { color: #293951; }
        QFrame#mast { background: #152944; }
        QFrame#mast QLabel { color: white; }
        QLabel#brand { font-size: 21px; font-weight: bold; }
        QWidget#workspace QPushButton { background: white; color: #293951; border: 1px solid #C3CEDD;
            border-radius: 4px; padding: 7px 11px; }
        QWidget#workspace QPushButton:hover { background: #E9EFF8; }
        QWidget#workspace QPushButton:focus { border-color: #406BC3; }
        QWidget#workspace QPushButton:disabled { color: #8895A8; border-color: #DBE2EB; background: #F4F6F9; }
        QWidget#workspace QPushButton#add { background: #315DB2; color: white; border-color: #315DB2; }
        QWidget#workspace QPushButton#add:hover { background: #244989; }
        QFrame#mast QPushButton { background: #283D5F; color: white; border-color: #506585; }
        QFrame#mast QPushButton:hover { background: #385177; }
        QWidget#workspace QPushButton[tab="true"] { border: none; border-bottom: 3px solid transparent;
            border-radius: 0; padding: 7px 14px; background: transparent; color: #52647D; }
        QWidget#workspace QPushButton[tab="true"]:checked { color: #234C96; border-bottom-color: #315DB2; font-weight: bold; }
        QFrame#sheet { background: white; border: 1px solid #CBD5E2; border-radius: 6px; }
        QWidget#workspace QLineEdit, QWidget#workspace QComboBox { background: #FFFFFF; color: #1E2E46;
            border: 1px solid #BFCBDC; border-radius: 4px; padding: 7px 8px;
            selection-background-color: #315DB2; selection-color: white; }
        QWidget#workspace QComboBox QAbstractItemView { background: white; color: #1E2E46;
            selection-background-color: #315DB2; selection-color: white; }
        QWidget#workspace QTableWidget { background: white; color: #203048; alternate-background-color: #F5F8FC;
            border: none; selection-background-color: #C7DAF9; selection-color: #162E53; }
        QWidget#workspace QHeaderView::section { background: #E9EFF6; color: #40536F; padding: 7px 4px;
            border: none; border-bottom: 1px solid #C7D3E3; font-weight: bold; }
        QLabel#sheetTitle { font-size: 17px; font-weight: bold; }
        QLabel#feedback { color: #536781; }
        QWidget#workspace QLabel#stats { background: #EAF1FC; color: #234372; border-radius: 6px;
            padding: 10px 12px; font-size: 14px; font-weight: bold; }
        QWidget#workspace QPushButton#receive:enabled { color: #087356; background: #EFFBF6; border-color: #9CD8C2; }
        QWidget#workspace QPushButton#issue:enabled { color: #95470D; background: #FFF6E9; border-color: #EAC7A2; }
        QWidget#workspace QPushButton#delete:enabled { color: #AD3636; }
        QWidget#workspace QLineEdit:focus { border-color: #315DB2; }
    )");

    auto button = [&](QBoxLayout* layout, const QString& label, const char* id, void (StockWindow::*action)()) {
        auto b = new QPushButton(label); b->setObjectName(id); layout->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, action] { perform(action); });
        return b;
    };
    auto mast = new QFrame; mast->setObjectName("mast"); root->addWidget(mast);
    auto header = new QHBoxLayout(mast); header->setContentsMargins(18, 12, 18, 12);
    auto icon = new QLabel; icon->setPixmap(chipIcon()); header->addWidget(icon);
    auto brand = new QLabel("Склад комплектующих"); brand->setObjectName("brand"); header->addWidget(brand);
    header->addStretch();
    create = button(header, "Создать базу", "create", &StockWindow::createBase);
    button(header, "Сводка по складу", "summary", &StockWindow::summary);
    auto quit = new QPushButton("Выход"); header->addWidget(quit);
    connect(quit, &QPushButton::clicked, this, &QWidget::close);

    auto body = new QVBoxLayout; body->setContentsMargins(18, 10, 18, 14); body->setSpacing(10);
    root->addLayout(body, 1);
    auto nav = new QHBoxLayout; body->addLayout(nav);
    auto catalog = button(nav, "Каталог", "all", &StockWindow::allItems);
    auto deficit = button(nav, "Дефицит", "selection", &StockWindow::selection);
    auto tabs = new QButtonGroup(this);
    for (auto tab : {catalog, deficit}) {
        tab->setProperty("tab", true);
        tab->setCheckable(true); tabs->addButton(tab);
    }
    nav->addStretch();
    button(nav, "Копировать страницу", "copy", &StockWindow::copyPage);
    button(nav, "Сформировать отбор", "export", &StockWindow::exportSelection);

    auto sheet = new QFrame; sheet->setObjectName("sheet"); body->addWidget(sheet, 1);
    auto panel = new QVBoxLayout(sheet); panel->setContentsMargins(12, 12, 12, 8); panel->setSpacing(9);
    auto actions = new QHBoxLayout; panel->addLayout(actions);
    title = new QLabel; title->setObjectName("sheetTitle"); actions->addWidget(title, 1);
    receive = button(actions, "Приход", "receive", &StockWindow::receiveStock);
    issue = button(actions, "Выдача", "issue", &StockWindow::issueStock);
    edit = button(actions, "Изменить", "edit", &StockWindow::editItem);
    remove = button(actions, "Удалить", "delete", &StockWindow::deleteItem);
    add = button(actions, "+ Новая позиция", "add", &StockWindow::newItem);

    stats = new QLabel;
    stats->setObjectName("stats");
    stats->setWordWrap(true);
    panel->addWidget(stats);
    auto filter = new QHBoxLayout; panel->addLayout(filter);
    search = new QLineEdit;
    search->setObjectName("search");
    search->setPlaceholderText("Модель или производитель");
    search->setClearButtonEnabled(true);
    number = new QLineEdit; number->setPlaceholderText("Инвентарный номер"); number->setObjectName("query");
    category = new QLineEdit; category->setPlaceholderText("Категория"); category->setObjectName("filterCategory");
    status = new QComboBox; status->setObjectName("filterStatus");
    status->addItems({"Все статусы", "На складе", "Списано"});
    number->setToolTip("Полный номер с учётом регистра, например SSD-01");
    category->setToolTip("Точное название категории, например SSD или ОЗУ");
    search->setToolTip("Часть названия без учёта регистра, например king или 870");
    filter->addWidget(search, 3); filter->addWidget(number, 2); filter->addWidget(category, 2); filter->addWidget(status);
    button(filter, "Найти", "find", &StockWindow::refresh); button(filter, "Сбросить", "reset", &StockWindow::reset);

    table = new QTableWidget(0, 9); table->setObjectName("stock");
    table->setHorizontalHeaderLabels({"Инв. номер", "Категория", "Модель", "Производитель",
                                      "Остаток, шт.", "Мин., шт.", "Цена, руб.", "Статус", "К закупке"});
    table->verticalHeader()->setDefaultAlignment(Qt::AlignCenter);
    table->verticalHeader()->setDefaultSectionSize(37);
    auto columns = table->horizontalHeader();
    columns->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    columns->setSectionResizeMode(QHeaderView::Interactive);
    columns->setSectionResizeMode(2, QHeaderView::Stretch);
    columns->setMinimumSectionSize(65);
    table->setColumnWidth(0, 110); table->setColumnWidth(1, 115);
    table->setColumnWidth(3, 140); table->setColumnWidth(4, 100);
    table->setColumnWidth(5, 80); table->setColumnWidth(6, 110);
    table->setColumnWidth(7, 100); table->setColumnWidth(8, 92);
    table->setWordWrap(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true); table->setShowGrid(false);
    panel->addWidget(table, 1);

    auto pages = new QHBoxLayout;
    panel->addLayout(pages);
    pages->addStretch();
    back = button(pages, "Назад", "back", &StockWindow::previousPage);
    pageInfo = new QLabel;
    pages->addWidget(pageInfo);
    forward = button(pages, "Далее", "forward", &StockWindow::nextPage);
    auto footer = new QHBoxLayout; body->addLayout(footer);
    feedback = new QLabel; feedback->setObjectName("feedback"); feedback->setWordWrap(true);
    footer->addWidget(feedback, 1); footer->addWidget(new QLabel("Порядок"));
    order = new QComboBox; order->setObjectName("sort");
    order->addItems({"Как в файле", "По номеру", "По количеству", "По цене"});
    direction = new QComboBox; direction->addItems({"По возрастанию", "По убыванию"});
    footer->addWidget(order); footer->addWidget(direction);
    button(footer, "Обновить", "refresh", &StockWindow::refresh);

    connect(table, &QTableWidget::itemSelectionChanged, this, &StockWindow::updateSelection);
    connect(table, &QTableWidget::cellDoubleClicked, this, [this] {
        if (edit->isEnabled()) perform(&StockWindow::editItem);
    });
    for (auto combo : {order, direction, status})
        connect(combo, &QComboBox::currentIndexChanged, this, [this] { perform(&StockWindow::refresh); });
    for (auto field : {number, category, search})
        connect(field, &QLineEdit::returnPressed, this, [this] { perform(&StockWindow::refresh); });
    perform(&StockWindow::allItems);
}

// Ошибка чтения или записи завершает текущую команду. Окно остаётся открытым.
void StockWindow::perform(void (StockWindow::*action)()) {
    try { (this->*action)(); }
    catch (const exception& e) {
        QString message = QString::fromUtf8(e.what());
        statusBar()->showMessage(message);
        QMessageBox::warning(this, "Операция не выполнена", message);
    }
}

void StockWindow::updateSelection() {
    bool enabled = current == FileKind::Main && !table->selectedItems().isEmpty();
    edit->setEnabled(enabled); remove->setEnabled(enabled);
    bool active = enabled && table->item(table->currentRow(), 7)->data(Qt::UserRole).toInt() == 0;
    receive->setEnabled(active);
    issue->setEnabled(active);
}

constexpr int pageSize = 100;

void StockWindow::appendRow(const Component& item) {
    int index = table->rowCount(); table->insertRow(index);
    table->setVerticalHeaderItem(index, new QTableWidgetItem(QString::number(page * pageSize + index + 1)));
    QStringList fields = {QString::fromUtf8(item.inv_number), QString::fromUtf8(item.category),
        QString::fromUtf8(item.model), QString::fromUtf8(item.manufacturer),
        QString::number(item.quantity), QString::number(item.min_stock), rubles(item.price),
        item.status ? "Списано" : "На складе",
        isLowStock(item) ? QString::number(item.min_stock - item.quantity) + " шт." : "—"};
    for (int col = 0; col < fields.size(); ++col) {
        auto cell = new QTableWidgetItem(fields[col]);
        if (col < 4) cell->setToolTip(Qt::convertFromPlainText(fields[col]));
        if (col >= 4 && col <= 6) cell->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (col == 7) cell->setData(Qt::UserRole, item.status);
        if (col == 8) cell->setTextAlignment(Qt::AlignCenter);
        if (item.status) cell->setForeground(QColor("#68788E"));
        if ((col == 4 || col == 8) && isLowStock(item)) {
            cell->setData(Qt::BackgroundRole, QColor("#FFF0CD"));
            cell->setData(Qt::ForegroundRole, QColor("#714300"));
            cell->setToolTip("Остаток ниже минимального");
        }
        table->setItem(index, col, cell);
    }
}

void StockWindow::refresh() { page = 0; displayPage(); }
void StockWindow::previousPage() { if (page > 0) --page; displayPage(); }
void StockWindow::nextPage() { ++page; displayPage(); }

void StockWindow::displayPage() {
    table->setRowCount(0); updateSelection();
    feedback->clear(); statusBar()->clearMessage();
    stats->hide();
    findChild<QPushButton*>("copy")->setEnabled(false);
    back->hide(); forward->hide(); pageInfo->hide();
    const bool catalog = current == FileKind::Main;
    findChild<QPushButton*>(catalog ? "all" : "selection")->setChecked(true);
    title->setText(catalog ? "Учётные позиции" : "Позиции с дефицитом");
    create->setVisible(false);
    add->setEnabled(false);
    if (!inventory.exists(current)) {
        create->setVisible(catalog);
        feedback->setText(catalog ? "Основной файл отсутствует. Нажмите «Создать базу»."
                                 : "Отбор ещё не сохранён. Нажмите «Сформировать отбор».");
        return;
    }
    const string key = trim(number->text().toStdString());
    const string group = trim(category->text().toStdString());
    const QString query = search->text().trimmed();
    const int state = status->currentIndex() - 1;
    int count = 0;
    // Отбираем строки до разбивки на страницы. В таблицу попадает не больше 100 строк.
    auto showMatch = [&](const Component& item) {
        if (!query.isEmpty() && !QString::fromUtf8(item.model).contains(query, Qt::CaseInsensitive)
            && !QString::fromUtf8(item.manufacturer).contains(query, Qt::CaseInsensitive)) return;
        if (count / pageSize == page) appendRow(item);
        ++count;
    };
    try {
        if (catalog) {
            // Даже если стоимость не помещается в int64_t, каталог должен открываться для правки.
            try {
                const auto info = inventory.summary();
                stats->setText(QString("Весь склад     •     Позиций: %1     •     В наличии: %2 шт.     •     Стоимость: %3 ₽     •     В дефиците: %4")
                    .arg(info.positions).arg(info.units).arg(rubles(info.total)).arg(info.deficit));
            } catch (const InputError& e) {
                stats->setText(QString::fromUtf8(e.what()));
            }
        } else {
            stats->setText("Сохранённый отбор. После изменения остатков нажмите «Сформировать отбор» ещё раз.");
        }
        if (order->currentIndex() == 0 || !key.empty()) {
            auto in = inventory.open(current);
            Component item{};
            while (Inventory::nextMatch(in, key, item)) {
                if ((group.empty() || group == item.category) && (state < 0 || state == item.status))
                    showMatch(item);
            }
        } else {
            optional<int> filter;
            if (state >= 0) filter = state;
            auto field = static_cast<SortField>(order->currentIndex() - 1);
            auto rows = inventory.view(field, direction->currentIndex() == 0, group, filter, current);
            for (const auto& item : rows) showMatch(item);
        }
    } catch (...) {
        table->setRowCount(0); feedback->setText("Не удалось показать данные."); throw;
    }
    if (page > 0 && page * pageSize >= count) { refresh(); return; }
    add->setEnabled(catalog);
    findChild<QPushButton*>("copy")->setEnabled(count != 0);
    stats->show();
    if (count > pageSize) {
        const int pages = (count + pageSize - 1) / pageSize;
        pageInfo->setText(QString("  %1 из %2  ").arg(page + 1).arg(pages));
        back->setEnabled(page > 0);
        forward->setEnabled(page + 1 < pages);
        back->show(); forward->show(); pageInfo->show();
    }
    if (count) feedback->setText(QString("Показано позиций: %1 из %2").arg(table->rowCount()).arg(count));
    else feedback->setText(key.empty() && group.empty() && query.isEmpty() && state < 0
                           ? "Файл пуст." : "Совпадений нет.");
}

// Текст для вставки в редактор: только то, что видно на текущей странице.
void StockWindow::copyPage() {
    QString text;
    for (int row = -1; row < table->rowCount(); ++row) {
        for (int col = 0; col < table->columnCount(); ++col) {
            if (col) text += '\t';
            auto cell = row < 0 ? table->horizontalHeaderItem(col) : table->item(row, col);
            text += cell->text();
        }
        text += '\n';
    }
    QApplication::clipboard()->setText(text);
    statusBar()->showMessage("Страница скопирована. Вставьте текст в редактор с помощью Ctrl+V.");
}

void StockWindow::showFile(FileKind kind) {
    current = kind; number->clear(); category->clear(); search->clear();
    // Меняем сразу три поля и читаем файл один раз, после их сброса.
    QSignalBlocker a(order), b(direction), c(status);
    order->setCurrentIndex(0); direction->setCurrentIndex(0); status->setCurrentIndex(0);
    refresh();
}

void StockWindow::allItems() { showFile(FileKind::Main); }
void StockWindow::selection() { showFile(FileKind::Selection); }
void StockWindow::reset() { showFile(current); }
void StockWindow::exportSelection() {
    inventory.selectLow(); selection(); statusBar()->showMessage("Файл дефицита сохранён.");
}
void StockWindow::summary() {
    auto result = inventory.summary();
    QMessageBox::information(this, "Сводка по основному складу",
        QString("Стоимость остатков: %1 руб.\nПозиций с дефицитом: %2")
            .arg(rubles(result.total)).arg(static_cast<qulonglong>(result.deficit)));
}

string StockWindow::selectedKey() const {
    if (current != FileKind::Main || table->selectedItems().isEmpty())
        throw InputError("Выберите позицию в основной таблице.");
    return table->item(table->currentRow(), 0)->text().toStdString();
}

// Первичное наполнение можно отменить целиком, пока пользователь не нажал «Создать базу».
void StockWindow::createBase() {
    auto base = inventory.create();
    int count = 0;
    while (true) {
        QMessageBox choice(QMessageBox::Question, "Создание базы",
            QString("Добавлено позиций: %1").arg(count), QMessageBox::NoButton, this);
        auto add = choice.addButton("Добавить позицию", QMessageBox::ActionRole);
        auto save = choice.addButton(count ? "Создать базу" : "Создать пустую базу", QMessageBox::AcceptRole);
        choice.addButton("Отмена", QMessageBox::RejectRole); choice.setDefaultButton(count ? save : add);
        choice.exec();
        if (choice.clickedButton() == save) break;
        if (choice.clickedButton() != add) { statusBar()->showMessage("Операция отменена."); return; }
        if (componentDialog(this, nullptr, [&](const Component& item) { base.add(item); })) ++count;
    }
    base.finish(); allItems(); statusBar()->showMessage("Основной файл создан.");
}

void StockWindow::addItem(bool editing) {
    if (!inventory.exists(FileKind::Main)) throw InputError("Сначала создайте базу.");
    optional<Component> previous;
    if (editing) {
        previous = inventory.find(selectedKey());
        if (!previous) throw InputError("Совпадений нет.");
    }
    bool saved = componentDialog(this, previous ? &*previous : nullptr, [&](const Component& item) {
        if (editing) inventory.edit(previous->inv_number, item);
        else inventory.add(item);
    });
    if (!saved) { statusBar()->showMessage("Операция отменена."); return; }
    allItems(); statusBar()->showMessage(editing ? "Запись изменена." : "Запись добавлена.");
}
void StockWindow::newItem() { addItem(false); }
void StockWindow::editItem() { addItem(true); }

void StockWindow::deleteItem() {
    string key = selectedKey();
    QMessageBox box(QMessageBox::Question, "Удаление позиции",
        "Удалить позицию " + QString::fromStdString(key) + "?", QMessageBox::NoButton, this);
    box.setTextFormat(Qt::PlainText);
    auto yes = box.addButton("Удалить", QMessageBox::DestructiveRole);
    box.setDefaultButton(box.addButton("Отмена", QMessageBox::RejectRole)); box.exec();
    if (box.clickedButton() != yes) { statusBar()->showMessage("Операция отменена."); return; }
    inventory.remove(key); refresh(); statusBar()->showMessage("Запись удалена.");
}

void StockWindow::receiveStock() { moveStock(true); }
void StockWindow::issueStock() { moveStock(false); }

void StockWindow::moveStock(bool incoming) {
    string key = selectedKey();
    auto item = inventory.find(key);
    if (!item) throw InputError("Совпадений нет.");
    int limit = incoming ? max_quantity - item->quantity : item->quantity;
    if (limit == 0) throw InputError(incoming ? "Достигнут максимальный остаток." : "На складе нет остатка.");
    QInputDialog dialog(this);
    dialog.setWindowTitle(incoming ? "Приход" : "Выдача");
    dialog.setInputMode(QInputDialog::IntInput);
    dialog.setIntRange(1, limit);
    dialog.setIntValue(1);
    dialog.setLabelText(QString("%1 · %2\nНа складе: %3 шт. Количество: от 1 до %4 шт.")
        .arg(QString::fromUtf8(item->inv_number), QString::fromUtf8(item->model))
        .arg(item->quantity).arg(limit));
    for (auto label : dialog.findChildren<QLabel*>()) label->setTextFormat(Qt::PlainText);
    dialog.setOkButtonText(incoming ? "Принять" : "Выдать");
    dialog.setCancelButtonText("Отмена");
    if (dialog.exec() != QDialog::Accepted) return;
    int change = incoming ? dialog.intValue() : -dialog.intValue();
    inventory.moveStock(key, change);
    displayPage();
    statusBar()->showMessage(QString("Операция выполнена. Новый остаток: %1 шт.").arg(item->quantity + change));
}
