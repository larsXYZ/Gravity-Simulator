# Gravity Simulator

## Workflow Preferences

- Use subagents (Agent tool) for feature work that splits into independent tasks from `todo/`, running side by side. How: `todo/README.md`. Give each its own build folder (`python tests/run.py --build --build-dir build_<task>`) and files that no other agent edits. The main agent reviews, runs the full tests and commits; subagents do not commit.
- The main agent is a manager (user, 2026-12-28: "any task you do you do via subagent"): it plans, briefs, reviews, asks the user, merges and commits, and keeps `todo/` up to date. All other work goes to subagents, also small fixes, tests and measurements. Subagents do their own searching and reading directly and start no subagents.
- **Keep usage low** (user, 2026-12-28). The manager picks the model for each subagent and says so in the call:
  - Sonnet: clear, well-defined jobs (tests, release checks, measurements, small fixes, documentation, simple tools).
  - Opus: work where a wrong turn is costly (simulation, graphics, design, bugs with an unknown cause, large changes across files). If Sonnet gets stuck, hand the job to Opus instead of trying again.
  - At most three subagents at a time. Short briefs that name the files; short reports.
  - Start a fresh subagent for a new task. Resume an old one only when it needs what it already knows.
- **Do not change the underlying simulation unless the user explicitly asked for that change**: no rule, rate, constant or behaviour, not even as a side effect of another task. A scenario is tuned through its own data. If a change to the simulation seems useful or unavoidable, ask first. Fixing a clear bug in it is fine; tell the user what plays out differently.
- **Do not add anything the player can see or notice that the user did not ask for** (features, labels, changed sizes, defaults, hotkeys, texts), also not as a solution to a problem within a task. Stop at what was asked, describe the idea, and ask first. Subagents report it to the manager, who asks the user; the manager does not merge it before the user has said yes.
- Work is managed in `todo/`: one file per task, state on `todo/workboard.txt`. Update both when starting and finishing a task, and tick its "Done when" list only for things you have checked.

## The loop

```bash
python tests/run.py --build              # build Debug and run all tests
python tests/run.py --build physics udp  # only some test files
```

- Tests run on this PC only: do not add GitHub Actions.
- Every bug fix gets a test that fails without the fix. Every feature gets a test, and a picture if it is visible.
- Tests run in hidden games and never touch the user's own game, settings, mouse or screen. **Never `taskkill` by name**: that closes the user's game and those of other agents.

## Build

```bash
cmake --build build --config Debug --target Gravity-Simulator -- -m
```

- A new build folder needs `cmake -S . -B build` first and about 2.5 minutes. Edits take 10-20 s. Do not configure two build folders at the same time (TGUI writes a file into its source folder).
- `src/` is compiled once as the library `GravityCore`, used by the game and `UnitTests` (built only when named with `--target`).
- Release: `--config Release` (the user's Visual Studio may have `build_x64` open). Installers: `make_installer.bat x64` and `Win32`.

## Driving the game from a script

`tests/sim.py` starts a hidden game (`--test`) and drives it over UDP. Write a short script and run it from the repository root:

```python
import sys; sys.path.insert(0, "tests")
from sim import Sim

with Sim() as sim:                       # paused; Sim(width=1920, height=1080, seed=7)
    sim.reset()                          # empty space, timestep 1, no fuel burn
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 300, 5)
    sim.cmd("CAM TO 0 0 900 0")
    sim.step(5000)                       # or sim.play(5000) so trails are drawn
    print(sim.metrics(), sim.object(planet), sim.history(), sim.errors())
    sim.shot("shot.png", labels=True)    # one picture, with body ids
    sim.sheet("sheet.png", steps=500)    # nine pictures over time in one image
```

Then view the image with the Read tool. Also: `sim.load(path)`, `sim.step_until(condition, limit)`, `sim.batch([...])`, `sim.objects()`, `sim.dump()`.

Using the interface (window pixels, no real mouse involved):

```python
    sim.ui_set("tools", "New Object (N)")    # also check boxes, sliders, dropdowns, text boxes
    sim.drag(*sim.world_to_window(300, 0), *sim.world_to_window(300, 100))
    sim.ui_click("options_button"); print(sim.ui()["fuel_burn"], sim.ui_get("bloom")); sim.ui_close("options")
    with sim.hold_key("UP"): sim.step(100)   # steer the ship
```

Also: `sim.select(id)` (click a body with the Info tool), `sim.move`, `sim.click`, `sim.press`/`release`, `sim.wheel`, `sim.press_key`, `sim.tap_key` (pressed and let go within one frame).

`--test`: hidden window, temporary settings folder, starts paused, free port (written to `--port-file PATH`), no error dialogs, closes when its script ends (`--owner PID`) or after `--idle-timeout` seconds (600) without a command.

To show the user a running game instead: `Gravity-Simulator.exe --skip-launcher --windowed --udp-server 5555` with a separate `APPDATA` if settings are changed.

## Tests

| Where | What |
|---|---|
| `tests/unit/unit_tests.cpp` | Pure rules, no window |
| `tests/test_physics.py` | Conservation laws, orbits, collisions |
| `tests/test_roche.py` | Shedding, breakup, mass and momentum of torn bodies, generated moons |
| `tests/test_scenarios.py` | Star deaths, magnetars, colony ships |
| `tests/test_saved_scenes.py` | Every scene file loads and runs |
| `tests/test_repeatable.py` | Same seed gives the same result, on any number of threads |
| `tests/test_udp.py` | Commands, save files, leaving the user alone |
| `tests/test_interface.py` | Every tool, option and panel, used with the mouse |
| `tests/test_scenario_menu.py` | The scenario menu, its files and what they show, saving your own |
| `tests/test_lagrange.py` | Lagrange points: light bodies staying there, the pair, the layer |
| `tests/test_orbit_layer.py` | Orbit layer: bodies stay on the line drawn at the start |
| `tests/test_roche_layer.py` | Roche limit layer: the danger area ends where shedding and breakup start; the Options menu fits 800x600 |
| `tests/test_pictures.py` | `SHOT` and what is drawn |
| `tests/benchmark.py` | Update and draw times on a Release build; `--compare OLD.exe` against another build. Run by hand after changes to the main loop, particles or drawing |
| `tests/manual/` | `camera.py` (opens a window) and `focus.py` (takes over the mouse): run these only when the user is not using the PC |

## UDP Command Reference

| Command | Syntax | Response |
|---------|--------|----------|
| PING | `PING` | `PONG` |
| METRICS | `METRICS` | JSON: iteration, time, bodies, particles, mass, momentum, energy, invalid_bodies, fps, update_ms, draw_ms |
| OBJECT | `OBJECT <id>` | JSON with everything about one body |
| LAGRANGE | `LAGRANGE` | JSON: the pair in Object Info and its points L1..L5 (`x`, `y`, `stable`, `confidence` 0..1), or `NONE`; also with the layer off |
| HISTORY | `HISTORY [since_iteration]` | JSON list of `COLLISION`, `SHEDDING` (once each time a body starts losing mass to `other`), `BREAKUP` (`other`: the body that tore it, -1 for an explosion), `STAR_DEATH`, `WHITE_DWARF_COLLAPSE` since the last reset/load (max 5000) |
| ERRORS | `ERRORS` | warnings and errors shown in Diagnostics, or `NONE` |
| SHOT | `SHOT <path>` | saves the drawn window as an image, `OK <w> <h> <path>`; also works when hidden or covered |
| QUIT | `QUIT` | `OK` — closes the game |
| ADD | `ADD <x> <y> <xv> <yv> <mass> [TYPE]` | `OK <id>` |
| REMOVE | `REMOVE <id>` | `OK` / `ERR not found` |
| PAUSE | `PAUSE` | `OK` |
| UNPAUSE | `UNPAUSE` | `OK` |
| TOGGLE_PAUSE | `TOGGLE_PAUSE` | `OK paused` / `OK running` |
| TIMESTEP | `TIMESTEP <value>` | `OK` |
| STEP | `STEP <n>` | `OK <iteration>` — advances n updates synchronously (uses SET timestep; works while paused) |
| SEED | `SEED <n>` / `SET seed <n>` | `OK` — reseeds all RNG streams (also `--seed N` CLI flag) |
| DUMP | `DUMP [path]` | JSON state (inline, or writes savefile to path: `OK <path> <bytes> <count>`) |
| LOAD | `LOAD <path>` | `OK <count>` / `ERR ...` — loads a DUMP savefile (validates bodies and particles; life-internal state not saved) |
| RESET | `RESET` | `OK` |
| SCENARIO | `SCENARIO LIST`, `SCENARIO <title or file>`, `SCENARIO SAVE [REPLACE] <title>`, `SCENARIO FOLDER` | JSON list / `OK <count>` / `OK` / path of the player's folder |
| KEY | `KEY <key_name>` | `OK` |
| GET_OBJECT | `GET_OBJECT <id>` | `<id> <x> <y> <xv> <yv> <mass> <radius> <type>` |
| LIST | `LIST` | `<id1> <id2> ...` |
| COUNT | `COUNT` | `<N>` |
| STATE | `STATE` | `<paused\|running> <timestep> <count> <iteration>` |
| EVENTS | `EVENTS` | last life-sim events, newest first |
| CAM | `CAM [action ...]` | camera state / `OK` — smooth pans and zooms, see below |
| SET | `SET <key> <value>` | `OK` |
| GET | `GET <key>` | `<value>` |
| MOUSE | `MOUSE MOVE <x> <y>`, `MOUSE DOWN\|UP <LEFT\|RIGHT\|MIDDLE>`, `MOUSE CLICK [button]`, `MOUSE WHEEL <delta>` | `OK` — `--test` only, see below |
| KEYDOWN, KEYUP | `KEYDOWN <key>` | `OK` — holds a key until `KEYUP`; `--test` only |
| KEYTAP | `KEYTAP <key>` | `OK` — pressed and let go within one frame, like a quick press in a slow game; `--test` only |
| UI | `UI LIST`, `UI GET\|CLICK\|CLOSE <name>`, `UI SET <name> <value>` | `--test` only, see below |

Several commands can go in one packet, one per line; the replies come back in one packet, one per line. `SHOT` must be the last. A reply too long for one packet arrives as `FILE <bytes> <path>`. `STEP` does not draw, so trails need many small steps (`sim.play`).

### MOUSE, KEYDOWN and UI

`src/ui_control.h/.cpp`, on the virtual mouse and keyboard in `src/input.h/.cpp`. A normal game answers `ERR only in --test`. Each mouse or key action takes one drawn frame; the reply, and the next commands, come after it.

- `UI LIST`: JSON of the visible widgets: `name`, `kind`, `x`, `y`, `width`, `height`, `enabled`, `text`, `value`, and `min`/`max` or `items`. Options have the name of their `SET` key (their sliders count in slider steps, e.g. `fuel_burn` 0..100). Table rows have tabs between the cells.
- `UI CLICK <name> [item]` clicks the middle of a widget, or an item of a list or table (text, first cell or number from 0). `ERR covered by ...` when something is in front.
- `UI SET`: check box `0`/`1`, slider number, list, dropdown or tab item, or text (typed, then Enter). `UI CLOSE` clicks the close button of a panel.
- Name new widgets with `setWidgetName` (`Space::nameWidgets()` in `runsim.cpp`, or `add(widget, name)`); others get a name from their text.

### CAM smooth camera

Implemented in `src/camera_director.h/.cpp`. Moves run on real time, so they are independent of the timestep and also work while paused. `width` is the visible width in world units (smaller = closer).

| Syntax | Effect |
|--------|--------|
| `CAM` | `<cx> <cy> <width> <height> <moving\|following\|idle>` |
| `CAM TO <x> <y> <width> [seconds] [ease]` | pan and zoom together |
| `CAM PAN <x> <y> [seconds] [ease]` | pan, zoom unchanged |
| `CAM ZOOM <width> [seconds] [ease]` | zoom about the anchor point; keeps following a followed body |
| `CAM FOLLOW <id\|SHIP> [width] [seconds] [ease]` | glide to a body and stay locked on it (`width` 0 = keep zoom) |
| `CAM ANCHOR <fx> <fy>` | screen position (0..1) where the target of later moves sits, e.g. `0.618 0.5`; default `0.5 0.5` |
| `CAM STOP` | stop moving/following where it is |

`seconds` defaults to 2, `0` cuts. `ease`: `SMOOTH` (default, soft start and stop), `LINEAR`, `IN`, `OUT`. A new move replaces the running one from the current view, but `ZOOM` during a pan/follow and `PAN` during a zoom run side by side. Dragging or wheel zooming, `RESET`, `LOAD` and the Follow tool cancel a move; `RESET` also resets the anchor. Poll `CAM` until it is no longer `moving` to chain moves. Test: `python tests/manual/camera.py`.

### ADD type override

Types: `ROCKY`, `TERRESTRIAL`, `GASGIANT`, `BROWNDWARF`, `STAR`, `WHITEDWARF`, `NEUTRONSTAR`, `BLACKHOLE`

Example: `ADD 0 0 0 0 100 WHITEDWARF`

### SET/GET keys

`gravity`, `heat`, `bloom`, `gui`, `system_insight`, `autobound`, `autobound_size`, `fuel_burn`, `render_life`, `timestep`, `paused`, `seed`, `pred_bodies`, `pred_mass_ratio`, `pred_corridor`, `layer_gravity`, `layer_temp` (alias `layer_temperature`), `layer_gravity_vectors` (alias `layer_grav_vectors`), `layer_life` (legacy alias `render_life`), `layer_trails`, `layer_habitability`, `layer_orbit`, `layer_roche`, `layer_lagrange`, `viz_density`, `temperature_unit`, `max_particles`, `show_console`

Boolean settings use `0`/`1`. Example: `SET gravity 0`, `GET bloom`

`viz_density` is an integer 0..100 controlling the sampling fineness of spatial visualization layers (gravity potential / steady-state temperature / habitability heatmaps, and future grid layers). Default `50` (24 px sampling cells); `25` = 48 px, `75` = 12 px, `100` = 6 px (grid clamped to 200x150). Example: `SET viz_density 100`

`temperature_unit` is `0` (K), `1` (°C) or `2` (°F); maps to the Options menu Temperature unit tabs.

`max_particles` is an integer 0..20000 (default `10000`) capping dust particles spawned by collisions, disintegrations, explosions and generated stable systems. Existing particles are not deleted when lowered; they expire naturally or are capped from further spawning. Example: `SET max_particles 500`

### Persistent Options menu settings

Options-menu choices are saved automatically whenever changed (widget callbacks, F2/F3/F4/F6/F8/F10/F11/F12 layer hotkeys, and UDP `SET` for option keys) to `%APPDATA%/Gravity-Simulator/options.json` and loaded on startup before the widgets are initialized. Persisted fields: `gravity_enabled`, `heat_enabled`, `bloom_enabled`, `autobound`, `autobound_size`, `fuel_burn_rate`, `temperature_unit`, `layer_gravity`, `layer_temperature`, `layer_gravity_vectors`, `layer_life`, `layer_trails`, `layer_habitability`, `layer_orbit`, `layer_roche`, `layer_lagrange`, `viz_density`, `predictor_max_bodies`, `predictor_mass_ratio`, `predictor_corridor_factor`, `max_particles`, `show_console`. Session state (`paused`, `timestep`, `seed`, `gui`, `system_insight`, camera) is not persisted. Missing/corrupt/partial files fall back to defaults and out-of-range values are clamped; delete `options.json` to reset to defaults. Loading a save state (F7/`LOAD`) applies that scene's config for the session without rewriting `options.json`.

Launcher window mode/resolution are remembered separately in `%APPDATA%/Gravity-Simulator/settings.txt` (written only by the launcher START button). `--skip-launcher` runs only read this file as a fallback for unspecified `--width`/`--height`/window-mode flags and never overwrite it.

### Diagnostics & console

In-game error/warning reporting (`src/diagnostics.h/.cpp` core, `src/diagnostics_ui.h/.cpp` TGUI overlay, `src/console.h/.cpp` Windows console toggle):

- Diagnostics are kept **in memory only — no log file is written**. The logger is thread-safe, keeps a ~200-entry ring buffer with dedup/cooldown (`xN` counts), writes `[HH:MM:SS.mmm] [LEVEL] [Source] message | detail` to stderr only when a console is attached, and tees SFML's `sf::err()` output as `[SFML]` entries (shown in window only, no toast).
- Warnings/Errors appear as a top-center toast (amber warning ~4 s, red error ~8 s, click to dismiss, hover pauses timer). Unseen warnings/errors collect on a small badge above the Options cog (red if any error, amber otherwise); clicking opens the white `Diagnostics` ChildWindow (also via Options > `Diagnostics...`) with newest-first entries, `Copy` (clipboard) and `Clear`. With the HUD hidden (F1) a minimal SFML alert strip still shows the active toast. Info entries are window/console only.
- Routed failure sites include Bloom shader/render-texture failures, font loads, UDP bind/listener errors, F5/F7 save/load failures (full `err` detail; `saveStateInfo` label and UDP `ERR ...` strings unchanged), `options.json` read/save failures, launcher `settings.txt` read/save failures and startup fatal exceptions (`MessageBoxA` + exit code 1).
- `Show console window` checkbox lives inside the Diagnostics ChildWindow (`show_console`, default 0; also UDP `SET show_console 0|1` / `GET show_console`): in Release builds enabling it calls `AllocConsole()` (title `Gravity Simulator Console`, stdout/stderr redirected via `freopen_s`) and unchecking hides only the console the app allocated; later re-enabling shows it again. Debug builds inherit the terminal/IDE console, which is never hidden or freed, so toggling is a no-op there. Applied at startup in `Space::runSim` and on change/`syncConfigToWidgets`.

### Scenarios

`src/scenarios.h/.cpp`. The menu lists every save file in `resources/scenarios/` (comes with the game) and `%APPDATA%/Gravity-Simulator/scenarios/` (the player's own), read again each time it opens. With scenarios of both kinds, each group has a heading ("Included", "Your own") and a thin line is between them. The player's own rows end in a small x that asks first and then moves the file to the Windows Recycle Bin (in `--test`: to `recycled/` beside the scenario folder); the game's scenarios have none. To add one: drop a save file (F5, `DUMP`) in a folder, or use "Save as scenario..." in the menu. An optional block in front describes it, all fields optional:

`{"scenario": {"title": "Trojans", "description": "...", "order": 6, "timestep": 10, "layers": "life trails", "select": "Jupiter"}, ...`

`select` opens Object Info on a body. What a scenario sets (layers, gravity, heat, fuel burn, auto bound and its size, max particles) lasts until the scene is cleared or another is loaded and is never written to `options.json`. `solar_system.json` and the Lagrange scenarios are computed by `tools/make_solar_system.py` and `tools/make_lagrange.py`: change those, not the files.

### Visualization layers

Toggleable via the Options menu checkboxes, UDP `SET layer_* 0|1`, or hotkeys. All enabled layers are listed together in a single compact white layer-indicator window anchored at the bottom right, immediately left of the bottom-right icon cluster (bottom edge aligned with the icon buttons; it hugs the icons whether or not the edit pencil is visible), titles comma-separated on one line in layer registration order; hidden when no layer is active or the HUD is hidden (F1). Toggles are persisted in `options.json`.

The Options menu also has a `Max particles` slider (left column, under Temperature unit, 0..20000, default 10000) controlling the dust particle cap; it is persisted in `options.json` and mirrored by UDP `max_particles`.

- Gravity Potential (`layer_gravity`, F2): log gravity potential heatmap.
- Temperature (`layer_temperature` / `layer_temp`, F3): log ambient equilibrium temperature heatmap.
- Gravity Vectors (`layer_gravity_vectors`, F6): acceleration-direction arrow field.
- Life (`layer_life`, F4): life rings and civilization connection lines.
- Trails (`layer_trails`, F8): long orbital trails for all bodies.
- Habitability (`layer_habitability`, F10): spatial habitability heatmap for a hypothetical TERRESTRIAL planet showing the union/max envelope across all attainable atmospheres A in [0, maxAtmo] (0..600 kPa). Ambient equilibrium temperature T_eq from heat-emitting bodies is heated with the game's greenhouse formula T_body(A) = T_eq * (1 + greenHouseEffectMult*A); the supported-biomass formula (with both temperature and atmosphere comfort terms) is maximized analytically over A at each point (denominator is a convex quadratic in A, best A clamped to [0, maxAtmo], O(1) per sample) and log-compressed for visibility; inhospitable areas are transparent, fading into a translucent orange/yellow fringe and brighter green where strongly habitable.
- Orbit (`layer_orbit`, F12): path of the body in Object Info around the common centre with its partner, as if only the two existed (ellipse, or open when it escapes). Only that body's own path, nothing when it is too small to see. Drawn under the bodies. Maths in `src/orbit_path.h/.cpp`.
- Roche limit (`layer_roche`, no hotkey, on by default): danger area around the heavier body of that pair: where the other one would shed mass, and stronger where it would be torn apart; purple for magnetars (tearing only). Drawn under the bodies. Nothing when it would not be torn. Zones from `RocheLimit::zonesFor`. With the tool N, O or A and the mouse in the window, instead: the area around every body that would tear the new one (for its mass), and around the new one when it would tear the body in Object Info; the pair shows again when there is none. Nothing with gravity off. Only areas in view, at least 2 pixels and larger than their body are drawn; overlapping ones are merged in a render texture (max blending, one pass per sort of shape, hatching on one grid tied to the world) so that they do not add up.
- Lagrange points (`layer_lagrange`, F11): L1 to L5 of the body in Object Info and its partner; nothing without a selection. Red crosses, one arm towards the centre of the pair and one along the orbit. They fade when the orbit is not circular or other bodies disturb. Maths in `src/lagrange.h/.cpp`.

The partner (`ObjectInfo::getPartnerId()`) is the body that pulls hardest, also for moons; a new one must stay stronger for half a second. The line and distance in Object Info and the orbit, Roche limit and Lagrange layers use the same partner, and these layers show nothing without a selection (except the Roche limit with O and A). `attractor` in `OBJECT` is the same without the wait, and -1 before the first update.

### KEY names

`P` (pause), `R` (reset), `N`, `O`, `A`, `D`, `C`, `G`, `S`, `Q`, `I`, `F`, `B`, `COMMA`, `PERIOD`, `F1` (toggle GUI), `F2` (gravity potential layer), `F3` (steady-state temp layer), `F4` (life drawing layer), `F5` (save state), `F6` (gravity vectors layer), `F7` (load state), `F8` (trails layer), `F9` (toggle System Insight panel), `F10` (habitability layer), `F11` (Lagrange points), `F12` (orbit layer). All letters, `UP`, `DOWN`, `LEFT`, `RIGHT`, `SPACE`, `ENTER`, `ESCAPE`, `BACKSPACE`, `LCTRL`, `RCTRL`, `LSHIFT`, `RSHIFT` also work, mostly useful with `KEYDOWN`. `KEY` only does what happens on release; choosing a tool or changing the timestep needs `KEYDOWN`.

### System Insight panel

Floating light-themed `ChildWindow` listing every body from `Space::getPlanets()` in a live multi-column `ListView` (Name, Type, Mass, Radius, Temp, Speed, Life/civ). Toggle with `F9`, the table-icon button left of the Options cog, the panel close button, or UDP `SET system_insight 0|1` / `GET system_insight`.

- Controls: one compact row containing the search box (name / civilization name, case-insensitive), Type dropdown, Life dropdown (Any / Lifeless / Living / Civilization), and the right-aligned `Showing N / total` count beside the Life dropdown; clickable column headers sort/toggle ascending/descending (`^`/`v` indicator; default Mass descending); double-click a row to pan the camera to the body and open Object Info (there are no Focus/Info buttons).
- Selecting a row draws a thin faint cyan connector line from the panel's nearest corner to the selected body (no square or other world marker); double-clicking a row jumps the camera to the body (into the largest unobstructed area if the panel covers screen centre) and opens the Object Info panel. Selection is preserved across sorts/filters/reloads and cleared when the body is removed. The table takes a periodic snapshot (~0.5 Hz) and patches only changed cells in small per-frame batches; it also refreshes immediately on sort/filter/structure changes and while paused.

### v1.4 simulation notes

- **Steps** (leapfrog in `Space::update`): the first half kick uses the acceleration of the last update. When a body has none yet (new, loaded, moved or given another mass in the editor, gravity switched on again) or a body is gone (merged, removed), `Space::findAccelerations` works out those of all bodies first, so circular orbits stay round and saving and loading changes no orbit. It is not in save files.
- **Colony ships**: use a Lambert orbital-transfer planner around the common central body (star, shared parent for moons, etc.) with a small N-body target predictor and receding-horizon guidance; timeout 80,000 time units; cadence/16-ship cap/retargeting/particle trail preserved.
- **Player ship landing**: `SpaceShip` lands on `ROCKY`/`TERRESTRIAL` worlds below `TERRESTRIALLIMIT` when relative speed <= `maxCollisionSpeed` (0.5); it snaps to the surface and rides the planet, locks controls for ~60 frames, and `Up` takes off along the outward normal. Fast impacts/non-landable bodies keep the existing shield/explosion behavior.
- **Remnant cooling**: `WHITEDWARF`/`NEUTRONSTAR` radiative cooling is divided by `REMNANT_COOLING_SLOWDOWN` (400; ~18-22 h time constant at 1x, no floor). Habitable distance is shown by the **Habitability** / **Temperature** layers — do NOT render goldilocks/HZ rings in Object Info or tool previews.
- **Roche limit** (`src/roche_limit.h`, the only place with the rule and its constants): limit = k × victim radius × cbrt(heavy mass / victim mass). `STRETCH_K` 6 (turns egg-shaped, which is drawing only, and heats up), `SHEDDING_K` 4.5 (loses mass, faster when deeper: `SHEDDING_RATE` 1/1000 per time unit at the inner edge), `BREAKUP_K` 3.5 (bursts). Used by the simulation, predictor (path is orange while shedding), rings of the placement preview (`drawTidalRings`: breakup, and fainter shedding), the Roche limit layer and the system generator, which keeps worlds and moons outside the shedding zone.
  - Not torn: compact remnants, bodies below mass 4 (shedding stops there, a body on a circular orbit in the zone ends as a small survivor) and bodies above 30% of the heavy body's mass, which merge instead; the 30% rule does not apply to compact remnants.
  - The limit depends on the density of the victim, which jumps at a type limit (gas giant 0.3, terrestrial 0.5). `CelestialBody::loseMass` therefore lets a shedding body keep its density (`swelling`, 1 for all other bodies). When it no longer sheds, `settle` shrinks it to the normal size of its new type within about `SETTLING_TIME` (1500). The predictor uses the same functions.
  - The shape (`tidal_stretch`, `tidal_angle`) is a state that follows the tide within about `STRETCH_TIME` (100), also back to round (`CelestialBody::followTide`). Drawing and the start of the dust use it; heating, shedding and breakup follow the present distance. Save files contain it and `swelling` only for bodies that have them.
  - Tidal heating: a stretched body that can be torn (mass 4 or more, not a remnant) heats towards `TIDAL_TEMP` (5000 K) x stretch / `MAX_STRETCH`, within about `TIDAL_HEATING_TIME` (40), and cools normally afterwards. Outside the stretching zone there is none. Stars get at most `MAX_STAR_HEATING` (1.2) x their own temperature. The energy is not taken from the orbit. Off with `SET heat 0`.
  - `Space::applyTides`: dust has no mass, so all shed mass, momentum, heat and fuel go to the heavy body at once (`splitOff` + `becomeAbsorbedBy`); the dust stream is only its look. Losing mass never refuels a star; a brown dwarf fed above 600 ignites with full fuel, as in a merger.
  - `disintegratePlanet` with a heavy body: pieces and dust take over the stretched shape from tip to tip, turn along with it and move on towards the tips, where the dust moves like the streams (`src/tidal_shape.h`, also used by `addStream`): one torn body, then an arc, then a ring. The same for magnetars and bodies that did not shed. `BREAKUP_SPEED` sets how fast the pieces move apart. The pieces are lighter than 4, so they do not break up again. Without a heavy body (explosions) they fill a disc. Pieces know the body they were `torn_from`, only for `BodyRenderer::glowShare`: they share their glow while they are close together.
  - Streams use at most `STREAM_DUST_SHARE` (70%) of `max_particles`. They start inside the two tips of the stretched body, with its temperature. A shedding body neither pulls nor swallows dust within `STREAM_FREE_RADIUS` (2.5 radii). Their looks are `STREAM_*` and `BREAKUP_*` in `CONSTANTS.h`.
  - Dust at the limit: `Space::makeDustRoom` lets the dust of streams, breakups, explosions and collisions take the place of old dust (`remove_spent`): what is out of sight or too small to see, the farthest first, then dust in sight older than `DUST_OLD`, the coldest first and at most 10% of all dust per event (a stream is one event per update, so a long one can use up the old dust in sight). Never dust younger than `DUST_YOUNG`, rings or belts. The random numbers are drawn for all dust that was wanted, also when it is not made, so `max_particles` never changes what bodies do.
  - Light of torn stars and brown dwarfs (`hasStellarInterior`: also when they shed down to a gas giant): `INNER_HEAT` makes their dust and pieces look hotter for a while, and `BodyRenderer::addOpenedStars` draws the glow around the pieces, at most a quarter of the screen brightness. Only seen; the temperature of the pieces is not changed. Planets have none.
- **Magnetar Roche limit**: `NEUTRONSTAR` + `MAGNETAR` subtype tears bodies with its magnetic field at `RocheLimit::MAGNETAR_DIST_MULTIPLIER` (10× radiusSum), without a shedding zone; its ring is purple.
- **Warm worlds radiate**: `CelestialBody::emitsHeat()` is true for any world with positive temp/radius (luminosity `SBconst*r²*T`), so large warm gas giants/terrestrials contribute to the shared heat loop, particles, `thermalEnergyAtPosition`, and Temperature/Habitability layers (cold/small worlds negligible). Field sampling clamps emitter distance to `max(dist, bodyRadius, 1)` so a sample inside a body stays at its surface value (continuous, no transparent/hot blinking grid point).
- **Runtime resources**: shaders/fonts are resolved via `diag::resolveResourcePath()` relative to the executable directory (plus cwd/install layouts), so launching from another working directory does not disable Bloom or break fonts.

### Drawing bodies

- `src/body_renderer.h/.cpp` + `resources/shaders/body.frag` draw all bodies in one batch of squares and only read the simulation. `CelestialBody` holds no graphics. New per-body looks go there; `Place` carries the tidal stretch.
- `ShapeBatch` (`src/shape_batch.h`) collects discs, glows and rings for one draw call; bodies and effects share it.
- Explosions and fading stars (`src/Effect.h`) age once per `update()`, not per drawn frame. All flashes together are limited to a quarter of the screen brightness.
- Black holes are drawn last. `bloom_combine.frag` bends the picture around them (up to 6 radii, also with bloom off); layers drawn on the window are not bent. Their disc shows only while dust or a small body is on a path into the hole (`Space::matterFallingInto`).
- Trails (`TrailsLayer`) are ribbons of a fixed width in pixels (`src/ribbon.h`). The body in Object Info also has a cyan one of its last 1,200 updates, whether the layer is on or not; a new selection starts a new one.
- Light comes from the strongest hot body (`nightStrength`); worlds change to their heat colour between 450 and 1,100 K (`heated_color` in `HeatSim`, shared with dust and stars).
- `BloomEffect`: the sum of scene and glow may be brighter than white; `bloom_combine.frag` compresses it and keeps the colour. Bodies have smooth edges from the shader, everything else from 4x antialiasing.
- `Sim(shaders=False)` (`--test --no-shaders`) runs the game as on a PC without shaders: plain discs, no bloom.

### Auto Bound

Off by default. A reset (R, the clear button, `RESET`) removes the boundary and never turns Auto Bound on, also not when a scenario had turned off the player's own setting; it leaves it on when it is on. Its radius is the option "Auto bound size" (`autobound_size`, 1,000 to 50,000 in steps of 1,000, default 8,000; other values are rounded and clamped); the boundary drawn with B is not affected. A save without the size but with Auto Bound on loads with 8,000. The fuel burn option is at most 10x (`FUEL_BURN_MAX`), also from `SET`, `options.json` and save files.

### Input focus

`src/input.h/.cpp`: use `input::isMouseDown` / `input::isKeyDown` / `input::mousePosition` instead of `sf::Mouse` / `sf::Keyboard`, which report the whole desktop and do not know the virtual mouse of `--test`. While the game is not focused everything reads as released, a drag in progress is cancelled, and the click that focuses the window is not a tool click. Scripts sending real clicks/keys must focus the game first. Hotkeys use the key events and `input::wasKeyDown`, never `isKeyDown`: in a slow frame a quick press is over before it would be seen. Only text boxes hold hotkeys back, in the object editor until Enter. A button or list clicked with the mouse lets go of the keyboard (`releaseKeyboard` in `runsim.cpp`), else the keys of the ship would work on it. Test: `python tests/manual/focus.py`.

## Tips

- Always `RESET` before spawning test objects to start clean (`sim.reset()`)
- New bodies appear in `LIST`/`OBJECT` from the next frame or step
- After RESET, IDs continue incrementing (they don't reset to 0)
- `SET fuel_burn 0` prevents stars from consuming fuel during tests
