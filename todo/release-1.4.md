# 1.4 release checklist

Status: **DONE** - v1.4.0 was published on 2026-12-27. Old `trailer/` files named here are now in `trailer/archive/`.

## Done (committed on `feature/v1.4`)

- Version bumped to **1.4.0** (`CMakeLists.txt`, CPack config).
- Launcher text updated to `"v1.4"` and launcher version color changed to violet `sf::Color(160, 90, 255)` (`src/main.cpp`).
- Major features: visualization layers (6, incl. Habitability) + compact layer indicator, System Insight table, stable system generator overhaul, life/colony ships, persistent options/launcher settings, Max particles slider, diagnostics (in-memory only, no log file), launcher/settings fixes, scenario + UDP tooling, trailer plan.

## Launcher color history (to avoid repeats)

| Color | RGB | Releases |
|---|---|---|
| Cyan | `51, 255, 255` | v1.0 / v1.1 |
| Yellow | `252, 240, 3` | v1.2, 1.2.1, 1.2.2, 1.2.3 |
| Crimson | `175, 27, 63` | v1.3.0 |
| Violet | `160, 90, 255` | v1.4 |

Future unused choices: green, orange, white, blue, pink, etc.

## Remaining release tasks

- [x] Finish current v1.4 polish fixes and commit one per fix:
  - [x] Colony-ship trajectory/energy fix (`f5648ce`)
  - [x] Slow remnant cooling + habitability distance (white dwarfs / neutron stars / pulsars) (`8fd5a9d`; habitable distance shown via Habitability layer, no goldilocks rings; ring rendering removed in `2e7ef01`)
  - [x] Player ship landing on slow contact + shield dynamic on fast contact (`0963852`)
  - [x] System Insight single-row controls, Focus/Info removed, count top-right (`4536327`)
  - [x] Tool-info box heights fit text (`9e8ed28`)
  - [x] Object Info polish/rework (`35b0026`; fixed 296px width, aligned rows, 22 educational descriptions without type repetition)
  - [x] Magnetar magnetic Roche limit (`afc67ee`; 10x radiusSum, purple rings in preview/Object Info, predictor-aware)
  - [x] Warm worlds radiate into heat sim/Temperature/Habitability layers (`4cc2690`)
  - [x] Resolve shaders/fonts relative to exe dir so launching from other cwd doesn't warn/disables Bloom (`5f125b5`)
- [ ] Trailer capture/edit/export per [trailer-plan.md](trailer-plan.md) — scene planning locked, first-pass footage collection in progress.
- [ ] Split up `space.cpp` per [space-split.md](space-split.md) starting with `colony.h` / `colony.cpp` (planned after trailer).
- [ ] Open/push PR from `feature/v1.4` (branch tracking exists; local `master` matches `origin/master` `67b9268`).
- [ ] Build release installers: `make_installer.bat` (x64 + Win32) — `installers/` currently empty/untracked; old 1.2.2/1.2.3 MSIs cleaned up.
- [ ] Write release notes / changelog (no changelog file exists; commit log since `v1.3.0` is the source).
- [ ] Optional README "Features" section (README currently has no feature list) + trailer/loop link.
- [ ] Decide on stale branches: `vibe_coding_1` (1 commit), `origin/develop` (2 small refactors: `Effect`, `object_info`, `Bound` modernization).
- [ ] Optional `.gitignore` additions for benchmark outputs (`benchmark_results.json`, `benchmark_report.png`, `benchmark_reports/`), `installers/`, `.claude/screenshots/`, `.claude/settings.local.json`.

## Known caveats (not blockers)

- Life-internal state isn't serialized in save states, so after `LOAD` the event ticker replays life events from scratch.
- `STEP` blocks UDP command handling while stepping; `STEP 2000` on the 6-body colonization scenario took ~4.6 s in Debug (likely fine in Release).
- CMake post-build now copies `sansation.ttf` + `resources/shaders` next to the exe; if a non-CMake/copied build dir lacks them, copy manually.
- User preference: do not use subagents per old CLAUDE.md? Actually user prefers subagents; see `todo/README.md`.
