# Are the Lagrange points right?

Status: **DONE** (2026-12-29), v1.5. A report, no changes.

User (2026-12-29):
> "Id like you to note down a todo that we need to verify that the lagrange points actually are working in the simulation. a subagent shall run some experiments and report back with a report on the lagrange points simulation and whether the points we show actually are the mathematical lagrange points"

How they are made: [lagrange-points.md](lagrange-points.md), `src/lagrange.h/.cpp`, UDP `LAGRANGE`.

## Questions to answer

1. **Mathematics.** Are the five points shown the ones where gravity and the turning of the pair balance, by the game's own law of gravity (check its force law and any softening)? Worked out independently of `src/lagrange.cpp`, for mass ratios from 1:1 to 1:100,000 and for orbits that are not circular. Differences in units and in pixels.
2. **Simulation.** Does a nearly massless body, placed at rest in the turning frame on each point, behave as theory says?
   - L4 and L5: stays when the lighter body is under 1/25 of the pair (3.85 %), and leaves above it.
   - L1, L2, L3: leaves slowly; the time it takes to drift away compared with theory.
   - Also with a real planet and moon, a third body nearby, and heat and tides on.
3. **Steps.** What do timestep 1, 10, 30 and 50 and the `float` positions do to it?
4. **What is shown.** Do the crosses sit on the points while everything moves, or a frame behind? Do they fade when the points no longer mean anything? Does `stable` match what happens?

## Done when

- [x] A report with numbers, a few clear pictures and a plain answer: right, or where it is wrong and by how much
- [x] Faults found are listed as tasks, not fixed on the way

# Report: are the Lagrange points right? (2026-12-29)

**For a player:** Yes, the five crosses are the true mathematical Lagrange points of the two bodies, and they are drawn in the right place, also while everything moves fast. Light bodies do what theory says: they stay at L4 and L5 when the heavy body is about 25 times heavier or more (a few mass ratios up to about 1:75 still let them go), and they fall away from L1, L2 and L3 within about 1 to 20 orbits. Two things are not right: a new or loaded body gets a slightly wrong first step, which makes its orbit a little oval, and the crosses hardly fade when a third body spoils L4 and L5.

Release build, hidden games, nothing changed in the project. Unless noted: distance 300, heavy body 1000, timestep 10, test bodies of mass 1e-9 (radius 0.002), heat off. "d" is the distance of the pair.

**Pictures**, in `C:/Users/thehu/AppData/Local/Temp/claude/s/688122020586/scratchpad/lagrange_check/` (scripts are there too):
- `fig1_five_points.png`: paths around all five points in the turning frame, 1:100
- `fig2_l4_limit.png`: L4 at 1:20, 1:26, 1:40 and 1:100
- `fig3_shot_running_dt50.png`: game picture running at timestep 50; green rings are my own calculation

## 1. Mathematics: right

The game's force is plain G·m/r². The only softening is a floor at distance 0.1 (`space.cpp:213`), which plays no role here. I solved the balance of forces myself, starting L4/L5 away from the triangle, at 48 moments in each orbit.

| Ratios 1:1, 1:10, 1:24, 1:26, 1:100, 1:1,000, 1:100,000 | Eccentricity 0, 0.05 and 0.2 |
|---|---|
| Largest difference, any point | 0.00000016 units = 5e-10 d = 2e-7 px at 1.5 px per unit |
| Force left over at the game's points | 4e-9 of the pull of the pair |
| L4/L5 not an equal-sided triangle by | 4e-10 d |

On an oval orbit the points grow and shrink with d, which is the correct solution. Using the momentary turning speed instead would put L1 to L3 up to 0.02 d (e 0.05) or 0.08 d (e 0.2) elsewhere, and would be wrong.

## 2. Simulation: as theory says

**L4/L5**, 300 orbits, compared with my own double precision run of the same leapfrog:

| Ratio | Put on the point | Put 0.1% outside | Put 10% along the orbit |
|---|---|---|---|
| 1:15 to 1:22 | leaves after 7-16 orbits | 2-9 | 1-11 |
| 1:24 | wanders up to 0.42 d, does not leave | same | 4-10 |
| 1:24.8 | wanders up to 0.15 d | 0.23 d | 10-15 |
| 1:25.1 (limit is 24.96) | stays, 0.008 d or less | stays, 0.16 d | 10-26 |
| 1:26 to 1:38 | stays, 0.003 d or less | stays, 0.09-0.04 d | mostly leaves, 6-44 |
| **1:40 (resonance 0.0243)** | stays | **leaves, 40 (L4), 122 (L5)** | 7-8 |
| 1:50 to 1:70 | stays | stays, 0.03 d | stays |
| **1:73 (resonance 0.0135)** | stays | stays (0.3% outside: leaves, 115-217) | 52-94 |
| 1:76 to 1:1,000 | stays | stays, 0.03-0.08 d | stays |

The double precision run leaves in nearly the same orbit (40 against 39, 122 against 124), so this is real physics, not game error. Exception: from exactly on the point above the limit, rounding makes bodies leave 2-3 times sooner.

**Time to drift away by a factor e**, in orbits, theory / game:

| | 1:1 | 1:10 | 1:24 | 1:100 | 1:1,000 | 1:100,000 |
|---|---|---|---|---|---|---|
| L1 | .042/.042 | .047/.047 | .050/.050 | .055/.055 | .059/.059 | .063/.063 |
| L2 | .138/.137 | .087/.087 | .080/.080 | .073/.073 | .068/.068 | .064/.065 |
| L3 | .138/.137 | .332/.334 | .497/.498 | .991/.994 | 3.11/3.19 | 31/18.5 (rounding dominates) |
| L4 | .252/.249 | .453/.474 | 2.36/2.46 | stable | stable | stable |

Put exactly on the point, bodies leave L1 and L2 after about 1 orbit, and L3 after 1.5 (1:1), 9 (1:100), 20 (1:1,000) or 79 (1:100,000).

**Real pairs:**
- Planet 60, moon 1 at 40, star 1000 at 800 or farther: L4/L5 stay for all 100 orbits.
- Heat on or off gives identical positions (difference 0.0).
- Planet 30 shedding down to mass 4: the points follow the changing masses to 1e-8 units, and L4/L5 bodies stay.
- Scenarios: Trojans stays. Sol as it is now (12 orbits, timestep 30): Mercury and Venus stay; the Earth-Sun camps empty after 5-7 orbits because the Moon has 1/4 of Earth's mass.

## 3. Steps and float positions

Farthest an L4/L5 body gets from its point in 60 orbits, as part of d, pair 1:100. In double precision all are 0.0000.

| From the origin | Step 1 | 10 | 30 | 50 |
|---|---|---|---|---|
| 0 | .0009 | .0004 | .0003 | .0001 |
| about 12,000 | .033 | .005 | .003 | .003 |
| about 58,000 | **.48** | .022 | .019 | .013 |

- Cause: `float` positions (`SimObject.h:8`). Small steps are worst, because each one is rounded to 0.004 units out there. My own float copy gives the same numbers.
- The size of the timestep alone does no harm: a moon pair at 50 (50 steps per orbit) turns 0.5% slower and gets eccentricity 0.004.

## 4. What is shown

| Running, compared with my own calculation for the same frame | Cross off by, mean / max | Light body moves per update |
|---|---|---|
| Star pair, timestep 10 | 0.07 / 0.27 px | 1.7 px |
| Star pair, timestep 50 | 0.08 / 0.45 px | 8.5 px |
| Moon pair, timestep 50, also with the camera following | 0.06 / 0.30 px | 30 px |
| The same, about 58,000 from the origin | 0.09 / 0.39 px | 52 px |

No frame behind. Paused: 0.06 px from `LAGRANGE`. For scripts: while running, `SHOT` shows the state 3 updates after the other replies in its packet (`udp_server.cpp:167`).

`stable` is right for two bodies alone (exact limit 24.96), but says nothing about the resonances or a third body. It is only in UDP; the crosses look the same either way.

**Fading (`confidence`) against orbits stayed at L4 / L5 (of 100):**

| Case | Confidence | Stayed |
|---|---|---|
| Third body 1 at 450 (planet 10 at 300) | 1.00 | 41 / 65 |
| Third body 3 at 450 | 0.99 | 14 / 13 |
| Third body 10 at 450 | 0.92-0.94 | 7.5 / 1.4 |
| Third body 10 at 600 | 1.00 | 40 / 70 |
| Moon pair, star at 600 / at 450 | 1.00 / 0.96 | 16-22 / 5-8 (moon circling the other way: 100) |
| Eccentricity 0.4, 1:100 | 0.55 | 100 |
| Eccentricity 0.5, 1:100 | 0.35 | 8-11 |
| Eccentricity 0.7, 1:1,000 | 0.05 | 100 |

## Faults found (as tasks; nothing was changed)

1. **The first step of every new or loaded body misses half a kick.** Acceleration starts at 0 (`SimObject.h:10`), is not in save files, and is used in `space.cpp:136` and `155`.
   - Effect: a circular orbit gets eccentricity (turning speed × timestep / 2). Star pair: 0.0025 at timestep 10, 0.0125 at 50. Moon pair at 50: 0.063.
   - **It adds up with each save and load:** 0.063, 0.126, 0.187 after three (d 40 became 34 to 49).
   - The Lagrange points stay right; the orbits do not.
   - Fix: work out the acceleration of bodies that have none yet before their first kick. This is a bug fix in the simulation, so tell the user: new and loaded orbits become rounder at large timesteps.
2. **Crosses hardly fade when a third body disturbs** (`lagrange.cpp:120`: from 1% to 100% of the pair's pull). Camps already empty at about 0.4-4%. Suggestion: fade from about 0.3% to 5%. Worked out by hand from the cases above, not tested. Visible, so ask the user.
3. **Crosses fade too much on oval orbits of light planets** (`lagrange.cpp:95`: 0.05 to 0.8). Minor, and a matter of taste.
4. **Float positions far out**: only matters beyond about 10,000 units at small timesteps. Fix would be `double` positions, or keeping the scene near the origin. Large change; I would leave it.

## Not checked

- Fading was judged from `confidence` and the drawing code, not measured in pixels.
- Bodies heavy enough to disturb the pair themselves, magnetars, and pairs whose heavy body burns out.
- Fault 1 with bodies placed by mouse or by the system generator; I measured only `ADD` and `LOAD`. The code path looks the same.
- Sol's outer planets beyond 12 orbits, and Saturn and farther at all. That file is being rewritten anyway.

Decision (user, 2026-12-29), fault 2 and 3: "Leave them". The crosses keep fading as they do.

## The negative case (user, 2026-12-29: "did the agent test placing the objects just outside l4 and l5?", "testing the negative case")

Covered so far: leaving above the mass limit, leaving L1 to L3, leaving at 1:40 from 0.1% outside. Missing: a stable pair where bodies placed too far from L4 and L5 do *not* stay, so that "stays" proves something about the point.

- [x] Map for 1:100 and 1:1,000: start 1 to 40% away, along the orbit and towards or away from the star; where does staying end, compared with an independent calculation
- [x] Automatic test with both sides: close by stays, too far away leaves

Result (2026-12-29, after the fix of the first step). Bodies of mass 1e-9, started at the speed of the turning frame, 100 orbits, timestep 10. How far from the point a body may start and still stay, as part of the distance star to planet:

| | 1:100 | 1:1,000 |
|---|---|---|
| Along the orbit, towards the planet | 35% (from 40 degrees ahead of the planet) | 59% (from 26 degrees) |
| Along the orbit, away from the planet | 49% (up to 88 degrees) | nearly to the far side of the star (about 166 degrees), then around both points |
| Towards the star | 1.5% | 1.25% |
| Away from the star | 1.25% | 1% |

- The safe zones are long and thin: 2% too near or too far from the star is enough to leave, mostly after 5 to 13 orbits; at 10% within 2 orbits.
- Just outside the zone at 1:1,000 some bodies go around both points (horseshoe). None do at 1:100.
- The game and an independent double precision run put 127 of the 128 bodies of the list asked for in the same class (the other, 1:1,000 and 2% farther out: around both points for 100 orbits in the game, gone after 90 in the other), and all 578 of the map for 1:100. The map for 1:1,000 and the exact edges are from the double precision run alone.
- Picture: `.review/l4_zones.png` (not in git). Test: `test_only_bodies_close_to_l4_and_l5_stay`.
