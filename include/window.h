#pragma once

#include "storage.h"
#include <QMainWindow>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QTabWidget;
class QVBoxLayout;

namespace tournament {

class Window final : public QMainWindow {
public:
    explicit Window(std::filesystem::path folder);

private:
    QVBoxLayout* page(const QString& title);
    void setupRoster();
    void setupSchedule();
    void setupRating();
    void refresh(Id participant = 0, Id match = 0);
    void showMatches(Id match = 0);
    void selectMatch();
    void selectParticipant();
    void renameParticipant();
    void saveMatch();
    void exportReport();
    void switchMode();
    void reset();
    std::filesystem::path database(bool demoMode) const;
    bool change(const QString& message, const std::function<void(Tournament&)>& edit,
                Id participant = 0, Id match = 0);

    std::filesystem::path folder_;
    Tournament cup_;
    bool demoMode_ = false;
    QTabWidget* tabs_;
    QLabel *summary_, *status_, *hint_, *pair_, *leader_, *mode_;
    QTableWidget *players_, *matches_, *rating_;
    QComboBox *rules_, *round_;
    QLineEdit *name_, *when_, *home_, *away_;
    QPushButton *generate_, *rename_, *remove_, *add_, *save_, *clear_, *report_, *demo_, *reset_;
};
} // namespace tournament
