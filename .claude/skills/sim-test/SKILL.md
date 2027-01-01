---
name: sim-test
description: Run the Gravity Simulator hidden from the user, drive it over UDP, measure it and take pictures to verify a change
argument-hint: [what to check]
---

# Sim Test Skill

1. Build: `cmake --build build --config Debug --target Gravity-Simulator -- -m`
2. Write a short script with `tests/sim.py` (see "Driving the game from a script" in `CLAUDE.md`, and the docstring in `tests/sim.py`). It starts its own hidden game and closes it again.
3. Judge numbers with `sim.metrics()`, `sim.objects()`, `sim.history()`; judge looks with `sim.shot(...)` or `sim.sheet(...)` and the Read tool. Save pictures in the scratchpad.
4. If the check is worth repeating, turn it into a test in `tests/`.
5. Finish with `python tests/run.py`.

Never `taskkill` by name, and never use the user's running game: it may be open for their own play. The UDP commands are listed in `CLAUDE.md`.
