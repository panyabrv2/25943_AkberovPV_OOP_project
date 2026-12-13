#include "standings.h"
#include <algorithm>
#include <map>
#include <tuple>

namespace tournament {

std::vector<Standing> rankParticipants(const std::vector<Participant>& participants,
                                       const std::vector<Match>& matches,
                                       const ScoringRules& rules) {
    std::map<Id, Standing> rows;
    for (const auto& player : participants) {
        rows.emplace(player.id, Standing{player});
    }
    for (const auto& match : matches) {
        if (!match.score) {
            continue;
        }
        const auto& score = *match.score;
        auto& home = rows.at(match.home);
        auto& away = rows.at(match.away);
        const auto [homePoints, awayPoints] = rules.points(score);
        home.points += homePoints;
        away.points += awayPoints;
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
    for (auto& [id, row] : rows) {
        result.push_back(std::move(row));
    }
    std::sort(result.begin(), result.end(), [](const Standing& a, const Standing& b) {
        const auto rank = [](const Standing& row) {
            return std::tuple{-row.points, -row.difference(), -row.goalsFor, row.participant.id};
        };
        return rank(a) < rank(b);
    });
    return result;
}

} // namespace tournament
