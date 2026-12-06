---
name: rr99-build-and-test
description: Build, run, test, format, and sanitize Rollercoaster Revolution 99 (C++20/SDL2/CMake). Use when configuring the project, fixing compile or link errors, running the game or ctest, reproducing CI, or checking clang-format/clang-tidy.
---

# RR99 Build and Test

Use this skill whenever the task starts with "build", "run", "test", "CI",
"format", or "why won't it compile" in this repository.

## 1. Configure and build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel "$(nproc)"
```

- `rr99_core` is a static library of every `src/**/*.cpp` except `main.cpp`.
- `RollercoasterRevolution99` is the game.
- `rr99_tests` is the custom test runner.
- Source globs use `CONFIGURE_DEPENDS`; new `.cpp` files are picked up on the
  next build. If a target looks stale, re-run the configure command.
- Dependencies on Debian/Ubuntu:

```bash
sudo apt install build-essential cmake \
  libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev libsdl2-ttf-dev libsqlite3-dev
```

## 2. Run

```bash
./build/RollercoasterRevolution99
```

Run from the repository root. `resources/OpenSans.ttf` and
`resources/menu.jpg` are relative paths, and `rr99_save.db` is created in the
CWD. Delete the DB to reset progress.

## 3. Test

```bash
ctest --test-dir build --output-on-failure
./build/rr99_tests        # full per-test log
```

- 122 tests at the time of writing; all should pass.
- The harness is custom (`test/TestHarness.h`), not GoogleTest.
- Tests are headless: no SDL init, no `Renderer`, no window.
- A test name starting with `DISABLED_` is skipped, not failed. Do not add one
  unless you are documenting a real known gap.
- The runner takes no filter arguments.

## 4. Sanitizers

```bash
cmake -B build-asan -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON -DENABLE_UBSAN=ON
cmake --build build-asan --parallel "$(nproc)"
ctest --test-dir build-asan --output-on-failure
```

Use a separate build directory; do not mix sanitizer and normal objects.

## 5. Format and static analysis

```bash
find src/ -name '*.cpp' -o -name '*.h' | xargs clang-format -i

cmake -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
run-clang-tidy -p build -quiet -warnings-as-errors=* src/
```

- CI uses clang-format 20 and checks `src/` only. Match the local version if
  possible; the config is Google-based, 4 spaces, 128 columns, pointer-left.
- clang-tidy is strict only for a small check set; warnings are errors in CI.
- `test/` is not format-gated by CI, but new test code should follow the style.

## 6. Common failures

| Symptom | Cause / fix |
|---|---|
| `Could NOT find SDL2` / missing `sqlite3.h` | Install the `-dev` packages above. |
| `Failed to load font: resources/OpenSans.ttf` | You launched from the wrong directory. `cd` to the repo root. |
| Game opens but has no menu image | Same: `resources/menu.jpg` is relative. |
| New test/source not compiled | Re-run `cmake -B build ...`; `CONFIGURE_DEPENDS` should handle it, but a manual configure is the safe fallback. |
| `rr99_tests` fails on a DB test | The singleton DB is `:memory:` and shared; reset the table at the start of the test. Do not call `DatabaseManager::initialize` with a second path. |
| ASan reports leaks from SDL/driver | Keep tests headless. If you must initialize SDL in a test, isolate it and document the suppression. |
| `clang-format` changes unrelated code | You ran it on the whole tree. Format only files you touched, or accept the diff only if it is intentional. |

## 7. CI parity checklist

Before handing back:

- [ ] Debug build succeeds.
- [ ] `ctest --test-dir build --output-on-failure` passes.
- [ ] Touched `src/` files are clang-format clean.
- [ ] `run-clang-tidy` is clean for changed `src/` code.
- [ ] ASan/UBSan suite passes if you touched memory-sensitive code
      (physics, track ownership, DB).
- [ ] You did not commit `build/`, `*.db`, or `handoff.md`.
