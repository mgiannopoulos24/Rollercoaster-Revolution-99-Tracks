#include "TrackValidator.h"

#include "TrackElements.h"
#include "TrackLayout.h"
#include "physics/CoasterPhysics.h"
#include "physics/TrackSegment.h"
#include "physics/Train.h"

#include <vector>

namespace rr99 {

ValidationResult TrackValidator::validate(const TrackLayout& layout) {
    ValidationResult result;

    if (layout.getSegmentCount() == 0) {
        addError(result, "Track has no segments");
        return result;
    }

    if (!checkConnectivity(layout)) {
        addError(result, "Track segments are not properly connected");
    }

    if (!checkNoGaps(layout)) {
        addError(result, "Track has gaps between segments");
    }

    if (!checkReachableFinish(layout)) {
        addError(result, "Track finish line is not reachable");
    }

    if (!checkValidLoopSpeeds(layout)) {
        addWarning(result, "Some loops may be impossible to complete at any speed");
    }

    for (int i = 0; i < layout.getSegmentCount(); ++i) {
        auto* seg = layout.getSegment(i);
        if (!seg) {
            addError(result, "Null segment found at index " + std::to_string(i));
            continue;
        }

        if (seg->getLength() <= 0.0f) {
            addError(result, "Segment " + std::to_string(i) + " has zero or negative length");
        }

        if (seg->getMaxSafeSpeed() < seg->getMinSafeSpeed()) {
            addError(result, "Segment " + std::to_string(i) + " has max speed less than min speed");
        }
    }

    result.valid = result.errors.empty();
    return result;
}

ValidationResult TrackValidator::validateWithElements(const TrackLayout& layout, const TrackElements& elements) {
    ValidationResult result = validate(layout);
    if (!result.valid)
        return result;

    for (int i = 0; i < elements.getTokenCount(); ++i) {
        auto* token = elements.getToken(i);
        if (!token)
            continue;

        if (token->segmentIndex < 0 || token->segmentIndex >= layout.getSegmentCount()) {
            addWarning(result, "Token " + std::to_string(i) + " references invalid segment");
            continue;
        }

        if (token->speedMax < token->speedMin) {
            addWarning(result, "Token " + std::to_string(i) + " has speed window where max < min");
        }

        auto* seg = layout.getSegment(token->segmentIndex);
        if (seg) {
            if (token->speedMin < seg->getMinSafeSpeed()) {
                addWarning(result, "Token " + std::to_string(i) + " min speed below segment safe minimum");
            }
            if (token->speedMax > seg->getMaxSafeSpeed()) {
                addWarning(result, "Token " + std::to_string(i) + " max speed above segment safe maximum");
            }
        }
    }

    for (int i = 0; i < elements.getPowerUpCount(); ++i) {
        auto* pu = elements.getPowerUp(i);
        if (!pu)
            continue;

        if (pu->segmentIndex < 0 || pu->segmentIndex >= layout.getSegmentCount()) {
            addWarning(result, "Power-up " + std::to_string(i) + " references invalid segment");
        }
    }

    for (int i = 0; i < elements.getHazardCount(); ++i) {
        auto* hazard = elements.getHazard(i);
        if (!hazard)
            continue;

        if (hazard->segmentIndex < 0 || hazard->segmentIndex >= layout.getSegmentCount()) {
            addWarning(result, "Hazard " + std::to_string(i) + " references invalid segment");
        }
    }

    if (!areTokensReachable(layout, elements)) {
        addWarning(result, "Some tokens may be unreachable at any valid speed");
    }

    result.valid = result.errors.empty();
    return result;
}

bool TrackValidator::isCompletable(const TrackLayout& layout) {
    return checkReachableFinish(layout) && checkValidLoopSpeeds(layout);
}

bool TrackValidator::areTokensReachable(const TrackLayout& layout, const TrackElements& elements) {
    for (int i = 0; i < elements.getTokenCount(); ++i) {
        auto* token = elements.getToken(i);
        if (!token || token->collected)
            continue;

        if (token->segmentIndex < 0 || token->segmentIndex >= layout.getSegmentCount()) {
            return false;
        }

        auto* seg = layout.getSegment(token->segmentIndex);
        if (!seg)
            continue;

        float segMin = seg->getMinSafeSpeed();
        float segMax = seg->getMaxSafeSpeed();

        if (token->speedMin > segMax || token->speedMax < segMin) {
            return false;
        }
    }
    return true;
}

bool TrackValidator::checkConnectivity(const TrackLayout& layout) {
    (void)layout;
    (void)layout;
    return layout.getSegmentCount() > 0;
}

bool TrackValidator::checkNoGaps(const TrackLayout& layout) {
    for (int i = 0; i < layout.getSegmentCount(); ++i) {
        auto* seg = layout.getSegment(i);
        if (!seg || seg->getLength() <= 0.0f) {
            return false;
        }
    }
    return true;
}

namespace {

// Simulates one train type over the whole track with the same physics the game
// uses, driving conservatively: hold the middle of each segment's safe speed
// window. Returns false if the train derails or never reaches the end.
bool completesTrack(const TrackLayout& layout, TrainType type) {
    const float dt = 1.0f / 60.0f;
    const int segmentCount = layout.getSegmentCount();
    if (segmentCount == 0) {
        return false;
    }

    std::vector<float> segmentStarts;
    segmentStarts.reserve(static_cast<size_t>(segmentCount) + 1);
    float cumulative = 0.0f;
    segmentStarts.push_back(0.0f);
    for (int i = 0; i < segmentCount; ++i) {
        const auto* segment = layout.getSegment(i);
        if (!segment) {
            return false;
        }
        cumulative += segment->getLength();
        segmentStarts.push_back(cumulative);
    }
    const float trackLength = cumulative;
    if (trackLength <= 0.0f) {
        return false;
    }

    Train train(type);
    CoasterPhysics physics;
    for (int i = 0; i < train.getCarCount(); ++i) {
        train.getCar(i).speed = 30.0f;
    }

    // A minute of simulated time is far longer than any hand-authored track.
    const int maxTicks = 60 * 60;
    for (int tick = 0; tick < maxTicks; ++tick) {
        const float position = train.getCar(0).trackPosition;
        if (position >= trackLength) {
            return true;
        }

        int index = segmentCount - 1;
        for (int i = 0; i < segmentCount; ++i) {
            if (position >= segmentStarts[static_cast<size_t>(i)] && position < segmentStarts[static_cast<size_t>(i) + 1]) {
                index = i;
                break;
            }
        }

        const auto* segment = layout.getSegment(index);
        if (!segment) {
            return false;
        }

        const float speed = train.getCar(0).speed;
        const float target = (segment->getMinSafeSpeed() + segment->getMaxSafeSpeed()) * 0.5f;
        const bool accelerating = speed < target;
        const bool braking = speed > target;

        physics.tick(train, *segment, dt, accelerating, braking, false);

        if (physics.getLastResult().crashed) {
            return false;
        }
    }

    return false;
}

} // namespace

bool TrackValidator::checkReachableFinish(const TrackLayout& layout) {
    // A track counts as completable when at least one train type can get to the
    // end of it, which is exactly what the validator promises the level editor.
    for (auto type : { TrainType::Light, TrainType::Medium, TrainType::Heavy }) {
        if (completesTrack(layout, type)) {
            return true;
        }
    }
    return false;
}

bool TrackValidator::checkValidLoopSpeeds(const TrackLayout& layout) {
    bool allLoopsValid = true;
    for (int i = 0; i < layout.getSegmentCount(); ++i) {
        auto* seg = layout.getSegment(i);
        if (seg && seg->getType() == SegmentType::Loop) {
            if (seg->getMinSafeSpeed() <= 0.0f || seg->getMaxSafeSpeed() <= seg->getMinSafeSpeed()) {
                allLoopsValid = false;
            }
        }
    }
    return allLoopsValid;
}

void TrackValidator::addError(ValidationResult& result, const std::string& error) {
    result.errors.push_back(error);
    result.valid = false;
}

void TrackValidator::addWarning(ValidationResult& result, const std::string& warning) {
    result.warnings.push_back(warning);
}

} // namespace rr99
