#include "checks.h"
#include <set>

namespace checks {
void scheduleCheck() {
    for (int n = 2; n <= Tournament::maxParticipants; ++n) {
        const auto cup = scheduled(n);
        require(cup.matches().size() == static_cast<std::size_t>(n * (n - 1) / 2), "match count");
        require(cup.rounds() == (n % 2 == 0 ? n - 1 : n), "round count");
        std::set<std::pair<Id, Id>> pairs;
        std::vector<std::set<Id>> rounds(cup.rounds() + 1);
        std::vector<int> hosts(n + 1);
        for (const auto& match : cup.matches()) {
            ++hosts.at(match.home);
            require(pairs.emplace(std::min(match.home, match.away),
                                  std::max(match.home, match.away)).second, "repeated pair");
            auto& round = rounds.at(match.round);
            require(round.insert(match.home).second && round.insert(match.away).second,
                    "participant repeats within a round");
        }
        for (int i = 1; i <= n; ++i)
            require(hosts[i] >= (n - 1) / 2 && hosts[i] <= n / 2, "unbalanced home matches");
        for (int round = 1; round <= cup.rounds(); ++round) {
            require(rounds[round].size() == static_cast<std::size_t>(n - n % 2), "wrong number of byes");
        }
    }
}

const std::vector<Case> matches{
    {"schedule.all_sizes", scheduleCheck},
    {"match.score", [] {
        rejects<ValidationError>([] { parseScore(L"2", L""); });
        rejects<ValidationError>([] { parseScore(L"q", L"0"); });
        require(!parseScore(L"", L""), "missing score");
        require(parseScore(L"0", L"0")->home() == 0, "goalless draw");
        rejects<ValidationError>([] { Score(-1, 0); });
        rejects<ValidationError>([] { Score(1, 100); });
        auto cup = scheduled(2);
        cup.setResult(1, Score(99, 99));
        require(cup.totalGoals() == 198, "goals");
        rejects<NotFoundError>([&] { cup.setResult(2, 1, 1); });
    }},
    {"match.dates", [] {
        for (auto bad : {L"29.02.1900 15:00", L"31.04.2026 10:00", L"01.12.2026 24:00",
                         L"31.12.2026 23:60", L"2026-02-01 11:00", L"01.12.0000 11:00"})
            rejects<ValidationError>([&] { parseMatchTime(bad); });
        for (auto time : {L"", L"29.02.2000 00:00", L"29.02.2028 23:59"})
            require(displayMatchTime(parseMatchTime(time)) == time, "round trip");
    }},
    {"match.stages", [] {
        Tournament cup;
        require(cup.stage() == Stage::Registration, "registration");
        cup = scheduled(3);
        require(cup.stage() == Stage::Scheduled, "schedule");
        cup.setResult(1, 0, 0);
        require(cup.stage() == Stage::InProgress, "draw counts");
        cup.setResult(2, 1, 2);
        cup.setResult(3, 0, 1);
        require(cup.stage() == Stage::Finished, "finished");
        cup.clearResult(1);
        require(cup.stage() == Stage::InProgress, "reopened");
    }},
    {"match.reset", [] {
        auto cup = scheduled(2);
        cup.setTime(1, L"2026-12-21 17:00");
        cup.setResult(1, 1, 2);
        cup.clearResult(1);
        require(cup.completed() == 0 && cup.totalGoals() == 0, "score reset");
        require(cup.matches()[0].time == L"2026-12-21 17:00", "time reset");
    }}
};
} // namespace checks
