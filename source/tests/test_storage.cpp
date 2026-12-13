#include "checks.h"
#include <sqlite3.h>
#include <random>

namespace checks {
namespace fs = std::filesystem;

// use a fresh directory per test
struct TemporaryDatabase {
    fs::path dir = fs::temp_directory_path() / ("cup-" + std::to_string(std::random_device{}()));
    fs::path path = dir / "test.sqlite3";
    TemporaryDatabase() { require(fs::create_directory(dir), "test directory exists"); }
    ~TemporaryDatabase() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    void execute(const char* sql) {
        sqlite3* raw = nullptr;
        const int result = sqlite3_open(path.u8string().c_str(), &raw);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(raw, sqlite3_close);
        require(result == SQLITE_OK, "open");
        require(sqlite3_exec(raw, sql, nullptr, nullptr, nullptr) == SQLITE_OK, "execute");
    }
};

void databaseCheck() {
    TemporaryDatabase temp;
    const auto& path = temp.path;
    require(load(path).participants().empty(), "missing database should be treated as empty");
    Tournament cup;
    const auto discarded = cup.addParticipant(L"Бронза");
    cup.removeParticipant(discarded);
    const auto id = cup.addParticipant(L"Север \"7\"");
    cup.addParticipant(L"Орбита");
    rejects([&] { cup.addParticipant(L"  оРБИТА  "); });
    cup.generateSchedule();
    cup.renameParticipant(id, L"Север \"8\"");
    cup.setRules(RuleKind::TwoPoints);
    cup.setTime(1, L"2028-02-29 17:05");
    cup.setResult(1, 0, 3);
    save(path, cup);

    auto restored = load(path);
    require(restored.participant(id).name == L"Север \"8\"", "UTF-8 or participant ID lost");
    require(restored.kind() == RuleKind::TwoPoints, "point scheme lost");
    require(restored.matches().front().time == L"2028-02-29 17:05", "datetime lost");
    const auto winner = restored.matches().front().away;
    require(restored.standings().front().participant.id == winner &&
            restored.standings().front().points == 2, "wrong ranking");

    restored.setResult(1, 3, 0);
    save(path, restored);
    auto edited = load(path);
    require(edited.standings().front().participant.id != winner, "score correction did not move winner");
    edited.clearResult(1);
    save(path, edited);
    require(load(path).completed() == 0, "score reset not persisted");

    sqlite3* raw = nullptr;
    const auto open = sqlite3_open_v2(path.u8string().c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
    const std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(raw, sqlite3_close);
    require(open == SQLITE_OK, "cannot inspect database");
    require(sqlite3_exec(db.get(), "PRAGMA foreign_keys = ON", nullptr, nullptr, nullptr) == SQLITE_OK,
            "cannot enable foreign keys");
    for (const auto* sql : {
         "INSERT INTO matches VALUES (2,1,100,101,NULL,NULL,NULL)",
         "UPDATE matches SET home_score=1, away_score=NULL",
         "INSERT INTO matches SELECT 2,round,away_id,home_id,starts_at,NULL,NULL FROM matches"}) {
        require(sqlite3_exec(db.get(), sql, nullptr, nullptr, nullptr) == SQLITE_CONSTRAINT,
                "database accepted invalid match");
    }
    require(sqlite3_exec(db.get(), "CREATE TRIGGER reject_late_write BEFORE INSERT ON matches "
                         "BEGIN SELECT RAISE(ABORT, 'test rejection'); END;",
                         nullptr, nullptr, nullptr) == SQLITE_OK, "cannot install failure trigger");
    edited.renameParticipant(id, L"Новый Север");
    rejects([&] { save(path, edited); });
    require(load(path).participant(id).name == L"Север \"8\"" && load(path).matches().size() == 1,
            "failed save partially modified the database");
}

const std::vector<Case> storage{
    {"storage.rollback", databaseCheck},
    {"storage.legacy", [] {
        TemporaryDatabase temp;
        save(temp.path, demo());
        temp.execute("UPDATE matches SET home_id=away_id,away_id=home_id WHERE id=1");
        auto cup = load(temp.path);
        const auto& m = cup.matches().front();
        require(m.home == 2 && m.away == 5 && m.score->home() == 2, "reversed score");
        save(temp.path, cup);
        require(load(temp.path).matches()[0].home == 2, "reversed on save");
    }},
    {"storage.incomplete", [] {
        TemporaryDatabase temp;
        save(temp.path, demo());
        temp.execute("DELETE FROM matches WHERE id=10");
        rejects<StorageError>([&] { load(temp.path); });
    }},
    {"storage.foreign", [] {
        TemporaryDatabase temp;
        temp.execute("CREATE TABLE unrelated(id INTEGER)");
        rejects<StorageError>([&] { save(temp.path, demo()); });
        rejects<StorageError>([&] { load(temp.path); });
        temp.execute("INSERT INTO unrelated VALUES (1)");
    }},
    {"storage.maximum", [] {
        TemporaryDatabase temp;
        auto cup = scheduled(32);
        for (const auto& m : cup.matches()) cup.setResult(m.id, 99, 99);
        save(temp.path, cup);
        const auto restored = load(temp.path);
        require(restored.completed() == 496 && restored.totalGoals() == 98208, "lost matches");
    }}
};
} // namespace checks
