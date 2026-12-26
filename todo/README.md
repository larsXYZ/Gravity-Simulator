# Gravity Simulator — TODO / Feature Backlog

Working notes for planned features. Each topic has its own file with enough context to brief a subagent directly.
Status last updated: **2026-12-27**

## Status at a glance

| Topic | File | Status |
|---|---|---|
| Improved system generation tool (habitable world, stability, moons, asteroid field) | [system-generation.md](system-generation.md) | **Implemented, uncommitted** — built + verified |
| Visualization layer system (gravity potential, steady-state temperature, life drawing) | [visualization-layers.md](visualization-layers.md) | **Implemented, uncommitted** — built + runtime-verified |
| System Visualizer (object browser GUI) | [system-visualizer.md](system-visualizer.md) | **Sketched** — needs decisions, not implemented |
| 1.4 release prep | [release-1.4.md](release-1.4.md) | Partially done — version/color bumped locally, not committed |

## Recent completed commits

- `c323a55` Auto-size tool explainer boxes to wrapped text (`updateGuiSize` uses TGUI `getLinesCount()`)
- `845d25e` Fix launcher custom-resolution inputs blinking (`clear()` moved out of event loop)
- `c21915f` Ticker: only announce new all-time life-level records
- `v1.3.0` was `67b9268`; 28 commits landed since then (life-sim/colony ships, trajectory predictor rewrite, save states, seeded RNG/UDP tooling).

## Uncommitted work currently in the tree (as of 2026-12-27)

These were already in the working tree before the two in-progress subagents:

- **1.4 version bump + launcher color** — `CMakeLists.txt` (1.4.0), `src/main.cpp` (launcher text `v1.4`, violet `sf::Color(160, 90, 255)`).
- **Event ticker hover/click links** — `src/space.h/.cpp`, `src/runsim.cpp`:
  - `LifeEvent` now carries `target_id`; hovering a bottom-left ticker row highlights it and draws a line to its planet; clicking opens `ObjectInfo` for that planet (consumes press/release). Ticker rows with no living target (e.g. "lost with X") are inert.
- **Asteroid/rocky life fix** — `src/sim_objects/celestial_body.cpp`, `src/space.cpp`: only `TERRESTRIAL` bodies can host life or be colony targets (previously `ROCKY`/asteroids near 298 K could get level-1 life).

Completed subagent work now also sits uncommitted in the tree:

- **Improved system generation** (`src/space.h/.cpp`, `src/user_functions.cpp`) — habitable terrestrial world, Hill-stable spacing/barycentre recoil, moons, asteroid belt + dust. Verified numerically and in Debug runtime.
- **Visualization layers** (`src/visualization.h/.cpp` new; `src/sim_config.h`, `src/space.h/.cpp`, `src/runsim.cpp`, `src/object_info.cpp`, `src/udp_server.cpp`, `CLAUDE.md`) — F2 gravity potential, F3 steady-state temperature, F4 life drawing layers with legends/options menu/UDP/save-load; `render_life_always` replaced by `layer_*` with legacy aliases.
- **`todo/`** docs (untracked).

All of the above still needs review and clean commit separation (both subagents' edits overlap `space.cpp/.h`). `build_x64` exists from a user/subagent test; Debug instance may still be running.

## Conventions for future subagent briefs

- Primary build: `cmake --build build --config Debug --target Gravity-Simulator`. If `LNK1168`, stop only the Debug instance locking `build/bin/Debug/Gravity-Simulator.exe`.
- When running subagents concurrently, give each its own build dir (`build_layers`, etc. — all `build*` are gitignored) and a distinct UDP port for sim testing.
- Runtime assets for launching from a fresh build dir: copy `resources/sansation.ttf` to the exe dir and `resources/shaders` to `<exe dir>/resources/shaders` (BloomEffect loads `resources/shaders/*.frag` relative to cwd; fonts load `sansation.ttf`).
- Legacy doc `CLAUDE.md` says not to use subagents, but the user explicitly prefers subagents for feature work.
- UDP test helper and commands: see `CLAUDE.md` / `.claude/skills/sim-test/SKILL.md`.
- Launch window for visual verification: `Gravity-Simulator.exe --skip-launcher --windowed --udp-server <port> --width 800 --height 600`. `PrintWindow` (Win32, flag 2) captures the window even when occluded; real input injection (`keybd_event`/`mouse_event`) needs `AttachThreadInput` + `SetForegroundWindow` to work reliably.
- Unrelated uncommitted work may exist in the tree — instruct subagents **not to revert unrelated changes** and to commit only when explicitly asked.
