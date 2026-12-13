#include "checks.h"

namespace checks {
const std::vector<Case> standings{
    {"ranking.rules", [] {
        auto cup = scheduled(4);
        cup.setResult(1, 1, 0);
        cup.setResult(2, 2, 2);
        const auto original = cup;
        cup.setRules(RuleKind::TwoPoints);
        const auto rows = cup.standings();
        require(rows[0].points == 2 && rows[1].points == 1 && rows[2].points == 1 &&
                rows[3].points == 0, "rules");
        require(original.standings()[0].points == 3, "copy modified");
    }},
    {"ranking.correction", [] {
        auto cup = scheduled(2);
        cup.setResult(1, 0, 5);
        const auto first = cup.standings();
        cup.setResult(1, 3, 1);
        const auto second = cup.standings();
        require(first[0].participant.id != second[0].participant.id && cup.completed() == 1, "winner");
        require(second[0].wins == 1 && second[0].losses == 0 && second[0].difference() == 2, "stale result");
    }},
    {"ranking.difference", [] {
        auto cup = scheduled(4);
        cup.setResult(1, 4, 3);
        cup.setResult(2, 2, 0);
        require(cup.standings()[0].participant.id == cup.matches()[1].home, "goal difference");
    }},
    {"ranking.goals", [] {
        auto cup = scheduled(4);
        cup.setResult(1, 1, 0);
        cup.setResult(2, 3, 2);
        require(cup.standings()[0].participant.id == cup.matches()[1].home, "goals scored");
    }},
    {"ranking.order", [] {
        auto cup = scheduled(5);
        for (const auto& m : cup.matches()) cup.setResult(m.id, 0, 0);
        int expected = 1;
        for (const auto& r : cup.standings())
            require(r.participant.id == expected++ && r.points == 4 && r.draws == 4, "tie order");
    }}
};
} // namespace checks
