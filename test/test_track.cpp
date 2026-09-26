#include "TestHarness.h"

#include "core/Random.h"
#include "physics/TrackSegment.h"
#include "physics/Train.h"
#include "track/TrackBuilder.h"
#include "track/TrackElements.h"
#include "track/TrackLayout.h"
#include "track/TrackValidator.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace rr99;

namespace {

SegmentProperties propertiesFor(SegmentType type) {
    return TrackSegment::getDefaultProperties(type);
}

TrackLayout makeLayout(const std::vector<SegmentType>& types) {
    TrackLayout layout;
    for (auto type : types) {
        layout.addSegment(std::make_unique<TrackSegment>(type, propertiesFor(type)));
    }
    return layout;
}

std::filesystem::path tempFilePath(const std::string& name) {
    return std::filesystem::temp_directory_path() / ("rr99_test_" + name);
}

} // namespace

RR99_TEST(layout_accumulates_total_length) {
    auto layout = makeLayout({ SegmentType::Straight, SegmentType::Curve, SegmentType::Drop });

    CHECK_EQ(layout.getSegmentCount(), 3);
    const float expected = propertiesFor(SegmentType::Straight).length + propertiesFor(SegmentType::Curve).length +
        propertiesFor(SegmentType::Drop).length;
    CHECK_NEAR(layout.getTotalLength(), expected, 0.001);
}

RR99_TEST(layout_returns_nullptr_for_out_of_range_segments) {
    auto layout = makeLayout({ SegmentType::Straight });

    CHECK(layout.getSegment(0) != nullptr);
    CHECK(layout.getSegment(1) == nullptr);
    CHECK(layout.getSegment(-1) == nullptr);
}

RR99_TEST(layout_iterates_over_every_segment) {
    auto layout = makeLayout({ SegmentType::Straight, SegmentType::Loop, SegmentType::Tunnel });

    int visited = 0;
    for (auto it = layout.begin(); it != layout.end(); ++it) {
        CHECK(*it != nullptr);
        ++visited;
    }
    CHECK_EQ(visited, 3);
}

RR99_TEST(layout_clear_empties_the_track) {
    auto layout = makeLayout({ SegmentType::Straight, SegmentType::Curve });
    layout.clear();

    CHECK_EQ(layout.getSegmentCount(), 0);
    CHECK_NEAR(layout.getTotalLength(), 0.0f, 0.001);
}

RR99_TEST(builder_loads_metadata_from_a_definition) {
    TrackDefinition def;
    def.levelNumber = 7;
    def.theme = "desert";
    def.parTime = 42.5f;
    def.weather = "rain";
    def.requiredTrainType = static_cast<int>(TrainType::Heavy);
    def.segmentTypes = { static_cast<int>(SegmentType::Straight), static_cast<int>(SegmentType::Loop) };
    def.segmentHeights = { 0.0f, 50.0f };

    auto layout = TrackBuilder().loadFromDefinition(def);
    CHECK(layout != nullptr);

    const auto& meta = layout->getMetadata();
    CHECK_EQ(meta.levelNumber, 7);
    CHECK_EQ(meta.theme, std::string("desert"));
    CHECK_NEAR(meta.parTime, 42.5f, 0.001);
    CHECK_EQ(meta.weather, std::string("rain"));
    CHECK(meta.hasRequiredTrain);
    CHECK_EQ(static_cast<int>(meta.requiredTrain), static_cast<int>(TrainType::Heavy));
    CHECK_EQ(layout->getSegmentCount(), 2);
    CHECK_NEAR(layout->getSegment(1)->getHeightDelta(), 50.0f, 0.001);
}

RR99_TEST(builder_leaves_required_train_unset_when_absent) {
    TrackDefinition def;
    def.requiredTrainType = -1;
    def.segmentTypes = { static_cast<int>(SegmentType::Straight) };
    def.segmentHeights = { 0.0f };

    auto layout = TrackBuilder().loadFromDefinition(def);
    CHECK(!layout->getMetadata().hasRequiredTrain);
}

RR99_TEST(builder_falls_back_to_straight_for_invalid_segment_types) {
    TrackDefinition def;
    def.segmentTypes = { 99, -4, static_cast<int>(SegmentType::Loop) };
    def.segmentHeights = { 0.0f, 0.0f, 0.0f };

    auto layout = TrackBuilder().loadFromDefinition(def);
    CHECK_EQ(layout->getSegmentCount(), 3);
    CHECK(layout->getSegment(0)->getType() == SegmentType::Straight);
    CHECK(layout->getSegment(1)->getType() == SegmentType::Straight);
    CHECK(layout->getSegment(2)->getType() == SegmentType::Loop);
}

RR99_TEST(builder_forces_drops_to_have_negative_height) {
    TrackDefinition def;
    def.segmentTypes = { static_cast<int>(SegmentType::Drop) };
    def.segmentHeights = { 25.0f };

    auto layout = TrackBuilder().loadFromDefinition(def);
    CHECK(layout->getSegment(0)->getHeightDelta() < 0.0f);
}

RR99_TEST(builder_returns_nullptr_for_a_missing_file) {
    CHECK(TrackBuilder().loadFromFile((tempFilePath("does_not_exist.json")).string()) == nullptr);
}

RR99_TEST(builder_round_trips_a_track_through_a_file) {
    TrackDefinition def;
    def.levelNumber = 12;
    def.theme = "canyon";
    def.parTime = 55.0f;
    def.weather = "snow";
    def.requiredTrainType = static_cast<int>(TrainType::Light);
    def.segmentTypes = {
        static_cast<int>(SegmentType::Straight),
        static_cast<int>(SegmentType::Drop),
        static_cast<int>(SegmentType::Loop),
        static_cast<int>(SegmentType::FallingTrack)
    };
    def.segmentHeights = { 0.0f, -18.0f, 47.0f, -33.0f };

    const auto path = tempFilePath("round_trip.json");
    std::filesystem::remove(path);

    auto original = TrackBuilder().loadFromDefinition(def);
    CHECK(TrackBuilder().saveToFile(*original, path.string()));

    auto reloaded = TrackBuilder().loadFromFile(path.string());
    CHECK(reloaded != nullptr);
    if (reloaded) {
        CHECK_EQ(reloaded->getSegmentCount(), original->getSegmentCount());
        CHECK_EQ(reloaded->getMetadata().levelNumber, 12);
        CHECK_EQ(reloaded->getMetadata().theme, std::string("canyon"));
        CHECK_NEAR(reloaded->getMetadata().parTime, 55.0f, 0.001);
        CHECK_EQ(reloaded->getMetadata().weather, std::string("snow"));
        CHECK(reloaded->getMetadata().hasRequiredTrain);

        for (int i = 0; i < reloaded->getSegmentCount(); ++i) {
            CHECK(reloaded->getSegment(i)->getType() == original->getSegment(i)->getType());
            CHECK_NEAR(reloaded->getSegment(i)->getHeightDelta(), original->getSegment(i)->getHeightDelta(), 0.001);
        }
    }

    std::filesystem::remove(path);
}

RR99_TEST(builder_reads_named_segment_types_from_json) {
    const auto path = tempFilePath("named_types.json");
    {
        std::ofstream file(path);
        file << "{\n";
        file << "    \"level\": 3,\n";
        file << "    \"theme\": \"forest\",\n";
        file << "    \"par_time\": 40,\n";
        file << "    \"segments\": [\n";
        file << "        { \"type\": \"straight\" },\n";
        file << "        { \"type\": \"water_splash\", \"height\": -6 },\n";
        file << "        { \"type\": \"loop\", \"height\": 44 }\n";
        file << "    ]\n";
        file << "}\n";
    }

    auto layout = TrackBuilder().loadFromFile(path.string());
    CHECK(layout != nullptr);
    if (layout) {
        CHECK_EQ(layout->getSegmentCount(), 3);
        CHECK(layout->getSegment(1)->getType() == SegmentType::WaterSplash);
        CHECK_NEAR(layout->getSegment(1)->getHeightDelta(), -6.0f, 0.001);
        CHECK_NEAR(layout->getSegment(2)->getHeightDelta(), 44.0f, 0.001);
        CHECK_EQ(layout->getMetadata().levelNumber, 3);
        CHECK_NEAR(layout->getMetadata().parTime, 40.0f, 0.001);
    }

    std::filesystem::remove(path);
}

RR99_TEST(procedural_tracks_start_and_end_with_straights) {
    auto layout = TrackBuilder().generateProcedural(4, 15);
    CHECK_EQ(layout->getSegmentCount(), 15);
    CHECK(layout->getSegment(0)->getType() == SegmentType::Straight);
    CHECK(layout->getSegment(1)->getType() == SegmentType::Straight);
    CHECK(layout->getSegment(13)->getType() == SegmentType::Straight);
    CHECK(layout->getSegment(14)->getType() == SegmentType::Straight);
    CHECK(!layout->getMetadata().hasRequiredTrain);
}

RR99_TEST(procedural_tracks_scale_segment_count_and_par_time) {
    auto shortTrack = TrackBuilder().generateProcedural(1, 8);
    auto longTrack = TrackBuilder().generateProcedural(90, 40);

    CHECK_EQ(shortTrack->getSegmentCount(), 8);
    CHECK_EQ(longTrack->getSegmentCount(), 40);
    CHECK(longTrack->getTotalLength() > shortTrack->getTotalLength());
    CHECK(longTrack->getMetadata().parTime > shortTrack->getMetadata().parTime);
    CHECK_EQ(longTrack->getMetadata().levelNumber, 90);
}

RR99_TEST(random_generation_is_deterministic_for_a_seed) {
    Random::seed(1234);
    std::vector<uint64_t> first;
    for (int i = 0; i < 8; ++i) {
        first.push_back(Random::next());
    }

    Random::seed(1234);
    for (int i = 0; i < 8; ++i) {
        CHECK_EQ(Random::next(), first[static_cast<size_t>(i)]);
    }

    Random::seed(4321);
    CHECK(Random::next() != first[0]);
}

RR99_TEST(random_helpers_stay_within_their_bounds) {
    Random::seed(99);
    for (int i = 0; i < 200; ++i) {
        const float value = Random::nextFloat();
        CHECK(value >= 0.0f);
        CHECK(value <= 1.0f);

        const int bounded = Random::nextInt(3, 7);
        CHECK(bounded >= 3);
        CHECK(bounded <= 7);

        CHECK_EQ(Random::nextInt(5, 5), 5);
    }
}

RR99_TEST(validator_rejects_an_empty_track) {
    TrackLayout layout;
    const auto result = TrackValidator().validate(layout);

    CHECK(!result.valid);
    CHECK(!result.errors.empty());
}

RR99_TEST(validator_accepts_a_simple_hand_built_track) {
    auto layout = makeLayout({ SegmentType::Straight, SegmentType::Curve, SegmentType::Tunnel, SegmentType::Straight });
    const auto result = TrackValidator().validate(layout);

    CHECK_MSG(result.valid, result.errors.empty() ? std::string("no errors") : result.errors.front());
}

RR99_TEST(validator_rejects_zero_length_segments) {
    TrackLayout layout;
    SegmentProperties props = propertiesFor(SegmentType::Straight);
    props.length = 0.0f;
    layout.addSegment(std::make_unique<TrackSegment>(SegmentType::Straight, props));

    const auto result = TrackValidator().validate(layout);
    CHECK(!result.valid);
    CHECK(!result.errors.empty());
}

RR99_TEST(validator_rejects_an_inverted_speed_window) {
    TrackLayout layout;
    SegmentProperties props = propertiesFor(SegmentType::Straight);
    props.minSafeSpeed = 80.0f;
    props.maxSafeSpeed = 20.0f;
    layout.addSegment(std::make_unique<TrackSegment>(SegmentType::Straight, props));

    const auto result = TrackValidator().validate(layout);
    CHECK(!result.valid);
    CHECK(!result.errors.empty());
}

RR99_TEST(validator_warns_about_impossible_loops) {
    TrackLayout layout;
    SegmentProperties props = propertiesFor(SegmentType::Loop);
    props.minSafeSpeed = 0.0f;
    layout.addSegment(std::make_unique<TrackSegment>(SegmentType::Loop, props));

    const auto result = TrackValidator().validate(layout);
    CHECK(!result.warnings.empty());
    CHECK(!TrackValidator::isCompletable(layout));
}

RR99_TEST(validator_flags_elements_on_missing_segments) {
    auto layout = makeLayout({ SegmentType::Straight, SegmentType::Curve });

    TrackElements elements;
    SmileToken token;
    token.segmentIndex = 99;
    elements.addToken(token);

    PowerUp powerUp;
    powerUp.segmentIndex = 42;
    elements.addPowerUp(powerUp);

    Hazard hazard;
    hazard.segmentIndex = -1;
    elements.addHazard(hazard);

    const auto result = TrackValidator().validateWithElements(layout, elements);
    // Three bad references, plus the token reachability check that trips on the first one.
    CHECK(result.valid);
    CHECK_EQ(result.warnings.size(), 4u);
}

RR99_TEST(validator_reports_unreachable_tokens) {
    auto layout = makeLayout({ SegmentType::Straight, SegmentType::Straight });

    TrackElements elements;
    SmileToken token;
    token.segmentIndex = 1;
    token.speedMin = 200.0f;
    token.speedMax = 260.0f;
    elements.addToken(token);

    CHECK(!TrackValidator::areTokensReachable(layout, elements));
    const auto result = TrackValidator().validateWithElements(layout, elements);
    CHECK_MSG(result.valid, "the layout itself is fine, only the token is broken");
    CHECK(!result.warnings.empty());
}

RR99_TEST(validator_accepts_reachable_tokens) {
    auto layout = makeLayout({ SegmentType::Straight, SegmentType::Straight });

    TrackElements elements;
    SmileToken token;
    token.segmentIndex = 1;
    token.speedMin = 30.0f;
    token.speedMax = 60.0f;
    elements.addToken(token);

    CHECK(TrackValidator::areTokensReachable(layout, elements));
    const auto result = TrackValidator().validateWithElements(layout, elements);
    CHECK(result.valid);
    CHECK(result.warnings.empty());
}

RR99_TEST(validator_stops_at_the_first_structural_failure) {
    // A falling-track section that demands 95 m/s: the fastest train settles at
    // about 87 m/s on that surface, so no train type can get through it.
    TrackLayout layout;
    layout.addSegment(std::make_unique<TrackSegment>(SegmentType::Straight, propertiesFor(SegmentType::Straight)));

    SegmentProperties falling = propertiesFor(SegmentType::FallingTrack);
    falling.minSafeSpeed = 95.0f;
    falling.maxSafeSpeed = 99.0f;
    layout.addSegment(std::make_unique<TrackSegment>(SegmentType::FallingTrack, falling));

    TrackElements elements;
    SmileToken token;
    token.segmentIndex = 7;
    elements.addToken(token);

    const auto result = TrackValidator().validateWithElements(layout, elements);
    CHECK(!result.valid);
    CHECK(!result.errors.empty());
    CHECK(result.warnings.empty());
    CHECK(!TrackValidator::isCompletable(layout));
}

RR99_TEST(validator_confirms_that_a_generated_track_can_be_completed) {
    for (int level = 1; level <= 30; ++level) {
        Random::seed(static_cast<uint64_t>(level));
        auto layout = TrackBuilder().generateProcedural(level, 15);

        const auto result = TrackValidator().validate(*layout);
        CHECK_MSG(result.valid, "level " + std::to_string(level) + ": " + (result.errors.empty() ? std::string("unknown") : result.errors.front()));
        CHECK(TrackValidator::isCompletable(*layout));
    }
}

RR99_TEST(tokens_are_only_collectible_inside_their_speed_window) {
    TrackElements elements;
    SmileToken token;
    token.speedMin = 20.0f;
    token.speedMax = 40.0f;
    elements.addToken(token);

    CHECK(!elements.collectToken(0, 19.9f));
    CHECK(!elements.collectToken(0, 40.1f));
    CHECK(elements.collectToken(0, 20.0f));
    CHECK(elements.getToken(0)->collected);
    CHECK(elements.getToken(0)->state == TokenState::Collected);
}

RR99_TEST(tokens_cannot_be_collected_twice_or_out_of_range) {
    TrackElements elements;
    SmileToken token;
    token.speedMin = 0.0f;
    token.speedMax = 100.0f;
    elements.addToken(token);

    CHECK(elements.collectToken(0, 50.0f));
    CHECK(!elements.collectToken(0, 50.0f));
    CHECK(!elements.collectToken(1, 50.0f));
    CHECK(!elements.collectToken(-1, 50.0f));
    CHECK(elements.getToken(1) == nullptr);
}

RR99_TEST(power_ups_activate_once_and_expose_metadata) {
    TrackElements elements;
    PowerUp powerUp;
    powerUp.type = PowerUpType::NitroBoost;
    elements.addPowerUp(powerUp);

    CHECK(elements.collectPowerUp(0));
    CHECK(elements.getPowerUp(0)->state == PowerUpState::Active);
    CHECK(!elements.collectPowerUp(0));
    CHECK(!elements.collectPowerUp(3));

    CHECK_NEAR(TrackElements::getPowerUpDuration(PowerUpType::NitroBoost), 3.0f, 0.001);
    CHECK_NEAR(TrackElements::getPowerUpDuration(PowerUpType::StickyWheels), 5.0f, 0.001);
    CHECK_NEAR(TrackElements::getPowerUpDuration(PowerUpType::Wings), 4.0f, 0.001);
    CHECK_NEAR(TrackElements::getPowerUpDuration(PowerUpType::Magnet), 6.0f, 0.001);
    CHECK_NEAR(TrackElements::getPowerUpDuration(PowerUpType::SlowMotion), 4.0f, 0.001);

    CHECK_EQ(std::string(TrackElements::getPowerUpName(PowerUpType::Magnet)), std::string("magnet"));
    CHECK_EQ(std::string(TrackElements::getPowerUpName(PowerUpType::COUNT)), std::string("unknown"));
}

RR99_TEST(elements_clear_removes_everything) {
    TrackElements elements;
    elements.addToken(SmileToken{});
    elements.addPowerUp(PowerUp{});
    elements.addHazard(Hazard{});
    elements.clear();

    CHECK_EQ(elements.getTokenCount(), 0);
    CHECK_EQ(elements.getPowerUpCount(), 0);
    CHECK_EQ(elements.getHazardCount(), 0);
}

RR99_TEST(procedural_elements_stay_inside_the_track_and_speed_limits) {
    auto layout = TrackBuilder().generateProcedural(6, 20);
    TrackElements elements;
    TrackBuilder().generateProceduralElements(elements, *layout, 6);

    CHECK(elements.getTokenCount() >= 5);
    CHECK(elements.getTokenCount() <= 9);
    CHECK(elements.getPowerUpCount() >= 1);
    CHECK(elements.getPowerUpCount() <= 3);

    for (int i = 0; i < elements.getTokenCount(); ++i) {
        const auto* token = elements.getToken(i);
        CHECK(token->segmentIndex >= 0);
        CHECK(token->segmentIndex < layout->getSegmentCount());
        CHECK(token->speedMin <= token->speedMax);
        CHECK(token->position >= 0.0f);
        CHECK(token->position <= 1.0f);
    }

    for (int i = 0; i < elements.getPowerUpCount(); ++i) {
        const auto* powerUp = elements.getPowerUp(i);
        CHECK(powerUp->segmentIndex >= 0);
        CHECK(powerUp->segmentIndex < layout->getSegmentCount());
        CHECK(powerUp->activeDuration > 0.0f);
    }
}

RR99_TEST(procedural_elements_handle_an_empty_track) {
    TrackLayout empty;
    TrackElements elements;
    TrackBuilder().generateProceduralElements(elements, empty, 3);

    CHECK_EQ(elements.getTokenCount(), 0);
    CHECK_EQ(elements.getPowerUpCount(), 0);
}

RR99_TEST(segment_defaults_cover_every_type) {
    for (int i = 0; i < static_cast<int>(SegmentType::COUNT); ++i) {
        const auto type = static_cast<SegmentType>(i);
        const auto props = TrackSegment::getDefaultProperties(type);

        CHECK(props.length > 0.0f);
        CHECK(props.frictionCoeff >= 0.0f);
        CHECK(props.maxSafeSpeed >= props.minSafeSpeed);
        CHECK(std::string(TrackSegment::getTypeName(type)) != std::string("unknown"));
    }

    CHECK_EQ(std::string(TrackSegment::getTypeName(SegmentType::WaterSplash)), std::string("water_splash"));
    CHECK_EQ(std::string(TrackSegment::getTypeName(SegmentType::FallingTrack)), std::string("falling_track"));
}
