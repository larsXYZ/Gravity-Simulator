# Gravity Simulator — TODO / Feature Backlog

**Start here:** [workboard.txt](workboard.txt) is the canonical overview/board of all PBI files and their work states (like a local Azure DevOps backlog). Each board line links to a detailed task/PBI `.md` file in this folder.

Working notes for planned/past features. Each topic has its own file with enough context to brief a subagent directly.

Status last updated: **2026-12-27** (branch `feature/v1.4`)

## Order of work / priorities

1. **Finish current v1.4 polish** (in progress, uncommitted): colony-ship trajectory/energy fix, slow remnant cooling + visible habitable zones, player-ship landing, tighter tool-info boxes. Commit one fix at a time; verify Debug build + UDP scenario checks.
2. **Trailer** — see [trailer-plan.md](trailer-plan.md); capture prep is next after these fixes.
3. **Split up `space.cpp`** — see [space-split.md](space-split.md); first extraction is `colony.h` / `colony.cpp`, then UI/persistence/generation/rendering.
4. **Backlog features/design docs** — see board for Object Info polish, temperature-model redesign, etc.

## How work is managed (subagent workflow)

- The main agent acts as **manager**: it owns `todo/workboard.txt`, assigns PBIs to subagents, reviews their diffs/reports, runs the build/UDP/visual verification, makes the commits (one per fix/PBI), and updates the board state + PBI `Status:` line.
- **Subagents** implement a single PBI in the background, avoid files owned by other active agents, verify functionally, and report back what changed/findings/caveats. They do **not** commit; the manager commits after review.
- When starting a PBI: move its line to `IN_PROGRESS` on the board (or add the new PBI file + board line). When finished/verified/committed: move it to `DONE` (or `READY_NEXT`/`PLANNED` as appropriate).
- Keep detailed research/design notes inside the PBI `.md` (context, user request, findings, implementation/verification notes, caveats), and keep the board lines one per PBI.

## Recent commits on `feature/v1.4-release` (as of 2026-12-27)

- `4cc2690` Warm worlds radiate into the heat simulation and habitability fields
- `5f125b5` Resolve runtime resources (shaders/fonts) relative to executable directory
- `afc67ee` Magnetars have a 10x magnetic Roche limit that tears bodies apart from afar
- `b25d163` Workboard/backlog: Object Info rework done (35b0026); magnetar Roche in progress
- `35b0026` Rework Object Info panel: stable width, aligned rows, educational object descriptions
- `e734b78` Backlog: start Object Info rework, add magnetar magnetic Roche PBI for v1.4
- `f5648ce` Colony ships: Lambert orbital-transfer planner and receding-horizon guidance
- `39bd6cd` Backlog/trailer: document habitability layer instead of goldilocks rings
- `2e7ef01` Remove goldilocks ring rendering; habitability is shown by the Habitability layer
- `01e3a08` Update workboard/backlog for committed remnant cooling + habitable zones
- `8fd5a9d` Slow remnant cooling for white dwarfs/neutron stars (ring part reverted by `2e7ef01`)
- `1d5c37c` Update trailer plan and release checklist for ship landing, remnant HZ, single-row Insight, tool boxes
- `9e8ed28` Fit bottom-left tool info boxes tightly to their wrapped text
- `0963852` Restore player ship landing on slow contact; keep shield dynamic for fast impacts
- `f356289` Refresh todo backlog README and track all planning docs
- `4536327` System Insight: single-row controls, remove Focus/Info buttons, move count to top right
- `5a5b420` Remove Object Info selection square; add System Insight connector line to selected body
- `13779fe` Remove diagnostics log file entirely (in-memory diagnostics only)
- `b158624` Fix diagnostics log/discoverability, move console toggle into Diagnostics, translucent habitability layer
- `29623b0` Make trailer plan feature-focused rather than changelog-style
- `v1.3.0` was `67b9268`.

## Active/uncommitted work right now

- None — all v1.4 code polish (including Object Info rework and magnetar Roche) is committed on `feature/v1.4`; next: new branch + push for PR, then trailer capture.

## Conventions for future subagent briefs

- Primary build: `cmake --build build --config Debug --target Gravity-Simulator`. If `LNK1168`, stop only the Debug instance locking `build/bin/Debug/Gravity-Simulator.exe`.
- When running subagents concurrently, give each its own build dir (e.g. `build_remnant`, `build_landing` — all `build*` are gitignored) and a distinct UDP port for sim testing. Never kill another agent's process; only the PID(s) you start.
- CMake globs `src/*` (`file(GLOB_RECURSE SOURCE "src/*")`) without `CONFIGURE_DEPENDS`: newly added source files require re-running CMake configure.
- CMake post-build copies `sansation.ttf` + `resources/shaders` next to the exe; if a build dir lacks them, copy `resources/sansation.ttf` to the exe dir and `resources/shaders` to `<exe dir>/resources/shaders` manually.
- Subagent preference: the user explicitly prefers subagents for feature work (CLAUDE.md's old "no subagents" line is stale); organize by disjoint files/build dirs. No performance measurements while the user is on battery.
- UDP test helper and commands: see `CLAUDE.md` / `.claude/skills/sim-test/SKILL.md`. Launch: `Gravity-Simulator.exe --skip-launcher --windowed --udp-server <port> --width 800 --height 600`. `PrintWindow` (Win32, flag 2) captures the window even when occluded; real input injection (`keybd_event`/`mouse_event`) needs `AttachThreadInput` + `SetForegroundWindow` to work reliably.
- Persistent settings: `%APPDATA%/Gravity-Simulator/options.json` is written by UI callbacks and UDP `SET` for option keys; hash before/after tests and restore if changed. `settings.txt` is written only by the launcher START button.
- Diagnostics are **in-memory only — no log file is written**; `last.log` references in `error-reporting.md` are historical research notes.
- When adding/editing docs in `todo/`: update `workboard.txt` and each file's `Status:` line; commit docs so fresh checkouts see them.
