# The first step of a new or loaded body is wrong

Status: **IN_PROGRESS** (2026-12-29), v1.5. Found by [lagrange-check.md](lagrange-check.md), fault 1. A clear bug, so it is fixed; the user is told what plays out differently.

The acceleration of a body starts at 0 and is not in save files, so its first step misses half a kick: a circular orbit becomes slightly oval, more at large timesteps (0.0025 at timestep 10 for a star pair, 0.063 at 50 for a moon). It adds up with every save and load.

- [ ] Bodies without an acceleration get theirs worked out before their first step
- [ ] Saving and loading in the middle of a run no longer changes the orbits (test that fails without the fix)
- [ ] New circular orbits stay circular at timestep 1, 10 and 50
- [ ] Repeatable, no slowdown; what plays out differently is listed
