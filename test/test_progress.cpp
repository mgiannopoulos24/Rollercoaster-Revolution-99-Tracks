#include "DatabaseFixture.h"
#include "TestHarness.h"

#include "game/ProgressManager.h"

using namespace rr99;

namespace {

// Each test starts from an empty progress table so ordering never matters.
void resetProgress() {
    rr99test::ensureDatabase();
    DatabaseManager::instance().execute("DELETE FROM levels");
}

ProgressManager loadedProgress() {
    ProgressManager manager;
    manager.load();
    return manager;
}

} // namespace

RR99_TEST(a_new_player_can_only_play_the_first_level) {
    resetProgress();

    auto progress = loadedProgress();

    CHECK(progress.isLevelUnlocked(0));
    CHECK(!progress.isLevelUnlocked(1));
    CHECK_EQ(progress.getUnlockedLevels(), 1);
    CHECK_EQ(progress.getLevelScore(0), 0);
    CHECK_EQ(progress.getLevelStars(0), 0);
    CHECK_EQ(progress.getLevelTokens(0), 0);
}

RR99_TEST(completing_a_level_unlocks_the_next_one) {
    resetProgress();

    ProgressManager session;
    session.setLevelScore(0, 2000, 2, 5);

    auto progress = loadedProgress();

    CHECK(progress.isLevelUnlocked(0));
    CHECK(progress.isLevelUnlocked(1));
    CHECK(!progress.isLevelUnlocked(2));
    CHECK_EQ(progress.getUnlockedLevels(), 2);
    CHECK_EQ(progress.getLevelScore(0), 2000);
    CHECK_EQ(progress.getLevelStars(0), 2);
    CHECK_EQ(progress.getLevelTokens(0), 5);
}

RR99_TEST(progress_survives_several_completed_levels) {
    resetProgress();

    ProgressManager session;
    session.setLevelScore(0, 1500, 1, 4);
    session.setLevelScore(1, 2600, 2, 9);

    auto progress = loadedProgress();

    CHECK_EQ(progress.getUnlockedLevels(), 3);
    CHECK(progress.isLevelUnlocked(2));
    CHECK(!progress.isLevelUnlocked(3));
    CHECK_EQ(progress.getLevelScore(0), 1500);
    CHECK_EQ(progress.getLevelScore(1), 2600);
    CHECK_EQ(progress.getLevelTokens(1), 9);
}

RR99_TEST(records_are_written_immediately_without_an_explicit_save) {
    resetProgress();

    ProgressManager session;
    session.setLevelScore(3, 3300, 2, 6);
    // save() is intentionally not called: setLevelScore already hit the database.

    auto progress = loadedProgress();
    CHECK_EQ(progress.getLevelScore(3), 3300);
    CHECK_EQ(progress.getLevelStars(3), 2);
}

RR99_TEST(best_results_only_ever_improve) {
    resetProgress();

    ProgressManager session;
    session.setLevelScore(0, 1000, 1, 2);
    session.setLevelScore(0, 500, 3, 1);

    auto progress = loadedProgress();

    CHECK_EQ(progress.getLevelScore(0), 1000);
    CHECK_EQ(progress.getLevelStars(0), 3);
    CHECK_EQ(progress.getLevelTokens(0), 2);
}

RR99_TEST(a_run_without_stars_does_not_unlock_the_next_level) {
    resetProgress();

    ProgressManager session;
    session.setLevelScore(0, 120, 0, 1);

    auto progress = loadedProgress();

    CHECK_EQ(progress.getLevelScore(0), 120);
    CHECK_EQ(progress.getUnlockedLevels(), 1);
    CHECK(!progress.isLevelUnlocked(1));
}

RR99_TEST(unlocking_a_level_directly_opens_it_and_its_predecessors) {
    resetProgress();

    ProgressManager session;
    session.unlockLevel(5);

    CHECK(session.isLevelUnlocked(5));
    CHECK_EQ(session.getUnlockedLevels(), 6);
}

RR99_TEST(the_final_level_can_be_completed) {
    resetProgress();

    ProgressManager session;
    session.setLevelScore(98, 5200, 3, 30);

    auto progress = loadedProgress();

    CHECK_EQ(progress.getUnlockedLevels(), 99);
    CHECK(progress.isLevelUnlocked(98));
    CHECK_EQ(progress.getLevelStars(98), 3);
    CHECK_EQ(progress.getLevelTokens(98), 30);
}

RR99_TEST(out_of_range_levels_are_ignored_safely) {
    resetProgress();

    ProgressManager progress;
    progress.load();
    progress.setLevelScore(-1, 5000, 3, 10);
    progress.setLevelScore(99, 5000, 3, 10);
    progress.unlockLevel(-5);
    progress.unlockLevel(500);

    CHECK(!progress.isLevelUnlocked(-1));
    CHECK(!progress.isLevelUnlocked(99));
    CHECK_EQ(progress.getLevelScore(-1), 0);
    CHECK_EQ(progress.getLevelStars(150), 0);
    CHECK_EQ(progress.getLevelTokens(99), 0);
    CHECK_EQ(progress.getUnlockedLevels(), 1);
}
