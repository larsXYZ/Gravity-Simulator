# 1.4 release checklist

Status: **partially done** (local only, not released).

## Done locally (uncommitted)

- Version bumped to **1.4.0**: `CMakeLists.txt` `VERSION_MINOR 3 → 4` (CPack config regenerates to 1.4.0).
- Launcher text updated to `"v1.4"` in `src/main.cpp` (`LauncherConfig::Version::Text`).
- Launcher version color changed to violet `sf::Color(160, 90, 255)` (user picks a new color per release).

## Launcher color history (to avoid repeats)

| Color | RGB | Releases |
|---|---|---|
| Cyan | `51, 255, 255` | v1.0 / v1.1 |
| Yellow | `252, 240, 3` | v1.2, 1.2.1, 1.2.2, 1.2.3 |
| Crimson | `175, 27, 63` | v1.3.0 |
| Violet | `160, 90, 255` | v1.4 (planned) |

Future unused choices: green, orange, white, blue, pink, etc.

## Remaining release tasks

- [ ] Review/commit pending uncommitted work:
  - [ ] 1.4 version bump + launcher violet color (`CMakeLists.txt`, `src/main.cpp`)
  - [ ] Event ticker hover/click links (`space.h/.cpp`, `runsim.cpp`)
  - [ ] Asteroid/rocky life restriction (`celestial_body.cpp`, `space.cpp`)
  - [ ] Results of in-progress subagents: system generation improvements, visualization layers
- [ ] Push `master` to `origin` (was 28+ commits ahead before recent work).
- [ ] Build release installers: `make_installer.bat` (x64 + Win32) — `installers/` currently empty (old 1.2.2/1.2.3 MSIs were cleaned up; folder untracked/rebuildable).
- [ ] Write release notes / changelog (no changelog file exists; commit log since `v1.3.0` is the source).
- [ ] Optional README "Features" section (README currently has no feature list).
- [ ] Decide on stale branches: `vibe_coding_1` (1 commit), `origin/develop` (2 small refactors: `Effect`, `object_info`, `Bound` modernization).
- [ ] Optional `.gitignore` additions for benchmark outputs (`benchmark_results.json`, `benchmark_report.png`, `benchmark_reports/`), `installers/`, `.claude/screenshots/`, `.claude/settings.local.json`.

## Known caveats (not blockers)

- Life-internal state isn't serialized in save states, so after `LOAD` the event ticker replays life events from scratch.
- `STEP` blocks UDP command handling while stepping; `STEP 2000` on the 6-body colonization scenario took ~4.6 s in Debug (likely fine in Release).
- Fresh build dirs don't get runtime assets copied: copy `resources/sansation.ttf` to exe dir and `resources/shaders` to `<exe dir>/resources/shaders` to launch.
