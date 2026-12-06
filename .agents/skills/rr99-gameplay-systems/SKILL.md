---
name: rr99-gameplay-systems
description: Modify Rollercoaster Revolution 99 gameplay — physics, track segments, tokens, power-ups, hazards, trains, scoring, happiness, and passengers. Use when adding or tuning a segment type, power-up, token rule, crash behavior, score formula, or gameplay test.
---

# RR99 Gameplay Systems

Use this skill for changes under `src/physics/`, `src/track/`, and the gameplay
half of `src/game/` (`PlayState`, `ScoreManager`, `HappinessSystem`,
`PassengerSystem`, `PowerUpManager`). Read `AGENTS.md` §4.3–4.5 first.

## 1. Data flow

```
TrackBuilder
  ├─ TrackLayout  (segments + metadata)
  └─ TrackElements (tokens, power-ups, hazards)
        │
        ▼
PlayState::setLevelData(track, elements)
PlayState::setTrainType(type)
PlayState::setLevelNumber(n)
        │
        ▼
PlayState::enter() -> setupRun()
  Train + CoasterPhysics + ScoreManager + PowerUpManager
  HappinessSystem + PassengerSystem + Camera + particles + weather + HUD
  precomputes m_segmentStartPositions
        │
        ▼
tick(dt):
  physics.tick -> powerUps.update -> checkElementCollection
  -> crash? -> passengers.update -> happiness.update
  -> score.updateSpeedBonus -> camera.followTrack -> particles -> weather
  -> HUD -> completion?
        │
        ▼
Game::setLevelResult(...) -> PlayState pops after ~2s -> parent mode records it
```

Key files:

| Concern | File |
|---|---|
| Segment enum/properties/crash types | `src/physics/TrackSegment.h/.cpp` |
| Per-tick physics, drag, gravity, nitro, G-force | `src/physics/CoasterPhysics.h/.cpp` |
| Train types, cars, passengers | `src/physics/Train.h/.cpp` |
| Track ownership/metadata | `src/track/TrackLayout.h/.cpp` |
| JSON load/save + procedural generation | `src/track/TrackBuilder.h/.cpp` |
| Tokens, power-ups, hazards | `src/track/TrackElements.h/.cpp` |
| Validation | `src/track/TrackValidator.h/.cpp` |
| Collection/crash/completion | `src/game/PlayState.cpp` |
| Score/stars | `src/game/ScoreManager.cpp` |
| Happiness curve | `src/game/HappinessSystem.cpp` |
| Passenger ejection/multiplier | `src/game/PassengerSystem.cpp` |
| Power-up timers/effects | `src/game/PowerUpManager.cpp` |

## 2. Invariants

- `SegmentType` and `PowerUpType` values must be added **before `COUNT`**;
  code iterates `COUNT` and casts integers to the enum.
- `TrackElements` stores `segmentIndex` + normalized `position` (0..1).
  `PlayState::getElementGlobalPosition` converts to track distance.
- `PlayState::setupRun` precomputes segment starts. Do not mutate the track
  after `enter()` without rebuilding them.
- The front car (`getCar(0)`) drives segment lookup and completion. Cars are
  kept `CAR_SPACING` apart by `CoasterPhysics`.
- `ScoreManager::calculateFinalScore` is called exactly once per run (crash or
  completion). Do not call it again in a parent mode.
- `Game::LevelResult` is the only handoff from `PlayState` to a mode. Set it
  once, let `PlayState` pop, then clear it in the parent.
- Use `rr99::Random`, never `rand()`/`std::random`. `main` seeds 42; tests that
  care must seed explicitly.
- `HappinessSystem::update` changes happiness **per call**, not per second.
  `PlayState` calls it once per fixed 1/60 tick; tests use a fixed tick count.
- Only one power-up may be active. `PowerUpManager::activate` replaces the
  current one.

## 3. Recipes

### Add a segment type

1. `src/physics/TrackSegment.h`: add before `COUNT`; add a `CrashType` only if
   the existing four cannot express the failure.
2. `src/physics/TrackSegment.cpp`: `getDefaultProperties` and `getTypeName`.
3. `src/track/TrackBuilder.cpp`: `parseSegmentType` name; add to
   `generateDefinition` if procedural tracks should use it.
4. `src/game/PlayState.cpp::drawTrack`: color/branch.
5. `src/physics/CoasterPhysics.cpp`: only if the segment needs new crash
   behavior; prefer reusing `Derailment`/`LoopOvershoot`/`FallingTrackFailure`.
6. `src/tools/LevelEditor.cpp`: preview and canvas colors; the palette iterates
   `COUNT`.
7. Tests:
   - `test/test_physics.cpp`: default properties and crash boundaries.
   - `test/test_track.cpp`: layout totals, save/load round-trip.
   - `test/test_track.cpp` validator case if it has special constraints.

### Add a power-up

1. `src/track/TrackElements.h`: enum before `COUNT`.
2. `src/track/TrackElements.cpp`: name + duration.
3. `src/game/PowerUpManager.h/.cpp`: `isXActive()` and the effect in `update`.
   For physics effects, pass a flag into `CoasterPhysics::tick` rather than
   reaching into the train from the manager.
4. `src/game/PlayState.cpp`: wire the flag into the tick. For SlowMotion, call
   `m_game->setSlowMotion(true/false)` and reset it on exit; this is currently
   not wired.
5. `src/game/PlayState.cpp::drawElements`: pickup color.
6. `src/tools/LevelEditor.cpp::drawElementIcons`: color if the editor is used.
7. Tests: `test/test_powerups.cpp` — activation, single-active replacement,
   duration, and the effect. Only NitroBoost currently has an effect.

### Add or change a token/hazard rule

1. `TrackElements.h/.cpp`: state/fields and collection API.
2. `PlayState::checkElementCollection`: proximity and speed window.
3. `TrackBuilder::generateProceduralElements`: placement/speed window.
4. `TrackValidator`: reference and reachability checks.
5. Tests: `test/test_track.cpp` (elements/validator),
   `test/test_physics.cpp` or a new `test_*` if the rule affects motion.

Hazards are currently **not simulated** in `PlayState`; adding one means adding
trigger logic, not just a `Hazard` entry.

### Tune physics or scoring

- Physics constants: `CoasterPhysics.h` (`GRAVITY`, `NITRO_IMPULSE`,
  `CAR_SPACING`, `DRAG_REFERENCE`, `NITRO_SPEED_CAP`).
- Per-segment feel: `TrackSegment::getDefaultProperties`.
- Train feel: `Train::getDefaultProperties`.
- Score: `ScoreManager.cpp` (token 100, speed 10/s above 0.6 happiness, time
  bonus 5/s under par, star thresholds 1000/2500/5000).
- Happiness: `HappinessSystem.cpp` (per-update increments and 0.2/0.4/0.6/0.8
  level boundaries).
- Passengers: `PassengerSystem.cpp` (G-force thresholds, 0.5–2.0 multiplier).

Changing any of these will break exact-value tests. Update the tests with the
new expected values; do not loosen tolerances to hide a regression.

## 4. Test matrix

| Area | File | What to cover |
|---|---|---|
| Physics | `test/test_physics.cpp` | gravity, acceleration, braking, drag, nitro impulse, speed clamp, car spacing, crash boundaries, G-force |
| Track | `test/test_track.cpp` | totals, iteration, JSON round-trip, validator, procedural determinism, element references |
| Scoring | `test/test_scoring.cpp` | token points, time bonus, multipliers, star thresholds |
| Happiness | `test/test_happiness.cpp` | neutral start, sweet spot, too fast/slow, multipliers, level names |
| Power-ups | `test/test_powerups.cpp` | activation, single-active, duration, nitro burst, reset |
| Progress/DB | `test/test_progress.cpp`, `test/test_database.cpp` | unlock, upsert, schema, BLOB/ghost table, corruption |

Run `ctest --test-dir build --output-on-failure`. For a single area, run
`./build/rr99_tests` and read the per-test log (there is no filter flag).

## 5. Pitfalls

- `TrackBuilder::loadFromFile` is an ad-hoc scanner, not a JSON parser. It only
  understands the keys `level`, `theme`, `par_time`, `weather`,
  `required_train`, and `segments` with `type`/`height`. Do not add nested data
  without replacing it.
- `TrackBuilder::saveToFile` writes segment `type` as an integer, while
  `parseSegmentType` accepts names. Round-trip tests must account for this.
- `PlayState` draws a fixed 2× side view; `Camera` is updated but not applied.
  Do not assume world/screen transforms exist.
- `ParticleSystem` emissions in `PlayState` use hard-coded `(100, 100)`.
- Hazards and three of the five power-ups are flags with no consumer. Do not
  report them as working.
- `PlayState` sets `LevelResult` and pops itself after ~2 seconds. A parent mode
  must not read the result while `PlayState` is still on top.
- `ProgressManager` unlock state is derived from `stars > 0`; a 0-star
  completion may not persist. Fix the persistence if your change depends on it.
