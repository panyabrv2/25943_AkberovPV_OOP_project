#include "scoring.h"
#include "errors.h"

namespace tournament {

namespace {
template<int WinPoints>
class PointsRules final : public ScoringRules {
    int winPoints() const noexcept override { return WinPoints; }
};

template<class Rules>
class Format final : public TournamentFormat {
    std::unique_ptr<const ScoringRules> makeRules() const override {
        return std::make_unique<Rules>();
    }
};
} // namespace

std::pair<int, int> ScoringRules::points(const Score& score) const {
    if (score.home() == score.away()) {
        return {1, 1};
    }
    return score.home() > score.away() ? std::pair{winPoints(), 0} : std::pair{0, winPoints()};
}

std::shared_ptr<const ScoringRules> TournamentFormat::create() const {
    return makeRules();
}

std::unique_ptr<TournamentFormat> TournamentFormat::select(RuleKind kind) {
    switch (kind) {
        case RuleKind::ThreePoints: return std::make_unique<Format<PointsRules<3>>>();
        case RuleKind::TwoPoints: return std::make_unique<Format<PointsRules<2>>>();
    }
    throw ValidationError(L"неизвестная система начисления очков.");
}

} // namespace tournament
