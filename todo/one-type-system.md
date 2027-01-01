# One system for what an object is

Status: IN_PROGRESS (2026-12-30), branch `v15/types`. The user said yes ("Lets try this") to this package:
1. The rule below (share of gas), with one change after "Irl would a solid world not collapse into something else before a black hole?": a solid world that reaches **600 becomes a white dwarf**, not a black hole at 3,300. The rules for white dwarfs and neutron stars do the rest.
2. The bug fixes: "Fuel 2500%", stars that die twice (neutron star from 2,500), the typed mass and temperature, numbers not above 0 refused.
3. As a trial, shown in pictures before it goes into the game: **gas clouds** ("introduce a gas gloud concept w very low density?"): a body below 5 that is mostly gas is a gas cloud instead of an asteroid: large, thin, drawn soft. Clouds merge into a gas dwarf, giant, star.

User: "right now i feel there are two systems kind of overlapping, the composition based system and the mass based system".
Idea of the manager, "Yes, i like this idea": composition says what it is, mass says how much of it there is.

- Asteroid: below mass 5, whatever it is made of
- Solid world: mostly not gas, at any mass; no swelling at 120
- Gas giant: mostly gas, but not enough gas to burn
- Brown dwarf, star: by the amount of gas (share x mass), not the total mass; the fuel of a star is its gas
- A solid world of extreme mass becomes a black hole at the mass where a star does (4000)

Evidence: [type-transitions.md](type-transitions.md)

## Summary

**What a body is made of decides what it can be. Its mass decides which of these it is.**

- With enough gas (15% or more, the limit the game already has) it grows as now: gas giant, brown dwarf from 400, star from 600.
- With less gas it stays a solid world at any mass. It never swells and never lights up. Give it gas, and it can.
- What burns goes on burning, whatever falls into it.
- A solid world above 3,300 becomes a black hole, as neutron stars and dead stars of that mass do.

Three things in the idea do not hold, and are changed in this plan:
1. Counting the *amount* of gas would take the stars out of proto-systems (0 of 16 light up, now 16 of 16). The *share* keeps them all.
2. Fuel = gas would make these stars die in roughly half the time. Fuel stays as it is.
3. Stars do not become black holes at 4,000 today: they stay stars and become one when they die, from 3,300.

Ordinary play does not change: 20 generated systems, Sol and three scenarios are the same to the last digit. **Recommendation: yes, this version, for 1.5.**

## 1. The rule

`typeOf` in `composition.cpp`, the only place that decides. Remnants never ask it; they keep their type.

```
gas   = share of gas >= 15%         (not known what it is made of: mass >= 120, as today)
burns = it is a star, or a brown dwarf with fuel

gas or burns:   mass >= 600 star;  mass >= 400 and fuel: brown dwarf
gas:            mass >= 120, or it is a giant already, weighs 5 or more and is not being stripped: gas giant
the rest:       mass > 3300 black hole;  below 20 rocky (below 5 called asteroid);  else terrestrial
```

- **One threshold is enough.** Ordinary ice giants hold 18% gas or more, Uranus and Neptune in Sol 16%, so "mostly gas" (50%) would make them solid. 15% is a cliff only for bodies mixed by hand or by large collisions.
- **"A giant already"** is needed: Saturn (15), Uranus and Neptune (12) and all giants of generated systems (6 to 7 in the 20 measured) are lighter than 120. Today they are giants only because the type was set once, and the first grain that falls on one takes it away: Saturn hit by 0.05 becomes "Rocky, Gas dwarf", radius 8.2 to 5.1. **This is a bug nobody had seen; the rule solves it.**
- Pieces of torn giants and stars start as asteroids (below 4), are never "a giant already", and so stay small, also when they merge (largest radius 4.3 to 5.1, as today).
- Hysteresis: only the two "already" above. A burnt-out brown dwarf stays dark until it passes 600, as now.
- Fuel is given when a gas-rich body *passes* 400 or 600, by growing or by hand; not when it is stripped.

### The three rules compared (16 proto-systems, radius 300 to 600, 8,000 steps; the same seeds)

| | Today | Amount, limits 400/600 | Amount, limits 133/200 | **Share 15%** |
|---|---|---|---|---|
| Proto-systems with a star | 16 | **0** (dark giants of 677 to 825) | 16 | **16** |
| Fuel per mass left in it | 59 to 76 | 0 | 31 to 57 | 62 to 79 |
| Placed Jupiter-like of 250 (225 gas) | giant | giant | **star** | giant |
| Two giants of 350 + 150 (90% gas) | dark | brown dwarf | star | brown dwarf |
| and + 150 = 650 | star | brown dwarf | star | star |
| Brown dwarf 590 + rock 20 | star | brown dwarf | star | star |
| Rock grown to 1,000 | star | solid | solid | solid |
| Generated systems, Sol | | same (nothing there is near a limit) | same | same, compared digit by digit |

Lower limits only trade one problem for another: an ordinary gas giant holds as much gas (108 to 360) as the stars of proto-systems (270 to 524).
The "same" of the two amount rules follows from the masses; it was not run.

### What the share rule leaves odd
- A star of 85% rock and 15% gas with full fuel, while 86% rock never lights. Not visible: what a star is made of is not shown. It takes a mix by hand or a rare merger; the 16 proto-stars held 36 to 74% gas.
- A star fed with rock or gold until it is nearly all rock stays a star until its fuel is gone. Meant so.
- A Neptune of 150 that swallows 120 of rock falls below 15% and becomes a Mega-Earth: radius 19.8 to 13.9, in the flash of the collision.
- The gas slider on a world of 300 (by `COMPOSE`, which does the same) swells it at 15% (14.1 to 22.3) in one step.
- Gas dwarfs of 20 to 120 still swell 1.65 times at 120. They are gas; nothing in ordinary play makes them.

## 2. Size

No change of any density: solid worlds have the size of their mix at any mass, giants 0.3, brown dwarfs 0.25, stars as they are. The jump at 120 is gone because rock never becomes a giant.
A smooth curve between solid and gas was tried: it changed the lab values and made clumps of torn giants 1.5 to 1.7 times larger (7.9: radius 4.0 to 6.0), which was a complaint before. Not worth it.

## 3. Fuel and fusion

- **Keep the full tank by mass.** Fuel = gas works technically, if the full tank is measured by the gas too: the star is then born full and young. (Measured by mass it would be born old and swollen, as `type-transitions.md` warns.) But proto-stars get 36 to 74% of the tank and live that much shorter, about 5 to 11 minutes at 1x instead of 15 (worked out from the burn rate, not run to the end). Stars of pure gas would not differ.
- Burnt gas stays gas: "gas" is hydrogen and helium, and burning makes one of the other. No ash is needed, and a star keeps its share.
- Luminosity, temperature, giant phase, ageing and deaths ask for mass and fuel only: unchanged. Measured dying stars of 601, 1000, 2000, 3000 and 3600: same time, same remnant, same number of pieces.
- Mergers that refuel today (brown dwarf past 600) still do. "Losing mass never refuels" still holds.
- Rock or iron in a star: makes it heavier and hotter, adds no fuel, as today.

## 4. Places in the code

**Changed in the prototype**
- `celestial_body.cpp` `updateMainSequenceType` (524): asks `typeOf`
- `celestial_body.cpp` `initializeFuel` (264), `becomeAbsorbedBy` (476): fuel when a limit is passed; new `burnable`, `ignite`
- `celestial_body.cpp` `updateRadiAndType` (483): a new black hole has no composition and no fuel
- `celestial_body.cpp`, new `remake` and `giveMass`: changes by hand, from `object_info.cpp` 307, 519, 534 and `COMPOSE` (`udp_server.cpp` 305, 357)
- `planet_state.cpp` 358 `radiusOf`: solid above 120 has the size of its mix
- `object_info.cpp` 545: the "Made of" list stays hidden above 120, as now (its kinds are for worlds up to 120)

**Still to change**
- `planet_state.cpp` 359 `sizeOf(mass)`: how well a world holds heat jumps at 120, also for rock; give it the gas share
- `composition.cpp` 337: 0.15 written out, use `GAS_WORLD`
- `udp_server.cpp` 514 `ADD`: the type is set and at once worked out again from the mass, so `ADD ... 1000 ROCKY` is a star. Choose the composition for the named type first. Tests and scripts only
- `space_ui.cpp` 391: comment only, the ranges are for what the tools make

**Right as they are, because they ask for the type, and the type is now true**
- Life, people: `celestial_body.cpp` 743 (people end on a gas giant), 789. A solid 130 keeps its people
- Colonies: `colony.cpp` 589, 1016 (settle any solid world, now also heavy ones)
- Drawing: `body_renderer.cpp` 325, 343, 364, 497; `world_look.cpp` 475; `visualization.cpp` 899
- System Insight filter: `system_insight.cpp` 401. Mega-Earths are found under Terrestrial
- Tides: `space.cpp` 448, 496, 517 and `roche_limit.h`. Limits follow the radius, so a solid world of 300 may come 1.7 times closer
- Predictor: `user_functions.cpp` 271, 296 (uses `CelestialBody`, follows by itself)
- Star deaths: `space_planets.cpp` 375 to 460, Chandrasekhar, neutron star to black hole
- Object Info: `object_info.cpp` 542 to 545 (sliders)

**Right as they are, because they really ask for mass**
- Asteroids: `ASTEROID_LIMIT` everywhere
- Landing and ship: `Spaceship.cpp` 22, 920: no landing above 120, whatever it is made of
- Names: `planet_state.cpp` 595 Super-Jupiter, 597 Mega-Earth, 622 Super-Earth
- Star names, colours, light: `celestial_body.cpp` 17 to 40, 555, 562
- Generator: `space_generation.cpp` 42, 51, 135, 173 (probe without composition: by mass), 230, 345, 471, 537 (sets light giants); `user_functions.cpp` 1050
- `CONSTANTS.h` `STARLIMIT`: only the comment was wrong

**Tools.** Every type in the list gives what it says at both ends. The list "Made of" is shown for rocky and terrestrial, at most 120. No change.

**Object Editor.** Mass: the body stays what it is made of, as warm as before; rock never lights up. Gas slider on a heavy world: at 15% it becomes a giant, from 400 a brown dwarf, from 600 a star. Then the sliders disappear, as for all stars, and it cannot be undone with them. No list of kinds there.

**Texts.** All stay true. "A world as heavy as a giant, but not made of gas." is a bit weak at 2,000 but not wrong. No new text needed.

**Save files.** Loading never works out the type again, so every file looks as it was saved. Files from 1.4 have no composition: it is chosen by type, so it always fits. Rock saved as "gas giant" by today's builds keeps that until its mass changes. A star of rock goes on burning.

**Scenarios and trailer.** Nothing filmed becomes untrue: its giants (350 to 395) are placed as giants and get gas, and the three of 390 (scene `triple`, run in both builds) merge into the same star.

## 5. What the player notices

Measured, old and new build side by side.

| Ordinary | Today | New |
|---|---|---|
| 19 placed bodies, 0.5 to 3999: type, radius, heat, fuel | | same |
| 20 generated systems, at the start and 4,000 steps later | | same |
| Sol, Life arrives, Torn apart, Neighbours, 5,000 steps | | same |
| Saturn hit by a grain | shrinks to 5.1, "Gas dwarf", Rocky | stays Saturn |
| Two giants merge to 500 | dark "Hot giant" | brown dwarf |
| Star fed with rock, brown dwarf fed past 600 | | same |
| Proto-systems | star 16 of 16 | star 16 of 16; those with too little gas stay solid worlds and look smaller |
| Torn giant and star, dying stars | | same (the odd double death of 2,500 to 2,866 leaves a solid 120 instead of a "giant") |

| Odd cases | Today | New |
|---|---|---|
| Earth typed to 120 / 400 | radius 16.4 / 24.6, people gone, 72 K / 22 K | 9.9 / 14.8, solid, 290 K |
| Earth or gold typed to 600, 700 | explodes | solid, 16.9 / 14.9 at 600 |
| Earth or gold typed to 4,000 | explodes into 601 bodies | black hole |
| Jupiter typed to 400 / 600 / 4,000 | dark / explodes / explodes | brown dwarf / star / star |
| Rock grown to 1,000 | star with full fuel | Mega-Earth, radius 19.8 |
| Rock grown past 3,300 | star | black hole (radius 29 to 15) |
| Star eats gold | star | star |
| 700 of rock given 20% gas | had exploded before that | becomes a star |

## 6. Bugs from type-transitions.md

| Bug | Solved by |
|---|---|
| Typed 600 or more explodes; 0 and negative accepted | `giveMass`, part of this |
| Giants grown past 400 stay dark | `ignite`, part of this |
| Typing a mass changes the temperature | `giveMass`, part of this |
| Light giants lose their type when hit (new) | the rule |
| Stars of 2,500 to 2,866 die twice | separate: one number, needs its own yes |
| "Fuel 2500%" | separate: show at most 100% |
| A typed temperature leaves the old kind while paused | separate: one line |

The first three and the light giants can also be fixed without the rule.

## 7. Choices for the user

1. **Share or amount of gas?** Recommended: share. The amount takes the stars out of proto-systems.
2. **Fuel of a star that holds rock as well:** full as today (recommended), or only its gas (truer, but proto-stars live about half as long).
3. **When does a solid world collapse to a black hole?** Recommended: 3,300, where neutron stars and dead stars do. 4,000 would be a second number for the same thing. Or never.
4. **Neutron stars from 2,500 instead of 2,867,** so that stars do not die twice? Recommended: yes, small and separate.

## 8. Smaller alternative

Only the bugs: `giveMass`, `ignite`, light giants stay giants, fuel text. About 40 lines, no new rule.
It leaves what bothered the user: rock swells at 120, loses its people, and burns as a star at 600.
The rule itself is only about 20 lines more, so the smaller version saves little.

## 9. Recommendation, risk, size

**Yes for 1.5, in the share version.** It is small, removes a special case the player could see, and ordinary play was measured as unchanged. If the release is a matter of a day or two, take the smaller alternative now and the rule in 1.6.

What could go wrong:
- Proto-systems with 10 to 14% gas in the middle end as a solid world of 600 or more where today a star lights up. None in 16 here, none of 15 stars in `type-transitions.md`; rare, but possible.
- Heavy solid worlds were hardly tried: people stay on one of 130 for 50,000 time units, but colonies, seas and tides on 120 to 3,300 are not tested.
- Two "already" conditions: a later change that sets a type without thinking of them can bring the light-giant bug back. The tests below guard it.

Size: 8 source files, about 90 lines added and 25 removed, and about 120 lines of tests. Risk: low to medium.

## 10. Steps

1. **Rule and fuel** (`typeOf`, `ignite`). Tests: table of mass x gas x type before (unit); rock grown to 1,000 stays solid with the size of its mix; 396 + 8 lights up; burnt-out + 1 stays dark; Saturn hit by a grain keeps radius and type; rock past 3,300 is a black hole, mass and momentum kept.
2. **By hand** (`giveMass`, `remake`). Tests: typed 700 of rock, gold and Jupiter; typed 0 and -5 ignored; temperature kept; gas slider over 15% at 300 and at 700; a body lit by hand shines at once.
3. **Leftovers**: `sizeOf`, `ADD` with a type, 0.15 written out. Test: no jump in the core's warmth at 120.
4. **Compare** old and new build: 20 generated systems, Sol and all scenarios digit by digit; 20 proto-systems; a living, warm solid 130 after 100,000.
5. **Separate fixes** of section 6, each with its test.
6. `CLAUDE.md` (types, `ADD`), `mass-limits.md`, release notes. Pictures: rock of 119 and 121, gold of 700.

## Prototype

Uncommitted in the worktree `editor` (branch `v15/types`), build folder `build_types`: steps 1 and 2 without their new tests. `build_types/base` holds the game before the change.
Full test suite with the prototype: all pass but four.
- `test_object_editor` expects a rock world typed to 1,200 to be a star: the test has to change.
- `test_survivor_shrinks_slowly_to_its_normal_size` and `test_shape_is_saved` (Roche) shed a rock of 121 that was as large as a giant: they need a real gas giant.
- `test_world_looks_as_its_sliders_say` also fails without the change, when the whole file runs; alone it passes in both.

After the last small edit (a body lit by hand shines at once) only the unit, composition, planets and scenarios tests were run again.

BUILT (2026-12-31): points 1 and 2 on `v15/types` (f743d00), whole suite passed, in `play_planets/` for the user to play. Point 3, the trial of gas clouds, on `v15/clouds`.
For the user: the text of a white dwarf ("left behind by a dying star") is not true for a crushed world.

Gas clouds (user, 2026-12-31, after the first pictures: "It looks amazing"): they go into 1.5. "Gas cloud" in the list of objects to place ("sure"); proto-systems start as a field of gas clouds ("yes"), if stars and solid worlds still come out of them.
