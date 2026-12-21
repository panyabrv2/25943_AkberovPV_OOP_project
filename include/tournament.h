#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace tournament {

// Ошибки
/// provide errors as wide text and utf-8
class Error : public std::runtime_error {
public:
    explicit Error(std::wstring message);
    const wchar_t* message() const noexcept { return message_.c_str(); }
private:
    std::wstring message_;
};

class ValidationError : public Error { public: using Error::Error; };
class StateError : public Error { public: using Error::Error; };
class NotFoundError : public Error { public: using Error::Error; };
class StorageError : public Error { public: using Error::Error; };

// Участники, матчи и счёт
using Id = int;

struct Participant {
    Id id;
    std::wstring name;
};

class Score {
public:
    static constexpr int maxGoals = 99;
    Score(int home, int away);
    int home() const noexcept { return home_; }
    int away() const noexcept { return away_; }
    friend std::ostream& operator<<(std::ostream& out, const Score& score);
private:
    int home_;
    int away_;
};

/// leave both scores blank to edit only the time
std::optional<Score> parseScore(const std::wstring& home, const std::wstring& away);

struct Match {
    Id id;
    int round;
    Id home;
    Id away;
    std::wstring time;
    std::optional<Score> score;
};

/// store yyyy-mm-dd, show dd.mm.yyyy
std::wstring parseMatchTime(const std::wstring& text);
std::wstring displayMatchTime(const std::wstring& iso);
void validateMatchTime(const std::wstring& iso);

// Правила очков и турнирная таблица
enum class RuleKind { ThreePoints, TwoPoints };

class ScoringRules {
public:
    virtual ~ScoringRules() = default;
    std::pair<int, int> points(const Score& score) const;
    virtual int winPoints() const noexcept = 0;
protected:
    ScoringRules() = default;
};

struct Standing {
    Participant participant;
    int wins = 0;
    int draws = 0;
    int losses = 0;
    int goalsFor = 0;
    int goalsAgainst = 0;
    int points = 0;

    int played() const noexcept { return wins + draws + losses; }
    int difference() const noexcept { return goalsFor - goalsAgainst; }
};

/// rebuild standings from current results
std::vector<Standing> rankParticipants(const std::vector<Participant>& participants,
                                       const std::vector<Match>& matches,
                                       const ScoringRules& rules);

// Турнир
enum class Stage { Registration, Scheduled, InProgress, Finished };
const wchar_t* stageName(Stage stage) noexcept;

class Tournament {
public:
    static constexpr int maxParticipants = 32;
    explicit Tournament(RuleKind kind = RuleKind::ThreePoints);

    const std::vector<Participant>& participants() const noexcept { return participants_; }
    const std::vector<Match>& matches() const noexcept { return matches_; }
    RuleKind kind() const noexcept { return kind_; }
    const Participant& participant(Id id) const;
    const Match& match(Id id) const;

    Id addParticipant(std::wstring name);
    void renameParticipant(Id id, std::wstring name);
    void removeParticipant(Id id);
    void setRules(RuleKind kind);
    /// lock the roster once scheduled
    void generateSchedule();
    void setResult(Id matchId, Score score);
    void setResult(Id matchId, int home, int away);
    void clearResult(Id matchId);
    void setTime(Id matchId, std::wstring time);

    int rounds() const noexcept;
    std::size_t completed() const noexcept;
    /// derive the stage from the matches
    Stage stage() const noexcept;
    int winPoints() const noexcept { return rules_->winPoints(); }
    int totalGoals() const;
    /// rank by points, goal difference, goals scored, then entry order
    std::vector<Standing> standings() const;

private:
    friend class TournamentStore;
    static std::wstring checkedName(std::wstring name);
    void checkUnique(const std::wstring& name, Id except = 0) const;
    Participant& editableParticipant(Id id);
    Match& editableMatch(Id id);

    RuleKind kind_;
    std::shared_ptr<const ScoringRules> rules_;
    std::vector<Participant> participants_;
    std::vector<Match> matches_;
    Id nextId_ = 1;
};

Tournament demo();

// Текст и протокол
std::string toUtf8(const std::wstring& text);
std::wstring fromUtf8(const std::string& text);

/// shared steps for text and html
class ReportBuilder {
public:
    virtual ~ReportBuilder() = default;
    virtual void begin(const Tournament& cup) = 0;
    virtual void addStanding(int position, const Standing& row) = 0;
    virtual void beginSchedule() = 0;
    virtual void addMatch(const Match& match, const Participant& home, const Participant& away) = 0;
    virtual std::string finish() = 0;
protected:
    std::ostringstream out_;
};

class TextReportBuilder final : public ReportBuilder {
public:
    void begin(const Tournament& cup) override;
    void addStanding(int position, const Standing& row) override;
    void beginSchedule() override;
    void addMatch(const Match& match, const Participant& home, const Participant& away) override;
    std::string finish() override;
};

class HtmlReportBuilder final : public ReportBuilder {
public:
    void begin(const Tournament& cup) override;
    void addStanding(int position, const Standing& row) override;
    void beginSchedule() override;
    void addMatch(const Match& match, const Participant& home, const Participant& away) override;
    std::string finish() override;
};

/// build a utf-8 report
std::string buildReport(const Tournament& cup, ReportBuilder& builder);
void exportHtml(const Tournament& cup, const std::filesystem::path& path);

} // namespace tournament
