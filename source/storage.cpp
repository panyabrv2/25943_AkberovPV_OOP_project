#include "storage.h"

#include <sqlite3.h>

#include <limits>
#include <system_error>

namespace tournament {
namespace {

constexpr int applicationId = 1413761874;
constexpr int schemaVersion = 1;

constexpr char schema[] = R"sql(
    CREATE TABLE tournament_settings (
        id INTEGER PRIMARY KEY CHECK (id = 1),
        win_points INTEGER NOT NULL CHECK (win_points IN (2, 3))
    ) STRICT;

    CREATE TABLE participants (
        id INTEGER PRIMARY KEY CHECK (id BETWEEN 1 AND 2147483646),
        name TEXT NOT NULL COLLATE NOCASE UNIQUE CHECK (length(trim(name)) BETWEEN 1 AND 40)
    ) STRICT;

    CREATE TABLE matches (
        id INTEGER PRIMARY KEY CHECK (id > 0),
        round INTEGER NOT NULL CHECK (round BETWEEN 1 AND 31),
        home_id INTEGER NOT NULL REFERENCES participants(id),
        away_id INTEGER NOT NULL REFERENCES participants(id),
        starts_at TEXT CHECK (starts_at IS NULL OR length(starts_at) = 16),
        home_score INTEGER,
        away_score INTEGER,
        CHECK (home_id <> away_id),
        CHECK ((home_score IS NULL AND away_score IS NULL) OR
               (home_score IS NOT NULL AND away_score IS NOT NULL AND
                home_score BETWEEN 0 AND 99 AND away_score BETWEEN 0 AND 99))
    ) STRICT;

    CREATE UNIQUE INDEX match_pair ON matches (min(home_id, away_id), max(home_id, away_id));
    PRAGMA application_id = 1413761874;
    PRAGMA user_version = 1;
)sql";

void check(int code, sqlite3* db, const wchar_t* action) {
    if (code == SQLITE_OK) {
        return;
    }
    const std::wstring detail = fromUtf8(db ? sqlite3_errmsg(db) : sqlite3_errstr(code));
    throw StorageError(std::wstring(action) + L"\n" + detail);
}

class Database {
public:
    Database(const std::filesystem::path& path, int mode) {
        sqlite3* raw = nullptr;
        const int result = sqlite3_open_v2(path.u8string().c_str(), &raw, mode, nullptr);
        db_.reset(raw);
        check(result, db_.get(), L"не удалось открыть базу турнира.");
        check(sqlite3_busy_timeout(get(), 2000), get(), L"не удалось настроить базу.");
        exec("PRAGMA foreign_keys = ON");
    }

    sqlite3* get() const { return db_.get(); }

    void exec(const char* sql) const {
        check(sqlite3_exec(get(), sql, nullptr, nullptr, nullptr), get(), L"ошибка операции с базой.");
    }
private:
    std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db_{nullptr, sqlite3_close};
};

class Statement {
public:
    Statement(const Database& db, const char* sql) : db_(db.get()) {
        sqlite3_stmt* raw = nullptr;
        const int result = sqlite3_prepare_v2(db_, sql, -1, &raw, nullptr);
        stmt_.reset(raw);
        check(result, db_, L"не удалось подготовить запрос.");
    }

    void bind(int index, int value) {
        check(sqlite3_bind_int(stmt_.get(), index, value), db_, L"не удалось привязать число.");
    }

    void bind(int index, const std::wstring& value) {
        const std::string text = toUtf8(value);
        check(sqlite3_bind_text(stmt_.get(), index, text.data(), static_cast<int>(text.size()),
                                SQLITE_TRANSIENT), db_, L"не удалось привязать текст.");
    }

    void bindNull(int index) {
        check(sqlite3_bind_null(stmt_.get(), index), db_, L"не удалось привязать NULL.");
    }

    bool step() const {
        const int result = sqlite3_step(stmt_.get());
        if (result == SQLITE_ROW) return true;
        if (result != SQLITE_DONE) check(result, db_, L"не удалось выполнить запрос.");
        return false;
    }

    void execute() {
        step();
        check(sqlite3_reset(stmt_.get()), db_, L"не удалось завершить запрос.");
        check(sqlite3_clear_bindings(stmt_.get()), db_, L"не удалось сбросить параметры.");
    }

    int number(int column) const { return sqlite3_column_int(stmt_.get(), column); }
    bool null(int column) const { return sqlite3_column_type(stmt_.get(), column) == SQLITE_NULL; }

    std::wstring text(int column) const {
        const char* raw = reinterpret_cast<const char*>(sqlite3_column_text(stmt_.get(), column));
        return raw ? fromUtf8(std::string(raw, sqlite3_column_bytes(stmt_.get(), column))) : L"";
    }
private:
    sqlite3* db_;
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> stmt_{nullptr, sqlite3_finalize};
};

class Transaction {
public:
    explicit Transaction(const Database& db) : db_(db) { db_.exec("BEGIN IMMEDIATE"); }

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    ~Transaction() {
        if (!committed_) sqlite3_exec(db_.get(), "ROLLBACK", nullptr, nullptr, nullptr);
    }

    void commit() {
        db_.exec("COMMIT");
        committed_ = true;
    }

private:
    const Database& db_;
    bool committed_ = false;
};

int scalar(const Database& db, const char* sql) {
    Statement query(db, sql);
    if (!query.step()) {
        throw StorageError(L"в базе отсутствуют обязательные данные.");
    }
    return query.number(0);
}

void checkSchema(const Database& db, bool canCreate) {
    const int id = scalar(db, "PRAGMA application_id");
    const int version = scalar(db, "PRAGMA user_version");
    if (id == applicationId && version == schemaVersion) return;
    if (canCreate && id == 0 && version == 0 &&
        scalar(db, "SELECT count(*) FROM sqlite_schema WHERE name NOT LIKE 'sqlite_%'") == 0) {
        db.exec(schema);
        return;
    }
    throw StorageError(L"файл базы имеет неизвестный формат или версию.");
}

} // namespace

Tournament TournamentStore::load() const try {
    std::error_code error;
    const bool exists = std::filesystem::exists(path_, error);
    if (error) {
        throw StorageError(L"не удалось проверить файл базы турнира.");
    }
    if (!exists) return Tournament{};

    const Database db(path_, SQLITE_OPEN_READONLY);
    db.exec("BEGIN");
    checkSchema(db, false);
    const int points = scalar(db, "SELECT win_points FROM tournament_settings WHERE id = 1");
    if (points != 2 && points != 3) {
        throw StorageError(L"база содержит неизвестную систему очков.");
    }
    Tournament cup(points == 3 ? RuleKind::ThreePoints : RuleKind::TwoPoints);
    Statement players(db, "SELECT id, name FROM participants ORDER BY id");
    while (players.step()) {
        const int id = players.number(0);
        if (id < cup.nextId_ || id == std::numeric_limits<Id>::max()) {
            throw StorageError(L"база содержит неверный идентификатор участника.");
        }
        cup.nextId_ = id;
        cup.addParticipant(players.text(1));
    }

    Statement matches(db, "SELECT id, round, home_id, away_id, starts_at, home_score, away_score "
                          "FROM matches ORDER BY id");
    if (!matches.step()) return cup;
    cup.generateSchedule();
    std::size_t index = 0;
    do {
        if (index >= cup.matches().size()) {
            throw StorageError(L"в базе лишние матчи.");
        }
        Match& expected = cup.matches_[index++];
        // keep the original home and away sides
        // so old scores stay with the right teams
        if (matches.number(2) == expected.away && matches.number(3) == expected.home) {
            std::swap(expected.home, expected.away);
        }
        const int id = matches.number(0);
        if (id != expected.id || matches.number(1) != expected.round ||
            matches.number(2) != expected.home || matches.number(3) != expected.away ||
            matches.null(5) != matches.null(6)) {
            throw StorageError(L"матч в базе не соответствует расписанию.");
        }
        cup.setTime(id, matches.text(4));
        if (!matches.null(5)) cup.setResult(id, matches.number(5), matches.number(6));
    } while (matches.step());
    if (index != cup.matches().size()) throw StorageError(L"в базе отсутствуют матчи расписания.");
    return cup;
} catch (const StorageError&) {
    throw;
} catch (const Error& error) {
    throw StorageError(std::wstring(L"Ошибка в данных турнира. ") + error.message());
}

void TournamentStore::save(const Tournament& cup) const {
    const Database db(path_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
    Transaction tx(db);
    checkSchema(db, true);
    db.exec("DELETE FROM matches; DELETE FROM participants;");
    Statement settings(db, "INSERT INTO tournament_settings (id, win_points) VALUES (1, ?) "
                           "ON CONFLICT(id) DO UPDATE SET win_points = excluded.win_points");
    settings.bind(1, cup.winPoints());
    settings.execute();

    Statement playerRow(db, "INSERT INTO participants(id, name) VALUES (?, ?)");
    for (const Participant& player : cup.participants()) {
        playerRow.bind(1, player.id);
        playerRow.bind(2, player.name);
        playerRow.execute();
    }
    Statement matchRow(db, "INSERT INTO matches(id, round, home_id, away_id, starts_at, home_score, away_score)"
                           " VALUES (?, ?, ?, ?, ?, ?, ?)");
    for (const Match& match : cup.matches()) {
        matchRow.bind(1, match.id);
        matchRow.bind(2, match.round);
        matchRow.bind(3, match.home);
        matchRow.bind(4, match.away);
        if (match.time.empty()) matchRow.bindNull(5);
        else matchRow.bind(5, match.time);
        if (match.score) {
            matchRow.bind(6, match.score->home());
            matchRow.bind(7, match.score->away());
        } else {
            matchRow.bindNull(6);
            matchRow.bindNull(7);
        }
        matchRow.execute();
    }
    tx.commit();
}

} // namespace tournament
