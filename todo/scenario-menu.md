# Scenario menu

Status: **DONE** (2026-12-28), for v1.5, including the user's feedback.

**Changed 2026-12-29** (section B of [play-test-3.md](play-test-3.md)): only "Sol" (`resources/scenarios/sol.json`) comes with the game. The other seven files are test scenes in `scenarios/`. Sol replaces the solar system described below: heavier bodies (no mass under 6, Jupiter 205) and wider, up to Neptune at 24,700 (it was 15,400). The opening view is as close as before. What follows is as it was on 2026-12-28.

User request (2026-12-28):
> "Add a task there to expose the scenarios to the user via a GUI menu. It shall have an icon in the bottom right of the simulator and contain a few pre-made scenarios. One of the scenarios shall be a 'recreation of the solar system'"
>
> "From the picture it kind of seems like the scenario menu is hardcoded. I want it to dynsmically load whatever is in a folder. Dont we keep the scenarios as json or something?"
>
> "Dont we have an appdata folder we can use? Or is it preferable to have the scenarious next to the binaries? Thats in program files when installed.."
>
> "Have the agent add a 'save as scenario' feature"
>
> "Can you tell the scenario agent to add some lagrange point scenarious? Trojans, l1 l2, etc"

## What it does

- Icon (ringed planet) in the bottom-right row. The menu lists every save file in two folders, read again each time it opens:
  1. `resources/scenarios/` next to the exe: comes with the game, sorted by `order`.
  2. `%APPDATA%/Gravity-Simulator/scenarios/`: the player's own, under "Your own", sorted by title. Made if missing.
- A file with the same name in both folders is shown twice. `SCENARIO <name>` takes the built-in one.
- Choosing one replaces an empty space at once, else after "Replace the current simulation?".
- A scenario is a normal save file. An optional `scenario` block in front holds title, description, order, timestep, layers, select (see CLAUDE.md). Without it the title comes from the file name and the rest from the saved settings.
- Files that are no save files are left out, with one warning in Diagnostics. Only the ends of a file are read for the list.
- "Save as scenario..." asks for a title and a description. The file is named after the title. It asks before replacing, and writes to a temporary file first. Like F5, a save does not hold missiles, the ship, colony ships, explosions or the inner state of life.
- What a scenario sets never reaches `options.json`; clearing the scene brings the user's options back.
- Fixed: after loading, dragging and zooming were mis-scaled. The saved view now always fits, unstretched, in any window.
- Save files now also keep the colour of an atmosphere (`atmo_r/g/b`), which was random again after each load. Drawing only.

## Scenarios

| File | Made by |
|---|---|
| `solar_system` | `tools/make_solar_system.py`; `--check` follows 100,000 steps |
| `trojans`, `l1_and_l2`, `shared_orbit` | `tools/make_lagrange.py` |
| `figure_eight`, `flower`, `dying_star`, `colonizing_civilization` | copies of trailer scenes, with their own view; lighter petals so the flower lasts |

### Solar system

- Bodies are drawn at their real size (user: no enlarged planets, no name labels). Object Info and System Insight show the names.
- The Sun is a yellow dwarf of 5,700 K (mass 1,750). By the game's rule its warm zone is around 1,900, so Earth is there and the whole system is large: seen as a whole, every planet is drawn as a dot of the smallest size. Heavier planets (100 to 200) would be visibly larger, but throw each other out within the 100,000 steps.
- The opening view reaches to Jupiter, with Saturn at the side. Uranus and Neptune come into view when zooming out.
- Not used: with heat turned off in this one scenario the planets could circle 5 times closer to a yellow Sun, with Jupiter and Saturn visibly larger. The user chose the version with heat on.
- Earth starts with single cells and thin air, so life develops slowly by the existing rules.

### Lagrange points

- Trojans: 40 bodies of nearly no mass. Heavier ones scatter each other within a few orbits, and with a planet of 1/38 of the star's mass the swarms fell apart as well (a known resonance near 1:40).
- L1 and L2: three stations at each point, 2, 0.3 and 0.04 beside it. The nearer, the longer it takes.
- Shared orbit: horseshoe orbits like Janus and Epimetheus.

## Done when

- [x] Icon and menu work at 1280x720 and 1920x1080, without covering other icons
- [x] Every scenario loads from an installed copy, not just from the repository
- [x] Solar system: after 100,000 steps no planet is lost and the order is unchanged (done by hand on a Release build; the automatic test covers the first 8,000)
- [ ] The user has approved the look of the menu and each scenario

## Feedback on the finished menu (user, 2026-12-28)

> "Make the scenario list more compact. Do not have the enlarged planet features. Try to make the sun a yellow star."
>
> "remove labels."

- [x] The list is clearly more compact, in the existing look
- [x] No enlarged drawing of bodies anywhere, and its code is gone
- [x] The Sun is a yellow star in colour and in Object Info, through data only
- [x] The solar system is still stable, habitable and good to look at without enlarging

The user chose version A of the solar system (heat on, small planets) and approved it ("I like option A").
