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
| `tests/unit/unit_tests.cpp` | Pure rules, no window; the planet rules against `tests/planet_check_values.json` (from a changed copy of Planet-Lab, see "Planets") |
| `tests/test_physics.py` | Conservation laws, orbits, collisions |
| `tests/test_impacts.py` | Dust of impacts: how much, where to, limits, and that bodies do not change with it |
| `tests/test_roche.py` | Shedding, breakup, mass and momentum of torn bodies, generated moons |
| `tests/test_scenarios.py` | Star deaths, magnetars, colony ships |
| `tests/test_saved_scenes.py` | Every scene file loads and runs |
| `tests/test_composition.py` | Ingredients: conserved in collisions, shedding, breakup and explosions; save files; they change nothing else |
| `tests/test_planets.py` | Bodies in the game live by the planet rules: life in places, civilizations and colonies, `life_rate`, saves and older files |
| `tests/test_generated_systems.py` | Generated systems: shares of dead and living worlds, green land, giants, asteroids. More of them, with a table: `python tools/survey_systems.py` |
| `tests/test_types.py` | What a body is by its gas and its mass: solid worlds up to 600 and as white dwarfs, giants lighting up, masses typed in the editor |
| `tests/test_life_forms.py` | Forms of life in files, life brought by asteroids and pieces |
| `tests/test_repeatable.py` | Same seed gives the same result, on any number of threads |
| `tests/test_saving.py` | What gets into save files and `options.json`; a failed save keeps the old file |
| `tests/test_udp.py` | Commands, save files, leaving the user alone |
| `tests/test_interface.py` | Every tool, option and panel, used with the mouse |
| `tests/test_scenario_menu.py` | The scenario menu, its files and what they show, saving your own |
| `tests/test_lagrange.py` | Lagrange points: light bodies staying there, the pair, the layer |
| `tests/test_orbit_layer.py` | Orbit layer: bodies stay on the line drawn at the start |
| `tests/test_cloud_feeding.py` | Gas clouds becoming part of close bodies: nothing lost, reach, speed, who gets them; not in System Insight |
| `tests/test_roche_layer.py` | Roche limit layer: the danger area ends where shedding and breakup start; the Options menu fits 800x600 |
| `tests/test_pictures.py` | `SHOT` and what is drawn |
| `tests/same_as.py` | `python tests/same_as.py OLD.exe [--exe NEW.exe]`: 19 scenes in both games, pictures compared pixel by pixel and `DUMP`s byte by byte. Run by hand after changes that must not be seen |
| `tests/benchmark.py` | Update and draw times on a Release build; `--compare OLD.exe` against another build. Run by hand after changes to the main loop, particles or drawing |
| `tests/manual/` | `camera.py` (opens a window) and `focus.py` (takes over the mouse): run these only when the user is not using the PC |

## UDP Command Reference

| Command | Syntax | Response |
|---------|--------|----------|
| PING | `PING` | `PONG` |
| METRICS | `METRICS` | JSON: iteration, time, bodies, particles, effects (explosions, fading stars and torn bodies), mass, ingredients (mass of each), remnants (mass without ingredients), momentum, energy, invalid_bodies, fps, update_ms, draw_ms |
| OBJECT | `OBJECT <id>` | JSON with everything about one body; for a world also `class`, `made_of`, `air` (`atmosphere`: kPa together), `greenhouse`, `warmth`, `starlight`, `sea`, `core`, `field`, `volcanoes`, `life` and `life_limits` per place, `luck`, `life_level`, `biomass`, `civ_id`, `civ_name` and the words of Object Info (`*_text`) |
| LAGRANGE | `LAGRANGE` | JSON: the pair in Object Info and its points L1..L5 (`x`, `y`, `stable`, `confidence` 0..1), or `NONE`; also with the layer off |
| HISTORY | `HISTORY [since_iteration]` | JSON list of `COLLISION`, `LIFE_BROUGHT` (`other`: the body whose life came to a lifeless world), `SHEDDING` (once each time a body starts losing mass to `other`), `BREAKUP` (`other`: the body that tore it, -1 for an explosion), `STAR_DEATH`, `WHITE_DWARF_COLLAPSE`, `RARE_WORLD` and `RARE_LOST` (a super rare world appears or is gone; `type` is its class) since the last reset/load (max 5000) |
| ERRORS | `ERRORS` | warnings and errors shown in Diagnostics, or `NONE` |
| SHOT | `SHOT <path>` | saves the drawn window as an image, `OK <w> <h> <path>`; also works when hidden or covered |
| QUIT | `QUIT` | `OK` — closes the game |
| ADD | `ADD <x> <y> <xv> <yv> <mass> [TYPE]` | `OK <id>` |
| COMPOSE | `COMPOSE <id> <class name>` or `COMPOSE <id> rock=60 iron=40 n2=78 co2=7 core=5500 luck=0.9 life_ocean=2 life_land=1.5 life_form=carbon` | `OK <class>` — ingredients, gases (kPa) and life in places each replace the old ones together; `life_form`: carbon, methane, sulphur or exotic, else the one that suits the world; see Planets |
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
| KEYDOWN, KEYUP | `KEYDOWN <key>` | `OK` — holds a key until `KEYUP`; letters, `COMMA`, `PERIOD` and `SPACE` are also typed, as Windows does; `--test` only |
| KEYTAP | `KEYTAP <key>` | `OK` — pressed and let go within one frame, like a quick press in a slow game; `--test` only |
| UI | `UI LIST`, `UI GET\|CLICK\|CLOSE <name>`, `UI SET <name> <value>` | `--test` only, see below |
| WINDOW | `WINDOW <w> <h>` | `OK` — resizes the window as when the player drags its edge (100 to 8000); `--test` only; `sim.resize(w, h)` |

Several commands can go in one packet, one per line; the replies come back in one packet, one per line. `SHOT` must be the last. A reply too long for one packet arrives as `FILE <bytes> <path>`. `STEP` does not draw, so trails need many small steps (`sim.play`).

### MOUSE, KEYDOWN and UI

`src/ui_control.h/.cpp`, on the virtual mouse and keyboard in `src/input.h/.cpp`. A normal game answers `ERR only in --test`. Each mouse or key action takes one drawn frame; the reply, and the next commands, come after it.

- `UI LIST`: JSON of the visible widgets: `name`, `kind`, `x`, `y`, `width`, `height`, `enabled`, `text`, `value`, and `min`/`max` or `items`. Speed buttons give their look as `value` (see Speed buttons). Options have the name of their `SET` key (their sliders count in slider steps, e.g. `fuel_burn` 0..100). Table rows have tabs between the cells.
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

`seconds` defaults to 2, `0` cuts. `ease`: `SMOOTH` (default, soft start and stop), `LINEAR`, `IN`, `OUT`. A new move replaces the running one from the current view, but `ZOOM` during a pan/follow and `PAN` during a zoom run side by side. Dragging or wheel zooming, `RESET`, `LOAD` and following a body (the button in Object Info, F) cancel a move; `RESET` also resets the anchor. Poll `CAM` until it is no longer `moving` to chain moves. Test: `python tests/manual/camera.py`.

### ADD type override

Types: `ROCKY`, `TERRESTRIAL`, `GASGIANT`, `BROWNDWARF`, `STAR`, `WHITEDWARF`, `NEUTRONSTAR`, `BLACKHOLE`

Example: `ADD 0 0 0 0 100 WHITEDWARF`. The mass decides between the first five, except that `ROCKY` and `TERRESTRIAL` from 120 on give a solid world (from 600 on a white dwarf).

### SET/GET keys

`gravity`, `heat`, `bloom`, `gui`, `system_insight`, `autobound`, `autobound_size`, `fuel_burn`, `life_rate`, `render_life`, `timestep`, `paused`, `seed`, `pred_bodies`, `pred_mass_ratio`, `pred_corridor`, `layer_gravity`, `layer_temp` (alias `layer_temperature`), `layer_gravity_vectors` (alias `layer_grav_vectors`), `layer_life` (legacy alias `render_life`), `layer_trails`, `layer_habitability`, `layer_orbit`, `layer_roche`, `layer_lagrange`, `viz_density`, `temperature_unit`, `max_particles`, `show_console`

Boolean settings use `0`/`1`. Example: `SET gravity 0`, `GET bloom`

`life_rate` is 0..10 (default 1): the Options slider "Life rate", how fast life starts, spreads and develops, civilizations too (dying keeps its speed; at 0 no new colony ships). It is in `options.json` and scene files like `fuel_burn`, whose label is "Fusion rate".

`viz_density` is an integer 0..100 controlling the sampling fineness of spatial visualization layers (gravity potential / steady-state temperature / habitability heatmaps, and future grid layers). Default `50` (24 px sampling cells); `25` = 48 px, `75` = 12 px, `100` = 6 px (grid clamped to 200x150). Example: `SET viz_density 100`

`temperature_unit` is `0` (K), `1` (°C) or `2` (°F); maps to the Options menu Temperature unit tabs.

`max_particles` is an integer 0..20000 (default `10000`) capping dust particles spawned by collisions, disintegrations, explosions and generated stable systems. Existing particles are not deleted when lowered; they expire naturally or are capped from further spawning. Example: `SET max_particles 500`

### Persistent Options menu settings

Options-menu choices are saved automatically whenever changed (widget callbacks, F2/F3/F4/F6/F8/F10/F11/F12 layer hotkeys, and UDP `SET` for option keys) to `%APPDATA%/Gravity-Simulator/options.json` and loaded on startup before the widgets are initialized. Persisted fields: `gravity_enabled`, `heat_enabled`, `bloom_enabled`, `autobound`, `autobound_size`, `fuel_burn_rate`, `life_rate`, `temperature_unit`, `layer_gravity`, `layer_temperature`, `layer_gravity_vectors`, `layer_life`, `layer_trails`, `layer_habitability`, `layer_orbit`, `layer_roche`, `layer_lagrange`, `viz_density`, `predictor_max_bodies`, `predictor_mass_ratio`, `predictor_corridor_factor`, `max_particles`, `show_console`. Session state (`paused`, `timestep`, `seed`, `gui`, `system_insight`, camera) is not persisted. Missing/corrupt/partial files fall back to defaults and out-of-range values are clamped; delete `options.json` to reset to defaults. Loading a save state (F7/`LOAD`) applies that scene's config for the session without rewriting `options.json`.

Launcher window mode/resolution are remembered separately in `%APPDATA%/Gravity-Simulator/settings.txt` (written only by the launcher START button). `--skip-launcher` runs only read this file as a fallback for unspecified `--width`/`--height`/window-mode flags and never overwrite it.

### Diagnostics & console

In-game error/warning reporting (`src/diagnostics.h/.cpp` core, `src/diagnostics_ui.h/.cpp` TGUI overlay, `src/console.h/.cpp` Windows console toggle):

- Diagnostics are kept **in memory only — no log file is written**. The logger is thread-safe, keeps a ~200-entry ring buffer with dedup/cooldown (`xN` counts), writes `[HH:MM:SS.mmm] [LEVEL] [Source] message | detail` to stderr only when a console is attached, and tees SFML's `sf::err()` output as `[SFML]` entries (shown in window only, no toast).
- Warnings/Errors appear as a top-center toast (amber warning ~4 s, red error ~8 s, click to dismiss, hover pauses timer; in a window too narrow for both it sits below the speed buttons). Unseen warnings/errors collect on a small badge above the Options cog (red if any error, amber otherwise); clicking opens the white `Diagnostics` ChildWindow (also via Options > `Diagnostics...`) with newest-first entries, `Copy` (clipboard) and `Clear`. With the HUD hidden (F1) a minimal SFML alert strip still shows the active toast. Info entries are window/console only.
- Routed failure sites include Bloom shader/render-texture failures, font loads, UDP bind/listener errors, F5/F7 save/load failures (full `err` detail; `saveStateInfo` label and UDP `ERR ...` strings unchanged), `options.json` read/save failures, launcher `settings.txt` read/save failures and startup fatal exceptions (`MessageBoxA` + exit code 1).
- `Show console window` checkbox lives inside the Diagnostics ChildWindow (`show_console`, default 0; also UDP `SET show_console 0|1` / `GET show_console`): in Release builds enabling it calls `AllocConsole()` (title `Gravity Simulator Console`, stdout/stderr redirected via `freopen_s`) and unchecking hides only the console the app allocated; later re-enabling shows it again. Debug builds inherit the terminal/IDE console, which is never hidden or freed, so toggling is a no-op there. Applied at startup in `Space::runSim` and on change/`syncConfigToWidgets`.

### Speed buttons

A strip at the top right (`Space::setupSpeedButtons`, `space_ui.cpp`): pause and four speeds (timestep 2, 5, 20, 75; a new game starts at 5, play), 25x19 each, icons drawn in code pixel for pixel. UI names `speed_pause`, `speed_slow`, `speed_play`, `speed_fast`, `speed_fastest`; `UI LIST`/`GET` give their look: empty (plain), `chosen`, `paused` (the red pause button) or `back` (light grey, the speed a pause goes back to). The pause button pauses and goes on at the same speed; a speed button takes its timestep and runs. `,` and `.` go to the next button below or above the present timestep, one per press (a held key does not repeat: `input::isRepeat`), and only choose while paused. The game reads `config.timestep_slider_value` (name from the old slider), limited to 0..`MAX_TIMESTEP` (75). Other values from scenarios, saves or UDP are kept exactly and the nearest button by ratio is lit (10, between play and fast, lights play); at 0 nothing moves and no speed is lit. Hidden with the other panels (F1).

### Scenarios

`src/scenarios.h/.cpp`. The menu lists every save file in `resources/scenarios/` (comes with the game) and `%APPDATA%/Gravity-Simulator/scenarios/` (the player's own), read again each time it opens. With scenarios of both kinds, each group has a heading ("Included", "Your own") and a thin line is between them. The player's own rows end in a small x that asks first and then moves the file to the Windows Recycle Bin (in `--test`: to `recycled/` beside the scenario folder); the game's scenarios have none. To add one: drop a save file (F5, `DUMP`) in a folder, or use "Save as scenario..." in the menu. An optional block in front describes it, all fields optional:

`{"scenario": {"title": "Trojans", "description": "...", "order": 6, "timestep": 10, "layers": "life trails", "select": "Jupiter"}, ...`

`select` opens Object Info on a body. Four come with the game: "Sol", "Life arrives", "Neighbours" and "Torn apart"; `scenarios/` in the repository holds test scenes (the others that were once shipped, and trailer scenes). What a scenario sets (layers, gravity, heat, fuel burn, auto bound and its size, max particles) lasts until the scene is cleared or another is loaded and is never written to `options.json`. `sol.json` and the Lagrange test scenes (in `scenarios/`) are computed by `tools/make_solar_system.py` and `tools/make_lagrange.py`: change those, not the files.

### Visualization layers

Toggleable via the Options menu checkboxes, UDP `SET layer_* 0|1`, or hotkeys. All enabled layers are listed together in a single compact white layer-indicator window anchored at the bottom right, immediately left of the bottom-right icon cluster (bottom edge aligned with the icon buttons; it hugs the icons whether or not the edit pencil is visible), titles comma-separated on one line in layer registration order; hidden when no layer is active or the HUD is hidden (F1). Toggles are persisted in `options.json`.

The Options menu also has a `Max particles` slider (left column, under Temperature unit, 0..20000, default 10000) controlling the dust particle cap; it is persisted in `options.json` and mirrored by UDP `max_particles`.

- Gravity Potential (`layer_gravity`, F2): log gravity potential heatmap.
- Temperature (`layer_temperature` / `layer_temp`, F3): log ambient equilibrium temperature heatmap.
- Gravity Vectors (`layer_gravity_vectors`, F6): acceleration-direction arrow field.
- Life (`layer_life`, F4): life rings and civilization connection lines.
- Trails (`layer_trails`, F8): long orbital trails for all bodies.
- Habitability (`layer_habitability`, F10): how well life on land could do at each place, for a planet with a sea and the best air for that place: `PlanetRules::landComfort` of the ambient temperature times `1 + greenhouse`, with the greenhouse the air allows (1% to 48%). Transparent where nothing could live, orange/yellow fringe, green where all is well.
- Orbit (`layer_orbit`, F12): path of the body in Object Info around the common centre with its partner, as if only the two existed (ellipse, or open when it escapes). Only that body's own path, nothing when it is too small to see. Drawn under the bodies. Maths in `src/orbit_path.h/.cpp`.
- Roche limit (`layer_roche`, no hotkey, on by default): danger area around the heavier body of that pair: where the other one would shed mass, and stronger where it would be torn apart; purple for magnetars (tearing only). Drawn under the bodies. Nothing when it would not be torn. Zones from `RocheLimit::zonesFor`. With the tool N, O or A and the mouse in the window, instead: the area around every body that would tear the new one (for its mass), and around the new one when it would tear the body in Object Info; the pair shows again when there is none. Nothing with gravity off. Only areas in view, at least 2 pixels and larger than their body are drawn; overlapping ones are merged in a render texture (max blending, one pass per sort of shape, hatching on one grid tied to the world) so that they do not add up.
- Lagrange points (`layer_lagrange`, F11): L1 to L5 of the body in Object Info and its partner; nothing without a selection. Red crosses, one arm towards the centre of the pair and one along the orbit. They fade when the orbit is not circular or other bodies disturb. Maths in `src/lagrange.h/.cpp`.

The partner (`ObjectInfo::getPartnerId()`) is the body that pulls hardest, also for moons; a new one must stay stronger for half a second. The line and distance in Object Info and the orbit, Roche limit and Lagrange layers use the same partner, and these layers show nothing without a selection (except the Roche limit with O and A). `attractor` in `OBJECT` is the same without the wait, and -1 before the first update.

### KEY names

`P` (pause), `R` (reset), `N`, `O`, `A`, `D`, `C`, `G`, `S`, `Q`, `I`, `F`, `B`, `COMMA`, `PERIOD`, `F1` (toggle GUI), `F2` (gravity potential layer), `F3` (steady-state temp layer), `F4` (life drawing layer), `F5` (save state), `F6` (gravity vectors layer), `F7` (load state), `F8` (trails layer), `F9` (toggle System Insight panel), `F10` (habitability layer), `F11` (Lagrange points), `F12` (orbit layer). All letters, `UP`, `DOWN`, `LEFT`, `RIGHT`, `SPACE`, `ENTER`, `ESCAPE`, `BACKSPACE`, `LCTRL`, `RCTRL`, `LSHIFT`, `RSHIFT` also work, mostly useful with `KEYDOWN`. `F` follows: it stops a running follow, else follows the body in Object Info (button `follow_button` there), else the ship. Dragging the view (right button, more than 3 pixels, not from a panel) stops following and moves the view; the wheel zooms and keeps following. `KEY` only does what happens on release; choosing a tool or changing the timestep (`COMMA`, `PERIOD`) needs `KEYDOWN`.

### System Insight panel

Floating light-themed `ChildWindow` listing every body from `Space::getPlanets()` but gas clouds, which do not count either, in a live multi-column `ListView` (Name, Type, Mass, Radius, Temp, Speed, Life/civ). Toggle with `F9`, the table-icon button left of the Options cog, the panel close button, or UDP `SET system_insight 0|1` / `GET system_insight`.

- Controls: one compact row containing the search box (name / civilization name, case-insensitive), Type dropdown, Life dropdown (Any / Lifeless / Living / Civilization), and the right-aligned `Showing N / total` count beside the Life dropdown; clickable column headers sort/toggle ascending/descending (`^`/`v` indicator; default Mass descending); double-click a row to pan the camera to the body and open Object Info (there are no Focus/Info buttons).
- Selecting a row draws a thin faint cyan connector line from the panel's nearest corner to the selected body (no square or other world marker); double-clicking a row jumps the camera to the body (into the largest unobstructed area if the panel covers screen centre) and opens the Object Info panel; a double click on a line of the event ticker does the same (`SystemInsight::go_to`; a single click there only opens Object Info). Selection is preserved across sorts/filters/reloads and cleared when the body is removed or becomes a gas cloud. The table takes a periodic snapshot (~0.5 Hz) and patches only changed cells in small per-frame batches; it also refreshes immediately on sort/filter/structure changes and while paused.

### v1.4 simulation notes

- **Steps** (leapfrog in `Space::update`): the first half kick uses the acceleration of the last update. When a body has none yet (new, loaded, moved or given another mass in the editor, gravity switched on again) or a body is gone (merged, removed), `Space::findAccelerations` works out those of all bodies first, so circular orbits stay round and saving and loading changes no orbit. It is not in save files.
- **Overlapping bodies**: closer than `PhysicsUtils::contactDistance` the pull falls to nothing in the middle (`Separation::pull`), so a body that breaks up inside another does not hurl it away. Pieces of one explosion or breakup, and the remnant of the star, ignore each other at first, always both or neither (`ignoreEachOther`): a remnant ignores a piece until the piece's own time is over.
- **Colony ships**: settle any rocky or terrestrial world, also dead ones; use a Lambert orbital-transfer planner around the common central body (star, shared parent for moons, etc.) with a small N-body target predictor and receding-horizon guidance; timeout 80,000 time units; cadence/16-ship cap/retargeting/particle trail preserved.
- **Contact of bodies** (`PhysicsUtils::collide`, also used by the predictor): they collide `COLLISION_DEPTH` (1) inside each other, the smaller one at most to its middle, so that it is seen going into the ground. All whose circles overlap still collide: those that graze where they are closest, fast ones before they would be past each other. Tides, magnetars, the ship, rings and dust use the plain radii.
- **Player ship landing**: `SpaceShip` lands on `ROCKY`/`TERRESTRIAL` worlds below `TERRESTRIALLIMIT` when relative speed <= `maxCollisionSpeed` (0.5); it snaps to the surface and rides the planet, locks controls for ~60 frames, and `Up` takes off along the outward normal. Fast impacts/non-landable bodies keep the existing shield/explosion behavior.
- **Remnant cooling**: `WHITEDWARF`/`NEUTRONSTAR` radiative cooling is divided by `REMNANT_COOLING_SLOWDOWN` (400; ~18-22 h time constant at timestep 10, no floor). Habitable distance is shown by the **Habitability** / **Temperature** layers — do NOT render goldilocks/HZ rings in Object Info or tool previews.
- **Roche limit** (`src/roche_limit.h`, the only place with the rule and its constants): limit = k × victim radius × cbrt(heavy mass / victim mass). `STRETCH_K` 6 (turns egg-shaped, which is drawing only, and heats up), `SHEDDING_K` 4.5 (loses mass, faster when deeper: `SHEDDING_RATE` 1/1000 per time unit at the inner edge), `BREAKUP_K` 3.5 (bursts). Used by the simulation, predictor (path is orange while shedding), rings of the placement preview (`drawTidalRings`: breakup, and fainter shedding), the Roche limit layer and the system generator, which keeps worlds and moons outside the shedding zone.
  - No tides at all with gravity off (`SET gravity 0`), magnetars and the predictor included; stretched bodies become round again.
  - Not torn: compact remnants, bodies below mass 4 (shedding stops there, a body on a circular orbit in the zone ends as a small survivor) and bodies above 30% of the heavy body's mass, which merge instead; the 30% rule does not apply to compact remnants.
  - Air goes first: a shedding world with solid ground loses `AIR_SHEDDING` (200) times the lost part of its mass from its air (`keptAir` in `splitOff`), and without air the steam of its boiled seas is not drawn (`airRing`).
  - The limit depends on the density of the victim, which jumps when a stripped giant is no longer one (gas giant 0.3, a solid world about 0.5). `CelestialBody::loseMass` therefore lets a shedding body keep its density (`swelling`, 1 for all other bodies). When it no longer sheds, `settle` shrinks it to the normal size of its new type within about `SETTLING_TIME` (150). The predictor uses the same functions.
  - The shape (`tidal_stretch`, `tidal_angle`) is a state that follows the tide within about `STRETCH_TIME` (100), also back to round (`CelestialBody::followTide`). Drawing and the start of the dust use it; heating, shedding and breakup follow the present distance. Save files contain it and `swelling` only for bodies that have them.
  - Tidal heating: a stretched body that can be torn (mass 4 or more, not a remnant) heats towards `TIDAL_TEMP` (5000 K) x stretch / `MAX_STRETCH`, within about `TIDAL_HEATING_TIME` (40), and cools normally afterwards. Outside the stretching zone there is none. Stars get at most `MAX_STAR_HEATING` (1.2) x their own temperature. The energy is not taken from the orbit. Off with `SET heat 0`.
  - `Space::applyTides`: dust has no mass, so all shed mass, momentum, heat and fuel go to the heavy body at once (`splitOff` + `becomeAbsorbedBy`); the dust stream is only its look. Losing mass never refuels a star; a brown dwarf fed above 600 ignites with full fuel, as in a merger.
  - `disintegratePlanet` with a heavy body: pieces and dust take over the stretched shape from tip to tip, turn along with it and move on towards the tips, where the dust moves like the streams (`src/tidal_shape.h`, also used by `addStream`): one torn body, then an arc, then a ring. The same for magnetars and bodies that did not shed. `BREAKUP_SPEED` sets how fast the pieces move apart. The pieces are lighter than 4, so they do not break up again. Without a heavy body (explosions) they fill a disc. Pieces know the body they were `torn_from`, only for `BodyRenderer::glowShare`: they share their glow while they are close together.
  - Streams use at most `STREAM_DUST_SHARE` (70%) of `max_particles`. They start inside the two tips of the stretched body, with its temperature. A shedding body neither pulls nor swallows dust within `STREAM_FREE_RADIUS` (2.5 radii). Their looks are `STREAM_*` and `BREAKUP_*` in `CONSTANTS.h`.
  - Dust at the limit: `Space::makeDustRoom` lets the dust of streams, breakups, explosions and collisions take the place of old dust (`remove_spent`): what is out of sight or too small to see, the farthest first, then dust in sight older than `DUST_OLD`, the coldest first and at most 10% of all dust per event (a stream is one event per update, so a long one can use up the old dust in sight). Never dust younger than `DUST_YOUNG`, rings or belts. The random numbers are drawn for all dust that was wanted, also when it is not made, so `max_particles` never changes what bodies do.
  - The breakup must not be seen as a jump: `TornBodyFade` (`src/Effect.h`) is a copy of the body as it was, drawn over the dust (`BodyRenderer::drawTornBodies`) and moving along its path. Its light fades within about `TORN_BODY_FADE` (120) while that of the pieces grows by the same part (`tornBodyLeft`), its disc within `TORN_DISC_FADE` (40). The same for worlds, giants and stars; only seen.
  - Light of torn stars and brown dwarfs (`hasStellarInterior`: also when they shed down to a gas giant): `INNER_HEAT` makes their dust and pieces look hotter for a while, and `BodyRenderer::addOpenedStars` draws the glow around the pieces, at most a quarter of the screen brightness. Only seen; the temperature of the pieces is not changed. Planets have none.
- **Dust of impacts** (`Space::addEjecta`, `EJECTA_*`): an impact on a world throws up a fan from the point of contact, in the frame of the world: `EJECTA_DUST` x energy of the impact, at most `EJECTA_DUST_MAX`, slow pieces fall back, hot in the middle, ice of icy bodies at the edges. Stars and remnants only get the small cloud. Only seen: its random numbers are a stream of their own (`simrng::Stream::Ejecta`), so bodies never change with it.
- **Magnetar Roche limit**: `NEUTRONSTAR` + `MAGNETAR` subtype tears bodies with its magnetic field at `RocheLimit::MAGNETAR_DIST_MULTIPLIER` (10× radiusSum), without a shedding zone; its ring is purple.
- **Warm worlds radiate**: `CelestialBody::emitsHeat()` is true for any world with positive temp/radius (luminosity `SBconst*r²*T`), so large warm gas giants/terrestrials contribute to the shared heat loop, particles, `thermalEnergyAtPosition`, and Temperature/Habitability layers (cold/small worlds negligible). Field sampling clamps emitter distance to `max(dist, bodyRadius, 1)` so a sample inside a body stays at its surface value (continuous, no transparent/hot blinking grid point).
- **Runtime resources**: shaders/fonts are resolved via `diag::resolveResourcePath()` relative to the executable directory (plus cwd/install layouts), so launching from another working directory does not disable Bloom or break fonts.

### Planets

- **Size** of rocky and terrestrial bodies depends on what they are made of: `worldDensity` in `composition.cpp`, one density per ingredient (`DENSITIES`), volumes add up, gas is as dense as Earth's mix (gas dwarfs and pieces of torn giants and stars keep their size), Earth's mix (and unknown) is 0.5 with radius = cbrt(mass) / density. Use it for everything that needs a radius (`updateSize` after the mix changes); the tools place bodies of 0.5, because their mix is chosen when they are added. In tests: `world_radius(body)` in `sim.py`.
- **What a body is** (`typeOf` in `composition.cpp`, the only place that decides; limits in `CONSTANTS.h`): what it is made of says what it can be, its mass which of them. With `GAS_WORLD` (15%) gas or more: gas giant from 120, brown dwarf from 400, star from 600; what was a giant or more stays a giant down to 5 unless tides strip it. With less gas it is solid: asteroid below `ASTEROID_LIMIT` (5), rocky to 20, terrestrial at any mass, with the size of its mix; at 600 it is crushed to a white dwarf of the same mass and 25,000 K, without life or composition. What burns goes on burning, whatever falls into it. Fuel is given when a body with enough gas passes 400 or 600 (`ignite`), by mass, not by its gas. A star or brown dwarf that takes in mass (collision, cloud, tides; `becomeAbsorbedBy`) gains fuel for the gas in it, 100 per mass (brown dwarf 4), up to a full tank; another star or brown dwarf brings the fuel it has left instead. Remnants never change back.
- **By hand** (Object Editor, `COMPOSE`): `giveMass` keeps the temperature, except that stars and brown dwarfs shine as placed ones; `remake` for another composition. Both work out the type; `setPlanet` and save files do not. The mass box takes numbers up to `TYPED_MASS_MAX` (10,000; black holes 1e12).
- **Gas clouds** (`isGasCloud`): a body below `ASTEROID_LIMIT` with `GAS_WORLD` gas or more is a cloud, not an asteroid. Type `ROCKY`, `class` stays "Gas dwarf", the player sees "Gas cloud" with `GAS_CLOUD_GAS` (half) of its mass gas or more and "Dust cloud" with less (`shownName`; only the name, so ask `isCloud()`, never the text). `CLOUD_SIZE` (4) times as large as a ball of Earth's mix of its mass (`smallDensity`; radius 8 at mass 1, 13 at 4.5). Size never jumps when a body becomes a cloud or stops being one: `swelling` starts below or above 1 and `settle` ends it, within `PUFFING_TIME` (10,000) for growing and `SETTLING_TIME` for shrinking. The pieces of torn stars and giants start as dense as rock (`startDense`). Everything else is as for every body; from mass 4 on tides tear clouds from four times as far away as rock. Drawn by `BodyRenderer::addCloud`: one soft glow in the colour of the gas or of its heat, faded in by size (`cloudiness`), in place of the body. They come from torn stars and giants, from the tools (`cloudComposition`, 75% gas) and in proto-systems, where three of four bodies are clouds (`protoCloudComposition`, 18% gas: with more, no solid worlds come out) and the rest and the centre are rolled as everywhere. Exploded stars make none.
- **Proto-systems** (G; `Space::randomPlanets`, constants beside it; `Space::protoPlan` gives the number and mass the preview shows): a centre of 42-50% (at most 595, no star at the start), 0.55 bodies per radius (up to 0.8 in small circles, where all is lighter), every fourth a rock of 1.8 clouds lying further out, none but the centre at 5 or more, all near the speed of a round orbit for the mass inside their distance. Numbers from a search over many recipes: most mass stays, some in orbit, and worlds come out. Circles up to about 150 make no star.
- **Cloud feeding** (`src/cloud_feeding.h`, the only place with the numbers; `Space::feedClouds`, after the tides): a gas cloud hands itself over to the body that pulls hardest on it, when the centres are within `REACH` (30) radii of that body: a world, giant, star, remnant or heavier cloud (of two equal ones the first grows), never an asteroid. The cube root of its mass (its radius) shrinks evenly, so that it really ends at any timestep: the largest cloud is gone in `TIME_NEAR` (600) at the surface, `TIME_FAR` (18,000) at the end of the reach, a small one sooner. An even mix goes over (`splitEvenly`), because a cloud that gave its gas first would soon be a rock; without life. Mass, momentum, all of its warmth, and its motion as heat as in a collision. No dust, `HISTORY`, or message. Not with gravity off.
- **Asteroids**: Asteroids have the type `ROCKY`; lumpy = asteroid, round = world. They are made of what asteroids are made of when new, have their kinds, rare dormant life in the ground (soft from `ASTEROID_FULL` 4.5 on) and no messages about it. Pieces of torn worlds are asteroids. `Planet p(mass)` takes the type of its mass; `setType` and save files may give another one, which stays until the mass changes.
- **`src/planet_state.h/.cpp`** (`PlanetRules`): how one world lives: core, air, seas, magnetic field, volcanoes and life. Planet-Lab's rules nearly line by line; `LIFE_START` (30 s, the lab 12) and the sentences about the kinds differ. New values for `tests/planet_check_values.json`: `python tools/make_planet_check_values.py D:/Projects/Planet-Lab`, which changes a copy of the lab as the game has changed since, with planets 5 heavier because the lab knows no asteroids (add new changes of the carbon-based rules there). Pure: no `Space`, no graphics, no random numbers; all constants at the top of the .cpp. `PlanetState` is all that is remembered: mass, surface temperature, `made` (`Composition`: shares of the body, kPa of each gas), core, life in five places (ground, ocean, under ice, land, atmosphere; 0..3), its form, light, luck.
- **`CelestialBody`** holds one. `getPlanet()` gives it with the present mass and temperature; `setPlanet`, `setComposition`, `setAtmosphere(kPa)`, `setLifeLevel` change it. After any other change from outside (mass, temperature) call `updateDerived()`.
- Only worlds (`isWorld()`: rocky, terrestrial, gas giant) live by these rules, not stars, brown dwarfs or remnants. A world is a gas world when gas is 15% of it, whatever its type.
- Heat is the game's; added are `getGreenhouse()` and the warmth of the core (both in `absorbHeat`). `getWarmth()`: what all bodies around give (K, without air); `getStarlight()`: temperature of the star that warms it most (looked at every 32 updates, `Space::updateStarlight`); `getStarWarmth()`: the warmth, or 0 without a star.
- An update: `absorbHeat`, tides, `update_planet_sim` (cooling and `updatePlanet`; several threads, no random numbers), then `updatePeople` (one after the other, random numbers).
- **Forms of life** (carbon-based, methane-based, sulphur-based, exotic): everything in which they differ is one row of `FORM_RULES` in `planet_state.cpp` (sea, temperatures, air, most in each place, chance, pace, wait for people); no code asks for a form by name. `formOf`: what the world is made of decides, with soft edges below the limits of `kindOf`. One form at a time; `PlanetState::form` of a world without life is the one that could start there. Life starts by itself only with `luck > 1 - lifeChance()` (giants: their own rule); life that is there never asks for luck. Worlds of iron or carbon only have simple life. Asteroids: 1 in 10, only in the ground (`limitsWith`: no other place), where they get 45 to 60 K or more.
- **Dormant life on asteroids**: natural life on a body below `ASTEROID_LIMIT` does not count as alive: `Life::getTypeEnum()` (`life_level`, System Insight, Life layer, ticker) is NONE and Object Info says "Dormant life, in the ground". Only judged (`Life::setDormant`, set by `updateDerived`) and worded so: the amount in the ground and `getNaturalLevel()` are the real ones. It never spreads to other places there, so no people come from it; the ground still feeds colonies as the land of a world would (`updatePeople`). It counts once the body weighs 5 or falls on a world.
- **Life in the ground** goes dormant (`SLEEPING` 0.3) when it is too cold, dry or airless (`canSleep`), and dies in strong heat or when what the world is made of now suits another form. It travels: `PlanetRules::strike` puts that of the smaller body into the ground of the other, dormant, unless the impact burns it, the world suits another form (then it dies at once) or it is a giant (`LIFE_BROUGHT` in `HISTORY`, a message in the ticker). Pieces of broken worlds carry it too; they (`isPiece()`) announce no life of their own until they hit something that is not a piece of a broken world, and asteroids never do. Only interplanetary civilizations and their colonies live on worlds for another form.
- **Life**: `Life::getTypeEnum()` is the highest stage of all: a civilization, else (not on asteroids) `getNaturalLevel()`, the most advanced life in any place (`getLifeIn`). A civilization grows from large multicellular life on land and falls back or dies with it; interplanetary ones and colonies also live on dead worlds. `getId()` is -1 without people. Limits are `TRIBAL_*` and `GLOBAL_FALL` in `CONSTANTS.h`. Biomass counts only life on land (`BIOMASS_FULL` 95,000 at best).
- **Composition** (`src/composition.h/.cpp`): ingredients, how they are chosen and how they move. `Space::addPlanet` rolls composition, isotopes, air and core for a body that has none (`chooseComposition`, `chooseCore`, `simrng::Stream::Composition`). Collisions call `PlanetRules::strike`; shedding takes the outer layers and some air (`splitOff`); pieces of a broken world have no air and keep its core heat; an exploded star leaves `starAsh`, the only place where ingredients change. The kind (`WorldClass`, `className`, `classText`) comes from `PlanetRules::kindOf`. The player sees `shownName` and `shownText`: a body below `ASTEROID_LIMIT` is never called a world there ("Gold asteroid"); files, commands and `class` in `OBJECT` keep the name of the kind.
- **Descriptions of people** (`Life::genDesc`): the surface gravity (mass / radius², 1 = Earth-like world of mass 20) leans the odds of the adjective, at most at 1.5 times or through it (table and `FAVOUR` in `Life.cpp`). The stream gives as many numbers as with even odds. No text mentions gravity.
- **Words**: `src/planet_words.h/.cpp` (Object Info, from Planet-Lab's words.js). Plain sentences about the world, no real-world facts, comparisons or jokes. What the sentence of a kind (`CLASSES` in `composition.cpp`) says must be so for every world of that kind (tested). The rows must not deny each other (`rowsAgreeWithEachOther`). The row "Gravity" (all but black holes, in g) and the descriptions of people use the same `surfaceGravity` (`composition.h`). `lifeIs`: the row "Life is" (flourishing ... barely hanging on), about the first line of "Life"; where people live only about life on land, and left out without it. `peoplePlace`: where people live now, from the state of the world; `Life::getDesc` is only what they are (older files have both, `giveDesc` cuts the place off).
- **City lights and industry** (`SurfaceSpots` in `body_renderer.cpp`) look for a place on land (`Land` in `world_look.h`, the same shapes as in `body.frag`), in a fixed row of tries, and where land is scarce in a row that comes to all places (`Land::search`), so nobody lives in the sea while there is land. Where ice covers all land, the ground under it counts. Only on worlds without any land they stay where they are. Their least sizes, and those of stations (`smallest`), shrink below radius 2 with its square: on asteroids everything has its usual share of the radius.
- **Generated systems** (`src/space_generation.cpp`): planets weigh 5 or more, the habitable one 20.5 or more, and are never asteroids. The moon of the habitable one is a world too where it finds room outside the warming tides (`WARMING_TIDES`; not around the lightest stars), half of them mild; all other moons and the belt are asteroids. Planet and moon circle their common centre. The habitable world is mild air over a molten core without life (`makeMild`); up to four planets are 3.4 mutual Hill radii apart, more of them 4 (closer, some are lost within an hour); beyond it there can be giants; about half of all worlds stay dead, and half of the mild ones without life. `tools/survey_systems.py` measures it.
- **Files**: `made_*` (shares), `air_*` (kPa), `core`, `life_ground/ocean/under_ice/land/atmosphere`, `life_light`, `life_form` (only when not carbon), `piece` (only of broken worlds), `luck`, `warmth`, `starlight`, `life_natural`, `life_settled`, `life_timer`. A body without `core` is from an older file: `savedPlanet` in `space_persistence.cpp` gives it what keeps its life alive, the same on every load. Colony ships and missiles in flight and the state of the random numbers are not saved (they are reseeded from the file's seed).

### Drawing bodies

- `Space::drawWorld(LayerContext& picture)` draws the whole world into one picture (target, bloom, view, zoom), without the interface. Only what is in view gets vertices (dust, trails).
- `src/body_renderer.h/.cpp` + `resources/shaders/body.frag` draw all bodies in one batch of squares and only read the simulation. `CelestialBody` holds no graphics. New per-body looks go there; `Place` carries the tidal stretch.
- What a world looks like (ground, seas, ice, land in the colour of its life, air ring) is worked out from its state for each picture: `lookOf` in `src/world_look.h/.cpp`; the id picks one of 128 patterns of its seas.
- **Bare sea floor**: what a sea (water, methane, sulphur) leaves behind is bare: sand on rock worlds, else a paler shade of what colours the ground, or a darker one where paler would look like the ground (gold, diamond): `floorColor` in `world_look.cpp`. `CelestialBody::seaFloor`, only a look: the part of the disc up to which low ground is bare or under a sea. It rises with the sea (`PlanetRules::seaLevel`) and falls back to it only as life on land spreads (`coverSeaFloor`: `SEA_FLOOR_COVER_TIME` x life rate x `landCover`); without life it stays. `setPlanet` (new worlds, `COMPOSE`) clears it. In files and `OBJECT`: `sea_floor` (files only for worlds with bare floor). Strips under 3% of the disc are not drawn (`FLOOR_HIDDEN`).
- **Clouds** on worlds with air (not on gas worlds and asteroids): how many follows from the state, nothing is remembered: `PlanetRules::cloudsOf` (some over open seas, many when they boil, very thick CO2 closes the sky, none without air or over glowing ground), kept in `CelestialBody::getClouds()`, `clouds` (0..1) in `OBJECT`, the row "Clouds" in Object Info. Their one effect: they keep out up to `CLOUD_SHADE` (3%) of the warmth from outside (`throughClouds`), the same in `absorbHeat` and `PlanetRules::update`; `getWarmth`, `mildAir`, the generator and the layers do not count them.
  - Look (`lookOf`, `withClouds` in `body.frag`): flat patches from a pattern of their own (that of the seas + 64), finer, stretched along the wind, four waves. The level of the pattern is chosen so that they cover as much as `clouds` says, over a whole turn (at most 89%, so that gaps stay). They drift once around the pole in 210 s at timestep 10, from the age of the body. 80% opaque, in the colour of their gas; cities and industry are drawn on them. They use the texels of the outline, which only asteroids have.
  - `SET clouds 0|1` (`--test` only) hides them, to test what is under them; `world_picture` in `test_pictures.py` does so by default.
- **Bands of gas giants** (`addBands` in `world_look.cpp`, `bandColor` in `body.frag`): seen from the side, along lines of latitude with the lean of the worlds, widths fixed by the id, slightly wavy edges that drift around the pole in 120 s at timestep 10. Without shaders: plain discs. Rings stay round.
- **No jumps after an impact**, only a look: an impact heats a world in one update. What is seen of clouds, seas, ice, sea floor, air and life on land (`PlanetRules::Scenery`, `CelestialBody::getScenery`, used by `lookOf`) follows the state within about `SCENERY_TIME` (150), on hot ground faster: down to `SCENERY_HOT_SHARE` (7%) of it from a surface of `SCENERY_HOT_FROM` (550 K) to `SCENERY_HOT` (850 K), so that no seas or clouds are left on ground that glows. Eased only in `updatePlanet`; `updateDerived` from outside (new, loaded, edited) shows all at once. Not in files or `OBJECT`, which have the true values. Air that tides take (`splitOff`) is gone at once. Heat colours and seas of molten rock are seen at once. Asteroids and gas worlds have none.
- **Asteroids are lumpy**, only a look: for the simulation, selection and layers on top they are circles. `outlineOf` in `world_look.cpp`: one of 256 shapes (four waves around the edge, the area of the circle), picked by the id. Full height up to a mass of `LUMPY_FULL` (0.3), then rounder, exactly round from `ASTEROID_LIMIT` (5) and below 2 pixels in radius. They have one colour with their ice, no seas. They turn once in one to two minutes at timestep 10, from their age (`TURN_TIME`). `body.frag` maps the lumpy body to the disc (`fromOutline`), so ground, ice, light and air ring follow it; `WORLD_NIGHT` and `WORLD_DAY` are the night side and the air of such a body. Pieces of torn bodies weigh 1 to 4 and are lumpy too. Without shaders: discs.
- **Specks of life** (`addSpecks` in `world_look.cpp`): 3 to 6 on asteroids with dormant life in the ground: a faint tint (`SPECK_TINT`) in the colour of life on land (`landColor`), fading out as ice covers the body (none from 70% of the disc), from 5 to 7 pixels in radius. Drawn by `body.frag` from the texture of the worlds, in place of their layers.
- `ShapeBatch` (`src/shape_batch.h`) collects discs, glows and rings for one draw call; bodies and effects share it.
- Explosions and fading stars (`src/Effect.h`) age once per `update()`, not per drawn frame. All flashes together are limited to a quarter of the screen brightness.
- Black holes are drawn last. `bloom_combine.frag` bends the picture around them (up to 6 radii, also with bloom off); layers drawn on the window are not bent. Their disc shows only while dust or a small body is on a path into the hole (`Space::matterFallingInto`).
- Trails (`TrailsLayer`) are ribbons of a fixed width in pixels (`src/ribbon.h`). The body in Object Info also has a cyan one of its last 1,200 updates, whether the layer is on or not; a new selection starts a new one.
- Light comes from the strongest hot body (`nightStrength`); worlds change to their heat colour between 450 and 1,100 K (`heated_color` in `HeatSim`, shared with dust and stars).
- `BloomEffect`: the sum of scene and glow may be brighter than white; `bloom_combine.frag` compresses it and keeps the colour. Bodies have smooth edges from the shader, everything else from 4x antialiasing.
- `Sim(shaders=False)` (`--test --no-shaders`) runs the game as on a PC without shaders: plain discs, no bloom.

### Auto Bound

Off by default. A reset (R, the clear button, `RESET`) removes the boundary and never turns Auto Bound on, also not when a scenario had turned off the player's own setting; it leaves it on when it is on. Its radius is the option "Auto bound size" (`autobound_size`, 1,000 to 50,000 in steps of 1,000, default 8,000; other values are rounded and clamped); the boundary drawn with B is not affected. A save without the size but with Auto Bound on loads with 8,000. The fuel burn option is at most 10x (`FUEL_BURN_MAX`), also from `SET`, `options.json` and save files.

### New object tools (N, O, A)

The type list starts with "Asteroid" and "Gas cloud", of the same masses; "Rocky" is the default. Each type goes from its limit in `CONSTANTS.h` to one step below the next one (`Space::initSetup`; asteroids from one step, 0.01), in steps of 0.01, 0.1 (rocky) and 1, and the mass text shows as many decimals as the steps have. The body in the preview is at least a dot (0.8 pixels). In scripts pick types by name, not by number.

Below the type, for rocky and terrestrial worlds: what it is made of (`object_made_of`, not saved). "Random" is rolled in `addPlanet` as for every other body; the kinds use `PlanetRules::makeOf`, like `COMPOSE`, before the body is added, so the preview has its size. Only kinds that follow from ingredients are listed; which one a world then is still depends on the place: a methane world needs less than about 120 K, Earth-like and ocean worlds freeze or boil, and Earth-like above mass 70 is a Super-Earth.

### Object Editor

Below the life level, for bodies with ground: `edit_made_of`, the kinds of the tools (`MADE_OF_KINDS`, not for asteroids and Mega-Earths; `madeOfKind` says which one is shown, or none), and a recipe with one slider for each ingredient (`edit_part_rock` ..., 0..100). A slider says how much goes in and the shares are the amounts divided by their sum (`setRecipeAmount` in `composition.cpp`, with the curve `RECIPE_CURVE` and `RECIPE_MUCH`), so the others stay where they are. `ObjectInfo` remembers only that sum (1 for a newly selected body or a picked kind; 0 with all at none, when the world keeps its last mix). The sliders follow the world, except the one that is dragged; nothing is written to the world until the player moves one (`ignore_change_signals`), and then only the ingredients change.

### Input focus

`src/input.h/.cpp`: use `input::isMouseDown` / `input::isKeyDown` / `input::mousePosition` instead of `sf::Mouse` / `sf::Keyboard`, which report the whole desktop and do not know the virtual mouse of `--test`. While the game is not focused everything reads as released, a drag in progress is cancelled, and the click that focuses the window is not a tool click. Scripts sending real clicks/keys must focus the game first. Hotkeys use the key events and `input::wasKeyDown`, never `isKeyDown`: in a slow frame a quick press is over before it would be seen. Only text boxes hold hotkeys back, in the object editor until Enter. A button or list clicked with the mouse lets go of the keyboard (`releaseKeyboard` in `runsim.cpp`), else the keys of the ship would work on it. Test: `python tests/manual/focus.py`.

## Tips

- Always `RESET` before spawning test objects to start clean (`sim.reset()`)
- New bodies appear in `LIST`/`OBJECT` from the next frame or step
- After RESET, IDs continue incrementing (they don't reset to 0)
- `SET fuel_burn 0` prevents stars from consuming fuel during tests
