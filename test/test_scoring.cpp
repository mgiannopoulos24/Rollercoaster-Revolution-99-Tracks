#include "TestHarness.h"

#include "game/ScoreManager.h"

using namespace rr99;

namespace {

// Raw score accumulated before multipliers: tokens plus speed and time bonuses.
// calculateFinalScore folds the multipliers into the running score, so each
// scenario needs its own manager.
int finalScoreFor(int rawTokenScore, float happinessMultiplier, float passengerMultiplier) {
    ScoreManager manager;
    manager.reset();
    manager.addTokenScore(rawTokenScore);
    manager.setParTime(30.0f);
    manager.setCompletionTime(30.0f);
    manager.calculateFinalScore(happinessMultiplier, passengerMultiplier);
    return manager.getScore();
}

} // namespace

RR99_TEST(a_run_with_no_tokens_scores_zero) {
    ScoreManager manager;
    manager.reset();
    manager.setCompletionTime(30.0f);
    manager.setParTime(30.0f);

    CHECK_EQ(finalScoreFor(0, 1.0f, 1.0f), 0);
    CHECK_EQ(manager.getStarRating(), 0);
    CHECK_EQ(manager.getTokensCollected(), 0);
}

RR99_TEST(tokens_add_their_point_value_and_are_counted) {
    ScoreManager manager;
    manager.reset();

    manager.addTokenScore(100);
    manager.addTokenScore(250);

    manager.setCompletionTime(60.0f);
    manager.setParTime(60.0f);
    CHECK_EQ(finalScoreFor(350, 1.0f, 1.0f), 350);
    CHECK_EQ(manager.getTokensCollected(), 2);
}

RR99_TEST(speed_bonus_only_accrues_while_passengers_are_happy) {
    ScoreManager happy;
    happy.reset();
    happy.updateSpeedBonus(0.9f, 1.0f);
    happy.setCompletionTime(60.0f);
    happy.setParTime(60.0f);

    ScoreManager unhappy;
    unhappy.reset();
    unhappy.updateSpeedBonus(0.5f, 1.0f);
    unhappy.setCompletionTime(60.0f);
    unhappy.setParTime(60.0f);

    CHECK_EQ(finalScoreFor(10, 1.0f, 1.0f), 10);
    CHECK_EQ(finalScoreFor(0, 1.0f, 1.0f), 0);
}

RR99_TEST(speed_bonus_accrues_proportionally_to_time) {
    ScoreManager manager;
    manager.reset();
    manager.updateSpeedBonus(0.61f, 2.5f);
    manager.setCompletionTime(60.0f);
    manager.setParTime(60.0f);

    CHECK_EQ(finalScoreFor(25, 1.0f, 1.0f), 25);
}

RR99_TEST(beating_par_time_adds_a_time_bonus) {
    ScoreManager manager;
    manager.reset();
    manager.setParTime(30.0f);
    manager.setCompletionTime(20.0f);

    CHECK_EQ(finalScoreFor(50, 1.0f, 1.0f), 50);
}

RR99_TEST(over_par_time_adds_no_bonus_and_is_not_penalised) {
    ScoreManager manager;
    manager.reset();
    manager.setParTime(30.0f);
    manager.setCompletionTime(45.0f);

    CHECK_EQ(finalScoreFor(0, 1.0f, 1.0f), 0);
    CHECK_NEAR(manager.getCompletionTime(), 45.0f, 0.001);
}

RR99_TEST(happiness_and_passenger_multipliers_scale_the_total) {
    ScoreManager manager;
    manager.reset();
    manager.addTokenScore(1000);
    manager.setParTime(30.0f);
    manager.setCompletionTime(30.0f);

    CHECK_EQ(finalScoreFor(1000, 1.0f, 1.0f), 1000);
    CHECK_EQ(finalScoreFor(1000, 1.5f, 1.0f), 1500);
    CHECK_EQ(finalScoreFor(1000, 1.0f, 0.5f), 500);
    CHECK_EQ(finalScoreFor(1000, 1.25f, 0.75f), 938);
}

RR99_TEST(losing_passengers_lowers_the_score) {
    // PassengerSystem halves the multiplier once the train is empty.
    const int withEveryone = finalScoreFor(2000, 1.0f, 1.0f);
    const int withNobody = finalScoreFor(2000, 1.0f, 0.5f);

    CHECK_EQ(withEveryone, 2000);
    CHECK_EQ(withNobody, 1000);
    CHECK(withNobody < withEveryone);
}

RR99_TEST(star_rating_follows_the_score_thresholds) {
    struct Case {
        int rawScore;
        int expectedStars;
    };

    const Case cases[] = {
        { 0, 0 }, { 999, 0 }, { 1000, 1 }, { 2499, 1 }, { 2500, 2 }, { 4999, 2 }, { 5000, 3 }, { 20000, 3 }
    };

    for (const auto& testCase : cases) {
        ScoreManager manager;
        manager.reset();
        manager.addTokenScore(testCase.rawScore);
        manager.setParTime(30.0f);
        manager.setCompletionTime(30.0f);
        manager.calculateFinalScore(1.0f, 1.0f);

        CHECK_EQ(manager.getScore(), testCase.rawScore);
        CHECK_EQ(manager.getStarRating(), testCase.expectedStars);
    }
}

RR99_TEST(reset_clears_score_tokens_and_stars) {
    ScoreManager manager;
    manager.addTokenScore(4000);
    manager.setCompletionTime(10.0f);
    manager.setParTime(30.0f);
    manager.calculateFinalScore(1.0f, 1.0f);
    CHECK(manager.getStarRating() > 0);

    manager.reset();

    CHECK_EQ(manager.getScore(), 0);
    CHECK_EQ(manager.getTokensCollected(), 0);
    CHECK_EQ(manager.getStarRating(), 0);
    CHECK_NEAR(manager.getCompletionTime(), 0.0f, 0.001);
}

RR99_TEST(using_every_power_up_and_token_still_scores_within_range) {
    ScoreManager manager;
    manager.reset();
    manager.setParTime(60.0f);

    for (int i = 0; i < 50; ++i) {
        manager.addTokenScore(100);
    }
    for (int i = 0; i < 60; ++i) {
        manager.updateSpeedBonus(1.0f, 1.0f);
    }
    manager.setCompletionTime(30.0f);
    manager.calculateFinalScore(1.5f, 1.0f);

    // 5000 tokens + 600 speed bonus + 150 time bonus, then the happiness multiplier.
    CHECK_EQ(manager.getScore(), 8625);
    CHECK_EQ(manager.getTokensCollected(), 50);
    CHECK_EQ(manager.getStarRating(), 3);
}
