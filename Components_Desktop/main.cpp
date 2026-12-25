#include "window.hpp"
#include "dialogs.hpp"
#include "errors.hpp"
#include <QApplication>
#include <QMessageBox>
#include <sys/stat.h>

using namespace std;

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Склад комплектующих");
    app.setStyle("Fusion");
    app.setStyleSheet(R"(
        QDialog { background: #FFFFFF; color: #172941; }
        QDialog QLabel, QDialog QRadioButton { color: #293951; }
        QDialog QLineEdit, QDialog QSpinBox, QDialog QComboBox {
            background: #F7F9FC; color: #192B44; selection-background-color: #235ABF;
            selection-color: white; border: 1px solid #CBD5E1; border-radius: 5px; padding: 6px; }
        QDialog QLineEdit:focus, QDialog QSpinBox:focus { border-color: #2861BE; }
        QDialog QPushButton { color: #233858; background: white; padding: 7px 14px;
            border: 1px solid #CBD5E1; border-radius: 5px; }
        QDialog QPushButton:hover { background: #EDF3FC; }
        QDialog QPushButton#submit { background: #2558AC; border-color: #2558AC; color: white; }
        QDialog QPushButton:disabled { background: #E5EAF0; color: #546882; }
        QDialog QLabel#error { color: #AA322C; font-weight: bold; }
    )");
    try {
        umask(0077);
        auto directory = filesystem::path(QCoreApplication::applicationDirPath().toStdString()) / "data";
        error_code error;
        filesystem::create_directories(directory, error);
        if (error) throw FileError("Рабочий каталог недоступен.");
        DirectoryLock lock(directory);
        auto profile = loginDialog(directory);
        if (!profile) return 0;
        StockWindow window(profile->directory, profile->key);
        window.setWindowTitle("Склад комплектующих: " + QString::fromStdString(profile->login));
        window.show();
        return app.exec();
    } catch (const exception& e) {
        QMessageBox::critical(nullptr, "Ошибка запуска", QString::fromUtf8(e.what()));
        return 1;
    }
}
