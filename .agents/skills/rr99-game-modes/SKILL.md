---
name: rr99-game-modes
description: Work on Rollercoaster Revolution 99 game states and modes — the state stack, MenuState wiring, Career, Survival, Hot Seat, Ghost Race, Credits, pause behavior, and the PlayState result contract. Use when adding a mode, fixing mode transitions, or changing menu/level-select flow.
---

# RR99 Game Modes

Use this skill for changes in `src/core/Game.*`, `src/core/GameState.h`,
`src/game/*State.*`, and menu/level-select flow. Read `AGENTS.md` §4.1–4.3.

## 1. State stack rules

`Game` owns `std::vector<std::unique_ptr<GameState>>`.

- `pushState(state)` calls `state->enter()` and appends.
- `popState()` calls `exit()` on the top state and removes it.
- `replaceState(state)` exits/pops the top, then enters/pushes the new one.
- Only the **top** state is ticked and drawn. Underlying states are frozen.
- Input is delivered **once per frame** to the top state, before fixed ticks.
  Do not apply one-shot menu presses inside `tick` as if they were held.
- `tick(dt)` runs at a fixed 1/60; `draw` runs every rendered frame.
- Global pause (Escape) stops input and ticks but keeps drawing. There is no
  pause menu.
- `Game::run` caps frame time at 0.25 s and uses an accumulator.

`GameState` interface (`src/core/GameState.h`):

```cpp
virtual void enter();
virtual void exit();
virtual void tick(float dt) = 0;
virtual void draw(Renderer& renderer) = 0;
virtual void handleInput(const InputState&);
```

## 2. The PlayState result contract

`PlayState` is shared by every mode. A mode starts a run like this:

```cpp
auto track = TrackBuilder().generateProcedural(level, 15);
auto elements = std::make_unique<TrackElements>();
TrackBuilder().generateProceduralElements(*elements, *track, level);

auto play = std::make_unique<PlayState>(*m_game);
play->setLevelData(std::move(track), std::move(elements));
play->setTrainType(TrainType::Medium);
play->setLevelNumber(level + 1);
m_game->pushState(std::move(play));
m_handlingResult = true;
```

When the run ends, `PlayState`:

1. Calls `Game::setLevelResult(completed, levelNumber, score, stars)`.
2. Waits ~2 seconds.
3. Pops itself.

The parent mode polls in `tick` **after** `PlayState` has popped:

```cpp
if (m_handlingResult) {
    auto& result = m_game->getLevelResult();
    if (!result.active) return;
    // record result ...
    m_game->clearLevelResult();
    m_handlingResult = false;
    // return to your UI
}
```

Rules:

- Set the result exactly once per run.
- Clear it in the parent; stale results cause the next run to be recorded twice.
- Do not read it while `PlayState` is still on top — the parent is not ticked.
- `levelNumber` is 1-based in `LevelResult`; `ProgressManager` is 0-based.

## 3. Mode status (verified)

| Mode | State | Current behavior |
|---|---|---|
| Main menu | `MenuState` | Animated menu. Career/Survival/Hot Seat/Ghost Race/Credits work. **Options is a no-op.** |
| Career | `CareerState` | Loads progress, shows `LevelSelectScreen`, generates a procedural track per level, records score/stars, unlocks next. 99 cells, 5 columns. |
| Survival | `SurvivalState` | Loading screen, endless procedural runs, accumulates score, difficulty++ after each run. No persistent high score. |
| Hot Seat | `HotSeatState` | Two turns. Each turn generates a **fresh** procedural track and uses Light for P1, Heavy for P2. It is not the same track for both players. |
| Ghost Race | `GhostRaceState` | Level picker then a normal run; shows the score. **No ghost recording or playback.** |
| Credits | `CreditsState` | Auto-scrolling roll; Up/Down nudges, Enter/Backspace returns. |
| Gameplay | `PlayState` | Shared run state; see `rr99-gameplay-systems`. |

`TrainSelector` exists but is unused; every mode hard-codes a train type.

## 4. Add a mode

1. Create `src/game/MyModeState.h/.cpp`:

```cpp
class MyModeState : public GameState {
public:
    explicit MyModeState(Game& game);
    void enter() override;
    void exit() override;
    void tick(float dt) override;
    void draw(Renderer& renderer) override;
    void handleInput(const InputState& input) override;

private:
    Game* m_game;
    bool m_handlingResult = false;
};
```

2. `src/game/MenuState.h`: add an entry to `MenuOption` before `COUNT`.
3. `src/game/MenuState.cpp`: add a row to `kEntries` (same order) and a
   `case` in the `menu_confirm` switch that pushes the new state.
4. Implement the mode:
   - `enter()`: reset state, load progress if needed.
   - `handleInput()`: menu navigation and confirm/cancel.
   - Start a run by building track/elements and pushing `PlayState`.
   - `tick()`: poll `LevelResult` after the run.
   - `draw()`: your own UI; there is no inherited background.
5. CMake picks up the new `.cpp` automatically; re-run configure if needed.
6. If the mode persists data, use `ProgressManager`/`DatabaseManager` and add a
   DB test.

## 5. Manual test checklist

Automated tests do not cover states, menus, or input. After changing a mode:

- [ ] Menu → mode opens without a crash.
- [ ] The run starts, accelerates/brakes, and can crash and complete.
- [ ] The result is recorded once; returning to the mode shows updated state.
- [ ] Backspace cancels/returns; Escape pauses (and unpauses).
- [ ] Enter/Space confirms; Up/Down navigates.
- [ ] Resize the window; layout still reads.
- [ ] Re-enter the mode; no stale score/result/state.
- [ ] Delete `rr99_save.db` and repeat the first-run path.

## 6. Pitfalls

- **Input is one-shot per frame.** A `menu_confirm` flag is true for one frame;
  do not consume it in `tick` (which may run zero or multiple times).
- **Parent states are not ticked while `PlayState` is on top.** Handle results
  only after it pops.
- **`Game::LevelResult` is global.** Clear it, or the next run inherits it.
- **Pause is global.** A mode cannot implement its own pause by ignoring
  `pause_pressed`; `Game` already stops ticks.
- **Menu cancel is Backspace**, not Escape; Escape is pause. README is wrong.
- **Options does nothing.** Adding options means adding a state or a menu branch,
  not just filling in `Config`.
- **Ghost Race is a score attack.** Do not claim ghost playback until
  `ghost_runs` is written/read and a ghost train is rendered.
- **Hot Seat uses a new track per turn.** If the design requires the same track,
  generate it once in `enter()` and reuse it for both turns.
- **Career unlock persistence depends on stars.** A 0-star completion may not
  stay unlocked after `ProgressManager::load`; fix that if your mode relies on
  the same rule.
