#include "window.h"
#include <QApplication>
#include <QComboBox>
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
    auto item = window.findChild<T*>(name);
    check(item != nullptr, "widget missing");
    return item;
}
void capture(Window& window, const QString& name) {
    QApplication::processEvents();
    const auto folder = qEnvironmentVariable("TOURNAMENT_CAPTURE");
    if (!folder.isEmpty())
        check(window.grab().save(folder + "/" + name + ".png"), "capture failed");
}
}

int main(int argc, char** argv) try {
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    check(tmp.isValid(), "temporary directory");
    const auto dir = std::filesystem::u8path(tmp.path().toUtf8().toStdString());
    const auto db = dir / "tournament.sqlite3";
    {
        Window window(dir);
        window.show();
        auto tabs = find<QTabWidget>(window);
        auto click = [&](const char* name) {
            auto button = find<QPushButton>(window, name);
            check(button->isEnabled(), name);
            button->click();
        };
        auto type = [&](const char* key, const QString& value) {
            find<QLineEdit>(window, key)->setText(value);
        };
        for (auto team : {"Сокол", "Искра", "Луч", "Байкал"}) {
            type("name", team);
            click("add");
        }
        capture(window, "roster");
        click("generate");
        auto matches = find<QTableWidget>(window, "matches");
        check(tabs->currentIndex() == 1 && matches->rowCount() == 6, "schedule");
        check(!find<QPushButton>(window, "add")->isEnabled(), "roster must lock");
        find<QComboBox>(window, "round")->setCurrentIndex(3);
        check(matches->rowCount() == 2, "round filter");
        matches->selectRow(1);
        type("time", "21.12.2026 18:30");
        type("home", "0");
        type("away", "0");
        click("save");
        auto saved = load(db);
        check(saved.completed() == 1 && saved.match(6).score && !saved.match(2).score, "filtered id");
        click("clear");
        saved = load(db);
        check(saved.completed() == 0 && saved.match(6).time == L"2026-12-21 18:30", "reset");
        type("home", "3");
        type("away", "2");
        click("save");
        type("home", "1");
        click("save");
        tabs->setCurrentIndex(0);
        find<QComboBox>(window, "rules")->setCurrentIndex(1);
        auto grid = find<QTableWidget>(window, "rating");
        check(grid->item(0, 9)->text() == "2" &&
              grid->item(0, 1)->text() == matches->item(1, 2)->text(), "ranking after correction");
        click("demo");
        check(matches->rowCount() == 10 && load(db).completed() == 1, "demo isolation");
        matches->selectRow(2);
        capture(window, "schedule");
        tabs->setCurrentIndex(2);
        capture(window, "rating");
        window.resize(880, 530);
        tabs->setCurrentIndex(1);
        capture(window, "compact");
        type("home", "2");
        type("away", "0");
        click("save");
        check(grid->item(0, 1)->text() == "Волна" && grid->item(0, 9)->text() == "6", "demo score");
        check(load(db).completed() == 1, "working data after demo edit");
        const auto report = tmp.path() + "/test.html";
        QTimer::singleShot(0, [&] {
            auto file = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (file) {
                file->selectFile(report);
                static_cast<QDialog*>(file)->accept();
            }
        });
        click("export");
        QFile html(report);
        check(html.open(QIODevice::ReadOnly) && html.readAll().contains("Волна"), "export");
        click("demo");
        check(matches->rowCount() == 6, "return to work");
        QTimer::singleShot(0, [] {
            if (auto dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) dialog->reject();
        });
        click("reset");
        check(load(db).completed() == 1, "cancel reset");
    }
    Window reopened(dir);
    auto grid = find<QTableWidget>(reopened, "matches");
    check(grid->rowCount() == 6 && grid->item(5, 4)->text() == "1 : 2", "reload");
    check(find<QComboBox>(reopened, "rules")->currentIndex() == 1, "reload scoring rules");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
