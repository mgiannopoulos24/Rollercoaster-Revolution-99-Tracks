#include "PowerUpManager.h"

#include "physics/CoasterPhysics.h"
#include "physics/Train.h"

namespace rr99 {

void PowerUpManager::activate(PowerUpType type) {
    m_active = true;
    m_activeType = type;
    m_totalDuration = TrackElements::getPowerUpDuration(type);
    m_remainingTime = m_totalDuration;
    m_burstApplied = false;
}

void PowerUpManager::update(float dt, Train& train, CoasterPhysics& physics) {
    if (!m_active)
        return;

    m_remainingTime -= dt;

    if (m_remainingTime <= 0.0f) {
        deactivate();
        return;
    }

    switch (m_activeType) {
        case PowerUpType::NitroBoost:
            // The sustained boost comes from CoasterPhysics::tick via isNitroActive();
            // this only adds the one-off kick when the pickup is collected.
            if (!m_burstApplied) {
                physics.applyNitroBoost(train);
                m_burstApplied = true;
            }
            break;
        case PowerUpType::SlowMotion:
            break;
        default:
            break;
    }
}

void PowerUpManager::deactivate() {
    m_active = false;
    m_remainingTime = 0.0f;
    m_burstApplied = false;
}

void PowerUpManager::reset() {
    m_active = false;
    m_remainingTime = 0.0f;
    m_burstApplied = false;
}

} // namespace rr99
