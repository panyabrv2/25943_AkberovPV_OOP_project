#include "cup.h"

#include <gtest/gtest.h>

using namespace tournament;

class ScheduledTournament : public testing::Test {
protected:
    void SetUp() override {
        for (const auto* name : {L"Север", L"Метеор", L"Факел", L"Орбита"}) {
            cup.addParticipant(name);
        }
        cup.generateSchedule();
    }
    Tournament cup;
};

TEST_F(ScheduledTournament, CorrectedScoreReplacesPreviousResult) {
    const auto first = cup.matches().front();
    cup.setResult(first.id, 2, 1);
    ASSERT_EQ(cup.completed(), 1U);
    EXPECT_EQ(cup.standings().front().participant.id, first.home);
    EXPECT_EQ(cup.standings().front().points, 3);

    cup.setResult(first.id, Score(0, 3));
    EXPECT_EQ(cup.completed(), 1U);
    EXPECT_EQ(cup.standings().front().participant.id, first.away);
    EXPECT_EQ(cup.standings().front().difference(), 3);
}

TEST_F(ScheduledTournament, ChangingRulesRecalculatesSavedMatches) {
    cup.setResult(1, 1, 0);
    cup.setResult(2, 2, 2);
    cup.setRules(RuleKind::TwoPoints);
    const auto rows = cup.standings();
    ASSERT_EQ(rows.size(), 4U);
    EXPECT_EQ(rows[0].points, 2);
    EXPECT_EQ(rows[1].points, 1);
    EXPECT_EQ(rows[2].points, 1);
    EXPECT_EQ(rows[3].points, 0);
}

TEST_F(ScheduledTournament, RejectsInvalidScoreDateAndRosterChanges) {
    EXPECT_THROW(cup.setResult(1, -1, 3), Error);
    EXPECT_THROW(cup.setTime(1, L"2026-02-29 18:30"), Error);
    EXPECT_THROW(cup.setTime(1, L"2028-02-29 24:00"), Error);
    EXPECT_THROW(cup.removeParticipant(1), Error);
    EXPECT_NO_THROW(cup.setTime(1, L"2028-02-29 18:30"));
    EXPECT_NO_THROW(cup.renameParticipant(1, L"Новый Север"));
    EXPECT_EQ(cup.completed(), 0U);
}

TEST_F(ScheduledTournament, EqualPointsUseGoalDifferenceThenGoalsScored) {
    cup.setResult(1, 1, 0);
    cup.setResult(2, 3, 2);
    const auto first = cup.matches()[0];
    const auto second = cup.matches()[1];
    const auto rows = cup.standings();
    ASSERT_EQ(rows.size(), 4U);
    EXPECT_EQ(rows[0].participant.id, second.home);
    EXPECT_EQ(rows[1].participant.id, first.home);
}
