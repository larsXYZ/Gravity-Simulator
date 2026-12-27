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

## Recent commits on `feature/v1.4` (as of 2026-12-27)

- `f356289` Refresh todo backlog README and track all planning docs
- `4536327` System Insight: single-row controls, remove Focus/Info buttons, move count to top right
- `5a5b420` Remove Object Info selection square; add System Insight connector line to selected body
- `13779fe` Remove diagnostics log file entirely (in-memory diagnostics only)
- `b158624` Fix diagnostics log/discoverability, move console toggle into Diagnostics, translucent habitability layer
- `29623b0` Make trailer plan feature-focused rather than changelog-style
- `v1.3.0` was `67b9268`.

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
- When adding/editing docs in `todo/`: update `workboard.txt` and each file's `Status:` line; commit docs so fresh checkouts see them.
