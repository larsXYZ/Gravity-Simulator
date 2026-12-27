# Gravity Simulator — TODO / Feature Backlog

Working notes for planned/past features. Each topic has its own file with enough context to brief a subagent directly. **Start here:** this README is the entry point; update the status table when you start/finish something.

Status last updated: **2026-12-27** (branch `feature/v1.4`)

## Order of work / priorities

1. **Finish current v1.4 polish** (in progress, uncommitted): colony-ship trajectory/energy fix, slow remnant cooling + visible habitable zones, player-ship landing, tighter tool-info boxes. Commit one fix at a time; verify Debug build + UDP scenario checks.
2. **Trailer** — see [trailer-plan.md](trailer-plan.md); capture prep is next after these fixes.
3. **Split up `space.cpp`** — see [space-split.md](space-split.md); first extraction is `colony.h` / `colony.cpp`, then UI/persistence/generation/rendering.
4. **Backlog features/design docs** below (Object Info polish, temperature-model redesign, etc.).

## Status at a glance

| Topic | File | Status |
|---|---|---|
| Release trailer v1.4 | [trailer-plan.md](trailer-plan.md) | **Plan ready — capture next** (no assets captured yet; open questions inside) |
| Split up `space.cpp` (first: `colony.h` / `colony.cpp`) | [space-split.md](space-split.md) | **Planned — after trailer** (not started) |
| Object Info polish: stable width, brief educational kind descriptions, layout inspired by Object Editor | [object-info.md](object-info.md) | **Requested** — not implemented |
| Slower remnant cooling + habitable zones for white dwarfs/neutron stars/pulsars | [remnant-habitable-zones.md](remnant-habitable-zones.md) | **In progress** — implementation in working tree/uncommitted; see also [temperature-model.md](temperature-model.md) |
| Holistic layered temperature model (core/surface/climate, no floor) | [temperature-model.md](temperature-model.md) | **Design proposal** — not implemented (optional deeper model) |
| In-app error/warning reporting + console toggle | [error-reporting.md](error-reporting.md) | **Implemented** — in-memory diagnostics, toasts, badge, Diagnostics window, Show console window (`1639517`, `b158624`, `13779fe`); original research doc (ignore its log-file plan — no log file is written) |
| Improved "Generate system" tool (habitable world, stability, moons, asteroid field) | [system-generation.md](system-generation.md) | **Implemented & committed** |
| Visualization layer system | [visualization-layers.md](visualization-layers.md) | **Implemented & committed** — expanded to 6 layers: Gravity Potential, Temperature, Gravity Vectors, Trails, Life, Habitability; compact comma-separated indicator (see `CLAUDE.md`) |
| System Visualizer / object browser | [system-visualizer.md](system-visualizer.md) | **Implemented as "System Insight"** (`src/system_insight.*`, F9); currently single-row controls, no Focus/Info buttons, connector line to selected body |
| 1.4 release prep | [release-1.4.md](release-1.4.md) | **In progress** — version/launcher committed, many features committed; PR/installers/notes/trailer pending |

## Recent commits on `feature/v1.4` (as of 2026-12-27)

- `4536327` System Insight: single-row controls, remove Focus/Info buttons, move count to top right
- `5a5b420` Remove Object Info selection square; add System Insight connector line to selected body
- `13779fe` Remove diagnostics log file entirely (in-memory diagnostics only)
- `b158624` Fix diagnostics log/discoverability, move console toggle into Diagnostics, translucent habitability layer
- `29623b0` Make trailer plan feature-focused rather than changelog-style
- `13779fe`/`5a5b420`/`4536327` plus earlier v1.4 layer/generation/persistence commits; `v1.3.0` was `67b9268`.

## Active/uncommitted work right now

- `src/space.cpp` / `src/space.h`: colony-ship Lambert transfer planner + launch/update guidance rewrite (subagent, uncommitted)
- `src/sim_objects/celestial_body.*`, `src/CONSTANTS.h`, `src/object_info.cpp`, `src/user_functions.cpp`, `src/visualization.cpp`, `src/udp_server.cpp`: slow remnant cooling + HZ rings/predicate (subagent, uncommitted)
- `src/Spaceship.cpp` / `src/Spaceship.h`: player-ship slow landing + shield on fast contact (subagent, uncommitted)
- `src/user_functions.cpp`: tighter tool-info box heights (`updateGuiSize`)
- If a new agent starts: be aware of concurrent edits to these files; do not revert unrelated work.

## Conventions for future subagent briefs

- Primary build: `cmake --build build --config Debug --target Gravity-Simulator`. If `LNK1168`, stop only the Debug instance locking `build/bin/Debug/Gravity-Simulator.exe`.
- When running subagents concurrently, give each its own build dir (e.g. `build_remnant`, `build_landing` — all `build*` are gitignored) and a distinct UDP port for sim testing. Never kill another agent's process; only the PID(s) you start.
- CMake globs `src/*` (`file(GLOB_RECURSE SOURCE "src/*")`) without `CONFIGURE_DEPENDS`: newly added source files require re-running CMake configure.
- CMake post-build copies `sansation.ttf` + `resources/shaders` next to the exe; if a build dir lacks them, copy `resources/sansation.ttf` to the exe dir and `resources/shaders` to `<exe dir>/resources/shaders` manually.
- Subagent preference: the user explicitly prefers subagents for feature work (CLAUDE.md's old "no subagents" line is stale); organize by disjoint files/build dirs. No performance measurements while the user is on battery.
- UDP test helper and commands: see `CLAUDE.md` / `.claude/skills/sim-test/SKILL.md`. Launch: `Gravity-Simulator.exe --skip-launcher --windowed --udp-server <port> --width 800 --height 600`. `PrintWindow` (Win32, flag 2) captures the window even when occluded; real input injection (`keybd_event`/`mouse_event`) needs `AttachThreadInput` + `SetForegroundWindow` to work reliably.
- Persistent settings: `%APPDATA%/Gravity-Simulator/options.json` is written by UI callbacks and UDP `SET` for option keys; hash before/after tests and restore if changed. `settings.txt` is written only by the launcher START button.
- Diagnostics are **in-memory only — no log file is written**; `last.log` references in `error-reporting.md` are historical research notes.
- When adding/editing docs in `todo/`: update the status table here and each file's `Status:` line; commit docs so fresh checkouts see them.
