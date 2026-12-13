#pragma once

#include "standings.h"
#include "errors.h"

namespace tournament {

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

} // namespace tournament
