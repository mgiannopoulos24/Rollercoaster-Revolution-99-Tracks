# AGENTS.md

Operating manual for AI coding agents working on **Rollercoaster Revolution 99**
(`rr99`). Read this before changing code. Task-focused skills live in
`.agents/skills/`; `CLAUDE.md` is a one-line redirect to this file.

## TL;DR

- **Stack:** C++20, SDL2 (image/mixer/ttf), SQLite3, CMake. No external test or
  JSON library.
- **Build:** `cmake -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build --parallel "$(nproc)"`
- **Test:** `ctest --test-dir build --output-on-failure` (122 tests, all passing
  at the time of writing).
- **Run:** `./build/RollercoasterRevolution99` **from the repository root**
  (fonts and the menu image are loaded via relative paths).
- **Format:** clang-format (Google base, 4 spaces, 128 columns). CI checks
  `src/` with clang-format 20.
- **Namespace:** everything is in `namespace rr99`; headers use
  `RR99_<DIR>_<FILE>_H` guards.
- **Status:** the game is a playable vertical slice. `TODO.md` is the roadmap,
  but several checked items are stubs or are not wired into the game. Read
  [Verified gaps and traps](#7-verified-gaps-and-traps) before assuming a
  feature works.

Project skills are in `.agents/skills/` (the cross-agent Agent Skills standard
used by OpenCode, Codex, Cursor, Copilot, and Gemini CLI):

| Skill | Use for |
|---|---|
| `rr99-build-and-test` | CMake, build/link errors, running, ctest, sanitizers, format/tidy, CI |
| `rr99-gameplay-systems` | Physics, segments, tokens, power-ups, hazards, scoring, happiness, passengers |
| `rr99-game-modes` | State stack, menu wiring, mode transitions, `PlayState` result contract |
| `rr99-level-editor` | Track authoring, track JSON, wiring the hidden editor |

---

## 1. What the project is

A from-scratch C++20 reimplementation of the 2009 Digital Chocolate mobile game
*Rollercoaster Revolution: 99 Tracks*. The player controls a rollercoaster train
with accelerate/brake only, collecting smile tokens, managing passenger
happiness, and surviving track elements.

Current implemented modes: Career (level select + procedural tracks), Survival
(endless runs with loading screens), Hot Seat (two turns on the same machine),
Ghost Race (score attack; no actual ghost yet), and Credits. The main menu is a
custom-drawn animated screen with a photo background.

Target platforms in the build system: Linux/macOS/Windows, Emscripten, Android,
iOS. Only the desktop path is exercised today; the mobile/web platform files are
placeholders.

---

## 2. Build, run, and test

### 2.1 Dependencies (Ubuntu / Debian)

```bash
sudo apt install build-essential cmake \
  libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev libsdl2-ttf-dev libsqlite3-dev
```

Fedora: `gcc-c++ cmake SDL2-devel SDL2_image-devel SDL2_mixer-devel
SDL2_ttf-devel sqlite-devel`. Arch: `base-devel cmake sdl2 sdl2_image
sdl2_mixer sdl2_ttf sqlite`. macOS: Homebrew equivalents. Windows: vcpkg.

### 2.2 Configure and build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel "$(nproc)"
```

Targets:

| Target | What it is |
|---|---|
| `rr99_core` | static library containing every `src/**/*.cpp` except `main.cpp` |
| `RollercoasterRevolution99` | the game executable (`src/main.cpp`) |
| `rr99_tests` | the test runner (`test/*.cpp`) |

Source lists use `file(GLOB_RECURSE ... CONFIGURE_DEPENDS)`. A new `.cpp` under
`src/` or `test/` is picked up automatically; if a build ever looks stale, re-run
the configure command.

### 2.3 Run

```bash
./build/RollercoasterRevolution99
```

Run it from the repository root. The game loads `resources/OpenSans.ttf` and
`resources/menu.jpg` by relative path, and creates/opens `rr99_save.db` in the
current working directory. Delete `rr99_save.db` to reset progress; it is
gitignored.

### 2.4 Tests

```bash
ctest --test-dir build --output-on-failure
# or run the binary directly for the full per-test log:
./build/rr99_tests
```

The suite is a custom harness (`test/TestHarness.h`), not GoogleTest/Catch2. It
is headless: tests do not initialize SDL or create a `Renderer`. They link
`rr99_core` and use an in-memory SQLite database where needed.

### 2.5 Sanitizers

```bash
cmake -B build-asan -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON -DENABLE_UBSAN=ON
cmake --build build-asan --parallel "$(nproc)"
ctest --test-dir build-asan --output-on-failure
```

`cmake/CompilerFlags.cmake` adds the flags. CI runs this configuration.

### 2.6 Formatting and static analysis

```bash
# CI parity (checks src/ only):
find src/ -name '*.cpp' -o -name '*.h' | xargs clang-format -i

# Optional: same style for tests
find test/ -name '*.cpp' -o -name '*.h' | xargs clang-format -i

# clang-tidy (needs a compile_commands.json):
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
run-clang-tidy -p build -quiet -warnings-as-errors=* src/
```

CI uses clang-format 20. The clang-tidy config enables a deliberately small set:
macro usage, a few `modernize-*` checks, container `empty()`, identifier naming
(constexpr variables are `k` + CamelCase), redundant `typename`, and uppercase
integer literal suffixes. Warnings are errors in CI.

### 2.7 CI

`.github/workflows/ci.yml` runs four jobs: format (`src/`, clang-format 20),
Release build, Debug build + `ctest`, and ASan/UBSan build + `ctest`.
`.github/workflows/clang-tidy.yml` is a separate workflow that runs
`run-clang-tidy` on `src/`.

---

## 3. Repository map

```
CMakeLists.txt                 root build
cmake/                         compiler flags, SDL2 finder, platform toolchains
resources/                     OpenSans.ttf, menu.jpg, version.h.in
src/
  main.cpp                     entry point: seed RNG, config, DB, MenuState
  core/                        Game loop/state stack, GameState, Config, Random, EventBus
  db/                          SQLite wrapper + Schema.sql
  physics/                     TrackSegment, Train, CoasterPhysics
  track/                       TrackLayout, TrackBuilder, TrackElements, TrackValidator
  game/                        all GameState modes + scoring/happiness/passengers/power-ups
  input/                       InputManager (keyboard/gamepad/touch) + InputState
  render/                      Renderer, Sprite, SpriteSheet, Camera, particles, weather
  render/ui/                   HUD, LevelSelectScreen, LoadingScreen, MenuTheme
  platform/                    FileSystem, EmscriptenFS, AndroidFS, iOSFS
  tools/                       LevelEditor (hidden dev tool; currently disconnected)
test/                          custom harness + subsystem tests
```

There is **no** `src/audio/` and **no** `assets/` directory yet, despite what
`README.md` and `TODO.md` describe. `src/audio` appears in
`target_include_directories` but does not exist; that is harmless.

---

## 4. Runtime architecture

### 4.1 Entry point and main loop

`src/main.cpp`:

1. `Random::seed(42)` — deterministic run sequence.
2. `Config::instance().load()` — currently a no-op (empty path).
3. Opens `rr99_save.db` and calls `DatabaseManager::createTables()`.
4. `SDL_Init(SDL_INIT_VIDEO)`, queries the display, creates a `Game`, and
   initializes it with a **450-pixel-wide** window and the display height.
5. Pushes `MenuState` and calls `Game::run()`.

`Game::initialize` calls `SDL_Init` again with video/audio/events/gamecontroller/
haptic/timer, creates the `Renderer`, loads `resources/OpenSans.ttf`, and
initializes `InputManager`.

`Game::run` is a fixed-timestep loop:

- `FIXED_DT = 1/60`.
- Frame time is capped at 0.25 s; an accumulator drives zero or more fixed ticks.
- Input is collected once per frame and delivered **once** to the top state
  (one-shot key presses must not be applied per fixed step).
- Slow motion (`Game::setSlowMotion`) halves `dt`; nothing currently calls it.
- Pause (`Escape`) toggles `m_paused`: input and ticks stop, drawing continues.
  There is no pause menu.
- The top state is drawn every frame; only the top state is ticked/drawn. The
  stack does not render underlying states.

### 4.2 State stack and modes

`GameState` (`src/core/GameState.h`) is the interface:

```cpp
virtual void enter();
virtual void exit();
virtual void tick(float dt) = 0;
virtual void draw(Renderer& renderer) = 0;
virtual void handleInput(const InputState&);
```

`Game` owns `std::vector<std::unique_ptr<GameState>>` and exposes
`pushState`, `popState`, `replaceState`, `getCurrentState`. Pushing calls
`enter()`; popping calls `exit()`.

Modes:

| State | Role |
|---|---|
| `MenuState` | animated main menu; pushes Career/Survival/HotSeat/GhostRace/Credits. Options does nothing. |
| `CareerState` | loads `ProgressManager`, shows `LevelSelectScreen`, starts procedural level + `PlayState`, records result, unlocks next level. |
| `SurvivalState` | loading screen, endless procedural runs, accumulates score, increases difficulty. |
| `HotSeatState` | two turns; each turn starts a fresh procedural track and a different train type. |
| `GhostRaceState` | level picker then `PlayState`; shows the score afterward. No ghost recording/playback. |
| `CreditsState` | auto-scrolling credits roll. |
| `PlayState` | the shared gameplay state used by every mode. |

### 4.3 Gameplay pipeline

```
TrackBuilder::generateProcedural(level, segmentCount)
        │
        ├── TrackLayout (segments + metadata: level, theme, par time, weather, required train)
        └── TrackElements (tokens, power-ups, hazards)

Mode state ──> PlayState::setLevelData(track, elements)
              PlayState::setTrainType(...)
              PlayState::setLevelNumber(...)
              Game::pushState(PlayState)
                        │
                        ▼
PlayState::enter() ──> setupRun(): Train, ScoreManager, PowerUpManager,
                        HappinessSystem, PassengerSystem, Camera, particles,
                        weather, HUD; precomputes segment start positions.
                        │
                        ▼
tick(dt): physics -> power-ups -> element collection -> crash check ->
          passengers -> happiness -> score -> camera -> particles -> weather ->
          HUD -> completion check.
                        │
                        ▼
crash/complete -> Game::setLevelResult(completed, levelNumber, score, stars)
                  PlayState waits ~2 s, then pops itself.
                        │
                        ▼
Parent mode polls Game::getLevelResult() in its tick, records progress,
clears the result, and returns to its own UI.
```

`PlayState` owns the run; parent states own progression. Do not have a mode read
`LevelResult` while `PlayState` is still on top — the parent is not ticked until
`PlayState` pops.

### 4.4 Physics and track model

- `TrackSegment` has 8 types: `Straight`, `Curve`, `Drop`, `Jump`, `Loop`,
  `Tunnel`, `WaterSplash`, `FallingTrack` (plus `COUNT`). `README.md` says "6
  track element types"; the enum is the source of truth.
- `SegmentProperties`: `heightDelta`, `length`, `frictionCoeff`,
  `minSafeSpeed`, `maxSafeSpeed`, `gForceMultiplier`, `crashType`.
- `CoasterPhysics::tick` applies acceleration/braking, drag, gravity, optional
  nitro, speed clamp, car position update (cars are kept `CAR_SPACING` apart),
  G-force calculation, and crash detection. Constants live in
  `CoasterPhysics.h` (`GRAVITY`, `NITRO_IMPULSE`, `CAR_SPACING`,
  `DRAG_REFERENCE`, `NITRO_SPEED_CAP`).
- Crash types: `Derailment` (speed outside the safe window), `LoopOvershoot`
  (too slow in a loop), `FallingTrackFailure` (outside the window),
  `WaterSplashBump` (too fast; ejects a passenger but does not crash).
- `Train` has 3 types (Light/Medium/Heavy) with different mass, drag, max speed,
  grip, acceleration, braking, car count, and passengers per car.
- `TrackLayout` owns `unique_ptr<TrackSegment>` and metadata. `TrackValidator`
  checks connectivity, gaps, finish reachability, loop speeds, and element
  references.

### 4.5 Scoring, happiness, passengers

- `ScoreManager`: 100 points per token; speed bonus of 10/s while happiness is
  above 0.6; time bonus of 5 points per second under par; final score is
  multiplied by happiness and passenger multipliers. Stars: 1 at 1000, 2 at
  2500, 3 at 5000.
- `HappinessSystem`: starts at 0.5. Each `update` call (not per second) moves
  happiness by fixed increments depending on how close the current speed is to
  the segment's sweet spot. Levels: Miserable/Bored/Neutral/Happy/Thrilled;
  score multiplier 0.5/0.75/1.0/1.25/1.5.
- `PassengerSystem`: eject passengers when G-force exceeds thresholds; score
  multiplier from 0.5 (all lost) to 2.0 (all retained).
- Power-ups are declared in `TrackElements.h` (`NitroBoost`, `StickyWheels`,
  `Wings`, `Magnet`, `SlowMotion`) with durations in `TrackElements.cpp`.
  **Only NitroBoost currently has a gameplay effect** (one-off impulse plus
  sustained acceleration while active). The others are flags with no consumer.

### 4.6 Persistence

- `DatabaseManager` is a singleton wrapping SQLite. `initialize(path)` is
  one-shot: once initialized, later calls return `true` without switching
  databases. `execute` uses `sqlite3_exec`; `queryExec` prepares a statement and
  invokes a callback per row.
- `createTables()` hardcodes the schema. **`src/db/Schema.sql` is not read by the
  game**; it is used by a test that verifies the two schemas agree. If you change
  the schema, update both.
- Tables: `schema_version`, `levels`, `scores`, `ghost_runs`, `settings`,
  `achievements`. There is no migration framework; `schema_version` is unused.
- `ProgressManager` reads `levels` and writes with an upsert in
  `setLevelScore`. `save()` is a no-op because writes are immediate. Unlock
  state is derived from `stars > 0` on load, so a completion that earns 0 stars
  may not stay unlocked after a reload.
- `ghost_runs` exists but nothing writes or reads it.
- SQL in `ProgressManager` is built by string concatenation. Values are integers
  today; use prepared statements for any new string data.

### 4.7 Rendering and UI

- `Renderer` owns the SDL window/renderer and font cache. It provides rectangles,
  gradients, rounded rects, thick lines, circles, and two text APIs:
  `drawText`/`textWidth` (legacy, three fixed font sizes) and
  `drawTextPx`/`textWidthPx` (exact pixel size, bold, outline; preferred for the
  menu).
- `Sprite`/`SpriteSheet` are thin SDL texture wrappers; `SpriteSheet` supports
  frame animation. They are compiled but not used by the main game.
- `Camera` follows the track and computes zoom, but `PlayState::drawTrack` uses a
  fixed 2× scale and a fixed `trackBaseY`; the camera is currently not applied to
  drawing. Parallax helpers are unused.
- `ParticleSystem` is a fixed-size particle pool; `PlayState` emits particles at
  hard-coded coordinates (100, 100), not at the train/token position.
- `WeatherSystem` draws screen-space rain/snow/lightning based on
  `TrackMetadata::weather`.
- UI: `HUD` (speed/tokens/happiness/passengers/power-up/time/score),
  `LevelSelectScreen` (99-cell grid, 5 columns), `LoadingScreen` (simulated
  ~1.5 s progress), `MenuTheme` (palette, easing, key hints, `MenuBackground`
  with `resources/menu.jpg`).

### 4.8 Input

- `InputState` is a per-frame snapshot: `accelerating`, `braking`,
  `pause_pressed`, `menu_up`, `menu_down`, `menu_confirm`, `menu_cancel`.
- Default keyboard bindings: Left = accelerate, Right = brake, Escape = pause,
  Up/Down = menu, Return = confirm, **Backspace = cancel**.
- Gamepad defaults: D-pad left/right, Start, D-pad up/down, A, B.
- `InputManager` supports rebinding, gamepad open/close, rumble, and touch zones.
  **Nothing in the game calls `openGamepad`, `setTouchLayout`, or `rumble`**, so
  only the keyboard works out of the box. There are no mouse events in
  `InputState`.

### 4.9 Platform layer

- `FileSystem` returns `assets/<path>` and `saves/<file>`, but it is not called
  anywhere. The game uses `resources/...` and `rr99_save.db` directly.
- `EmscriptenFS`, `AndroidFS`, and `iOSFS` are placeholders. The Emscripten
  `EM_ASM` block contains malformed JavaScript tokens (`! = =`, `= >`) and the
  web build is not exercised.
- `cmake/Emscripten.cmake`, `Android.cmake`, and `iOS.cmake` exist but are not
  validated by CI.

---

## 5. Conventions

### 5.1 Naming and formatting

| Kind | Style | Example |
|---|---|---|
| Namespace | lowercase | `rr99`, `menu_theme`, `rr99test` |
| Types / enums | PascalCase | `PlayState`, `SegmentType`, `PowerUpType` |
| Functions / methods | PascalCase | `getSegmentAtPosition`, `handleCrash` |
| Member variables | `m_` + camelCase | `m_trainType`, `m_totalTime` |
| Locals / parameters | camelCase | `frontPos`, `segmentCount` |
| `constexpr` constants | `k` + PascalCase | `kPi`, `kPink`, `kSegmentMin` |
| Macros | `RR99_` + uppercase | `RR99_TEST`, `RR99_VERSION_STRING` |
| Test names | snake_case | `tokens_add_their_point_value` |

- 4-space indentation, no tabs, 128-column limit, pointer aligned left
  (`Type* ptr`), braces on the same line for functions/classes.
- `nullptr`, `override`, `std::make_unique`, `std::clamp`, `std::abs`.
- Prefer `constexpr` over macros for constants; the clang-tidy config enforces
  the `k` prefix.
- Integer literal suffixes should be uppercase (`U`, `L`, `UL`, `LL`, `ULL`);
  float literals use lowercase `f` (`1.0f`).

### 5.2 Headers and includes

- Guards: `RR99_<DIR>_<FILE>_H`, e.g. `RR99_GAME_PLAYSTATE_H`,
  `RR99_RENDER_UI_HUD_H`. Test headers use `RR99_TEST_..._H`.
- Include order (clang-format regroups): own header, then quoted project
  headers, then angle-bracket/SDL/system headers, alphabetized within groups.
- Cross-directory includes use the include root, e.g. `#include "core/Game.h"`;
  same-directory includes may be local, e.g. `#include "GameState.h"`.
- Forward-declare in headers where possible; include in `.cpp`.
- Do not put `using namespace` in headers. Tests commonly use
  `using namespace rr99;` at file scope.

### 5.3 Ownership and errors

- Own with `std::unique_ptr`; raw pointers are non-owning (often returned from
  getters and immediately null-checked). `TrackLayout` owns its segments;
  `Game` owns states; `PlayState` owns its systems.
- Public APIs generally return `bool` for success/failure and log to
  `std::cerr`. There is no logging framework, exception policy, or `Result<T>`
  type. `std::stoi`/`std::stof` in the track parser are not guarded against
  malformed input.
- No RTTI restrictions: `EventBus` uses `typeid`/`std::any`.
- `EventBus` is header-only and currently only constructed by `Game`; nothing
  publishes or subscribes to events yet.

### 5.4 Tests

- `test/TestHarness.h` provides:
  - `RR99_TEST(name) { ... }` — registers and defines a test.
  - `CHECK(cond)`, `CHECK_MSG(cond, msg)`.
  - `CHECK_EQ(actual, expected)`, `CHECK_NEAR(actual, expected, tolerance)`.
- Tests are auto-registered at static initialization; `TestMain.cpp` runs them
  in registration order and exits non-zero on failure.
- A test whose name starts with `DISABLED_` is skipped (counts as skipped, not
  failed). Use it only to document a known gap; rename it when fixed. There are
  currently no disabled tests.
- Database tests include `DatabaseFixture.h` and call
  `rr99test::ensureDatabase()`, which opens the singleton on `:memory:` and
  creates tables. Reset tables per test (`DELETE FROM levels`) so ordering does
  not matter.
- File tests use `std::filesystem::temp_directory_path() / "rr99_test_..."` and
  remove the file afterward.
- `RR99_SOURCE_DIR` is defined for tests and points at the repository root
  (used by `test_database.cpp` to read `Schema.sql`).
- Keep tests headless: no `SDL_Init`, no `Renderer`, no window. Test pure
  logic/systems; verify UI and input manually.

### 5.5 Commits and handoff

- Keep `handoff.md` current during multi-step work; never commit it.
- Commit messages: short subject, optional one- or two-line body. Do not add
  Claude/AI attribution or `Co-Authored-By` trailers.
- Do not commit `build/` or `*.db` (already gitignored).

---

## 6. Recipes

### 6.1 Add a track segment type

1. `src/physics/TrackSegment.h`: add the value **before `COUNT`**.
2. `src/physics/TrackSegment.cpp`: add default properties in
   `getDefaultProperties` and a name in `getTypeName`.
3. `src/track/TrackBuilder.cpp`: map a JSON name in `parseSegmentType`; include
   it in `generateDefinition` if procedural generation should produce it.
4. `src/game/PlayState.cpp`: add a color/branch in `drawTrack`; add crash or
   collection behavior in `CoasterPhysics`/`PlayState` if needed.
5. `src/tools/LevelEditor.cpp`: add preview/canvas colors; the palette iterates
   `SegmentType::COUNT` automatically.
6. Tests: extend `test/test_physics.cpp` (properties/crash) and
   `test/test_track.cpp` (layout/round-trip). Add a validator case if the type
   has special constraints.
7. Build, run the full suite, format touched `src` files, and update `TODO.md`
   only when the type is genuinely playable.

### 6.2 Add a power-up

1. `src/track/TrackElements.h`: add the enum value before `COUNT`.
2. `src/track/TrackElements.cpp`: add `getPowerUpName` and
   `getPowerUpDuration` cases.
3. `src/game/PowerUpManager.h/.cpp`: add an `isXActive()` flag and apply the
   effect in `update` (or pass the flag into `CoasterPhysics`).
4. `src/game/PlayState.cpp`: wire the effect into the tick (for slow motion, call
   `m_game->setSlowMotion(true/false)` — currently unused). Collection is
   generic; no per-type code is needed there.
5. `src/game/PlayState.cpp::drawElements`: add a pickup color.
6. `src/render/ui/HUD.cpp` is generic; no change needed unless the label should
   differ.
7. `src/tools/LevelEditor.cpp::drawElementIcons`: add a color if the editor is
   ever wired up.
8. Tests: extend `test/test_powerups.cpp` with activation, single-active rule,
   duration, and the new effect.
9. Remember: only one power-up may be active at a time; `activate` replaces the
   current one.

### 6.3 Add a game mode

1. Create `src/game/MyModeState.h/.cpp` deriving from `GameState`. Take `Game&`
   in the constructor; implement `enter`, `exit`, `tick`, `draw`, `handleInput`.
2. Add the entry to `MenuState::MenuOption` and `kEntries` in
   `src/game/MenuState.cpp`; push the new state from the `menu_confirm` switch.
3. Build a `TrackLayout`/`TrackElements` (procedural or `TrackBuilder::loadFromFile`),
   create `PlayState`, set data/train/level, and `pushState`.
4. After `PlayState` pops, poll `Game::getLevelResult()` in `tick`, record what
   you need, call `clearLevelResult()`, and return to your UI.
5. CMake picks up the new `.cpp` automatically (re-run configure if needed).
6. Manual check: menu → mode → play → crash and complete → result → return;
   Backspace/Escape behavior; resize.
7. If the mode persists anything, use `ProgressManager`/`DatabaseManager` and add
   a DB test.

### 6.4 Add a database column or table

1. Update `src/db/Schema.sql` **and** `DatabaseManager::createTables()`; the game
   uses the hardcoded schema, while tests verify the SQL file.
2. Add a column check in `test/test_database.cpp` if the table is part of the
   contract.
3. Update `ProgressManager` (or the owning system) to read/write it. Prefer
   `queryExec` for reads and prepared statements for string data.
4. There is no migration system; existing `rr99_save.db` files will not gain new
   columns automatically. For a schema change, either add a migration or document
   that the save must be deleted.

### 6.5 Add a test

1. Create `test/test_<area>.cpp` and include `TestHarness.h` (plus
   `DatabaseFixture.h` for DB tests).
2. Write `RR99_TEST(snake_case_name) { ... }` with `CHECK`/`CHECK_EQ`/
   `CHECK_NEAR`.
3. Keep it deterministic: seed `Random` if the code under test uses it; use
   fixed `dt` values (`1.0f / 60.0f` is the convention).
4. For DB tests, reset the relevant table first and clean up temp files.
5. Build and run `ctest`; the glob picks the file up automatically.

---

## 7. Verified gaps and traps

These were verified in the current tree. They are not necessarily bugs to fix in
every task, but do not assume the corresponding feature works.

### Features that are stubs or disconnected

1. **Options is a no-op.** `MenuState` has an Options entry, but
   `case Options: break;`.
2. **The level editor is disconnected and incomplete.** `LevelEditor` is never
   instantiated; `handleInput` is empty; `InputState` has no mouse events;
   editor elements are never rebuilt into `TrackElements` or saved; play-test is
   a fake speed decay. The toolbar/palette draw, but cannot be driven.
3. **`TrainSelector` is unused.** It compiles but no mode shows it; every mode
   hard-codes a train type.
4. **Ghost Race has no ghost.** Nothing records or plays back inputs, and
   `ghost_runs` is unused. The mode is a score attack with a level picker.
5. **No authored 99 tracks.** Career/Survival/HotSeat/Ghost all call
   `TrackBuilder::generateProcedural`. `TrackBuilder::loadFromFile` exists but
   no mode uses it, and `assets/` does not exist.
6. **Audio is absent.** `src/audio` does not exist; SDL2_mixer is linked but no
   music or SFX is loaded.
7. **Power-ups are mostly stubs.** Only NitroBoost affects physics. Sticky
   Wheels, Wings, and Magnet flags are never consulted; SlowMotion does not call
   `Game::setSlowMotion`.
8. **Hazards are not simulated.** `Hazard`/`HazardType` exist and the validator
   checks references, but `PlayState` never triggers a hazard.
9. **The camera is not used for drawing.** `Camera::followTrack` runs each tick,
   but `PlayState::drawTrack` uses fixed coordinates; parallax helpers are
   unused.
10. **Gamepad, touch, and rumble are dormant.** Nothing calls `openGamepad`,
    `setTouchLayout`, or `rumble`. Keyboard is the only working input path.
11. **`Config` is a stub.** `m_filePath` is empty, so `load()`/`save()` are
    no-ops; keybindings are not serialized; there is no options UI.
12. **`FileSystem` is unused.** Paths are hardcoded relative to the CWD.
    Android/iOS/Emscripten filesystem classes are placeholders.

### Persistence and data

13. **`Schema.sql` is not applied at runtime.** `DatabaseManager::createTables`
    hardcodes the schema. Update both, and note there is no migration path for
    existing save files.
14. **`ProgressManager::save()` is a no-op.** Writes happen inside
    `setLevelScore`; unlock state is recomputed from `stars > 0` on load, so a
    0-star completion may not persist the next-level unlock.
15. **SQL is concatenated in `ProgressManager`.** Values are ints today; use
    prepared statements for new string data.
16. **`DatabaseManager::initialize` is one-shot.** Once open, calling it with a
    different path returns `true` without switching. Tests rely on the singleton
    being initialized with `:memory:` once.
17. **The track "JSON" parser is ad-hoc.** `TrackBuilder::loadFromFile` scans for
    specific keys and the first `[...]`; it is not a general JSON parser. Saving
    writes valid JSON, but do not add nested structures without replacing the
    parser.

### Runtime and UI

18. **The window is 450 px wide** (`main.cpp`) and `setLogicalSize` is never
    called. UI layout is tuned for a narrow portrait-ish window; there is no
    aspect-ratio/letterbox strategy.
19. **README control drift:** the code binds menu cancel to **Backspace**, not
    Escape; pause is Escape only (P is not bound). README says Escape for back
    and P for pause.
20. **Pause has no menu.** Escape toggles a global pause that stops input/ticks
    but keeps drawing the current frame.
21. **`Game::setSlowMotion` and `Game::getTargetFPS` are unused.**
22. **Happiness is per-update, not per-second.** Fixed timestep makes it stable,
    but tests that call `update` a different number of times will see different
    values.
23. **Particles are emitted at fixed coordinates** (100, 100) in `PlayState`, not
    at the train/token.
24. **Weather is screen-space**, not tied to the camera/world.
25. **`m_focused` is set but never used**; losing focus does not pause.
26. **`main.cpp` seeds RNG with 42.** Procedural tracks are deterministic for a
    given call sequence; seed explicitly in tests that depend on RNG.

### Build/platform

27. **`src/audio` is listed as an include directory but does not exist.** This is
    harmless; do not add a dependency on it without creating the directory.
28. **The Emscripten `EM_ASM` JavaScript is malformed** (`! = =`, `= >`), and the
    web build is not tested. Android/iOS are placeholders.
29. **CI formats only `src/`**, not `test/`. New test code should still follow
    the style, but a test-only formatting diff will not fail CI.
30. **The tests do not cover rendering, input, or mode transitions.** Manual
    play-testing is required for UI changes.

---

## 8. Definition of done

Before handing work back:

- [ ] `cmake --build build --parallel "$(nproc)"` succeeds in Debug.
- [ ] `ctest --test-dir build --output-on-failure` passes (all tests, no
      unexpected skips).
- [ ] New logic has tests; edge cases (zero, negative, boundary speeds, empty
      tracks) are covered.
- [ ] Touched `src/` files are clang-format clean.
- [ ] `run-clang-tidy` is clean if you changed `src/` (CI treats warnings as
      errors).
- [ ] UI/input/mode changes were manually run from the repository root.
- [ ] `TODO.md` is updated only for genuinely complete features; stubs stay
      unchecked or are described honestly.
- [ ] `handoff.md` is current if the task is multi-step; it is not committed.
- [ ] Commit messages are short and have no AI attribution.

If a change affects architecture, commands, or the gap list above, update this
file and the relevant skill.
