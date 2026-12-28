# Interface control over UDP

Status: **IN_PROGRESS** (2026-12-28). Round 1 of v1.5.

Goal: scripts can use the game's tools, buttons, sliders and panels in a hidden test game (`--test`), without the user's mouse or keyboard. Needed to test the scenario menu, Lagrange points and the new interface look.

## Scope

- `MOUSE MOVE <x> <y>`, `MOUSE DOWN|UP <LEFT|RIGHT|MIDDLE>`, `MOUSE CLICK [button]`, `MOUSE WHEEL <delta>`: window pixels. Must act like a real mouse everywhere: events, held-button checks (`input::isMouseDown`), cursor position, hover, "is the cursor over a panel".
- `KEYDOWN <key>` / `KEYUP <key>` for held keys (ship steering), through `input::isKeyDown`.
- `UI LIST`: visible widgets with a stable name, kind, position, size, text and value. `UI CLICK <name>`, `UI SET <name> <value>` (slider, checkbox, dropdown, text, list choice), `UI GET <name>`.
- Works only in `--test`: in a normal game these commands answer `ERR`, so nothing can take over the user's real session.
- All cursor reads go through one place in `src/input.h/.cpp`.
- Python helpers in `tests/sim.py`, tests in `tests/test_interface.py`, commands in `CLAUDE.md`.

## Done when

- [ ] Each tool in the tool list does its job through `MOUSE` in a test (place, orbit, remove, rings, follow, info, bound, ship, generate system)
- [ ] Every option in the Options menu can be read and changed through `UI`, and changes the setting
- [ ] Object Info and System Insight open and close through `UI`
- [ ] The normal game behaves as before; the commands are refused there
- [ ] All tests pass
