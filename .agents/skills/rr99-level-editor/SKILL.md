---
name: rr99-level-editor
description: Work on Rollercoaster Revolution 99 track authoring and the hidden LevelEditor — the editor's current disconnected state, wiring it into the game, mouse input, track JSON format, TrackBuilder load/save, and validation. Use when authoring tracks, finishing the editor, or debugging track files.
---

# RR99 Level Editor

Use this skill for `src/tools/LevelEditor.*`, `TrackBuilder` JSON, track
authoring, and any task that mentions the hidden level editor. Read
`AGENTS.md` §4.4 and §7 first.

## 1. Current state (verified)

The editor is **not usable yet**:

- `LevelEditor` is never instantiated anywhere in `src/` (only its own files).
- `LevelEditor::handleInput(const InputState&)` is empty: `(void)input;`.
- `InputState` has no mouse position/buttons; `LevelEditor` has mouse handlers
  (`handleCanvasClick`, `handlePaletteClick`) but nothing calls them.
- `initialize()` advertises `[1-8]`, `[S]`, `[L]`, `[P]`, but no key handling
  exists.
- `m_editorElements` is drawn but never rebuilt into `m_elements`; `saveTrack`
  writes segments only, so tokens/power-ups/hazards are lost.
- `playTest()` uses a fake speed decay (`GRAVITY * 0.016 * 0.5`) and stops at
  zero; it does not run `CoasterPhysics` or `PlayState`.
- `validateTrack()` uses `m_elements`, which is always empty.
- The editor draws a full-screen toolbar/palette/canvas/properties layout, but
  without input it is a static screen.

Do not describe it as working. If a task says "use the editor", you likely need
to wire it first or author JSON directly.

## 2. Track JSON format

`TrackBuilder::saveToFile` writes:

```json
{
    "level": 1,
    "theme": "default",
    "par_time": 62,
    "weather": "rain",
    "required_train": 1,
    "segments": [
        { "type": 0 },
        { "type": 2, "height": -30 },
        { "type": 4, "height": 50 }
    ]
}
```

- `type` is the `SegmentType` integer (0–7) or a name accepted by
  `parseSegmentType`: `straight`, `curve`, `drop`, `jump`, `loop`, `tunnel`,
  `water_splash`, `falling_track`.
- `height` is optional; omitted means the segment's default `heightDelta`.
  `Drop` is forced negative in `loadFromDefinition`.
- `weather` is optional (`rain`, `snow`, `lightning`, `none`/empty).
- `required_train` is optional (`0` Light, `1` Medium, `2` Heavy).
- `level` is informational; the mode sets the actual level number.

`loadFromFile` is **not a real JSON parser**. It scans for the specific keys
above and the first `[...]` after `"segments"`, then parses `{...}` objects. It
does not handle nesting, escapes, comments, or multiple arrays. Do not extend
the format with nested objects unless you replace the parser (or add a real JSON
dependency, which needs approval).

## 3. Authoring tracks without the editor

1. Write the JSON by hand in the format above, or generate it with a small
   script.
2. Load it with `TrackBuilder().loadFromFile(path)` and inspect the result:
   `getSegmentCount()`, `getTotalLength()`, metadata.
3. Validate with `TrackValidator::validate` (and `validateWithElements` if you
   have elements).
4. To use it in a mode, replace the `generateProcedural` call in that mode with
   `loadFromFile`, and provide elements separately (there is no element
   load/save path yet).
5. Add a round-trip test in `test/test_track.cpp`:
   - build a layout,
   - `saveToFile` to a temp path,
   - `loadFromFile`,
   - compare segment count/types/heights and metadata,
   - remove the temp file.

There is no `assets/tracks/` directory yet; create one only if the mode is
actually wired to read it.

## 4. Wiring the editor into the game

Minimum viable path:

1. **Input:** add mouse fields to `InputState` (`mouseX`, `mouseY`,
   `mouseDown`, `mousePressed`) and populate them in `InputManager::processEvent`
   from `SDL_MOUSEMOTION`/`SDL_MOUSEBUTTONDOWN`/`SDL_MOUSEBUTTONUP`.
2. **Ownership:** create a `LevelEditor` in `Game` (or a dedicated dev state),
   call `initialize()` once, and route `tick`/`draw`/`handleInput` when visible.
3. **Toggle:** add a dev key (e.g. F1) in `InputManager`/`InputState`; do not
   ship it in the normal menu unless intended.
4. **Mouse routing:** call `handlePaletteClick`/`handleCanvasClick` with the
   canvas rect used by `drawCanvas`. The editor currently computes layout
   internally in `draw`, so factor the rects into members or a helper.
5. **Elements:** when placing tokens/power-ups/hazards, append to
   `m_editorElements`; `rebuildLayout()` must also rebuild `m_elements` and
   `TrackBuilder::saveToFile` must write them (the current JSON format has no
   element section — extend it deliberately).
6. **Play-test:** replace the fake decay with a real `PlayState` run, or a
   lightweight `CoasterPhysics` simulation using the rebuilt layout. The current
   `playTest()` is not representative.
7. **Validation:** call `validateTrack()` after edits and surface
   `ValidationResult.errors/warnings`; currently only a count is shown.

## 5. Finishing checklist

- [ ] Editor opens from a dev key and closes back to the previous state.
- [ ] Mouse hover/click selects palette segments and canvas segments.
- [ ] Place/delete/move segment works; element indices stay consistent.
- [ ] Token/power-up/hazard placement updates `m_elements`.
- [ ] Save writes segments **and** elements; load restores both.
- [ ] Validation reports real errors/warnings.
- [ ] Play-test uses the real physics and can be stopped.
- [ ] A round-trip test covers the extended JSON.
- [ ] The editor is not exposed in the normal menu unless intended.
- [ ] `AGENTS.md` §7 is updated (remove the "disconnected" gap once true).

## 6. Pitfalls

- `LevelEditor` is compiled into `rr99_core`; it is dead code, not an error.
- `TrackBuilder::saveToFile` writes `type` as an integer; hand-written names
  still load, but a save/load round-trip will normalize to integers.
- `Drop` heights are forced negative on load; do not rely on a positive value.
- `TrackBuilder` silently falls back to `Straight` for unknown type names or
  out-of-range integers.
- `TrackValidator` checks references and reachability, not visual/geometry
  correctness.
- The editor's `m_canvasZoom` is also used as grid spacing; changing it affects
  hit-testing.
- There is no undo/redo and no dirty-state prompt.
