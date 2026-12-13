#pragma once

#include "match.h"
#include <memory>
#include <utility>

namespace tournament {

enum class RuleKind { ThreePoints, TwoPoints };

class ScoringRules {
public:
    virtual ~ScoringRules() = default;
    std::pair<int, int> points(const Score& score) const;
    virtual int winPoints() const noexcept = 0;
protected:
    ScoringRules() = default;
};

/// factory for scoring rules
class TournamentFormat {
public:
    virtual ~TournamentFormat() = default;
    std::shared_ptr<const ScoringRules> create() const;
    static std::unique_ptr<TournamentFormat> select(RuleKind kind);
protected:
    virtual std::unique_ptr<const ScoringRules> makeRules() const = 0;
};

} // namespace tournament
