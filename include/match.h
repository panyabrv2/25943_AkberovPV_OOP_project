#pragma once

#include <iosfwd>
#include <optional>
#include <string>

namespace tournament {

using Id = int;

struct Participant {
    Id id;
    std::wstring name;
};

class Score {
public:
    static constexpr int maxGoals = 99;
    Score(int home, int away);
    int home() const noexcept { return home_; }
    int away() const noexcept { return away_; }
    friend std::ostream& operator<<(std::ostream& out, const Score& score);
private:
    int home_;
    int away_;
};

/// leave both scores blank to edit only the time
std::optional<Score> parseScore(const std::wstring& home, const std::wstring& away);

struct Match {
    Id id;
    int round;
    Id home;
    Id away;
    std::wstring time;
    std::optional<Score> score;
};

/// store yyyy-mm-dd, show dd.mm.yyyy
std::wstring parseMatchTime(const std::wstring& text);
std::wstring displayMatchTime(const std::wstring& iso);
void validateMatchTime(const std::wstring& iso);

} // namespace tournament
