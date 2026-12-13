#pragma once

#include "scoring.h"
#include <vector>

namespace tournament {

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

} // namespace tournament
