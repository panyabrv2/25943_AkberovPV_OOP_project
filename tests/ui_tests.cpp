#include "window.h"
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

using namespace tournament;
namespace {
void check(bool success, const char* message) {
    if (!success) throw std::runtime_error(message);
}
template<class T>
T* find(Window& window, const QString& name = {}) {
    T* item = window.findChild<T*>(name);
    check(item != nullptr, "widget missing");
    return item;
}
void click(Window& window, const char* name) {
    QPushButton* button = find<QPushButton>(window, name);
    check(button->isEnabled(), name);
    button->click();
}
void type(Window& window, const char* key, const QString& value) {
    find<QLineEdit>(window, key)->setText(value);
}
void capture(Window& window, const QString& name) {
    QApplication::processEvents();
    const QString folder = qEnvironmentVariable("TOURNAMENT_CAPTURE");
    if (!folder.isEmpty())
        check(window.grab().save(folder + "/" + name + ".png"), "capture failed");
}
}

int main(int argc, char** argv) try {
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    check(tmp.isValid(), "temporary directory");
    const std::filesystem::path dir = std::filesystem::u8path(tmp.path().toUtf8().toStdString());
    const std::filesystem::path db = dir / "tournament.sqlite3";
    {
        Window window(dir);
        window.show();
        QTabWidget* tabs = find<QTabWidget>(window);
        for (const char* team : {"Сокол", "Искра", "Луч", "Байкал"}) {
            type(window, "name", team);
            click(window, "add");
        }
        capture(window, "roster");
        click(window, "generate");
        QTableWidget* matches = find<QTableWidget>(window, "matches");
        check(tabs->currentIndex() == 1 && matches->rowCount() == 6, "schedule");
        check(!find<QPushButton>(window, "add")->isEnabled(), "roster must lock");
        find<QComboBox>(window, "round")->setCurrentIndex(3);
        check(matches->rowCount() == 2, "round filter");
        matches->selectRow(1);
        type(window, "time", "21.12.2026 18:30");
        type(window, "home", "0");
        type(window, "away", "0");
        click(window, "save");
        Tournament saved = load(db);
        check(saved.completed() == 1 && saved.match(6).score && !saved.match(2).score, "filtered id");
        click(window, "clear");
        saved = load(db);
        check(saved.completed() == 0 && saved.match(6).time == L"2026-12-21 18:30", "reset");
        type(window, "home", "3");
        type(window, "away", "2");
        click(window, "save");
        type(window, "home", "1");
        click(window, "save");
        tabs->setCurrentIndex(0);
        find<QComboBox>(window, "rules")->setCurrentIndex(1);
        QTableWidget* grid = find<QTableWidget>(window, "rating");
        check(grid->item(0, 9)->text() == "2" &&
              grid->item(0, 1)->text() == matches->item(1, 2)->text(), "ranking after correction");
        click(window, "demo");
        check(matches->rowCount() == 10 && load(db).completed() == 1, "demo isolation");
        matches->selectRow(2);
        capture(window, "schedule");
        tabs->setCurrentIndex(2);
        capture(window, "rating");
        window.resize(880, 530);
        tabs->setCurrentIndex(1);
        capture(window, "compact");
        type(window, "home", "2");
        type(window, "away", "0");
        click(window, "save");
        check(grid->item(0, 1)->text() == "Волна" && grid->item(0, 9)->text() == "6", "demo score");
        check(load(db).completed() == 1, "working data after demo edit");
        const QString report = tmp.path() + "/test.html";
        QTimer::singleShot(0, [&] {
            QFileDialog* file = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (file) {
                file->selectFile(report);
                static_cast<QDialog*>(file)->accept();
            }
        });
        click(window, "export");
        QFile html(report);
        check(html.open(QIODevice::ReadOnly) && html.readAll().contains("Волна"), "export");
        click(window, "demo");
        check(matches->rowCount() == 6, "return to work");
        QTimer::singleShot(0, [] {
            if (QMessageBox* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) dialog->reject();
        });
        click(window, "reset");
        check(load(db).completed() == 1, "cancel reset");
    }
    Window reopened(dir);
    QTableWidget* grid = find<QTableWidget>(reopened, "matches");
    check(grid->rowCount() == 6 && grid->item(5, 4)->text() == "1 : 2", "reload");
    check(find<QComboBox>(reopened, "rules")->currentIndex() == 1, "reload scoring rules");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
