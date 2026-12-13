#include "cup.h"
#include <algorithm>

namespace tournament {

void Tournament::generateSchedule() {
    if (!matches_.empty()) {
        throw StateError(L"расписание уже составлено.");
    }
    if (participants_.size() < 2) {
        throw StateError(L"для расписания нужны хотя бы два участника.");
    }
    // keep registration indices stable
    const auto n = participants_.size();
    std::vector<std::size_t> slots;
    for (std::size_t i = 0; i < n; ++i) slots.push_back(i);
    if (slots.size() % 2 != 0) {
        slots.push_back(n); // bye slot
    }

    std::vector<Match> schedule;
    schedule.reserve(n * (n - 1) / 2);
    const auto count = slots.size();
    Id nextMatchId = 1;
    for (std::size_t round = 0; round < count - 1; ++round) {
        for (std::size_t i = 0; i < count / 2; ++i) {
            auto home = slots[i];
            auto away = slots[count - 1 - i];
            if (home == n || away == n) {
                continue;
            }
            // the next half of the circle plays away
            // opposite slots favor the lower index
            const auto distance = (away + n - home) % n;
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

} // namespace tournament
