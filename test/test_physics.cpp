#include "TestHarness.h"

#include "physics/CoasterPhysics.h"
#include "physics/TrackSegment.h"
#include "physics/Train.h"

#include <cmath>

using namespace rr99;

namespace {

constexpr float kDt = 1.0f / 60.0f;

struct SegmentSpec {
    SegmentType type = SegmentType::Straight;
    float heightDelta = 0.0f;
    float length = 50.0f;
    float friction = 0.0f;
    float minSafe = 0.0f;
    float maxSafe = 1000.0f;
    float gForceMultiplier = 1.0f;
    CrashType crashType = CrashType::None;
};

TrackSegment makeSegment(const SegmentSpec& spec) {
    SegmentProperties props;
    props.heightDelta = spec.heightDelta;
    props.length = spec.length;
    props.frictionCoeff = spec.friction;
    props.minSafeSpeed = spec.minSafe;
    props.maxSafeSpeed = spec.maxSafe;
    props.gForceMultiplier = spec.gForceMultiplier;
    props.crashType = spec.crashType;
    return TrackSegment(spec.type, props);
}

void setSpeed(Train& train, float speed) {
    for (int i = 0; i < train.getCarCount(); ++i) {
        train.getCar(i).speed = speed;
    }
}

float frontSpeed(const Train& train) {
    return train.getCar(0).speed;
}

// Quadratic drag is always applied from the train's own properties, so tests that
// assert exact numbers switch it off through the public reset API.
Train makeTrain(TrainType type, bool withDrag = true) {
    Train train(type);
    if (!withDrag) {
        TrainProperties props = train.getProperties();
        props.drag = 0.0f;
        train.reset(props);
    }
    return train;
}

} // namespace

RR99_TEST(train_types_have_expected_pacing) {
    Train light(TrainType::Light);
    Train medium(TrainType::Medium);
    Train heavy(TrainType::Heavy);

    CHECK_EQ(light.getCarCount(), 3);
    CHECK_EQ(medium.getCarCount(), 4);
    CHECK_EQ(heavy.getCarCount(), 4);

    CHECK_NEAR(light.getProperties().mass, 0.5f, 0.001);
    CHECK_NEAR(medium.getProperties().mass, 1.0f, 0.001);
    CHECK_NEAR(heavy.getProperties().mass, 1.8f, 0.001);

    // Light trades stability for speed, heavy the other way around.
    CHECK(light.getProperties().acceleration > medium.getProperties().acceleration);
    CHECK(medium.getProperties().acceleration > heavy.getProperties().acceleration);
    CHECK(light.getProperties().maxSpeed > medium.getProperties().maxSpeed);
    CHECK(medium.getProperties().maxSpeed > heavy.getProperties().maxSpeed);
    CHECK(light.getProperties().grip < medium.getProperties().grip);
    CHECK(medium.getProperties().grip < heavy.getProperties().grip);

    CHECK_EQ(light.getTotalPassengers(), 6);
    CHECK_EQ(medium.getTotalPassengers(), 8);
    CHECK_EQ(heavy.getTotalPassengers(), 12);
}

RR99_TEST(cars_start_ordered_and_spaced) {
    Train train(TrainType::Medium);
    CHECK_EQ(train.getCarCount(), 4);

    for (int i = 1; i < train.getCarCount(); ++i) {
        const float gap = train.getCar(i - 1).trackPosition - train.getCar(i).trackPosition;
        CHECK_NEAR(gap, CoasterPhysics::CAR_SPACING, 0.001);
    }
}

RR99_TEST(tick_advances_cars_and_preserves_spacing) {
    Train train = makeTrain(TrainType::Medium, false);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    setSpeed(train, 20.0f);
    for (int i = 0; i < 30; ++i) {
        physics.tick(train, segment, kDt, false, false, false);
    }

    CHECK_NEAR(train.getCar(0).trackPosition, 20.0f * kDt * 30.0f, 0.01);
    for (int i = 1; i < train.getCarCount(); ++i) {
        const float gap = train.getCar(i - 1).trackPosition - train.getCar(i).trackPosition;
        CHECK_NEAR(gap, CoasterPhysics::CAR_SPACING, 0.001);
    }
}

RR99_TEST(slower_cars_cannot_pass_slower_leading_cars) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    // Rear car is much faster: the distance constraint must hold it back.
    setSpeed(train, 20.0f);
    train.getCar(3).speed = 60.0f;
    physics.tick(train, segment, kDt, false, false, false);

    CHECK(train.getCar(3).trackPosition <= train.getCar(2).trackPosition - CoasterPhysics::CAR_SPACING + 0.001f);
    CHECK(train.getCar(3).trackPosition < train.getCar(0).trackPosition);
}

RR99_TEST(acceleration_scales_with_train_type) {
    CoasterPhysics physics;
    auto segment = makeSegment({});

    Train light = makeTrain(TrainType::Light, false);
    Train heavy = makeTrain(TrainType::Heavy, false);
    physics.tick(light, segment, 0.1f, true, false, false);
    physics.tick(heavy, segment, 0.1f, true, false, false);

    CHECK_NEAR(frontSpeed(light), light.getProperties().acceleration * 0.1f, 0.001);
    CHECK_NEAR(frontSpeed(heavy), heavy.getProperties().acceleration * 0.1f, 0.001);
    CHECK(frontSpeed(light) > frontSpeed(heavy));
}

RR99_TEST(braking_never_drives_speed_negative) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    setSpeed(train, 1.0f);
    for (int i = 0; i < 60; ++i) {
        physics.tick(train, segment, kDt, false, true, false);
    }

    CHECK_EQ(frontSpeed(train), 0.0f);
    CHECK(!train.isAnyDerailed());
}

RR99_TEST(speed_is_capped_at_train_maximum) {
    Train train = makeTrain(TrainType::Medium, false);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    for (int i = 0; i < 600; ++i) {
        physics.tick(train, segment, kDt, true, false, false);
    }

    CHECK_NEAR(frontSpeed(train), train.getProperties().maxSpeed, 0.001);
}

RR99_TEST(gravity_accelerates_on_a_drop_and_decelerates_on_a_climb) {
    CoasterPhysics physics;

    auto drop = makeSegment({ .type = SegmentType::Drop, .heightDelta = -30.0f });
    auto climb = makeSegment({ .type = SegmentType::Loop, .heightDelta = 60.0f });

    Train dropping = makeTrain(TrainType::Medium, false);
    Train climbing = makeTrain(TrainType::Medium, false);
    setSpeed(dropping, 10.0f);
    setSpeed(climbing, 10.0f);

    physics.tick(dropping, drop, kDt, false, false, false);
    physics.tick(climbing, climb, kDt, false, false, false);

    CHECK_NEAR(dropping.getCar(0).speed - 10.0f, CoasterPhysics::GRAVITY * kDt, 0.001);
    CHECK_NEAR(climbing.getCar(0).speed - 10.0f, -CoasterPhysics::GRAVITY * kDt, 0.001);
}

RR99_TEST(gravity_acceleration_is_mass_independent) {
    CoasterPhysics physics;
    auto drop = makeSegment({ .type = SegmentType::Drop, .heightDelta = -25.0f });

    Train light = makeTrain(TrainType::Light, false);
    Train heavy = makeTrain(TrainType::Heavy, false);
    setSpeed(light, 30.0f);
    setSpeed(heavy, 30.0f);

    physics.tick(light, drop, kDt, false, false, false);
    physics.tick(heavy, drop, kDt, false, false, false);

    CHECK_NEAR(light.getCar(0).speed, heavy.getCar(0).speed, 0.001);
}

RR99_TEST(drag_slows_the_train_quadratically) {
    CoasterPhysics physics;
    // A segment with no friction falls back to the train's own drag coefficient.
    auto frictionless = makeSegment({ .friction = 0.0f });

    Train light = makeTrain(TrainType::Light);
    Train heavy = makeTrain(TrainType::Heavy);
    setSpeed(light, 40.0f);
    setSpeed(heavy, 40.0f);

    physics.tick(light, frictionless, 0.1f, false, false, false);
    physics.tick(heavy, frictionless, 0.1f, false, false, false);

    // Loss is drag * v^2 * dt: 0.015 * 1600 * 0.1 = 2.4 and 0.024 * 1600 * 0.1 = 3.84.
    CHECK_NEAR(frontSpeed(light), 37.6f, 0.001);
    CHECK_NEAR(frontSpeed(heavy), 36.16f, 0.001);
    CHECK(frontSpeed(heavy) < frontSpeed(light));
}

RR99_TEST(track_friction_is_what_slows_a_train_down) {
    CoasterPhysics physics;
    auto straight = makeSegment({ .type = SegmentType::Straight, .friction = 0.005f });
    auto loop = makeSegment({ .type = SegmentType::Loop, .friction = 0.010f });
    auto waterSplash = makeSegment({ .type = SegmentType::WaterSplash, .friction = 0.045f });

    Train onStraight = makeTrain(TrainType::Medium);
    Train onLoop = makeTrain(TrainType::Medium);
    Train inWater = makeTrain(TrainType::Medium);
    setSpeed(onStraight, 40.0f);
    setSpeed(onLoop, 40.0f);
    setSpeed(inWater, 40.0f);

    physics.tick(onStraight, straight, 0.1f, false, false, false);
    physics.tick(onLoop, loop, 0.1f, false, false, false);
    physics.tick(inWater, waterSplash, 0.1f, false, false, false);

    // 0.005 * 1600 * 0.1 = 0.8, 0.01 * 1600 * 0.1 = 1.6, 0.045 * 1600 * 0.1 = 7.2
    CHECK_NEAR(frontSpeed(onStraight), 39.2f, 0.001);
    CHECK_NEAR(frontSpeed(onLoop), 38.4f, 0.001);
    CHECK_NEAR(frontSpeed(inWater), 32.8f, 0.001);
    CHECK(frontSpeed(onStraight) > frontSpeed(onLoop));
    CHECK(frontSpeed(onLoop) > frontSpeed(inWater));
}

RR99_TEST(the_drag_coefficient_scales_with_the_train) {
    auto straight = makeSegment({ .type = SegmentType::Straight, .friction = 0.005f });
    auto noFriction = makeSegment({ .friction = 0.0f });

    Train light = makeTrain(TrainType::Light);
    Train medium = makeTrain(TrainType::Medium);
    Train heavy = makeTrain(TrainType::Heavy);

    // A reference train (drag 0.02) feels exactly the friction its segment declares.
    CHECK_NEAR(CoasterPhysics::getDragCoefficient(medium, straight), 0.005f, 0.00001);
    CHECK_NEAR(CoasterPhysics::getDragCoefficient(light, straight), 0.00375f, 0.00001);
    CHECK_NEAR(CoasterPhysics::getDragCoefficient(heavy, straight), 0.006f, 0.00001);

    CHECK(CoasterPhysics::getDragCoefficient(medium, straight) < CoasterPhysics::getDragCoefficient(heavy, straight));
    CHECK(CoasterPhysics::getDragCoefficient(medium, straight) > CoasterPhysics::getDragCoefficient(light, straight));

    // No track friction means the train's own drag is all that is left.
    CHECK_NEAR(CoasterPhysics::getDragCoefficient(light, noFriction), light.getProperties().drag, 0.00001);
    CHECK_NEAR(CoasterPhysics::getDragCoefficient(heavy, noFriction), heavy.getProperties().drag, 0.00001);
}

RR99_TEST(drag_brings_the_train_to_a_terminal_speed) {
    CoasterPhysics physics;
    auto frictionless = makeSegment({ .friction = 0.0f });

    Train train = makeTrain(TrainType::Medium);
    for (int i = 0; i < 3000; ++i) {
        physics.tick(train, frictionless, kDt, true, false, false);
    }

    // Acceleration and quadratic drag balance out at sqrt(acceleration / drag),
    // measured after the acceleration step, so the train settles just below it.
    const float terminal = std::sqrt(train.getProperties().acceleration / train.getProperties().drag) -
        train.getProperties().acceleration * kDt;
    CHECK_NEAR(frontSpeed(train), terminal, 0.05);
    CHECK(frontSpeed(train) < train.getProperties().maxSpeed);
}

RR99_TEST(every_train_can_reach_its_maximum_speed_on_a_long_drop) {
    // maxSpeed is a safety cap rather than the speed a train normally settles at.
    const TrainType types[] = { TrainType::Light, TrainType::Medium, TrainType::Heavy };

    for (auto type : types) {
        Train train = makeTrain(type);
        CoasterPhysics physics;
        auto drop = makeSegment({ .type = SegmentType::Drop, .heightDelta = -400.0f, .length = 400.0f, .friction = 0.003f });

        for (int i = 0; i < 3000; ++i) {
            physics.tick(train, drop, kDt, true, false, false);
        }

        CHECK_NEAR(frontSpeed(train), train.getProperties().maxSpeed, 0.01);
    }
}

RR99_TEST(nitro_boost_adds_an_impulse_to_every_attached_car) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    setSpeed(train, 10.0f);

    physics.applyNitroBoost(train);

    for (int i = 0; i < train.getCarCount(); ++i) {
        CHECK_NEAR(train.getCar(i).speed, 10.0f + CoasterPhysics::NITRO_IMPULSE, 0.001);
    }
}

RR99_TEST(nitro_boost_is_capped_above_the_train_maximum) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    setSpeed(train, train.getProperties().maxSpeed);

    physics.applyNitroBoost(train);

    const float cap = train.getProperties().maxSpeed * 1.3f;
    CHECK_NEAR(frontSpeed(train), cap, 0.01);
    CHECK(frontSpeed(train) > train.getProperties().maxSpeed);
}

RR99_TEST(active_nitro_adds_speed_every_tick) {
    Train train = makeTrain(TrainType::Medium);
    CoasterPhysics physics;
    auto segment = makeSegment({});
    setSpeed(train, 0.0f);

    physics.tick(train, segment, 0.1f, false, false, true);

    CHECK_NEAR(frontSpeed(train), CoasterPhysics::NITRO_IMPULSE * 0.1f, 0.001);
}

RR99_TEST(nitro_is_not_thrown_away_by_the_speed_cap) {
    // The cap is applied after nitro, so a boost survives the tick it was given in
    // and keeps the train above its own maximum speed for as long as it lasts.
    Train train = makeTrain(TrainType::Medium, false);
    CoasterPhysics physics;
    auto segment = makeSegment({});
    const float maxSpeed = train.getProperties().maxSpeed;

    setSpeed(train, maxSpeed);
    physics.tick(train, segment, kDt, false, false, true);
    const float boosted = frontSpeed(train);
    CHECK(boosted > maxSpeed);
    CHECK_NEAR(boosted, std::min(maxSpeed + CoasterPhysics::NITRO_IMPULSE * kDt, maxSpeed * CoasterPhysics::NITRO_SPEED_CAP), 0.001);

    // Without nitro the same tick is pulled straight back to the maximum.
    setSpeed(train, maxSpeed);
    physics.tick(train, segment, kDt, false, false, false);
    CHECK_NEAR(frontSpeed(train), maxSpeed, 0.001);
}

RR99_TEST(nitro_speed_is_capped_by_the_nitro_ceiling) {
    Train train = makeTrain(TrainType::Medium, false);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    for (int i = 0; i < 600; ++i) {
        physics.tick(train, segment, kDt, true, false, true);
    }

    CHECK_NEAR(frontSpeed(train), train.getProperties().maxSpeed * CoasterPhysics::NITRO_SPEED_CAP, 0.01);
}

RR99_TEST(derailed_cars_stop_being_simulated) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    setSpeed(train, 20.0f);
    train.getCar(1).derailed = true;
    const float strandedPosition = train.getCar(1).trackPosition;
    const float strandedSpeed = train.getCar(1).speed;

    for (int i = 0; i < 10; ++i) {
        physics.tick(train, segment, kDt, true, false, false);
    }

    CHECK_EQ(train.getCar(1).trackPosition, strandedPosition);
    CHECK_EQ(train.getCar(1).speed, strandedSpeed);
    CHECK(train.getCar(0).trackPosition > 0.0f);
    CHECK(!train.isFullyDerailed());
}

RR99_TEST(overspeeding_a_curve_derails_the_train) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto curve = makeSegment({ .type = SegmentType::Curve, .minSafe = 5.0f, .maxSafe = 60.0f, .crashType = CrashType::Derailment });

    setSpeed(train, 70.0f);
    physics.tick(train, curve, kDt, false, false, false);

    const auto result = physics.getLastResult();
    CHECK(train.isAnyDerailed());
    CHECK(result.crashed);
    CHECK(result.derailed);
    CHECK(!result.loopOvershoot);
}

RR99_TEST(underspeeding_a_curve_also_derails) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto curve = makeSegment({ .type = SegmentType::Curve, .minSafe = 5.0f, .maxSafe = 60.0f, .crashType = CrashType::Derailment });

    setSpeed(train, 2.0f);
    physics.tick(train, curve, kDt, false, false, false);

    CHECK(train.isAnyDerailed());
    CHECK(physics.getLastResult().crashed);
}

RR99_TEST(driving_a_curve_within_the_speed_window_is_safe) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto curve = makeSegment({ .type = SegmentType::Curve, .minSafe = 5.0f, .maxSafe = 60.0f, .crashType = CrashType::Derailment });

    setSpeed(train, 30.0f);
    for (int i = 0; i < 10; ++i) {
        physics.tick(train, curve, kDt, false, false, false);
    }

    CHECK(!train.isAnyDerailed());
    CHECK(!physics.getLastResult().crashed);
}

RR99_TEST(straight_segments_never_crash) {
    Train train(TrainType::Light);
    CoasterPhysics physics;
    auto straight = TrackSegment(SegmentType::Straight, TrackSegment::getDefaultProperties(SegmentType::Straight));

    for (int i = 0; i < 120; ++i) {
        physics.tick(train, straight, kDt, true, false, false);
    }

    CHECK(!train.isAnyDerailed());
    CHECK(!physics.getLastResult().crashed);
    CHECK(!physics.getLastResult().passengerEjected);
}

RR99_TEST(climbing_a_loop_too_slowly_is_a_loop_overshoot) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto loop = makeSegment({ .type = SegmentType::Loop, .heightDelta = 60.0f, .minSafe = 25.0f, .maxSafe = 70.0f, .crashType = CrashType::LoopOvershoot });

    setSpeed(train, 10.0f);
    physics.tick(train, loop, kDt, false, false, false);

    const auto result = physics.getLastResult();
    CHECK(result.crashed);
    CHECK(result.loopOvershoot);
    CHECK(!result.fallingTrackFailed);
}

RR99_TEST(a_loop_above_its_minimum_speed_is_safe) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto loop = makeSegment({ .type = SegmentType::Loop, .minSafe = 25.0f, .maxSafe = 70.0f, .crashType = CrashType::LoopOvershoot });

    setSpeed(train, 30.0f);
    physics.tick(train, loop, kDt, false, false, false);

    CHECK(!train.isAnyDerailed());
    CHECK(!physics.getLastResult().crashed);
}

RR99_TEST(falling_track_fails_outside_its_speed_window) {
    CoasterPhysics physics;
    auto falling = makeSegment({ .type = SegmentType::FallingTrack, .minSafe = 10.0f, .maxSafe = 70.0f, .crashType = CrashType::FallingTrackFailure });

    Train tooSlow(TrainType::Medium);
    setSpeed(tooSlow, 5.0f);
    physics.tick(tooSlow, falling, kDt, false, false, false);
    CHECK(physics.getLastResult().fallingTrackFailed);

    Train tooFast(TrainType::Medium);
    setSpeed(tooFast, 90.0f);
    physics.tick(tooFast, falling, kDt, false, false, false);
    CHECK(physics.getLastResult().fallingTrackFailed);

    Train inWindow(TrainType::Medium);
    setSpeed(inWindow, 40.0f);
    physics.tick(inWindow, falling, kDt, false, false, false);
    CHECK(!physics.getLastResult().crashed);
    CHECK(!inWindow.isAnyDerailed());
}

RR99_TEST(water_splash_bumps_eject_a_passenger_without_derailing) {
    Train train = makeTrain(TrainType::Medium, false);
    CoasterPhysics physics;
    auto splash = makeSegment({ .type = SegmentType::WaterSplash, .maxSafe = 60.0f, .crashType = CrashType::WaterSplashBump });

    const int before = train.getRemainingPassengers();
    setSpeed(train, 70.0f);
    physics.tick(train, splash, kDt, false, false, false);

    const auto result = physics.getLastResult();
    CHECK(result.passengerEjected);
    CHECK(!result.crashed);
    CHECK(!train.isAnyDerailed());
    // The whole train hits the water, so every car loses one passenger.
    CHECK_EQ(train.getRemainingPassengers(), before - train.getCarCount());
}

RR99_TEST(passengers_run_out_rather_than_going_negative) {
    Train train(TrainType::Light);
    CoasterPhysics physics;
    auto splash = makeSegment({ .type = SegmentType::WaterSplash, .maxSafe = 60.0f, .crashType = CrashType::WaterSplashBump });

    setSpeed(train, 70.0f);
    for (int i = 0; i < 20; ++i) {
        physics.tick(train, splash, kDt, false, false, false);
    }

    CHECK_EQ(train.getRemainingPassengers(), 0);
}

RR99_TEST(g_force_scales_with_the_square_of_speed) {
    Train train = makeTrain(TrainType::Medium, false);
    CoasterPhysics physics;
    auto curve = makeSegment({ .type = SegmentType::Curve, .length = 40.0f, .gForceMultiplier = 1.5f });

    setSpeed(train, 20.0f);
    physics.tick(train, curve, kDt, false, false, false);
    const float slowG = physics.calculateGForce(train, curve);

    setSpeed(train, 40.0f);
    physics.tick(train, curve, kDt, false, false, false);
    const float fastG = physics.calculateGForce(train, curve);

    const float expected = 20.0f * 20.0f / 41.0f / CoasterPhysics::GRAVITY * 1.5f;
    CHECK_NEAR(slowG, expected, 0.001);
    CHECK_NEAR(fastG, expected * 4.0f, 0.001);
    CHECK_NEAR(physics.getLastResult().maxGForce, fastG, 0.001);
}

RR99_TEST(g_force_respects_the_segment_multiplier) {
    Train train = makeTrain(TrainType::Medium, false);
    CoasterPhysics physics;
    auto plain = makeSegment({ .type = SegmentType::Loop, .length = 60.0f, .gForceMultiplier = 1.0f });
    auto loaded = makeSegment({ .type = SegmentType::Loop, .length = 60.0f, .gForceMultiplier = 3.0f });

    setSpeed(train, 35.0f);
    physics.tick(train, plain, kDt, false, false, false);
    const float plainG = physics.calculateGForce(train, plain);

    setSpeed(train, 35.0f);
    physics.tick(train, loaded, kDt, false, false, false);
    const float loadedG = physics.calculateGForce(train, loaded);

    CHECK_NEAR(loadedG, plainG * 3.0f, 0.001);
}

RR99_TEST(partial_derailment_keeps_the_rest_of_the_train_running) {
    Train train = makeTrain(TrainType::Medium);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    setSpeed(train, 20.0f);
    train.getCar(3).derailed = true;

    physics.tick(train, segment, kDt, false, false, false);

    CHECK(train.isAnyDerailed());
    CHECK(!train.isFullyDerailed());
    CHECK(physics.checkCrash(train, segment));
    CHECK(train.getCar(0).trackPosition > 0.0f);
}

RR99_TEST(a_fully_derailed_train_stops_simulating) {
    Train train = makeTrain(TrainType::Medium);
    CoasterPhysics physics;
    auto segment = makeSegment({});

    setSpeed(train, 20.0f);
    for (int i = 0; i < train.getCarCount(); ++i) {
        train.getCar(i).derailed = true;
    }
    const float position = train.getCar(0).trackPosition;

    physics.tick(train, segment, kDt, true, false, false);

    CHECK_EQ(train.getCar(0).trackPosition, position);
    CHECK_EQ(frontSpeed(train), 20.0f);
    CHECK(train.isFullyDerailed());
    CHECK(physics.checkCrash(train, segment));
}

RR99_TEST(check_crash_is_false_for_an_intact_train) {
    Train train(TrainType::Medium);
    CoasterPhysics physics;
    auto segment = makeSegment({ .type = SegmentType::Loop, .crashType = CrashType::LoopOvershoot });

    CHECK(!physics.checkCrash(train, segment));
}

RR99_TEST(speed_after_segment_applies_friction_and_gravity) {
    auto straight = makeSegment({ .friction = 0.02f });
    auto drop = makeSegment({ .type = SegmentType::Drop, .heightDelta = -30.0f, .friction = 0.0f });
    auto climb = makeSegment({ .type = SegmentType::Loop, .heightDelta = 60.0f, .friction = 0.0f });

    const float coasting = CoasterPhysics::getSpeedAfterSegment(30.0f, straight, 0.1f, false, false);
    const float accelerating = CoasterPhysics::getSpeedAfterSegment(30.0f, straight, 0.1f, true, false);
    const float braking = CoasterPhysics::getSpeedAfterSegment(30.0f, straight, 0.1f, false, true);
    const float falling = CoasterPhysics::getSpeedAfterSegment(30.0f, drop, 0.1f, false, false);
    const float rising = CoasterPhysics::getSpeedAfterSegment(30.0f, climb, 0.1f, false, false);

    CHECK_NEAR(coasting, 28.2f, 0.001);
    CHECK(accelerating > coasting);
    CHECK(braking < coasting);
    CHECK(falling > 30.0f);
    CHECK(rising < 30.0f);
}

RR99_TEST(speed_after_segment_never_returns_a_negative_speed) {
    auto straight = makeSegment({ .friction = 5.0f });

    CHECK_EQ(CoasterPhysics::getSpeedAfterSegment(1.0f, straight, 1.0f, false, true), 0.0f);
}

RR99_TEST(gravity_force_scales_with_mass) {
    CHECK_NEAR(CoasterPhysics::getGravityForce(2.0f), 2.0f * CoasterPhysics::GRAVITY, 0.001);
}
