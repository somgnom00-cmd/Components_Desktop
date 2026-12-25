#include "dialogs.hpp"
#include <QLabel>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QDialog>
#include <QPushButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <limits>
#include <QTimer>
#include <QHBoxLayout>
#include "errors.hpp"
#include "files.hpp"

using namespace std;

static QLabel* errorLabel(QFormLayout& form) {
    auto label = new QLabel;
    label->setObjectName("error");
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    form.addRow(label);
    return label;
}

optional<Profile> loginDialog(const filesystem::path& directory) {
    const bool first = !accountExists(directory);
    bool creating = first;
    if (creating && (dataFileExists(directory / "components.bin") ||
                     dataFileExists(directory / "low_stock.bin")))
        throw FileError("Учётная запись не найдена. Восстановите папку data из резервной копии.");
    QDialog dialog;
    dialog.setWindowTitle("Склад комплектующих — вход");
    dialog.setMinimumWidth(410);
    QFormLayout form(&dialog);
    form.setContentsMargins(22, 18, 22, 20);
    form.setVerticalSpacing(11);
    QLabel heading;
    form.addRow(&heading);
    QLineEdit name, password, repeat;
    name.setObjectName("login"); password.setObjectName("password"); repeat.setObjectName("repeat");
    name.setPlaceholderText("От 1 до 128 байт");
    password.setEchoMode(QLineEdit::Password);
    repeat.setEchoMode(QLineEdit::Password);
    if (creating) password.setPlaceholderText("Не менее 8 символов");
    form.addRow("Логин", &name);
    form.addRow("Пароль", &password);
    QLabel repeatLabel("Повторите пароль");
    form.addRow(&repeatLabel, &repeat);
    QLabel hint("У нового пользователя будет отдельный пустой склад.");
    form.addRow(&hint);
    auto error = errorLabel(form);
    QDialogButtonBox buttons;
    auto ok = buttons.addButton(creating ? "Создать учётную запись" : "Войти", QDialogButtonBox::AcceptRole);
    ok->setObjectName("submit"); ok->setDefault(true);
    buttons.addButton("Выход", QDialogButtonBox::RejectRole);
    form.addRow(&buttons);
    QPushButton toggle;
    toggle.setObjectName("switchMode");
    toggle.setAutoDefault(false);
    if (!first) form.addRow(&toggle);
    optional<Profile> result;
    QTimer clock;
    int seconds = 0;
    auto showWait = [&] {
        ok->setEnabled(seconds == 0);
        if (seconds > 0) {
            error->setText(QString("Слишком много попыток. Повторите через %1 с.").arg(seconds));
            clock.start(1000);
        } else {
            clock.stop();
            error->clear();
        }
    };
    QObject::connect(&clock, &QTimer::timeout, &dialog, [&] { --seconds; showWait(); });
    auto updateWait = [&] {
        try {
            seconds = creating ? 0 : profileWait(directory, name.text().toStdString());
            showWait();
        } catch (const exception& e) {
            clock.stop();
            ok->setEnabled(false);
            error->setText(QString::fromUtf8(e.what()));
        }
    };
    auto updateMode = [&] {
        heading.setText(creating ? "<h2>Создание учётной записи</h2>" : "<h2>Вход на склад</h2>");
        repeatLabel.setVisible(creating);
        repeat.setVisible(creating);
        hint.setVisible(creating);
        password.setPlaceholderText(creating ? "Не менее 8 символов" : "");
        ok->setText(creating ? "Создать учётную запись" : "Войти");
        toggle.setText(creating ? "Вернуться ко входу" : "Создать учётную запись");
        password.clear();
        repeat.clear();
        name.clear();
        name.setFocus();
        updateWait();
        dialog.adjustSize();
    };
    QObject::connect(&toggle, &QPushButton::clicked, &dialog, [&] {
        creating = !creating;
        updateMode();
    });
    QObject::connect(&name, &QLineEdit::textChanged, &dialog, updateWait);
    updateMode();
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, [&] {
        try {
            auto login = name.text().toStdString();
            auto secret = password.text().toStdString();
            if (creating) result = createProfile(directory, login, secret, repeat.text().toStdString());
            else result = openProfile(directory, login, secret);
            dialog.accept();
        } catch (const exception& e) {
            error->setText(QString::fromUtf8(e.what()));
            if (!creating) {
                password.clear();
                password.setFocus();
                try {
                    seconds = profileWait(directory, name.text().toStdString());
                    if (seconds > 0) showWait();
                } catch (const exception& problem) {
                    error->setText(QString::fromUtf8(problem.what()));
                }
            }
        }
    });
    dialog.exec();
    return result;
}

static void numberBox(QSpinBox& box, int max, int initial) {
    box.setRange(0, max);
    box.setValue(initial);
    box.setGroupSeparatorShown(false);
}

bool componentDialog(QWidget* parent, const Component* old,
                     const function<void(const Component&)>& save) {
    QDialog dialog(parent);
    dialog.setWindowTitle(old ? "Изменение позиции" : "Новая позиция");
    dialog.setMinimumWidth(490);
    QFormLayout form(&dialog);
    form.setContentsMargins(22, 18, 22, 20);
    form.setVerticalSpacing(11);
    Component initial{};
    if (old) initial = *old;
    QLineEdit number(QString::fromUtf8(initial.inv_number)), category(QString::fromUtf8(initial.category)),
              model(QString::fromUtf8(initial.model)), maker(QString::fromUtf8(initial.manufacturer));
    number.setObjectName("number"); category.setObjectName("category");
    model.setObjectName("model"); maker.setObjectName("maker");
    number.setReadOnly(old != nullptr);
    number.setPlaceholderText("SSD-01");
    category.setPlaceholderText("Например, SSD или ОЗУ");
    model.setPlaceholderText("Например, 870 EVO");
    maker.setPlaceholderText("Например, Samsung");
    auto hint = new QLabel("Все поля обязательны. Количество и минимум: от 0 до 100 000 шт. Цена: от 0 до 2 147 483 647 коп.");
    hint->setWordWrap(true);
    form.addRow(hint);
    QSpinBox quantity, minimum, price;
    quantity.setObjectName("quantity"); minimum.setObjectName("minimum"); price.setObjectName("price");
    numberBox(quantity, max_quantity, initial.quantity);
    numberBox(minimum, max_quantity, initial.min_stock);
    numberBox(price, numeric_limits<int32_t>::max(), initial.price);
    QComboBox status; status.setObjectName("status");
    status.addItems({"На складе", "Списано"}); status.setCurrentIndex(initial.status);
    form.addRow("Инвентарный номер", &number); form.addRow("Категория", &category);
    form.addRow("Модель", &model); form.addRow("Производитель", &maker);
    form.addRow("Количество, шт.", &quantity); form.addRow("Минимальный остаток, шт.", &minimum);
    auto money = new QHBoxLayout;
    money->setSpacing(10);
    auto equivalent = new QLabel;
    auto updatePrice = [equivalent](int cents) {
        equivalent->setText(QString("= %1,%2 ₽").arg(cents / 100).arg(cents % 100, 2, 10, QChar('0')));
    };
    QObject::connect(&price, &QSpinBox::valueChanged, equivalent, updatePrice);
    updatePrice(price.value());
    money->addWidget(&price, 1);
    money->addWidget(equivalent);
    form.addRow("Цена за единицу, коп.", money);
    form.addRow("Статус", &status);
    auto error = errorLabel(form);
    QDialogButtonBox buttons;
    auto ok = buttons.addButton("Сохранить", QDialogButtonBox::AcceptRole);
    ok->setDefault(true); ok->setObjectName("submit");
    buttons.addButton("Отмена", QDialogButtonBox::RejectRole); form.addRow(&buttons);

    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, [&] {
        try {
            Component item{};
            setText(item.inv_number, sizeof(item.inv_number), number.text().toStdString(), "Инвентарный номер");
            setText(item.category, sizeof(item.category), category.text().toStdString(), "Категория");
            setText(item.model, sizeof(item.model), model.text().toStdString(), "Модель");
            setText(item.manufacturer, sizeof(item.manufacturer), maker.text().toStdString(), "Производитель");
            item.quantity = quantity.value(); item.min_stock = minimum.value();
            item.price = price.value(); item.status = status.currentIndex();
            validate(item);
            save(item);
            dialog.accept();
        } catch (const InputError& e) {
            error->setText(QString::fromUtf8(e.what()));
        } catch (const exception& e) {
            error->setText(QString::fromUtf8(e.what()));
            ok->setEnabled(false);
        }
    });
    if (old) category.setFocus();
    return dialog.exec() == QDialog::Accepted;
}
