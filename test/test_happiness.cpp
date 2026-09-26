#include "TestHarness.h"

#include "game/HappinessSystem.h"

using namespace rr99;

namespace {

// A loop has the widest speed window in the game (25 - 70), which makes it the
// clearest segment for probing the happiness curve.
constexpr float kSegmentMin = 25.0f;
constexpr float kSegmentMax = 70.0f;
constexpr float kSweetSpot = (kSegmentMin + kSegmentMax) * 0.5f;
constexpr float kTolerance = (kSegmentMax - kSegmentMin) * 0.3f;

void tick(HappinessSystem& system, float speed, int times) {
    for (int i = 0; i < times; ++i) {
        system.update(speed, kSegmentMin, kSegmentMax);
    }
}

} // namespace

RR99_TEST(passengers_start_neutral) {
    HappinessSystem system;

    CHECK_NEAR(system.getHappiness(), 0.5f, 0.0001);
    CHECK(system.getLevel() == HappinessLevel::Neutral);
}

RR99_TEST(sweet_spot_speed_makes_passengers_happier) {
    HappinessSystem system;

    tick(system, kSweetSpot, 20);

    CHECK_NEAR(system.getHappiness(), 0.7f, 0.0001);
    CHECK(system.getLevel() == HappinessLevel::Happy);
}

RR99_TEST(off_centre_speed_improves_happiness_more_slowly) {
    HappinessSystem centred;
    HappinessSystem offCentre;

    tick(centred, kSweetSpot, 20);
    tick(offCentre, kSegmentMin + 5.0f, 20);

    CHECK_NEAR(centred.getHappiness(), 0.7f, 0.0001);
    CHECK_NEAR(offCentre.getHappiness(), 0.6f, 0.0001);
    CHECK(centred.getHappiness() > offCentre.getHappiness());
}

RR99_TEST(a_stalled_train_leaves_passengers_bored) {
    HappinessSystem system;

    tick(system, 0.0f, 10);

    CHECK_NEAR(system.getHappiness(), 0.3f, 0.0001);
    CHECK(system.getLevel() == HappinessLevel::Bored);
}

RR99_TEST(overspeeding_hurts_happiness_faster_than_going_too_slow) {
    HappinessSystem tooFast;
    HappinessSystem tooSlow;

    tick(tooFast, kSegmentMax + kTolerance + 10.0f, 5);
    tick(tooSlow, 0.0f, 5);

    CHECK_NEAR(tooFast.getHappiness(), 0.35f, 0.0001);
    CHECK_NEAR(tooSlow.getHappiness(), 0.4f, 0.0001);
    CHECK(tooFast.getHappiness() < tooSlow.getHappiness());
}

RR99_TEST(happiness_is_capped_at_one) {
    HappinessSystem system;

    tick(system, kSweetSpot, 200);

    CHECK_NEAR(system.getHappiness(), 1.0f, 0.0001);
    CHECK(system.getLevel() == HappinessLevel::Thrilled);
}

RR99_TEST(happiness_is_capped_at_zero) {
    HappinessSystem system;

    tick(system, 0.0f, 200);

    CHECK_NEAR(system.getHappiness(), 0.0f, 0.0001);
    CHECK(system.getLevel() == HappinessLevel::Miserable);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(system.getHappiness()), 0.5f, 0.0001);
}

RR99_TEST(happiness_levels_follow_their_bands) {
    HappinessSystem neutral;
    HappinessSystem happy;
    HappinessSystem thrilled;
    HappinessSystem bored;
    HappinessSystem miserable;

    tick(neutral, kSweetSpot, 1);
    tick(happy, kSweetSpot, 20);
    tick(thrilled, kSweetSpot, 40);
    tick(bored, 0.0f, 10);
    tick(miserable, 0.0f, 25);

    CHECK(neutral.getLevel() == HappinessLevel::Neutral);
    CHECK(happy.getLevel() == HappinessLevel::Happy);
    CHECK(thrilled.getLevel() == HappinessLevel::Thrilled);
    CHECK(bored.getLevel() == HappinessLevel::Bored);
    CHECK(miserable.getLevel() == HappinessLevel::Miserable);
}

RR99_TEST(score_multiplier_steps_up_with_happiness) {
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.0f), 0.5f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.19f), 0.5f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.2f), 0.75f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.39f), 0.75f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.4f), 1.0f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.59f), 1.0f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.6f), 1.25f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.79f), 1.25f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(0.8f), 1.5f, 0.0001);
    CHECK_NEAR(HappinessSystem::getScoreMultiplier(1.0f), 1.5f, 0.0001);
}

RR99_TEST(level_names_are_human_readable) {
    CHECK_EQ(std::string(HappinessSystem::getLevelName(HappinessLevel::Miserable)), std::string("Miserable"));
    CHECK_EQ(std::string(HappinessSystem::getLevelName(HappinessLevel::Bored)), std::string("Bored"));
    CHECK_EQ(std::string(HappinessSystem::getLevelName(HappinessLevel::Neutral)), std::string("Neutral"));
    CHECK_EQ(std::string(HappinessSystem::getLevelName(HappinessLevel::Happy)), std::string("Happy"));
    CHECK_EQ(std::string(HappinessSystem::getLevelName(HappinessLevel::Thrilled)), std::string("Thrilled"));
}

RR99_TEST(reset_returns_to_neutral) {
    HappinessSystem system;

    tick(system, 0.0f, 50);
    CHECK(system.getHappiness() < 0.5f);

    system.reset();

    CHECK_NEAR(system.getHappiness(), 0.5f, 0.0001);
    CHECK(system.getLevel() == HappinessLevel::Neutral);
}

RR99_TEST(speeds_beyond_the_tolerance_band_reduce_happiness) {
    // The legal band is (min - tolerance, max + tolerance); outside it passengers suffer.
    HappinessSystem justTooSlow;
    HappinessSystem justTooFast;

    tick(justTooSlow, kSegmentMin - kTolerance - 0.5f, 5);
    tick(justTooFast, kSegmentMax + kTolerance + 0.5f, 5);

    CHECK_NEAR(justTooSlow.getHappiness(), 0.4f, 0.0001);
    CHECK_NEAR(justTooFast.getHappiness(), 0.35f, 0.0001);
}
