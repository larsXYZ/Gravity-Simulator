# Split up `space.cpp` (starting with `colony.h` / `colony.cpp`)

Status: **Phase 1 DONE** (2026-12-28, round 1 of v1.5). Phase 2 is optional and not planned for v1.5.

User request:
> "I want us to split space.cpp up. Lets do the most immediate wins first, I'd love splitting out into colony.h /.cpp as an example."

## Result of Phase 1

A purely mechanical move: same behaviour, same order of random numbers, same public interface and save format.

| File | Lines | What |
|---|---|---|
| `src/space.cpp` | 753 | `update()` and its steps, effects, spaceship, random numbers, heat at a point |
| `src/colony.h/.cpp` | 1,095 | `ColonyShip`, transfer planner, target choice, launch, flight, drawing |
| `src/space_ui.cpp` | 757 | `initSetup`, hotkeys, option widgets, info texts, icon buttons |
| `src/space_persistence.h/.cpp` | 513 | Save files, `options.json`, JSON and path helpers |
| `src/space_planets.cpp` | 476 | Adding, finding, removing, breakup, explosions, star deaths, rings, reset, centres of mass |
| `src/space_generation.cpp` | 321 | Random clusters and stable systems |
| `src/space_render.cpp` | 280 | Drawing |

- `update()` calls, in this order: `prepareHotPlanets`, `firstKickAndDrift`, `computeForcesAndContacts`, `secondKick`, `applyContacts` (with `absorbCollidedPlanets`), `killBurntOutStars`, `checkChandrasekharLimit`, `launchColonyShips`, `updateLifeEvents`, `applyBounds`, `launchMissiles`, `updateMissiles`.
- The colony code stayed `Space` methods in their own file. A `ColonyFleet` class needs most of `Space` (bodies, particles, explosions, bound, clock), so it belongs in Phase 2.
- `saveStatePath()` is shared by the hotkeys and the save code through `space_persistence.h`.
- Checked against a Debug build of the old code: 54 scenes and scenarios after 100 and 1,500 steps, colony arrivals, star deaths, 600-body debris, hotkeys, 23 pictures, generated systems, rings and missiles all gave exactly the same result. Not checked: a Release build, and real mouse use of the widgets.
- Removed because nothing called them: `isIgnoringOtherPlanet`, `Space::findPlanet`, `Space::removeSmoke`.

## Phase 1 — Mechanical splits (original plan)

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
