#include "cup.h"
#include <algorithm>
#include <limits>
#include <numeric>

namespace tournament {

namespace {

template<class Range>
auto findById(Range& range, Id id) {
    return std::find_if(range.begin(), range.end(),
                        [id](const auto& item) { return item.id == id; });
}

std::wstring foldName(std::wstring name) {
    for (auto& ch : name) {
        if ((ch >= L'A' && ch <= L'Z') || (ch >= L'А' && ch <= L'Я')) {
            ch += 32;
        } else if (ch == L'Ё') {
            ch = L'ё';
        }
    }
    return name;
}
} // namespace

Tournament::Tournament(RuleKind kind)
    : kind_(kind), rules_(TournamentFormat::select(kind)->create()) {}

std::wstring Tournament::checkedName(std::wstring name) {
    const auto first = name.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) {
        throw ValidationError(L"введите название команды или имя участника.");
    }
    const auto last = name.find_last_not_of(L" \t\r\n");
    name = name.substr(first, last - first + 1);
    if (name.size() > 40 || std::any_of(name.begin(), name.end(), [](wchar_t ch) {
        return ch < 32 || ch == 127;
    })) {
        throw ValidationError(L"используйте до 40 символов в одной строке.");
    }
    return name;
}

void Tournament::checkUnique(const std::wstring& name, Id except) const {
    const auto folded = foldName(name);
    if (std::any_of(participants_.begin(), participants_.end(), [&](const Participant& player) {
        return player.id != except && foldName(player.name) == folded;
    })) {
        throw ValidationError(L"участник с таким именем уже зарегистрирован.");
    }
}

const Participant& Tournament::participant(Id id) const {
    const auto it = findById(participants_, id);
    if (it == participants_.end()) {
        throw NotFoundError(L"участник не найден.");
    }
    return *it;
}

Participant& Tournament::editableParticipant(Id id) {
    const auto it = findById(participants_, id);
    if (it == participants_.end()) {
        throw NotFoundError(L"участник не найден.");
    }
    return *it;
}

Id Tournament::addParticipant(std::wstring name) {
    if (!matches_.empty()) {
        throw StateError(L"состав уже зафиксирован расписанием.");
    }
    if (participants_.size() >= maxParticipants || nextId_ == std::numeric_limits<Id>::max()) {
        throw StateError(L"достигнут лимит участников.");
    }
    name = checkedName(std::move(name));
    checkUnique(name);
    participants_.push_back({nextId_, std::move(name)});
    return nextId_++;
}

void Tournament::renameParticipant(Id id, std::wstring name) {
    name = checkedName(std::move(name));
    checkUnique(name, id);
    editableParticipant(id).name = std::move(name);
}

void Tournament::removeParticipant(Id id) {
    if (!matches_.empty()) {
        throw StateError(L"состав уже зафиксирован расписанием.");
    }
    auto it = findById(participants_, id);
    if (it == participants_.end()) {
        throw NotFoundError(L"участник не найден.");
    }
    participants_.erase(it);
}

void Tournament::setRules(RuleKind kind) {
    auto rules = TournamentFormat::select(kind)->create();
    rules_ = std::move(rules);
    kind_ = kind;
}

const Match& Tournament::match(Id id) const {
    // match ids are fixed and start at 1
    if (id <= 0 || static_cast<std::size_t>(id) > matches_.size()) {
        throw NotFoundError(L"матч не найден.");
    }
    return matches_[id - 1];
}

Match& Tournament::editableMatch(Id id) {
    const auto& entry = match(id);
    return matches_[entry.id - 1];
}

void Tournament::setResult(Id matchId, Score score) { editableMatch(matchId).score = score; }

void Tournament::setResult(Id matchId, int home, int away) {
    setResult(matchId, Score(home, away));
}

void Tournament::clearResult(Id matchId) { editableMatch(matchId).score.reset(); }

void Tournament::setTime(Id matchId, std::wstring time) {
    validateMatchTime(time);
    editableMatch(matchId).time = std::move(time);
}

int Tournament::rounds() const noexcept { return matches_.empty() ? 0 : matches_.back().round; }

std::size_t Tournament::completed() const noexcept {
    return std::count_if(matches_.begin(), matches_.end(),
                         [](const Match& match) { return match.score.has_value(); });
}

Stage Tournament::stage() const noexcept {
    if (matches_.empty()) return Stage::Registration;
    const auto played = completed();
    if (played == 0) return Stage::Scheduled;
    return played == matches_.size() ? Stage::Finished : Stage::InProgress;
}

const wchar_t* stageName(Stage stage) noexcept {
    switch (stage) {
        case Stage::Registration: return L"Регистрация";
        case Stage::Scheduled: return L"Расписание готово";
        case Stage::InProgress: return L"Идёт турнир";
        case Stage::Finished: return L"Турнир завершён";
    }
    return L"";
}

int Tournament::totalGoals() const {
    return std::accumulate(matches_.begin(), matches_.end(), 0, [](int sum, const Match& match) {
        return sum + (match.score ? match.score->home() + match.score->away() : 0);
    });
}

std::vector<Standing> Tournament::standings() const {
    return rankParticipants(participants_, matches_, *rules_);
}

Tournament demo() {
    Tournament cup;
    for (const auto* name : {L"Север", L"Метеор", L"Факел", L"Орбита", L"Волна"}) {
        cup.addParticipant(name);
    }
    cup.generateSchedule();
    cup.setTime(1, L"2026-12-21 18:30");
    cup.setResult(1, 2, 1);
    cup.setResult(2, 0, 0);
    cup.setResult(3, 1, 3);
    return cup;
}

} // namespace tournament
