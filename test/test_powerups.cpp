#include "TestHarness.h"

#include "game/PowerUpManager.h"
#include "physics/CoasterPhysics.h"
#include "physics/TrackSegment.h"
#include "physics/Train.h"
#include "track/TrackElements.h"

using namespace rr99;

namespace {

constexpr float kDt = 1.0f / 60.0f;

void setSpeed(Train& train, float speed) {
    for (int i = 0; i < train.getCarCount(); ++i) {
        train.getCar(i).speed = speed;
    }
}

float frontSpeed(const Train& train) {
    return train.getCar(0).speed;
}

} // namespace

RR99_TEST(activating_a_power_up_stores_its_type_and_duration) {
    PowerUpManager manager;
    manager.activate(PowerUpType::Magnet);

    CHECK(manager.isActive());
    CHECK(manager.getActiveType() == PowerUpType::Magnet);
    CHECK_NEAR(manager.getTotalDuration(), TrackElements::getPowerUpDuration(PowerUpType::Magnet), 0.001);
    CHECK_NEAR(manager.getRemainingTime(), 6.0f, 0.001);
}

RR99_TEST(only_one_power_up_can_be_active_at_a_time) {
    PowerUpManager manager;
    manager.activate(PowerUpType::NitroBoost);
    manager.activate(PowerUpType::Wings);

    CHECK(manager.getActiveType() == PowerUpType::Wings);
    CHECK(manager.isWingsActive());
    CHECK(!manager.isNitroActive());
}

RR99_TEST(a_power_up_expires_when_its_time_is_up) {
    PowerUpManager manager;
    Train train(TrainType::Medium);
    CoasterPhysics physics;

    manager.activate(PowerUpType::StickyWheels);
    CHECK(manager.isStickyWheelsActive());

    for (int i = 0; i < 5 * 60; ++i) {
        manager.update(kDt, train, physics);
    }

    CHECK(!manager.isActive());
    CHECK(!manager.isStickyWheelsActive());
    CHECK(manager.getRemainingTime() <= 0.0f);
}

RR99_TEST(an_inactive_manager_leaves_the_train_alone) {
    PowerUpManager manager;
    Train train(TrainType::Medium);
    CoasterPhysics physics;

    setSpeed(train, 25.0f);
    manager.update(kDt, train, physics);

    CHECK_NEAR(frontSpeed(train), 25.0f, 0.001);
}

RR99_TEST(power_ups_other_than_nitro_do_not_touch_the_train) {
    const PowerUpType types[] = { PowerUpType::StickyWheels, PowerUpType::Wings, PowerUpType::Magnet, PowerUpType::SlowMotion };

    for (auto type : types) {
        PowerUpManager manager;
        Train train(TrainType::Medium);
        CoasterPhysics physics;

        setSpeed(train, 25.0f);
        manager.activate(type);
        for (int i = 0; i < 10; ++i) {
            manager.update(kDt, train, physics);
        }

        CHECK_NEAR(frontSpeed(train), 25.0f, 0.001);
    }
}

RR99_TEST(nitro_kicks_the_train_once_when_it_is_collected) {
    PowerUpManager manager;
    Train train(TrainType::Medium);
    CoasterPhysics physics;

    setSpeed(train, 10.0f);
    manager.activate(PowerUpType::NitroBoost);
    manager.update(kDt, train, physics);

    CHECK_NEAR(frontSpeed(train), 10.0f + CoasterPhysics::NITRO_IMPULSE, 0.001);
    CHECK(manager.isNitroActive());
}

RR99_TEST(nitro_does_not_repeat_its_kick_every_frame) {
    PowerUpManager manager;
    Train train(TrainType::Medium);
    CoasterPhysics physics;

    setSpeed(train, 10.0f);
    manager.activate(PowerUpType::NitroBoost);
    manager.update(kDt, train, physics);
    const float afterBurst = frontSpeed(train);

    // The sustained boost is CoasterPhysics::tick's job, so holding the power-up
    // must not keep re-applying the impulse.
    for (int i = 0; i < 30; ++i) {
        manager.update(kDt, train, physics);
    }

    CHECK_NEAR(frontSpeed(train), afterBurst, 0.001);
}

RR99_TEST(nitro_kicks_again_when_it_is_collected_a_second_time) {
    PowerUpManager manager;
    Train train(TrainType::Medium);
    CoasterPhysics physics;

    setSpeed(train, 10.0f);
    manager.activate(PowerUpType::NitroBoost);
    manager.update(kDt, train, physics);
    const float afterFirst = frontSpeed(train);

    manager.deactivate();
    CHECK(!manager.isActive());

    manager.activate(PowerUpType::NitroBoost);
    manager.update(kDt, train, physics);

    CHECK_NEAR(frontSpeed(train), afterFirst + CoasterPhysics::NITRO_IMPULSE, 0.001);
}

RR99_TEST(nitro_kick_respects_the_speed_ceiling) {
    PowerUpManager manager;
    Train train(TrainType::Medium);
    CoasterPhysics physics;

    setSpeed(train, train.getProperties().maxSpeed);
    manager.activate(PowerUpType::NitroBoost);
    manager.update(kDt, train, physics);

    const float ceiling = train.getProperties().maxSpeed * CoasterPhysics::NITRO_SPEED_CAP;
    CHECK_NEAR(frontSpeed(train), ceiling, 0.01);
}

RR99_TEST(reset_clears_the_active_power_up) {
    PowerUpManager manager;
    Train train(TrainType::Medium);
    CoasterPhysics physics;

    manager.activate(PowerUpType::SlowMotion);
    manager.reset();

    CHECK(!manager.isActive());
    CHECK_NEAR(manager.getRemainingTime(), 0.0f, 0.001);

    setSpeed(train, 10.0f);
    manager.update(kDt, train, physics);
    CHECK_NEAR(frontSpeed(train), 10.0f, 0.001);
}
