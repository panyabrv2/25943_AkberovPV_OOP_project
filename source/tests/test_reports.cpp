#include "checks.h"
#include "report.h"

namespace checks {
const std::vector<Case> reports{
    {"report.escape", [] {
        auto cup = demo();
        cup.renameParticipant(1, L"<Север> & Юг");
        HtmlReportBuilder builder;
        const auto html = buildReport(cup, builder);
        require(html.find("&lt;Север&gt; &amp; Юг") != std::string::npos, "markup");
        require(html.find("<Север>") == std::string::npos, "unescaped name");
    }},
    {"report.snapshot", [] {
        auto cup = demo();
        TextReportBuilder builder;
        const auto before = buildReport(cup, builder);
        cup.clearResult(1);
        const auto after = buildReport(cup, builder);
        require(before.find("3/10") != std::string::npos && after.find("3/10") == std::string::npos, "reuse");
        require(after.find("21.12.2026 18:30") != std::string::npos, "Russian date");
    }}
};
} // namespace checks
