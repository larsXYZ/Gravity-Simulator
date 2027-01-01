# The first step of a new or loaded body is wrong

Status: **DONE** (2026-12-29), v1.5. Found by [lagrange-check.md](lagrange-check.md), fault 1. A clear bug, so it is fixed; the user is told what plays out differently.

The acceleration of a body starts at 0 and is not in save files, so its first step misses half a kick: a circular orbit becomes slightly oval, more at large timesteps (0.0025 at timestep 10 for a star pair, 0.063 at 50 for a moon). It adds up with every save and load.

- [x] Bodies without an acceleration get theirs worked out before their first step
- [x] Saving and loading in the middle of a run no longer changes the orbits (test that fails without the fix)
- [x] New circular orbits stay circular at timestep 1, 10 and 50
- [x] Repeatable, no slowdown; what plays out differently is listed

## How

`Space::findAccelerations` (`space.cpp`): when any body has no acceleration yet, those of all bodies are worked out at the present positions before the first half kick. All, because the others do not know the pull of the newcomer either. The same pull function as the main loop (`Separation::pull`). Bodies that already touch are left out: they merge in the same update, and the huge pull near the middle would throw them apart first.

"None yet": new and loaded bodies, a body moved or given another mass in the editor, all bodies after gravity was off. A change of the timestep needs nothing. The acceleration is not saved: worked out again it is exactly the same, so a save in the middle changes nothing.

## What plays out differently

500 updates of all scene files, before and after:

- Nearly all: bodies less than 2.5% of the view from where they were, the same events. New circular orbits are rounder (`trailer_resonance` at timestep 50: planet at 105 to 178 instead of 81 to 308).
- Other details, the same kind of scene: the crowded breakups `sunflower`, `trailer_bh_wide`, `trailer_blackhole_action`, `trailer_magnetar`.
- Scenario menu, 20,000 updates: Solar system, Trojans, Figure eight, Shared orbit, L1 and L2 as before. **Flower** falls apart after 4,300 updates instead of 11,000 at its timestep 20 (chance: between 31,000 and 220,000 time units before the fix and 43,000 and 87,000 after it, at timesteps 18 to 22). Colonizing civilization: the first planet is torn after 5,300 updates instead of 3,900.

## The same fault when a body disappears (second round)

After a merger or a removal the bodies left still got half a kick from the one that was gone. Now all accelerations are worked out again then too.

| | Before | After |
|---|---|---|
| Merger of 1000 and 300 at timestep 1 / 10 / 50: momentum off by | 0.23 / 2.3 / 15.7 | 0 |
| Star removed: speed of its planet (0.149) changes by, timestep 1 / 10 / 50 | 0.00004 / 0.0004 / 0.0019 | 0 |

- Plays out differently: only after a merger or a removal. In the scenario menu Solar system, Trojans, Figure eight, Shared orbit, and L1 and L2 are identical over 20,000 updates. Scenes with many mergers differ in detail.
- Cost: only in updates after a merger or a removal. 500 bodies with a merger in 4 of 10 updates: about 0.5 ms more per update, a quarter to a third (one thread).
- Left as it is: continuous shedding. Mass 40 shed down to 9: momentum off by 0.003 at timestep 1 and 0.07 at 20, of 11.6. Recalculating in every update of a shedding body would cost more than it gains.
