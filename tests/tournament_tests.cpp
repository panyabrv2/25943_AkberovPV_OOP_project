#include "storage.h"

#include <gtest/gtest.h>
#include <sqlite3.h>

#include <algorithm>
#include <random>
#include <set>

namespace tournament::test {

namespace {
Tournament scheduled(int count) {
    Tournament cup;
    for (int i = 1; i <= count; ++i) cup.addParticipant(std::to_wstring(i));
    cup.generateSchedule();
    return cup;
}
} // namespace

// Регистрация участников

TEST(Roster, ValidatesNames) {
    Tournament cup;
    const Id id = cup.addParticipant(L"  Ёлка  ");
    EXPECT_EQ(cup.participant(id).name, L"Ёлка") << "trim";
    EXPECT_THROW(cup.addParticipant(L"ёЛКА"), ValidationError);
    for (const wchar_t* bad : {L" ", L"строка\nвторая", L""})
        EXPECT_THROW(cup.addParticipant(bad), ValidationError);
    EXPECT_THROW(cup.addParticipant(std::wstring(41, L'а')), ValidationError);
    cup.addParticipant(std::wstring(40, L'я'));
}

TEST(Roster, KeepsParticipantIdentity) {
    Tournament cup;
    const Id id = cup.addParticipant(L"A");
    cup.removeParticipant(id);
    const Id next = cup.addParticipant(L"B");
    ASSERT_TRUE(next != id) << "reused id";
    EXPECT_THROW(cup.participant(id), NotFoundError);
    EXPECT_THROW(cup.renameParticipant(id, L"C"), NotFoundError);
}

TEST(Roster, ChecksRosterLimits) {
    Tournament cup;
    EXPECT_THROW(cup.generateSchedule(), StateError);
    for (int i = 0; i < 32; ++i) cup.addParticipant(std::to_wstring(i));
    EXPECT_THROW(cup.addParticipant(L"33"), StateError);
}

TEST(Roster, LocksMembershipAfterScheduling) {
    Tournament cup = scheduled(2);
    EXPECT_THROW(cup.generateSchedule(), StateError);
    EXPECT_THROW(cup.removeParticipant(1), StateError);
    EXPECT_THROW(cup.addParticipant(L"3"), StateError);
    EXPECT_THROW(cup.renameParticipant(1, L"2"), ValidationError);
    cup.renameParticipant(1, L"3");
    EXPECT_EQ(cup.participant(1).name, L"3") << "rename";
}

// Расписание и результаты

TEST(Matches, AllSupportedScheduleSizes) {
    for (int n = 2; n <= Tournament::maxParticipants; ++n) {
        SCOPED_TRACE(n);
        const Tournament cup = scheduled(n);
        EXPECT_EQ(cup.matches().size(), static_cast<std::size_t>(n * (n - 1) / 2)) << "match count";
        EXPECT_EQ(cup.rounds(), (n % 2 == 0 ? n - 1 : n)) << "round count";
        std::set<std::pair<Id, Id>> pairs;
        std::vector<std::set<Id>> rounds(cup.rounds() + 1);
        std::vector<int> hosts(n + 1);
        for (const Match& match : cup.matches()) {
            ++hosts.at(match.home);
            ASSERT_TRUE(pairs.emplace(std::min(match.home, match.away),
                                  std::max(match.home, match.away)).second) << "repeated pair";
            std::set<Id>& round = rounds.at(match.round);
            ASSERT_TRUE(round.insert(match.home).second && round.insert(match.away).second) << "participant repeats within a round";
        }
        for (int i = 1; i <= n; ++i)
            ASSERT_TRUE(hosts[i] >= (n - 1) / 2 && hosts[i] <= n / 2) << "unbalanced home matches";
        for (int round = 1; round <= cup.rounds(); ++round) {
            EXPECT_EQ(rounds[round].size(), static_cast<std::size_t>(n - n % 2)) << "wrong number of byes";
        }
    }
}

TEST(Matches, ValidatesScore) {
    EXPECT_THROW(parseScore(L"2", L""), ValidationError);
    EXPECT_THROW(parseScore(L"q", L"0"), ValidationError);
    EXPECT_FALSE(parseScore(L"", L""));
    const std::optional<Score> draw = parseScore(L"0", L"0");
    ASSERT_TRUE(draw.has_value());
    EXPECT_EQ(draw->home(), 0);
    EXPECT_EQ(draw->away(), 0);
    EXPECT_THROW(Score(-1, 0), ValidationError);
    EXPECT_THROW(Score(1, 100), ValidationError);
    Tournament cup = scheduled(2);
    cup.setResult(1, Score(99, 99));
    EXPECT_EQ(cup.totalGoals(), 198) << "goals";
    EXPECT_THROW(cup.setResult(2, 1, 1), NotFoundError);
}

TEST(Matches, ValidatesDates) {
    for (const wchar_t* bad : {L"29.02.1900 15:00", L"31.04.2026 10:00", L"01.12.2026 24:00",
                     L"31.12.2026 23:60", L"2026-02-01 11:00", L"01.12.0000 11:00"})
        EXPECT_THROW(parseMatchTime(bad), ValidationError);
    for (const wchar_t* time : {L"", L"29.02.2000 00:00", L"29.02.2028 23:59"})
        EXPECT_EQ(displayMatchTime(parseMatchTime(time)), time) << "round trip";
}

TEST(Matches, DerivesStageFromResults) {
    Tournament cup;
    EXPECT_EQ(cup.stage(), Stage::Registration) << "registration";
    cup = scheduled(3);
    EXPECT_EQ(cup.stage(), Stage::Scheduled) << "schedule";
    cup.setResult(1, 0, 0);
    EXPECT_EQ(cup.stage(), Stage::InProgress) << "draw counts";
    cup.setResult(2, 1, 2);
    cup.setResult(3, 0, 1);
    EXPECT_EQ(cup.stage(), Stage::Finished) << "finished";
    cup.clearResult(1);
    EXPECT_EQ(cup.stage(), Stage::InProgress) << "reopened";
}

TEST(Matches, ClearScoreKeepsDate) {
    Tournament cup = scheduled(2);
    cup.setTime(1, L"2026-12-21 17:00");
    cup.setResult(1, 1, 2);
    cup.clearResult(1);
    ASSERT_TRUE(cup.completed() == 0 && cup.totalGoals() == 0) << "score reset";
    EXPECT_EQ(cup.matches()[0].time, L"2026-12-21 17:00") << "time reset";
}

// Турнирная таблица

TEST(Standings, RecalculatesAfterRulesChange) {
    Tournament cup = scheduled(4);
    cup.setResult(1, 1, 0);
    cup.setResult(2, 2, 2);
    const Tournament original = cup;
    cup.setRules(RuleKind::TwoPoints);
    const std::vector<Standing> rows = cup.standings();
    ASSERT_TRUE(rows[0].points == 2 && rows[1].points == 1 && rows[2].points == 1 &&
            rows[3].points == 0) << "rules";
    EXPECT_EQ(original.standings()[0].points, 3) << "copy modified";
}

TEST(Standings, ReplacesPreviousScore) {
    Tournament cup = scheduled(2);
    cup.setResult(1, 0, 5);
    const std::vector<Standing> first = cup.standings();
    cup.setResult(1, 3, 1);
    const std::vector<Standing> second = cup.standings();
    ASSERT_TRUE(first[0].participant.id != second[0].participant.id && cup.completed() == 1) << "winner";
    ASSERT_TRUE(second[0].wins == 1 && second[0].losses == 0 && second[0].difference() == 2) << "stale result";
}

TEST(Standings, BreaksTieByGoalDifference) {
    Tournament cup = scheduled(4);
    cup.setResult(1, 4, 3);
    cup.setResult(2, 2, 0);
    EXPECT_EQ(cup.standings()[0].participant.id, cup.matches()[1].home) << "goal difference";
}

TEST(Standings, BreaksTieByGoalsScored) {
    Tournament cup = scheduled(4);
    cup.setResult(1, 1, 0);
    cup.setResult(2, 3, 2);
    EXPECT_EQ(cup.standings()[0].participant.id, cup.matches()[1].home) << "goals scored";
}

TEST(Standings, BreaksTieByRegistrationOrder) {
    Tournament cup = scheduled(5);
    for (const Match& m : cup.matches()) cup.setResult(m.id, 0, 0);
    int expected = 1;
    for (const Standing& r : cup.standings())
        ASSERT_TRUE(r.participant.id == expected++ && r.points == 4 && r.draws == 4) << "tie order";
}

// Хранение в SQLite

namespace fs = std::filesystem;

// use a fresh directory per test
struct TemporaryDatabase {
    fs::path dir = fs::temp_directory_path() / ("cup-" + std::to_string(std::random_device{}()));
    fs::path path = dir / "test.sqlite3";
    TemporaryDatabase() {
        if (!fs::create_directory(dir)) throw std::runtime_error("test directory exists");
    }
    ~TemporaryDatabase() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    void execute(const char* sql) {
        sqlite3* raw = nullptr;
        const int result = sqlite3_open(path.u8string().c_str(), &raw);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(raw, sqlite3_close);
        ASSERT_EQ(result, SQLITE_OK) << "open";
        EXPECT_EQ(sqlite3_exec(raw, sql, nullptr, nullptr, nullptr), SQLITE_OK) << "execute";
    }
};

TEST(Storage, RoundTripAndRollback) {
    TemporaryDatabase temp;
    const fs::path& path = temp.path;
    ASSERT_TRUE(load(path).participants().empty()) << "missing database should be treated as empty";
    Tournament cup;
    const Id discarded = cup.addParticipant(L"Бронза");
    cup.removeParticipant(discarded);
    const Id id = cup.addParticipant(L"Север \"7\"");
    cup.addParticipant(L"Орбита");
    EXPECT_THROW(cup.addParticipant(L"  оРБИТА  "), Error);
    cup.generateSchedule();
    cup.renameParticipant(id, L"Север \"8\"");
    cup.setRules(RuleKind::TwoPoints);
    cup.setTime(1, L"2028-02-29 17:05");
    cup.setResult(1, 0, 3);
    save(path, cup);

    Tournament restored = load(path);
    EXPECT_EQ(restored.participant(id).name, L"Север \"8\"") << "UTF-8 or participant ID lost";
    EXPECT_EQ(restored.kind(), RuleKind::TwoPoints) << "point scheme lost";
    EXPECT_EQ(restored.matches().front().time, L"2028-02-29 17:05") << "datetime lost";
    const Id winner = restored.matches().front().away;
    ASSERT_TRUE(restored.standings().front().participant.id == winner &&
            restored.standings().front().points == 2) << "wrong ranking";

    restored.setResult(1, 3, 0);
    save(path, restored);
    Tournament edited = load(path);
    ASSERT_TRUE(edited.standings().front().participant.id != winner) << "score correction did not move winner";
    edited.clearResult(1);
    save(path, edited);
    EXPECT_EQ(load(path).completed(), 0) << "score reset not persisted";

    sqlite3* raw = nullptr;
    const int open = sqlite3_open_v2(path.u8string().c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
    const std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(raw, sqlite3_close);
    ASSERT_EQ(open, SQLITE_OK) << "cannot inspect database";
    EXPECT_EQ(sqlite3_exec(db.get(), "PRAGMA foreign_keys = ON", nullptr, nullptr, nullptr), SQLITE_OK) << "cannot enable foreign keys";
    for (const char* sql : {
         "INSERT INTO matches VALUES (2,1,100,101,NULL,NULL,NULL)",
         "UPDATE matches SET home_score=1, away_score=NULL",
         "INSERT INTO matches SELECT 2,round,away_id,home_id,starts_at,NULL,NULL FROM matches"}) {
        EXPECT_EQ(sqlite3_exec(db.get(), sql, nullptr, nullptr, nullptr), SQLITE_CONSTRAINT) << "database accepted invalid match";
    }
    ASSERT_TRUE(sqlite3_exec(db.get(), "CREATE TRIGGER reject_late_write BEFORE INSERT ON matches "
                         "BEGIN SELECT RAISE(ABORT, 'test rejection'); END;",
                         nullptr, nullptr, nullptr) == SQLITE_OK) << "cannot install failure trigger";
    edited.renameParticipant(id, L"Новый Север");
    EXPECT_THROW(save(path, edited), Error);
    ASSERT_TRUE(load(path).participant(id).name == L"Север \"8\"" && load(path).matches().size() == 1) << "failed save partially modified the database";
}

TEST(Storage, LoadsOlderHomeAndAwayOrder) {
    TemporaryDatabase temp;
    save(temp.path, demo());
    temp.execute("UPDATE matches SET home_id=away_id,away_id=home_id WHERE id=1");
    Tournament cup = load(temp.path);
    ASSERT_FALSE(cup.matches().empty());
    const Match& match = cup.matches().front();
    EXPECT_EQ(match.home, 2);
    EXPECT_EQ(match.away, 5);
    ASSERT_TRUE(match.score.has_value());
    EXPECT_EQ(match.score->home(), 2);
    save(temp.path, cup);
    EXPECT_EQ(load(temp.path).matches()[0].home, 2) << "reversed on save";
}

TEST(Storage, RejectsIncompleteSchedule) {
    TemporaryDatabase temp;
    save(temp.path, demo());
    temp.execute("DELETE FROM matches WHERE id=10");
    EXPECT_THROW(load(temp.path), StorageError);
}

TEST(Storage, RejectsUnrelatedDatabase) {
    TemporaryDatabase temp;
    temp.execute("CREATE TABLE unrelated(id INTEGER)");
    EXPECT_THROW(save(temp.path, demo()), StorageError);
    EXPECT_THROW(load(temp.path), StorageError);
    temp.execute("INSERT INTO unrelated VALUES (1)");
}

TEST(Storage, PersistsMaximumSchedule) {
    TemporaryDatabase temp;
    Tournament cup = scheduled(32);
    for (const Match& m : cup.matches()) cup.setResult(m.id, 99, 99);
    save(temp.path, cup);
    const Tournament restored = load(temp.path);
    ASSERT_TRUE(restored.completed() == 496 && restored.totalGoals() == 98208) << "lost matches";
}

// Протокол

TEST(Reports, EscapesParticipantNames) {
    Tournament cup = demo();
    cup.renameParticipant(1, L"<Север> & Юг");
    HtmlReportBuilder builder;
    const std::string html = buildReport(cup, builder);
    ASSERT_TRUE(html.find("&lt;Север&gt; &amp; Юг") != std::string::npos) << "markup";
    EXPECT_EQ(html.find("<Север>"), std::string::npos) << "unescaped name";
}

TEST(Reports, RebuildsReportFromCurrentResults) {
    Tournament cup = demo();
    TextReportBuilder builder;
    const std::string before = buildReport(cup, builder);
    cup.clearResult(1);
    const std::string after = buildReport(cup, builder);
    ASSERT_TRUE(before.find("3/10") != std::string::npos && after.find("3/10") == std::string::npos) << "reuse";
    ASSERT_TRUE(after.find("21.12.2026 18:30") != std::string::npos) << "Russian date";
}

// Сценарии с общей подготовкой турнира

class ScheduledTournament : public testing::Test {
protected:
    void SetUp() override {
        for (const wchar_t* name : {L"Север", L"Метеор", L"Факел", L"Орбита"}) {
            cup.addParticipant(name);
        }
        cup.generateSchedule();
    }
    Tournament cup;
};

TEST_F(ScheduledTournament, CorrectedScoreReplacesPreviousResult) {
    const Match first = cup.matches().front();
    cup.setResult(first.id, 2, 1);
    ASSERT_EQ(cup.completed(), 1U);
    EXPECT_EQ(cup.standings().front().participant.id, first.home);
    EXPECT_EQ(cup.standings().front().points, 3);

    cup.setResult(first.id, Score(0, 3));
    EXPECT_EQ(cup.completed(), 1U);
    EXPECT_EQ(cup.standings().front().participant.id, first.away);
    EXPECT_EQ(cup.standings().front().difference(), 3);
}

TEST_F(ScheduledTournament, ChangingRulesRecalculatesSavedMatches) {
    cup.setResult(1, 1, 0);
    cup.setResult(2, 2, 2);
    cup.setRules(RuleKind::TwoPoints);
    const std::vector<Standing> rows = cup.standings();
    ASSERT_EQ(rows.size(), 4U);
    EXPECT_EQ(rows[0].points, 2);
    EXPECT_EQ(rows[1].points, 1);
    EXPECT_EQ(rows[2].points, 1);
    EXPECT_EQ(rows[3].points, 0);
}

TEST_F(ScheduledTournament, RejectsInvalidScoreDateAndRosterChanges) {
    EXPECT_THROW(cup.setResult(1, -1, 3), Error);
    EXPECT_THROW(cup.setTime(1, L"2026-02-29 18:30"), Error);
    EXPECT_THROW(cup.setTime(1, L"2028-02-29 24:00"), Error);
    EXPECT_THROW(cup.removeParticipant(1), Error);
    EXPECT_NO_THROW(cup.setTime(1, L"2028-02-29 18:30"));
    EXPECT_NO_THROW(cup.renameParticipant(1, L"Новый Север"));
    EXPECT_EQ(cup.completed(), 0U);
}

TEST_F(ScheduledTournament, EqualPointsUseGoalDifferenceThenGoalsScored) {
    cup.setResult(1, 1, 0);
    cup.setResult(2, 3, 2);
    const Match first = cup.matches()[0];
    const Match second = cup.matches()[1];
    const std::vector<Standing> rows = cup.standings();
    ASSERT_EQ(rows.size(), 4U);
    EXPECT_EQ(rows[0].participant.id, second.home);
    EXPECT_EQ(rows[1].participant.id, first.home);
}

} // namespace tournament::test
