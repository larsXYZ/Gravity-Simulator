# Viewports: small windows that keep an object in sight

Status: **DESIGN** (2026-12-31), idea for v1.6. Nothing is built; four questions for the user below.

User: "Did you get the message about the viewports? Self contained gui viewports for keeping a specific object visible as the user looks sr ound. An idea for 1.6 but feel free to sketch it our properly"

Goes together with several Object Info windows, one kind of window for both: [info-windows.md](info-windows.md).

## Summary
- Object Info gets a button **Keep in view**. It opens a small window, like the others in the game, with a live picture of that object in the middle. The main picture is free to go anywhere. At most four.
- It shows what the main picture shows there: bodies, dust, light, trails, life. No interface, no coloured maps.
- The world is drawn a second time with another camera. Nothing in the simulation changes.
- Two things must be made cheaper first, dust and trails: today each window would add about 3 ms for 10,000 dust and about 4 ms for full trails, of the 16.7 ms a frame has. Without dust and trails a window costs about 0.3 to 0.4 ms (measured with a small game window, no viewport exists yet).
- Size: medium, five steps. Main risk: drawing that remembers things from frame to frame.

Mock-ups from real screenshots (`trailer/trailer1.5/captures/viewports/`, not in git): `one-viewport.png`, `three-viewports.png`.

## What the player sees
| | |
|---|---|
| Open | "Keep in view" beside the name in Object Info (no extra height, it is already tall). If the object has a window, that one comes to the front. Greyed out when four are open |
| Place | 300 x 200 picture; the first right of the tool list, below the timestep slider, the next ones beside it, then a second row. Four in a row at 1600x900, two at 800x600 |
| Move, resize, close | Title bar, edges, the small box, as in System Insight. At least 160 x 110. Kept inside the game window, also when that gets smaller |
| Zoom | Wheel over the picture; the object stays in the middle. At the start it is about a quarter of the height |
| Click / double click | Opens Object Info on this object / the main picture goes there, as a double click in System Insight |
| Text | Only the name in the title bar, no second line: Object Info is one click away |
| Pause | The picture stands still, zoom and resizing work |
| Main camera, Follow, `CAM` | Independent |
| F1 | Hidden with the rest and not drawn; back with F1 |
| Reset, load, scenario | All close. A new scene has other objects |
| Player's ship | Not in the first version (it has no Object Info) |

**Shown:** bodies, dust, explosions, missiles, colony ships, player's ship, boundary, light (bloom as set), black holes with their bending, and the line layers that are on: trails, life, orbit, Roche limit, Lagrange points.
**Not shown:** heat maps and arrows (each needs a grid of its own per picture), lines and rings of tools and of Object Info, texts.

**When the object ends**, the window stays and its title becomes "Haven (gone)", so the player sees what happened:
- merged or torn: the picture moves on with the body that swallowed or tore it (`other` in the event);
- star died: with what is left of it (the event has to name the remnant: a record only, no rule);
- blown up with nothing left: it drifts on at the last speed;
- removed with the tool or `REMOVE`: the window closes. There is no event for it, which is how the two are told apart.

## Questions for the user
1. **Where does the button go?** Recommended: Object Info only. A second one in System Insight is easy later.
2. **The object is gone: keep the window or close it?** Recommended: keep it with "(gone)" until the player closes it. The end is the best part to watch.
3. **Coloured maps in the small windows?** Recommended: no, only layers made of lines.
4. **Save the windows with a scene?** Recommended: not at first. Later a scenario could open one by itself.

## How to draw it
Into a texture of its own, shown by a TGUI canvas in a `ChildWindow`. Not straight into a part of the game window: TGUI draws all windows at the end, so the picture would be under or over all of them, never between two that overlap; bloom needs textures anyway.

`runsim.cpp:430-499` becomes one function `drawWorld(picture)`, called for the main picture and for each open window. A `picture` has: view, zoom, size, target, its own bloom textures, and whether maps are drawn. New files `src/viewport.h/.cpp` hold the windows: object id, zoom, canvas.

**What depends on the main view or remembers the last frame**
| What | Where | To do |
|---|---|---|
| Dust: all vertices are made anew for each picture, also out of sight | `particle_container.h:190-229` | make once per frame, draw for each picture; or leave out what is out of view |
| Dust in sight is spared when dust is short | `space_render.cpp:193-198`, `space_planets.cpp:233`, `particle_container.h:251` | the last picture drawn would win: keep a list of all views |
| Trails: points are stored per update, but one mesh for one zoom | `visualization.cpp:868-872`, `950-973` | store once; one mesh per picture, only of points in view |
| Heat maps: one grid for one view | `visualization.cpp:1428-1471` | not drawn in the windows, else both would be worked out anew each frame |
| `visualizations.update` | `runsim.cpp:466` | once per frame, for the main picture only |
| Life and Lagrange layers draw on the game window | `visualization.cpp:713-729`, `1295-1342`, `visualization.h:37` | draw on the picture's target |
| Body being placed (Roche limit layer) | `runsim.cpp:463-465` | main picture only |
| Zoom taken from the main camera (line widths, ships) | `space_render.cpp:101`, `188`, `colony.cpp:1058`, `runsim.cpp:487` | pass the zoom |
| Black holes: disc fades in by a step per drawing | `body_renderer.cpp:502-509`, `579` | step once per frame, else it runs faster with each window; `matterFallingInto` also once |
| Bending | `body_renderer.cpp:584`, `BloomEffect.cpp:119-161` | works per picture; `apply` must take any target, not only the window |
| Bloom textures have one size | `BloomEffect.cpp:41-67` | a set per window, made in steps of 64 pixels, else each pixel of resizing makes new ones |
| Limit on flashes, smallest size of bodies | `shape_batch.cpp:103-107`, `245` | right as it is: taken from the target |
| Edge smoothing | `runsim.cpp:514-522` | the canvas has none of its own: draw into our 4x texture and copy |

## Cost
Measured 2026-12-31, Release build of e66f9aa, hidden game, HUD off, other builds and tests running on the PC, so rough. A game window of 320x240 or 480x320 stands in for a viewport. `draw_ms` is processor time only.

| Scene | draw_ms small | draw_ms 1920x1080 |
|---|---|---|
| 10 bodies, bloom | 0.25-0.28 | 0.24 |
| 100 bodies, bloom / no bloom | 0.39-0.43 / 0.25-0.33 | 0.35 / 0.38 |
| 100 bodies, 9,600 dust | 3.0 | 2.8 |
| 1,000 bodies, 9,600 dust | 3.2 | 3.2 |
| Full trails (46 bodies, up to 60,000 points) | about 4 more while running (1600x900) | |

- So the size hardly matters for the processor; dust and trails do. Four windows: about 1.5 ms without dust, about 12 ms with 10,000 dust as it is now, 16 ms more with full trails: too slow.
- Estimate after the two fixes: 0.5 to 1 ms per window, 2 to 4 ms for four. To be measured in step 1.
- Graphics card: bloom at 1920x1080 made a whole frame about 2.4 ms longer; a 300x200 picture has 3% of the pixels. Expected small, not measured with several pictures.
- In reserve, only if needed: each window drawn every second frame (halves it, moves less smoothly); no bloom in the windows (saves only about 0.1 ms and looks different: not recommended).

## Mouse and keys (`src/input.h`)
- The game window is a widget, so tools and the main zoom already leave it alone (`is_mouse_on_widgets`, `runsim.cpp:32`, `359`). TGUI's canvas has no wheel signal: a small class of our own passes it on. All through TGUI events, never `sf::Mouse`.
- The canvas must not take the keyboard (`setFocusable(false)`), so the ship keys and hotkeys go on working. No new hotkey.
- Two things that are so today, tested, and would be noticed more: **dragging with the right button over any panel moves the main picture** (`runsim.cpp:362-365` does not ask whether the mouse is on a panel), and **panels hidden with F1 still catch clicks**. Fix both first, if the user agrees.

## UDP, for tests
`VIEW` lists id, name, place, size, width in the world, gone; `VIEW OPEN <id> [width]`, `VIEW ZOOM <id> <width>`, `VIEW CLOSE <id|ALL>`. Pictures: `SHOT` and cut out the place. Mouse use through `UI` and `MOUSE`.

## Steps
1. `drawWorld(picture)` and the table above, dust and trails made cheaper; the main picture must not change by a pixel (compare `SHOT`s). Large; useful for `performance.md` too.
2. One window: open, follow, move, resize, zoom, close, `VIEW`. Medium.
3. Up to four, placing, click and double click, 800x600, F1, reset and load. Small.
4. The end of an object. Small.
5. Tests (`tests/test_viewports.py`), benchmark with 0 to 4 windows, `CLAUDE.md`. Small.

**Tests:** same seed with and without windows gives the same bodies; object in the middle after 5,000 updates while the main camera moves; wheel changes only its own zoom; torn, merged, dead, removed; dust in a window is spared; works with `--no-shaders`.
**Risk:** medium. Several render textures with 4x smoothing on weak graphics cards; state per frame that was missed (disc of black holes, trails). Simulation: none, it is only read. Dust kept or dropped may differ when dust is short; it has no mass.
