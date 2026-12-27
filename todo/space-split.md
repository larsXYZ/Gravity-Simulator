# Split up `space.cpp` (starting with `colony.h` / `colony.cpp`)

Status: **planned / requested** (2026-12-27). Priority: **after the current v1.4 feature work is verified/committed and after the trailer capture/plan**, before the rest of the backlog. Do not start while feature subagents are still editing `space.cpp` / `space.h`.

User request:
> "I want us to split space.cpp up. Lets do the most immediate wins first, I'd love splitting out into colony.h /.cpp as an example."

## Current state

`src/space.cpp` is ~4,000 lines / 139 KB and `Space` is a god-object mixing simulation state, physics, persistence, GUI widgets/callbacks, rendering, system generation, spaceships and colony-ship orbital planners.

Approximate layout (after current colony-ship fix):

| Lines | Responsibility |
|---|---|
| 1–120 | Includes + anonymous helpers (icon setup, save paths, neutron subtype roll, star model) |
| 123–238 | Basic entity helpers (`addPlanet`, effects, particles, center of mass, `step`) |
| 240–673 | Save/load JSON, options persistence (`loadOptions`/`saveOptions`) |
| 684–743 | Option labels + `syncConfigToWidgets` |
| 774–1355 | `Space::update()` — gravity/heat/collision/Roche phases, absorption, stellar death, ticker, bounds, missiles |
| 1357–1459 | Hotkeys |
| 1460–1740 | Random planets + `planStableSystem` / `generateStableSystem` |
| 1742–2100 | Planet lifecycle: reset, disintegration, explosion, Chandrasekhar, find/remove |
| 2108–3100 | **Colony ships** — Lambert transfer planner, target tracking, launch/update/render (~1,000 lines) |
| 3103–3286 | Event link, rings, spaceship update, info box update |
| 3286–3736 | `initSetup()` — TGUI widgets/options/icon generation |
| 3737–3770 | RNG/math helpers |
| 3771–3997 | Drawing: MST, planets, life visuals, effects, dust, missiles, thermal field |

CMake uses `file(GLOB_RECURSE "src/*")`; new `.cpp` files under `src/` are picked up after a CMake reconfigure.

## Phase 1 — Mechanical splits (first wins)

Keep the `Space` public API/save format/behavior unchanged at first; move method definitions + their local helpers into separate `.cpp` files. Add/move methods only where a seam is obvious (especially colony).

### 1. `src/colony.h` / `src/colony.cpp` (first, requested example)

Extract the whole colony-ship subsystem out of `Space`:
- Move `ColonyShip` struct + `colony_ships` / `colony_launch_cooldown` (or a `ColonyFleet` class owning them) into `colony.h`.
- Move orbital-transfer planner helpers currently in `space.cpp` anonymous namespace: `colonyLambert`, Stumpff C/S, dominant-attractor/parent-chain/common-central helpers, target-track predictor (`ColonyTargetTrack`, `ColonyPlan`, `colonyBuildTargetTrack`, `colonyTrackAt`), `colonyOrbitClearsPrimary`, `colonyScanTransfer`, `colonyGuidanceVelocity`, `colonySetSteeringToward` and constants.
- Move `launchColonyShip`, `updateColonyShips`, `drawColonyShips` and target selection (`findBestPlanetByPosition` / `findBestPlanetByRef` if it doesn't stay as a thin `Space` convenience).
- Suggested shape: free planner code + `ColonyFleet` (or `ColonyManager`) with methods taking `Space&` (or a small context of planets/particles/bound/time/RNG/explosion callbacks) so it can still colonize, add particles/explosions, update source life level and retarget; `Space` holds `ColonyFleet colony;` and delegates in `Space::update()`, `Space::drawColonyShips`, etc.
- Keep deterministic RNG (use `simrng`, no new random streams), particle/trail/explosion behavior, timeout, 16-ship cap and retarget cadence identical.
- Header dependencies: `colony.h` should avoid needing all of `space.h` in the header if possible (forward-declare `Space`, include `sim_objects/celestial_body.h`/SFML only as needed); `colony.cpp` can include `space.h`.
- Verify: build Debug, `LOAD scenarios/colonization_test.json`, test launch/arrival/retarget/colony events via UDP `EVENTS`/`DUMP`/`STEP`, DEBUG/Release build, no crash.

### 2. `src/space_ui.cpp`
`initSetup`, `hotkeys`, `refreshOptionLabels`, `syncConfigToWidgets`, `updateInfoBox`, icon generation (`setupBottomRightIconButton`). Pure UI wiring; verify visually.

### 3. `src/space_persistence.cpp`
`dumpState`, `loadState`, `saveStateToFile`, `loadStateFromFile`, `loadOptions`, `saveOptions` + JSON/path helpers (`jsonNumberAt`, `jsonStringAt`, `jsonNum`, `jsonEscape`, `saveStatePath`, `optionsPath`). Verify `DUMP`/`LOAD` round trip and scenarios.

### 4. `src/space_generation.cpp`
`randomPlanets`, `planStableSystem`, `generateStableSystem`, `GeneratedStarModel`. Static planner stays accessible via `Space::planStableSystem` wrapper for preview.

### 5. `src/space_render.cpp`
`drawPlanets`, `drawBlackHoleDiscs`, `drawLifeVisuals`, `drawCivConnections`, `renderMST`, `drawEffects`, `drawDust`, `drawMissiles`, `drawEventLink`; maybe `thermalEnergyAtPosition` stays with simulation if preferred.

### 6. `src/space_planets.cpp` / `src/space_simulation.cpp`
`full_reset`, `disintegratePlanet`, `explodePlanet`, `checkChandrasekharLimit`, find/remove, `giveRings`, `set_ambient_temperature`, etc.; split `Space::update()` phase loops into small helpers so `space.cpp` becomes thin orchestration (~250–400 lines).

## Phase 2 — Real module extraction (optional, later)

- `ColonyFleet` + `ColonyTransfer` (pure planner math over `std::vector<Planet>`, unit-testable).
- `SystemGenerator` (pure plan + generation without `Space` statics).
- `SaveSystem` / `OptionsStore` (free functions taking `Space&`, no JSON parsing in `Space`).
- `Hud` / `SpaceUi` (move ~35 TGUI widget members + callbacks/hotkeys out of `space.h`).
- `SceneRenderer` for drawing helpers.

## Risks / notes

- Don't split while another agent is editing `space.cpp`; wait for current colony-ship/remnant/landing work to be merged/committed.
- Move anonymous-namespace helpers with their owning module to avoid duplicate symbols; share only via small internal headers if truly shared (paths, JSON utils, `rollNeutronStarSubType`, etc.).
- Keep all behavior/save/CLAUDE docs unchanged in Phase 1; commit per extraction (one file/concern per commit) for easy bisect/revert.
- Test each extraction with Debug build, UDP scenario load/step/dump, and a PrintWindow screenshot smoke test.
