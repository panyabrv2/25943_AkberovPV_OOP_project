#include "report.h"
#include "text.h"

#include <fstream>
#include <iomanip>

namespace tournament {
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
    for (const auto& row : cup.standings()) builder.addStanding(position++, row);
    builder.beginSchedule();
    for (const auto& match : cup.matches()) {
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
    const auto goals = std::to_string(row.goalsFor) + ":" + std::to_string(row.goalsAgainst);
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
*{box-sizing:border-box}body{margin:0 auto;max-width:1000px;padding:4vw 3vw 60px;
color:#172e3b;background:#f3f6f7;font:16px/1.45 system-ui,sans-serif}
header{background:#113443;color:white;border-radius:16px;padding:28px 32px}
b{color:#8de9cc;font-size:13px;letter-spacing:2px}
h1{font-size:clamp(24px,4vw,36px);margin:10px 0 16px}header p{color:#d8e6ed;margin:0}
h2{font-size:21px;margin:32px 0 12px}section{overflow:auto;border-radius:12px;background:white}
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
    const auto html = buildReport(cup, builder);
    std::ofstream file(path, std::ios::binary);
    file << html;
    file.close();
    if (!file) throw StorageError(L"Не удалось записать протокол.");
}

} // namespace tournament
