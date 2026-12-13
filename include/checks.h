#pragma once

#include "tournament.h"
#include <stdexcept>
#include <vector>

namespace checks {
using namespace tournament;

inline void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Expected = Error, class Action>
void rejects(Action action) {
    try {
        action();
    } catch (const Expected&) {
        return;
    }
    throw std::runtime_error("expected an exception");
}

inline Tournament scheduled(int count) {
    Tournament cup;
    for (int i = 1; i <= count; ++i) cup.addParticipant(std::to_wstring(i));
    cup.generateSchedule();
    return cup;
}

struct Case {
    const char* name;
    void (*run)();
};

extern const std::vector<Case> registration, matches, standings, storage, reports;
} // namespace checks
