# Fixes from playing v1.5

Status: **DONE** (2026-12-28), v1.5.

User (2026-12-28):
> "When i have roche limit visualization enabled it is not shown when I add new objects (N / O / A).. It shall be visible then...."
> "Sometimes it seems like the hotkeys do not work... I have to double press"
> "the bound shall be disabled by default (and not enabled when i press "R")"

## Done when

- [x] With the Roche limit layer on, the danger area is shown while placing with N, O and A
- [x] Cause of the lost key presses found, fixed, and covered by a test that fails without the fix
- [x] Auto Bound is off by default, and R never turns it (or the bound) on
- [ ] Pictures of N, O and A approved by the user

## Found

- Roche limit: the layer only knew the pair in Object Info. It now also draws the area for the body the chosen tool is about to add.
- Hotkeys, three causes: (1) tools and the timestep keys looked at the keyboard once per frame, so a press shorter than a slow frame was lost; (2) while the previous key was still held, its tool was chosen again; (3) no hotkey worked after using the life list of the object editor, until a click elsewhere.
- Bound: every reset (and the start of the game) made a boundary of radius 8000 that was active, also with Auto Bound off. A reset after a scenario also gave back the player's own "on".

## Decided by the user (2026-12-28)

> "show for another selected objet (selected w info gui) then the danger area for that pair of objects shall be shown"

- [x] N: the pair is the new body and the body in Object Info, one pair at a time; nothing without a selection. O and A as they were built.
- [x] Enter in a text box of the object editor lets go of the keyboard, so hotkeys work again.
- [x] A button or list clicked with the mouse no longer reacts to the keys of the ship. Sliders, tabs and closed dropdowns never did; the table of System Insight still moves with up and down.
- `options.json` files from before with `"autobound": 1` stay as they are.

## Danger areas of all bodies while placing (user, 2026-12-28)

> "maybe we can shiw the roche limit visualizations for all relevant bodies in the simulation if we have the "new object" tools selected? If that wouldnt be too slow... not just for the object weve selected.."

With the layer on and N, O or A chosen: the area around every body that would tear the new one, for its present mass. This replaces the rule "only the selected body" for N, and "only the parent" for O and A. A new body so heavy that it would tear the selected one keeps its own area, as now.

- [x] Shown for every body that would tear the new one, and for no other
- [x] Follows the mass slider; gone with another tool or with the layer off
- [x] Drawing time measured with many bodies (10, 100, 1000), only what is in view is drawn
- [x] Overlapping areas stay readable; pictures approved by the user

Frame time (Release, N, all in view, layer off -> on): 10 bodies 4-5 -> 5-6 ms, 100: 5 -> 8-9 ms, 1000 (800 areas): 5 -> 35-38 ms. Overlapping areas are merged, with all hatching on one grid.
