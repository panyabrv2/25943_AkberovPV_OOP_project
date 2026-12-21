#include "window.h"
#include <QComboBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QInputDialog>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

namespace tournament {
namespace {
QString number(qint64 n) { return QString::number(n); }
QString text(const std::wstring& s) { return QString::fromStdWString(s); }

QLabel* label(const QString& title = {}) {
    QLabel* item = new QLabel;
    item->setTextFormat(Qt::PlainText);
    item->setText(title);
    return item;
}

QHBoxLayout* line(QVBoxLayout* page) {
    QHBoxLayout* row = new QHBoxLayout;
    row->setSpacing(10);
    page->addLayout(row);
    return row;
}

QPushButton* button(QHBoxLayout* row, const QString& title, const QString& key) {
    QPushButton* b = new QPushButton(title);
    b->setObjectName(key);
    b->setMinimumSize(b->sizeHint().width() + 16, 32);
    row->addWidget(b);
    return b;
}

QLineEdit* field(QHBoxLayout* row, const QString& key, const QString& hint = {}) {
    QLineEdit* input = new QLineEdit;
    input->setObjectName(key);
    input->setPlaceholderText(hint);
    input->setMinimumHeight(31);
    row->addWidget(input);
    return input;
}

QTableWidget* table(QVBoxLayout* page, const QString& key, const QStringList& headings,
                    std::initializer_list<int> widths) {
    QTableWidget* grid = new QTableWidget(0, headings.size());
    grid->setObjectName(key);
    grid->setHorizontalHeaderLabels(headings);
    grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setSelectionMode(QAbstractItemView::SingleSelection);
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setAlternatingRowColors(true);
    grid->setShowGrid(false);
    grid->setWordWrap(false);
    grid->verticalHeader()->hide();
    grid->verticalHeader()->setDefaultSectionSize(32);
    QHeaderView* header = grid->horizontalHeader();
    header->setMinimumHeight(32);
    int column = 0;
    for (int w : widths) {
        if (w == 0) {
            header->setSectionResizeMode(column, QHeaderView::Stretch);
            grid->horizontalHeaderItem(column)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        }
        else header->resizeSection(column, w);
        ++column;
    }
    page->addWidget(grid, 1);
    return grid;
}

void append(QTableWidget* grid, Id id, const QStringList& fields, int boldColumn = -1) {
    const int row = grid->rowCount();
    grid->insertRow(row);
    for (int i = 0; i < fields.size(); ++i) {
        QTableWidgetItem* cell = new QTableWidgetItem(fields[i]);
        cell->setData(Qt::UserRole, id);
        cell->setToolTip(fields[i]);
        if (grid->horizontalHeader()->sectionResizeMode(i) != QHeaderView::Stretch)
            cell->setTextAlignment(Qt::AlignCenter);
        if (i == boldColumn) {
            QFont font = grid->font();
            font.setBold(true);
            cell->setFont(font);
        }
        grid->setItem(row, i, cell);
    }
}

Id selected(QTableWidget* grid) {
    const QModelIndexList rows = grid->selectionModel()->selectedRows();
    return rows.empty() ? 0 : rows.first().data(Qt::UserRole).toInt();
}

bool confirm(QWidget* owner, const QString& prompt, const QString& title) {
    QMessageBox box(QMessageBox::Question, title, prompt, QMessageBox::NoButton, owner);
    box.setTextFormat(Qt::PlainText);
    QPushButton* ok = box.addButton(title, QMessageBox::AcceptRole);
    box.setDefaultButton(box.addButton("Отмена", QMessageBox::RejectRole));
    box.exec();
    return box.clickedButton() == ok;
}
} // namespace

Window::Window(std::filesystem::path folder)
    : folder_(std::move(folder)), cup_(load(database(false))) {
    setWindowTitle("Турнирный штаб");
    resize(1090, 700);
    setMinimumSize(880, 530);
    QWidget* root = new QWidget;
    setCentralWidget(root);
    QPalette colors = root->palette();
    if (colors.color(QPalette::Window).lightness() > 145) {
        colors.setColor(QPalette::Window, QColor(235, 239, 247));
        colors.setColor(QPalette::WindowText, QColor(25, 38, 63));
        colors.setColor(QPalette::Text, QColor(25, 38, 63));
        colors.setColor(QPalette::AlternateBase, QColor(245, 248, 252));
        colors.setColor(QPalette::Highlight, QColor(37, 87, 153));
        colors.setColor(QPalette::HighlightedText, Qt::white);
        root->setPalette(colors);
        root->setAutoFillBackground(true);
    }
    QVBoxLayout* layout = new QVBoxLayout(root);
    layout->setContentsMargins(22, 16, 22, 13);
    layout->setSpacing(13);
    QHBoxLayout* top = line(layout);
    QLabel* title = label("Турнирный штаб");
    QFont font = title->font();
    font.setPixelSize(27);
    font.setBold(true);
    title->setFont(font);
    top->addWidget(title, 1);
    report_ = button(top, "Протокол HTML", "export");
    demo_ = button(top, "Демо-турнир", "demo");
    reset_ = button(top, "Новый турнир", "reset");
    connect(report_, &QPushButton::clicked, this, &Window::exportReport);
    connect(demo_, &QPushButton::clicked, this, &Window::switchMode);
    connect(reset_, &QPushButton::clicked, this, &Window::reset);
    layout->addWidget(summary_ = label());
    tabs_ = new QTabWidget;
    layout->addWidget(tabs_, 1);
    setupRoster();
    setupSchedule();
    setupRating();
    QHBoxLayout* bottom = line(layout);
    status_ = label("Изменения сохраняются автоматически");
    bottom->addWidget(status_, 1);
    bottom->addWidget(mode_ = label());
    refresh();
    tabs_->setCurrentIndex(cup_.matches().empty() ? 0 : 1);
    if (cup_.matches().empty()) name_->setFocus();
}

QVBoxLayout* Window::page(const QString& title) {
    QWidget* widget = new QWidget;
    tabs_->addTab(widget, "   " + title + "   ");
    QVBoxLayout* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(16, 16, 16, 15);
    layout->setSpacing(12);
    return layout;
}

void Window::setupRoster() {
    QVBoxLayout* layout = page("Участники");
    QHBoxLayout* row = line(layout);
    name_ = field(row, "name", "Имя участника или название команды");
    add_ = button(row, "Добавить", "add");
    rename_ = button(row, "Переименовать", "rename");
    remove_ = button(row, "Удалить", "remove");
    players_ = table(layout, "players", {"№", "Имя или команда"}, {70, 0});
    layout->addWidget(hint_ = label());
    QHBoxLayout* options = line(layout);
    options->addWidget(label("Очки за победу / ничью / поражение"));
    rules_ = new QComboBox;
    rules_->setObjectName("rules");
    rules_->addItems({"3 / 1 / 0", "2 / 1 / 0"});
    rules_->setMinimumSize(116, 31);
    options->addWidget(rules_);
    options->addStretch();
    generate_ = button(options, "Составить расписание", "generate");

    connect(players_, &QTableWidget::itemSelectionChanged, this, &Window::selectParticipant);
    connect(name_, &QLineEdit::returnPressed, add_, &QPushButton::click);
    connect(add_, &QPushButton::clicked, this, [this] {
        if (change("Участник добавлен", [this](Tournament& next) {
            next.addParticipant(name_->text().toStdWString());
        })) {
            name_->clear();
            name_->setFocus();
            players_->scrollToBottom();
        }
    });
    connect(rename_, &QPushButton::clicked, this, &Window::renameParticipant);
    connect(players_, &QTableWidget::cellDoubleClicked, this, &Window::renameParticipant);
    connect(remove_, &QPushButton::clicked, this, [this] {
        const Id id = selected(players_);
        if (id && confirm(this, "Удалить участника «" + text(cup_.participant(id).name) + "»?", "Удалить"))
            change("Участник удалён", [id](Tournament& next) { next.removeParticipant(id); });
    });
    connect(generate_, &QPushButton::clicked, this, [this] {
        if (change("Расписание составлено", [](Tournament& next) { next.generateSchedule(); }))
            tabs_->setCurrentIndex(1);
    });
    connect(rules_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        const RuleKind kind = index == 0 ? RuleKind::ThreePoints : RuleKind::TwoPoints;
        if (!change("Система очков обновлена", [kind](Tournament& next) { next.setRules(kind); },
                    selected(players_), selected(matches_))) {
            const QSignalBlocker guard(rules_);
            rules_->setCurrentIndex(cup_.kind() == RuleKind::ThreePoints ? 0 : 1);
        }
    });
}

void Window::renameParticipant() {
    const Id id = selected(players_);
    if (!id) return;
    QInputDialog dialog(this);
    dialog.setWindowTitle("Переименовать участника");
    dialog.setLabelText("Имя участника или название команды");
    dialog.setTextValue(text(cup_.participant(id).name));
    dialog.setOkButtonText("Сохранить");
    dialog.setCancelButtonText("Отмена");
    dialog.resize(420, 120);
    if (dialog.exec() == QDialog::Accepted)
        change("Имя обновлено", [&](Tournament& next) {
            next.renameParticipant(id, dialog.textValue().toStdWString());
        }, id, selected(matches_));
}

void Window::selectParticipant() {
    const bool found = selected(players_) != 0;
    rename_->setEnabled(found);
    remove_->setEnabled(found && cup_.matches().empty());
}

void Window::setupSchedule() {
    QVBoxLayout* layout = page("Расписание");
    QHBoxLayout* filters = line(layout);
    filters->addWidget(label("Показать"));
    round_ = new QComboBox;
    round_->setObjectName("round");
    round_->setMinimumSize(142, 31);
    filters->addWidget(round_);
    filters->addStretch();
    filters->addWidget(label("Чтобы назначить только дату, оставьте счёт пустым."));
    matches_ = table(layout, "matches", {"Тур", "Хозяева", "Гости", "Дата и время", "Счёт", "Статус"},
                     {60, 0, 0, 190, 90, 114});
    pair_ = label();
    pair_->setWordWrap(true);
    layout->addWidget(pair_);
    QHBoxLayout* edit = line(layout);
    edit->addWidget(label("Счёт"));
    home_ = field(edit, "home");
    edit->addWidget(label(":"));
    away_ = field(edit, "away");
    for (QLineEdit* input : {home_, away_}) {
        input->setFixedWidth(48);
        input->setAlignment(Qt::AlignCenter);
        input->setValidator(new QIntValidator(0, Score::maxGoals, input));
        input->setMaxLength(2);
    }
    edit->addWidget(label("Дата и время"));
    when_ = field(edit, "time", "ДД.ММ.ГГГГ ЧЧ:ММ");
    when_->setMinimumWidth(186);
    when_->setClearButtonEnabled(true);
    edit->addStretch();
    save_ = button(edit, "Сохранить матч", "save");
    clear_ = button(edit, "Сбросить счёт", "clear");
    connect(round_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this] { showMatches(selected(matches_)); });
    connect(matches_, &QTableWidget::itemSelectionChanged, this, &Window::selectMatch);
    connect(matches_, &QTableWidget::cellDoubleClicked, this, [this] {
        home_->setFocus();
        home_->selectAll();
    });
    connect(home_, &QLineEdit::returnPressed, this, [this] {
        away_->setFocus();
        away_->selectAll();
    });
    connect(away_, &QLineEdit::returnPressed, save_, &QPushButton::click);
    connect(when_, &QLineEdit::returnPressed, save_, &QPushButton::click);
    connect(save_, &QPushButton::clicked, this, &Window::saveMatch);
    connect(clear_, &QPushButton::clicked, this, [this] {
        const Id id = selected(matches_);
        change("Счёт сброшен, дата сохранена", [id](Tournament& next) {
            next.clearResult(id);
        }, 0, id);
    });
}

void Window::setupRating() {
    QVBoxLayout* layout = page("Таблица");
    layout->addWidget(leader_ = label());
    leader_->setWordWrap(true);
    rating_ = table(layout, "rating",
        {"Место", "Участник", "И", "В", "Н", "П", "Заб.", "Проп.", "Разн.", "Очки"},
        {76, 0, 54, 54, 54, 54, 70, 76, 78, 78});
    const QStringList explanations = {"Место", "Имя или команда", "Игры", "Победы", "Ничьи", "Поражения",
                                      "Забитые мячи", "Пропущенные мячи", "Разница мячей", "Очки"};
    for (int i = 0; i < explanations.size(); ++i)
        rating_->horizontalHeaderItem(i)->setToolTip(explanations[i]);
    QLabel* note = label("При равенстве очков учитываются разница мячей, забитые мячи и порядок регистрации.");
    note->setWordWrap(true);
    layout->addWidget(note);
}

void Window::showMatches(Id match) {
    const QSignalBlocker guard(matches_);
    matches_->setRowCount(0);
    int current = 0;
    for (const Match& m : cup_.matches()) {
        if (round_->currentIndex() > 0 && round_->currentIndex() != m.round) continue;
        if (m.id == match) current = matches_->rowCount();
        const QString score = m.score ? number(m.score->home()) + " : " + number(m.score->away()) : "—";
        append(matches_, m.id, {number(m.round), text(cup_.participant(m.home).name),
               text(cup_.participant(m.away).name), m.time.empty() ? "—" : text(displayMatchTime(m.time)),
               score, m.score ? "Сыгран" : "Ожидает"}, m.score ? 4 : -1);
    }
    if (matches_->rowCount()) matches_->selectRow(current);
    selectMatch();
}

void Window::selectMatch() {
    const Id id = selected(matches_);
    const Match* match = id ? &cup_.match(id) : nullptr;
    const bool played = match && match->score.has_value();
    for (QLineEdit* editor : {home_, away_, when_}) editor->setEnabled(match != nullptr);
    save_->setEnabled(match != nullptr);
    clear_->setEnabled(played);
    home_->setText(played ? number(match->score->home()) : QString());
    away_->setText(played ? number(match->score->away()) : QString());
    when_->setText(match ? text(displayMatchTime(match->time)) : QString());
    if (match)
        pair_->setText(text(cup_.participant(match->home).name) + "  —  " +
                       text(cup_.participant(match->away).name));
    else
        pair_->setText(cup_.matches().empty() ? "Составьте расписание на вкладке «Участники»."
                                               : "Выберите матч.");
}

void Window::saveMatch() {
    const Id id = selected(matches_);
    change("Матч сохранён, таблица обновлена", [this, id](Tournament& next) {
        next.setTime(id, parseMatchTime(when_->text().trimmed().toStdWString()));
        const std::optional<Score> score = parseScore(home_->text().toStdWString(), away_->text().toStdWString());
        if (score) next.setResult(id, *score);
    }, 0, id);
}

void Window::refresh(Id participant, Id match) {
    const bool open = cup_.matches().empty();
    const int count = static_cast<int>(cup_.participants().size());
    summary_->setText(QString("Участники  %1      •      Туры  %2      •      Сыграно  %3 из %4      •      %5")
        .arg(count).arg(cup_.rounds()).arg(cup_.completed()).arg(cup_.matches().size())
        .arg(text(stageName(cup_.stage()))));
    mode_->setText(demoMode_ ? "Демо-турнир" : "Рабочий турнир");
    demo_->setText(demoMode_ ? "К рабочему турниру" : "Демо-турнир");
    reset_->setText(demoMode_ ? "Восстановить демо" : "Новый турнир");
    report_->setEnabled(!open);
    const QSignalBlocker rosterGuard(players_), rulesGuard(rules_), roundGuard(round_);
    players_->setRowCount(0);
    for (const Participant& p : cup_.participants()) {
        append(players_, p.id, {number(players_->rowCount() + 1), text(p.name)});
        if (p.id == participant) players_->selectRow(players_->rowCount() - 1);
    }
    selectParticipant();
    generate_->setEnabled(open && count >= 2);
    add_->setEnabled(open && count < Tournament::maxParticipants);
    name_->setEnabled(add_->isEnabled());
    if (!name_->isEnabled()) name_->clear();
    hint_->setText(open ? "Добавьте от 2 до 32 участников. После составления расписания состав фиксируется."
                        : "Расписание готово. Можно изменить имена и систему очков.");
    hint_->setWordWrap(true);
    rules_->setCurrentIndex(cup_.kind() == RuleKind::ThreePoints ? 0 : 1);
    const int filter = round_->currentIndex();
    round_->clear();
    round_->addItem("Все туры");
    for (int r = 1; r <= cup_.rounds(); ++r) round_->addItem("Тур " + number(r));
    if (filter > 0 && filter <= cup_.rounds()) round_->setCurrentIndex(filter);
    round_->setEnabled(!open);
    showMatches(match);

    rating_->setRowCount(0);
    const std::vector<Standing> rows = cup_.standings();
    for (const Standing& s : rows) {
        append(rating_, s.participant.id, {number(rating_->rowCount() + 1), text(s.participant.name),
               number(s.played()), number(s.wins), number(s.draws), number(s.losses), number(s.goalsFor),
               number(s.goalsAgainst), number(s.difference()), number(s.points)}, 9);
    }
    if (cup_.completed() == 0) leader_->setText("Места определятся после первого результата.");
    else {
        const QString caption = cup_.stage() == Stage::Finished ? "Победитель" : "Лидер";
        leader_->setText(caption + " — " + text(rows.front().participant.name) +
                         "       •       Всего забито мячей  " + number(cup_.totalGoals()));
    }
}

std::filesystem::path Window::database(bool demoMode) const {
    return folder_ / (demoMode ? "demo.sqlite3" : "tournament.sqlite3");
}

// update the window after commit
bool Window::change(const QString& message, const std::function<void(Tournament&)>& edit,
                    Id participant, Id match) {
    try {
        Tournament next = cup_;
        edit(next);
        std::filesystem::create_directories(folder_);
        save(database(demoMode_), next);
        cup_ = std::move(next);
        refresh(participant, match);
        status_->setText(message);
        return true;
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Не удалось сохранить", QString::fromUtf8(e.what()));
        return false;
    }
}

void Window::switchMode() {
    try {
        const std::filesystem::path path = database(!demoMode_);
        Tournament next = load(path);
        if (!demoMode_ && next.participants().empty()) {
            next = demo();
            std::filesystem::create_directories(folder_);
            save(path, next);
        }
        cup_ = std::move(next);
        demoMode_ = !demoMode_;
        name_->clear();
        const QSignalBlocker guard(round_);
        round_->setCurrentIndex(0);
        refresh();
        tabs_->setCurrentIndex(cup_.matches().empty() ? 0 : 1);
        status_->setText(demoMode_ ? "Учебные результаты хранятся отдельно" : "Открыт рабочий турнир");
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Не удалось открыть турнир", QString::fromUtf8(e.what()));
    }
}

void Window::reset() {
    const char* message = demoMode_ ? "Вернуть исходные результаты демо-турнира?"
                                   : "Удалить состав, расписание и результаты рабочего турнира?";
    if (!cup_.participants().empty() && !confirm(this, message, reset_->text())) return;
    if (change(demoMode_ ? "Демо-турнир восстановлен" : "Создан новый турнир",
               [this](Tournament& next) { next = demoMode_ ? demo() : Tournament{}; })) {
        name_->clear();
        round_->setCurrentIndex(0);
        tabs_->setCurrentIndex(demoMode_ ? 1 : 0);
    }
}

void Window::exportReport() {
    QFileDialog dialog(this, "Сохранить протокол", "tournament.html", "Протокол HTML (*.html)");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix("html");
    if (dialog.exec() != QDialog::Accepted) return;
    const QString path = dialog.selectedFiles().first();
    if (!path.endsWith(".html", Qt::CaseInsensitive)) {
        QMessageBox::warning(this, "Протокол", "Выберите имя файла с расширением .html.");
        return;
    }
    try {
        HtmlReportBuilder builder;
        const std::string html = buildReport(cup_, builder);
        QSaveFile file(path);
        const qint64 size = static_cast<qint64>(html.size());
        if (!file.open(QIODevice::WriteOnly) || file.write(html.data(), size) != size || !file.commit())
            throw StorageError(L"Не удалось сохранить протокол. Проверьте путь и права записи.");
        status_->setText("Протокол сохранён. Откройте его в браузере для печати.");
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Протокол", QString::fromUtf8(e.what()));
    }
}
} // namespace tournament
