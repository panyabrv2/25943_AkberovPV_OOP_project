#include "tournament.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <numeric>
#include <ostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <codecvt>
#include <locale>
#endif

namespace tournament {

// Текст и исключения

std::string toUtf8(const std::wstring& value) {
#ifdef _WIN32
    if (value.empty()) return {};
    const int size = static_cast<int>(value.size());
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
                                         size, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) throw ValidationError(L"не удалось преобразовать текст в UTF-8.");
    std::string result(bytes, '\0');
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), size, result.data(),
                             bytes, nullptr, nullptr)) {
        throw ValidationError(L"не удалось преобразовать текст в UTF-8.");
    }
    return result;
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(value);
#endif
}

std::wstring fromUtf8(const std::string& value) {
#ifdef _WIN32
    if (value.empty()) return {};
    const int size = static_cast<int>(value.size());
    const int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, nullptr, 0);
    if (chars <= 0) throw ValidationError(L"неверный текст UTF-8.");
    std::wstring result(chars, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, result.data(), chars)) {
        throw ValidationError(L"неверный текст UTF-8.");
    }
    return result;
#else
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    try {
        std::wstring result = converter.from_bytes(value);
        if (converter.converted() == value.size()) return result;
    } catch (const std::range_error&) {
        throw ValidationError(L"неверный текст UTF-8.");
    }
    throw ValidationError(L"неполная последовательность UTF-8.");
#endif
}

Error::Error(std::wstring message)
    : std::runtime_error(toUtf8(message)), message_(std::move(message)) {}

// Счёт и время матча

namespace {
bool validTime(const std::wstring& time) {
    if (time.size() != 16 || time[4] != L'-' || time[7] != L'-' ||
        time[10] != L' ' || time[13] != L':') {
        return false;
    }
    for (std::size_t i = 0; i < time.size(); ++i) {
        if (i != 4 && i != 7 && i != 10 && i != 13 &&
            (time[i] < L'0' || time[i] > L'9')) {
            return false;
        }
    }

    const int year = std::stoi(time.substr(0, 4));
    const int month = std::stoi(time.substr(5, 2));
    const int day = std::stoi(time.substr(8, 2));
    const int hour = std::stoi(time.substr(11, 2));
    const int minute = std::stoi(time.substr(14, 2));
    if (year < 1 || month < 1 || month > 12 || day < 1 || hour > 23 || minute > 59) {
        return false;
    }
    constexpr std::array<int, 12> days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day <= days[month - 1] + (month == 2 && leap ? 1 : 0);
}

} // namespace

Score::Score(int home, int away) : home_(home), away_(away) {
    if (home < 0 || away < 0 || home > maxGoals || away > maxGoals) {
        throw ValidationError(L"счёт каждой стороны должен быть от 0 до 99.");
    }
}

std::ostream& operator<<(std::ostream& out, const Score& score) {
    return out << score.home_ << ':' << score.away_;
}

std::optional<Score> parseScore(const std::wstring& home, const std::wstring& away) {
    if (home.empty() && away.empty()) return std::nullopt;
    for (const std::wstring* field : {&home, &away}) {
        if (field->empty() || field->size() > 2 || field->find_first_not_of(L"0123456789") != std::wstring::npos)
            throw ValidationError(L"Укажите оба числа счёта от 0 до 99.");
    }
    return Score(std::stoi(home), std::stoi(away));
}

void validateMatchTime(const std::wstring& iso) {
    if (!iso.empty() && !validTime(iso)) {
        throw ValidationError(L"укажите существующую дату и время матча.");
    }
}

std::wstring displayMatchTime(const std::wstring& iso) {
    if (iso.empty()) return {};
    validateMatchTime(iso);
    return iso.substr(8, 2) + L"." + iso.substr(5, 2) + L"." + iso.substr(0, 4) + iso.substr(10);
}

std::wstring parseMatchTime(const std::wstring& text) {
    if (text.empty()) return {};
    if (text.size() != 16 || text[2] != L'.' || text[5] != L'.' || text[10] != L' ' ||
        text[13] != L':') {
        throw ValidationError(L"введите дату и время в формате ДД.ММ.ГГГГ ЧЧ:ММ.");
    }
    const std::wstring iso = text.substr(6, 4) + L"-" + text.substr(3, 2) + L"-" + text.substr(0, 2) + text.substr(10);
    validateMatchTime(iso);
    return iso;
}

// Правила начисления очков

namespace {
template<int WinPoints>
class PointsRules final : public ScoringRules {
    int winPoints() const noexcept override { return WinPoints; }
};

std::shared_ptr<const ScoringRules> makeScoringRules(RuleKind kind) {
    switch (kind) {
        case RuleKind::ThreePoints: return std::make_shared<PointsRules<3>>();
        case RuleKind::TwoPoints: return std::make_shared<PointsRules<2>>();
    }
    throw ValidationError(L"неизвестная система начисления очков.");
}
} // namespace

std::pair<int, int> ScoringRules::points(const Score& score) const {
    if (score.home() == score.away()) {
        return {1, 1};
    }
    return score.home() > score.away() ? std::pair{winPoints(), 0} : std::pair{0, winPoints()};
}

// Модель турнира

namespace {

template<class Iterator>
Iterator findById(Iterator begin, Iterator end, Id id) {
    return std::find_if(begin, end, [id](const Participant& participant) {
        return participant.id == id;
    });
}

std::wstring foldName(std::wstring name) {
    for (wchar_t& ch : name) {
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
    : kind_(kind), rules_(makeScoringRules(kind)) {}

std::wstring Tournament::checkedName(std::wstring name) {
    const std::wstring::size_type first = name.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) {
        throw ValidationError(L"введите название команды или имя участника.");
    }
    const std::wstring::size_type last = name.find_last_not_of(L" \t\r\n");
    name = name.substr(first, last - first + 1);
    if (name.size() > 40 || std::any_of(name.begin(), name.end(), [](wchar_t ch) {
        return ch < 32 || ch == 127;
    })) {
        throw ValidationError(L"используйте до 40 символов в одной строке.");
    }
    return name;
}

void Tournament::checkUnique(const std::wstring& name, Id except) const {
    const std::wstring folded = foldName(name);
    if (std::any_of(participants_.begin(), participants_.end(), [&](const Participant& player) {
        return player.id != except && foldName(player.name) == folded;
    })) {
        throw ValidationError(L"участник с таким именем уже зарегистрирован.");
    }
}

const Participant& Tournament::participant(Id id) const {
    const std::vector<Participant>::const_iterator it =
        findById(participants_.cbegin(), participants_.cend(), id);
    if (it == participants_.end()) {
        throw NotFoundError(L"участник не найден.");
    }
    return *it;
}

Participant& Tournament::editableParticipant(Id id) {
    const std::vector<Participant>::iterator it =
        findById(participants_.begin(), participants_.end(), id);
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
    const std::vector<Participant>::iterator it =
        findById(participants_.begin(), participants_.end(), id);
    if (it == participants_.end()) {
        throw NotFoundError(L"участник не найден.");
    }
    participants_.erase(it);
}

void Tournament::setRules(RuleKind kind) {
    rules_ = makeScoringRules(kind);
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
    const Match& entry = match(id);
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
    const std::size_t played = completed();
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
    for (const wchar_t* name : {L"Север", L"Метеор", L"Факел", L"Орбита", L"Волна"}) {
        cup.addParticipant(name);
    }
    cup.generateSchedule();
    cup.setTime(1, L"2026-12-21 18:30");
    cup.setResult(1, 2, 1);
    cup.setResult(2, 0, 0);
    cup.setResult(3, 1, 3);
    return cup;
}

// Календарь

void Tournament::generateSchedule() {
    if (!matches_.empty()) {
        throw StateError(L"расписание уже составлено.");
    }
    if (participants_.size() < 2) {
        throw StateError(L"для расписания нужны хотя бы два участника.");
    }
    // keep registration indices stable
    const std::size_t n = participants_.size();
    std::vector<std::size_t> slots;
    for (std::size_t i = 0; i < n; ++i) slots.push_back(i);
    if (slots.size() % 2 != 0) {
        slots.push_back(n); // bye slot
    }

    std::vector<Match> schedule;
    schedule.reserve(n * (n - 1) / 2);
    const std::size_t count = slots.size();
    Id nextMatchId = 1;
    for (std::size_t round = 0; round < count - 1; ++round) {
        for (std::size_t i = 0; i < count / 2; ++i) {
            std::size_t home = slots[i];
            std::size_t away = slots[count - 1 - i];
            if (home == n || away == n) {
                continue;
            }
            // the next half of the circle plays away
            // opposite slots favor the lower index
            const std::size_t distance = (away + n - home) % n;
            if (2 * distance > n || (2 * distance == n && home > away)) {
                std::swap(home, away);
            }
            schedule.push_back({nextMatchId++, static_cast<int>(round + 1),
                                participants_[home].id, participants_[away].id, {}, {}});
        }
        std::rotate(slots.begin() + 1, slots.end() - 1, slots.end());
    }
    matches_ = std::move(schedule);
}

// Расчёт мест

std::vector<Standing> rankParticipants(const std::vector<Participant>& participants,
                                       const std::vector<Match>& matches,
                                       const ScoringRules& rules) {
    std::map<Id, Standing> rows;
    for (const Participant& player : participants) {
        rows.emplace(player.id, Standing{player});
    }
    for (const Match& match : matches) {
        if (!match.score) {
            continue;
        }
        const Score& score = *match.score;
        Standing& home = rows.at(match.home);
        Standing& away = rows.at(match.away);
        const std::pair<int, int> points = rules.points(score);
        home.points += points.first;
        away.points += points.second;
        home.goalsFor += score.home();
        home.goalsAgainst += score.away();
        away.goalsFor += score.away();
        away.goalsAgainst += score.home();
        if (score.home() > score.away()) {
            ++home.wins;
            ++away.losses;
        } else if (score.home() < score.away()) {
            ++home.losses;
            ++away.wins;
        } else {
            ++home.draws;
            ++away.draws;
        }
    }
    std::vector<Standing> result;
    result.reserve(rows.size());
    for (std::pair<const Id, Standing>& entry : rows) {
        result.push_back(std::move(entry.second));
    }
    std::sort(result.begin(), result.end(), [](const Standing& a, const Standing& b) {
        if (a.points != b.points) return a.points > b.points;
        if (a.difference() != b.difference()) return a.difference() > b.difference();
        if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
        return a.participant.id < b.participant.id;
    });
    return result;
}

// Текстовый и HTML-протокол

namespace {

std::string escape(const std::wstring& name) {
    std::string result;
    for (char ch : toUtf8(name)) {
        switch (ch) {
            case '&': result += "&amp;"; break;
            case '<': result += "&lt;"; break;
            case '>': result += "&gt;"; break;
            default: result += ch;
        }
    }
    return result;
}

std::string matchTime(const Match& match) {
    return match.time.empty() ? "—" : toUtf8(displayMatchTime(match.time));
}

} // namespace

std::string buildReport(const Tournament& cup, ReportBuilder& builder) {
    builder.begin(cup);
    int position = 1;
    for (const Standing& row : cup.standings()) builder.addStanding(position++, row);
    builder.beginSchedule();
    for (const Match& match : cup.matches()) {
        builder.addMatch(match, cup.participant(match.home), cup.participant(match.away));
    }
    return builder.finish();
}

void TextReportBuilder::begin(const Tournament& cup) {
    out_.str({});
    out_ << toUtf8(stageName(cup.stage())) << "  •  сыграно " << cup.completed() << "/"
         << cup.matches().size() << "  •  голов " << cup.totalGoals()
         << "  •  очки " << cup.winPoints() << "/1/0\n"
         << "\nМесто   И   В   Н   П    Мячи   Очки   Участник (ID)\n";
}

void TextReportBuilder::addStanding(int position, const Standing& row) {
    const std::string goals = std::to_string(row.goalsFor) + ":" + std::to_string(row.goalsAgainst);
    out_ << std::setw(5) << position << std::setw(4) << row.played() << std::setw(4) << row.wins
         << std::setw(4) << row.draws << std::setw(4) << row.losses << std::setw(9) << goals
         << std::setw(7) << row.points << "   " << toUtf8(row.participant.name)
         << " (" << row.participant.id << ")\n";
}

void TextReportBuilder::beginSchedule() {
    out_ << "\nМатчи\n";
}

void TextReportBuilder::addMatch(const Match& match, const Participant& home, const Participant& away) {
    out_ << "#" << match.id << "  Тур " << match.round << "   " << toUtf8(home.name) << "  ";
    if (match.score) out_ << *match.score;
    else out_ << "—";
    out_ << "  " << toUtf8(away.name) << "   " << matchTime(match) << '\n';
}

std::string TextReportBuilder::finish() { return out_.str(); }

void HtmlReportBuilder::begin(const Tournament& cup) {
    out_.str({});
    out_ << R"html(<!doctype html>
<html lang="ru"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Турнирный штаб · Протокол</title>
<style>
*{box-sizing:border-box}body{margin:0 max(0px, calc((100% - 1000px) / 2));max-width:1000px;padding:4vw 3vw 60px;
color:#172e3b;background:#f3f6f7;font:16px/1.45 system-ui,sans-serif}
header{background:#113443;color:white;border-radius:16px;padding:28px 32px}
b{color:#8de9cc;font-size:13px;letter-spacing:2px}
h1{font-size:clamp(24px,4vw,36px);margin:10px 0 16px}header p{color:#d8e6ed;margin:0}
h2{font-size:21px;margin:32px 0 12px}section{overflow-x:scroll;border-radius:12px;background:white}
table{width:100%;border-collapse:collapse;font-variant-numeric:tabular-nums}
td,th{padding:12px;text-align:center;border-bottom:1px solid #e4ebee;white-space:nowrap}
th,footer{font-size:13px;color:#516674}footer{margin-top:12px}
td:nth-child(2),th:nth-child(2){text-align:left}
#rating td:last-child,#games td:nth-child(3){font-weight:700;color:#00674f}
#rating tbody tr:first-child{background:#dcf6ed}
#games td:nth-child(2),#games th:nth-child(2){text-align:right;width:30%}
#games td:nth-child(4),#games th:nth-child(4){text-align:left;width:30%}
@media print{body{background:white;padding:0;font-size:10pt}header{padding:0}
header,header p,b{color:#153743;background:white}section{overflow:visible}
td,th{padding:5px;white-space:normal;overflow-wrap:anywhere}tr{break-inside:avoid}
h2{break-after:avoid}}
</style></head><body>
<header><b>ТУРНИРНЫЙ ШТАБ</b><h1>)html"
         << toUtf8(stageName(cup.stage())) << "</h1><p>Сыграно " << cup.completed() << " из "
         << cup.matches().size() << " &nbsp; · &nbsp; Голов " << cup.totalGoals()
         << " &nbsp; · &nbsp; Очки " << cup.winPoints() << " / 1 / 0</p></header>"
         << "<h2>Турнирная таблица</h2><section><table id=\"rating\"><thead><tr>"
         << "<th>Место</th><th>Участник</th><th>И</th><th>В</th><th>Н</th><th>П</th>"
         << "<th>Мячи</th><th>Разница</th><th>Очки</th></tr></thead><tbody>\n";
}

void HtmlReportBuilder::addStanding(int position, const Standing& row) {
    out_ << "<tr><td>" << position << "</td><td>" << escape(row.participant.name)
         << "</td><td>" << row.played() << "</td><td>" << row.wins << "</td><td>" << row.draws
         << "</td><td>" << row.losses << "</td><td>" << row.goalsFor << ":" << row.goalsAgainst
         << "</td><td>" << row.difference() << "</td><td>" << row.points << "</td></tr>\n";
}

void HtmlReportBuilder::beginSchedule() {
    out_ << "</tbody></table></section><footer>При равенстве очков учитываются разница мячей, "
         << "забитые мячи и порядок регистрации.</footer>"
         << "<h2>Расписание и результаты</h2><section><table id=\"games\"><thead><tr>"
         << "<th>Тур</th><th>Хозяева</th><th>Счёт</th><th>Гости</th><th>Дата и время</th>"
         << "</tr></thead><tbody>\n";
}

void HtmlReportBuilder::addMatch(const Match& match, const Participant& home, const Participant& away) {
    out_ << "<tr><td>" << match.round << "</td><td>" << escape(home.name) << "</td><td>";
    if (match.score) out_ << *match.score;
    else out_ << "—";
    out_ << "</td><td>" << escape(away.name) << "</td><td>" << matchTime(match) << "</td></tr>\n";
}

std::string HtmlReportBuilder::finish() {
    out_ << "</tbody></table></section></body></html>\n";
    return out_.str();
}

void exportHtml(const Tournament& cup, const std::filesystem::path& path) {
    HtmlReportBuilder builder;
    const std::string html = buildReport(cup, builder);
    std::ofstream file(path, std::ios::binary);
    file << html;
    file.close();
    if (!file) throw StorageError(L"Не удалось записать протокол.");
}

} // namespace tournament
