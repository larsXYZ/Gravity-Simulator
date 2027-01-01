# Generated systems with a speed

Status: **DONE** (2026-12-28), v1.5. Built on branch v15/moving-systems, waiting for review.

**Decided** (user, 2026-12-28): "I like the ctrl holding solution, its a nice extra functionality. Dont worry about the other "issues"".
Build only the speed with Ctrl for H and G, with the arrow, speed text and hint from question 1. Not: setting systems in orbit around a star, a new scenario, or anything about fuel burn, heat or orbit times.

User (2026-12-28):
> "I want us to be able to create solar systems (H and G) with a speed vector. The idea is that we can create several solar systems circling eachother and have the civs fight eachother. 1. subagent to investigate this new function for giving H and G speed vectors"

See also [civ-battles.md](civ-battles.md).

## Investigation (2026-12-28)

Read from the code. Nothing was built or run in the game. Numbers marked (calc) come from a small script outside the project that copies the generator's formulas.

**In short**
- Giving a system a speed is a small change: one extra velocity in two functions, plus the mouse handling. No simulation rule changes.
- Getting two systems to circle each other by hand is hard: the speeds are tiny (about 0.02 each) and one orbit takes minutes.
- With the default fuel burn, the stars die after about half an orbit.

### How H and G work today
- **Input:** both tools work alike: press = centre, drag = radius, release = create (G `src/user_functions.cpp:786-846`, H `:879-944`). The preview is a circle, a line and a text (star mass, planets, radius).
- **H:** `Space::generateStableSystem` (`src/space_generation.cpp:187-337`).
  - It draws the planets first, then gives the star a recoil speed so that the momentum of star and planets is zero (`:233-234`).
  - Planets, moons, asteroids and the 120 dust particles all build on that star speed (`:249-250, 293-294, 326-327, 344`).
- **G:** `Space::randomPlanets` (`:52-96`).
  - The central body is at rest. The others get about the same speed at any distance, with a random part (`:54, 76-82`). It is meant to collapse.
  - It makes no dust. Q's rings already take over their planet's velocity (`src/space_planets.cpp:499`).
- **Random numbers:** tools draw from the separate Interface stream (`src/runsim.cpp:218`, `src/rng.h`). Every `Planet` that is constructed uses some (`celestial_body.cpp:47-60`), so a preview that builds one per frame changes which system a seed gives. H's preview avoids this today; keep it so.
- **Click without drag:** H gives its smallest system (star 600, one habitable world, a belt). G calls the generator with mass 0 and seems to add one invisible body without mass (`user_functions.cpp:840`). That looks like an old bug; check it separately.

### Which interaction fits
- **N** (drag backwards like a slingshot, `:383-388, 451-453`) uses 0.002 speed per world unit. For systems that is far too sensitive: a speed of 0.024 is a 12 unit drag, about 3 pixels when both systems are in view.
- **N's predicted path** looks 10,000 time units ahead (`:54-55`). That is about 2% of a mutual orbit, so it would show almost nothing.
- **O** (press a body, drag to a distance, `:485-582`) works out the speed itself. That suits "circling each other" best, but it only corrects the parent's own speed (`:565`). For a star with planets, that would pull the star away from them.

**Recommendation: hold Ctrl during the same drag.**
1. Press and drag for the size, as today.
2. Hold Ctrl: the circle stays as it is, and moving the mouse on sets the speed, in the opposite direction to the drag as with N.
3. Release: the system is created with that speed.

- Without Ctrl everything is as today, including a plain click: same system for the same seed, at rest.
- The A tool already uses Ctrl (`:1065, 1127`), and tool hotkeys are ignored while it is held (`:38`).
- Count the speed in screen pixels, not world units: about 0.0005 per pixel, so 100 pixels = 0.05 at any zoom.
- The player needs to see an arrow and a line "Speed: 0.024" in the existing preview text, and the hint text must mention Ctrl.
- Alternative: a second drag after the first. It is easier to discover, but every system then needs an extra click.

### Adding a common velocity
Add a parameter `sf::Vector2f velocity = {0, 0}` to both functions (`src/space.h:280, 282`). In H, add it to `starVx/starVy`; everything else follows, including the dust. In G, add it to the central body and to each body. No extra random numbers are drawn.

| Part | Does it assume a system at rest? |
|---|---|
| Gravity, collisions, tides, heat | No. Only distances count, and tides use relative speed |
| Bound | Yes. It is a fixed circle of 8000 that deletes what leaves it (`space.cpp:602-616`). Auto Bound follows the centre of mass of everything (`:619-624`). With Auto Bound off the bound must be off too, also after R (see play-test-fixes.md) |
| Trails | Drawn in world coordinates, so planets of a moving system draw waves instead of circles. Correct, but looks different |
| Orbit, Lagrange and Roche layers | No, they use relative positions and speeds |
| Partner in Object Info | Strongest pull. For a star this is usually its own habitable planet, not the other star (whose pull is about a third at 3700 apart). The orbit layer will not show the stars' mutual orbit |
| Colony ships | Transfers are relative to the central body, so motion is fine. Two similar systems usually have no common central body (`colony.cpp:118`), so ships fly the simple direct route (`:737-752`). They pick the nearest free world and asteroids count (`:577-610`), so usually their own belt first |
| Civilization missiles against the ship | Yes. They start without their planet's speed (`space.cpp:648`). Minor here, matters for civ-battles.md |
| Camera | Follow (F) works on the star |
| Heat at creation | H's planets get their temperature from their own star only (`:239, 251`). They warm up to include the other star afterwards |

### Two systems circling each other
Limits for equal stars on a circular orbit: planets are safe out to about 0.27 x the distance between the stars (Holman and Wiegert), so distance >= 3.7 x the outermost orbit. A test with massless particles over 1.5 to 2 mutual orbits agreed (calc): at 3.7 x the belt radius 98% of the belt stayed; at 3000 instead of 3700 only 19% did, while the planets were fine.

Two equal H systems (calc). Speeds are for each system, in opposite directions. Play time at timestep 10 (default) and 50 (maximum), at 60 updates per second:

| Drag radius | Star | Outer planet / belt | Distance | Speed each | Period (time units) | At 10 | At 50 | Habitable world |
|---|---|---|---|---|---|---|---|---|
| up to 500 | 600 | 373 / 1021 | 1361 (planets only) | 0.039 | 109,000 | 3 min | 37 s | 380 K, no life |
| up to 500 | 600 | 373 / 1021 | **3726 (all)** | 0.024 | 495,000 | 14 min | 2.8 min | 328 K, biomass 22,000 |
| 1000 | 637 | 1146 / 1998 | 4183 (planets only) | 0.023 | 572,000 | 16 min | 3.2 min | 326 K |
| 1000 | 637 | 1146 / 1998 | 7291 (all) | 0.017 | 1,315,000 | 37 min | 7 min | 314 K |
| 1800 | 775 | 1392 / 2426 | 8854 (all) | 0.017 | 1,596,000 | 44 min | 9 min | 314 K |
| 3000 | 1312 | 3192 / 5564 | 20,307 (all) | 0.015 | 4,253,000 | 2 h | 24 min | 314 K |

- **Formulas:** relative speed = sqrt(G x total mass / distance); each system gets the share of the other one's mass. Period = 2 pi x distance / relative speed.
- **Heat matters more than gravity.** Heat falls with distance, not distance squared (`space.cpp:235`). Biomass is about 95,000 alone, 22,000 at 328 K and 0 at 380 K. For civilizations, keep small systems about 3700 or more apart.
- **Stars burn out first.** With fuel burn 1.0 (default), a star of 600 turns giant after about 224,000 time units and dies after about 255,000 (calc): half an orbit. Heavier stars die sooner. The player must set fuel burn to 0.
- **Errors in speed:** 10% too slow brings them to 0.68 x the distance; 10% too fast takes them out to 1.5 x; 41% too fast and they part.
- **Without opposite speeds:** the first at rest and the second at the full relative speed (0.047) gives the same mutual orbit, but the pair drifts about 12,000 units per orbit. Follow and Auto Bound handle that.
- **Two G systems:** the same distance rule applies to the drawn circle, but they throw bodies out while collapsing, so no promise can be made.

**Would "set in orbit" as with O be useful?** Yes, it is the practical way to reach the goal. Proposal: with Ctrl held, releasing over an existing star puts the new system in a circular orbit around it at the distance where it was drawn. Both systems then need opposite speeds, so all bodies and dust of the first one must be shifted together. That needs a rule for what belongs to it (follow each body's strongest pull up to that star).

### Positions far from the origin
Positions are `float`. The smallest step is 0.001 at 8,000 to 16,000 from the origin, 0.004 at 32,000 to 65,000 and 0.016 beyond 131,000. A star at speed 0.024 moves 0.24 per update at timestep 10.
- Up to 16,000: error at most about 0.2% of its speed. Fine.
- Around 50,000: about 1%. Beyond 130,000: 3% and more, and visibly wrong at small timesteps.
- A mutual orbit around a centre at rest stays near the origin. A single system at speed 0.2 covers 72,000 in 10 minutes. No change needed now; doubles would be a simulation change.

### Size of the work
- **As asked (speed for H and G):** small, roughly 100 lines. `src/space.h`, `src/space_generation.cpp`, `src/user_functions.cpp`. H and G should share one small helper for the drag.
- **Set in orbit (idea):** medium, roughly another 100 to 150 lines, mostly for finding and shifting the first system.
- **Tests** in `tests/test_interface.py` (next to `test_proto_system`, `test_generate_system`):
  - drag with Ctrl gives the expected common speed for H and G, dust included
  - same seed: every body's velocity is that of the system at rest plus the common speed
  - no Ctrl, and a plain click: same result as before
  - H: two systems 3700 apart keep their planets for a stretch of a mutual orbit; one picture of the preview
- **Risks:** changing which system a seed gives (previews must not build bodies); the bound deleting moving systems; the player expecting a quick dance and seeing a very slow one; more than 1000 bodies with two large G systems.

### What was asked, and what needs a yes
- **Asked:** a speed vector for H and G. The arrow, speed text and Ctrl hint belong to it, but are visible, so confirm them with question 1.
- **Ideas, not to be built without a yes:** set in orbit around a star; switching fuel burn off, or a scenario with two circling systems and fuel burn 0; showing the stars' mutual orbit; missiles that inherit their planet's speed.

### Done when
- [x] H and G can be created with a speed, direction and size visible while dragging
- [x] Without Ctrl, and with a plain click, both tools give exactly the same system as before for the same seed (compared with a build of 7f7e97c: 24 cases, bodies and dust, also 200 updates later)
- [x] All bodies and dust of the system share the speed; its inner orbits are unchanged
- [x] The speed can be set to about 0.001 at any zoom
- [x] Nothing is deleted by a bound the player did not switch on (Auto Bound is off by default, a reset never turns it on)
- [x] Tests and a picture; all tests pass

### As built
- Ctrl is the left one, as for the A tool (releasing the right one switches the ship's tool).
- While it is held the size stays and the mouse movement throws the system the other way. Letting go keeps the speed; the size goes on from where it was, without a jump. Pressing again goes on with the speed.
- A Ctrl already down when the drag starts does nothing until it is pressed again.
- Helper `SystemDrag` in `src/user_functions.cpp`.

### Questions for the user
1. Hold Ctrl during the drag to set the speed, with an arrow and a speed text? *Recommended: yes.*
2. Also "release over a star = circular orbit around it", moving both systems? *Recommended: yes, as a second step. Without it, circling systems need careful aiming.*
3. A mutual orbit takes about 3 minutes at top speed, and stars burn out within half an orbit unless fuel burn is 0. Leave both as they are and offer a ready-made scenario with fuel burn 0? *Recommended: yes, no simulation change.*
