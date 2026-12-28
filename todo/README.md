# Gravity Simulator — TODO / Feature Backlog

**Start here:** [workboard.txt](workboard.txt) is the canonical overview/board of all PBI files and their work states (like a local Azure DevOps backlog). Each board line links to a detailed task/PBI `.md` file in this folder.

Working notes for planned/past features. Each topic has its own file with enough context to brief a subagent directly.

Status last updated: **2026-12-28** (branch `feature/v1.5`)

## Order of work / priorities

See [workboard.txt](workboard.txt). v1.4 is released; v1.5 starts with a better foundation for AI agent work ([v1.5-autonomy.md](v1.5-autonomy.md)).

## How work is managed (subagent workflow)

- The main agent acts as **manager**: it owns `todo/workboard.txt`, assigns PBIs to subagents, reviews their diffs/reports, runs the build/UDP/visual verification, makes the commits (one per fix/PBI), and updates the board state + PBI `Status:` line.
- **Subagents** implement a single PBI in the background, avoid files owned by other active agents, verify functionally, and report back what changed/findings/caveats. They do **not** commit; the manager commits after review.
- When starting a PBI: move its line to `IN_PROGRESS` on the board (or add the new PBI file + board line). When finished/verified/committed: move it to `DONE` (or `READY_NEXT`/`PLANNED` as appropriate).
- Keep detailed research/design notes inside the PBI `.md` (context, user request, findings, implementation/verification notes, caveats), and keep the board lines one per PBI.

## Conventions for future subagent briefs

- Primary build: `cmake --build build --config Debug --target Gravity-Simulator -- -m`. If `LNK1168`, stop only the Debug instance locking `build/bin/Debug/Gravity-Simulator.exe`.
- When running subagents concurrently, give each its own build dir (all `build*` are gitignored; configure them one at a time). Test games pick their own port. Never kill another agent's process; only the PID(s) you start.
- CMake post-build copies `sansation.ttf` + `resources/shaders` next to the exe; if a build dir lacks them, copy `resources/sansation.ttf` to the exe dir and `resources/shaders` to `<exe dir>/resources/shaders` manually.
- Subagent preference: the user prefers subagents for feature work (confirmed 2026-12-28); organize by disjoint files/build dirs. No performance measurements while the user is on battery.
- Tests, UDP commands and pictures: see `CLAUDE.md`. Use `tests/sim.py`; several agents can run it at the same time.
- Persistent settings: `%APPDATA%/Gravity-Simulator/options.json` is written by UI callbacks and UDP `SET` for option keys; hash before/after tests and restore if changed. `settings.txt` is written only by the launcher START button.
- Diagnostics are **in-memory only — no log file is written**; `last.log` references in `error-reporting.md` are historical research notes.
- When adding/editing docs in `todo/`: update `workboard.txt` and each file's `Status:` line; commit docs so fresh checkouts see them.
