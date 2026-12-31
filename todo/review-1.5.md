# Code review of everything since 1.4 (2026-12-31)

## Interface, saving, drawing, installer (14 findings; most are in 1.4 too)
To be fixed, clear bugs:
1. Installer leaves out VCOMP140.DLL: on a PC without the Visual C++ Redistributable the game does not start (1.4 too). `CMAKE_INSTALL_OPENMP_LIBRARIES`
2. After resizing or maximising the window the world is drawn enlarged and cut off, clicks do not fit (`getDefaultView` keeps the first size)
3. Fullscreen in a resolution the monitor does not have: picture cut off
4. A `]` or `}` in a name ruins the save (F5, scenarios)
5. A click exactly on the centre with O (or Ctrl-click with A) gives infinite speeds: the scene is ruined
6. The boundary tool works through panels: can remove or make a boundary, objects outside are deleted
7. Version 1.5.0 in CMake, fixed upgrade code for the installer
8. The game does not start from a folder with æ, ø or å in its path
9. Typing a name when the object disappears: the next letters are hotkeys, R clears everything
11. UDP server (only with `--udp-server`) listens to the whole network: only this PC
12. A failed F5 (full disk) destroys the old save
13. The event texts take clicks through windows over them
Ask the user:
10. Loading with F7 changes the player's own options for good with the next change of an option
14. With F1 active, Escape twice quits without the question being seen
Details of each (file:line, fix) are in the brief of the fixing agents.

## Simulation (9 findings; no crash in Release, no data race, all but no. 6 in 1.4 too)
To be fixed, plays the same:
1. Saving while paused brings removed and exploded objects back (F5, scenarios): `space_persistence.cpp:122` skip `isMarkedForRemoval()`; also `saveScenario` count and `select`
5. Timesteps with a fraction: heat, timers, ship and missiles count in whole numbers (`space.cpp:436`, `celestial_body.cpp:341, 405, 364`, `Life.cpp:150`, `space.cpp:911`, `SpaceShip::move`)
8. `space_planets.cpp:335` range with swapped ends for a small dense body
9. F7 keeps landing, tug and grapple of the ship on the id of another scene
Ask the user (changes how it plays):
2. Two swollen stars close together heat each other without limit, to millions of K (`space.cpp:351`). Simplest: stars take no heat from stars
3. White dwarfs and neutron stars near a star warm up instead of cooling: absorbed heat is not divided by `REMNANT_COOLING_SLOWDOWN` (`celestial_body.cpp:364`)
Later (1.6):
4. A save soon after an explosion forgets which pieces ignore each other
6. A stretched body that no longer sheds lets dust pass (`space.cpp:504`)
7. Colliding bodies miss part of the pull in their last half step

## Speed against 1.4.0 (milliseconds, medians, all threads)
| Bodies / dust | Update | Draw |
|---|---|---|
| 100 / 0 | 0.37 -> 0.17 | 10.4 -> 1.9 |
| 500 / 5000 | 24.1 -> 23.8 | 31.5 -> 2.4 |
| 1000 / 5000 | 48.7 -> 48.5 | 71 -> 2.3 |
| Proto-system, first minute | 1.42 -> 0.66 | 4.2 -> 3.8 |
Slower, not noticeable at 60 pictures a second: a planet filling the screen 2.6 -> 3.1 ms, 1000 giants without a star on one thread +10 to 18%, a generated system 0.103 -> 0.118 ms. Memory does not grow (408 -> 413 MB in 10 minutes at timestep 75).

Fixes: branch `v15/fix-interface` (worktree planets: 2, 3, 5, 6, 8, 9, 13, 11, 1, 7 of the first list) and `v15/fix-saves` (worktree cloudfeed: 4, 12 of the first list; 1, 5, 8, 9 of the second).

`v15/fix-saves` done and reviewed: all six were real, each with a test (`tests/test_saving.py`); at whole timesteps 24 long runs are the same to the byte. Loading while the ship is landed frees it just above the ground. Left: shots of the ship and warmth of dust at timesteps below 1.
