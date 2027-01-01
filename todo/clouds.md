# Clouds from the atmosphere

Status: **IN_PROGRESS** (2026-12-31), moved to v1.5 by the user, to be built during the night. Look: **drifting patches**, not the bands recommended below (user: "I love the patches, why did you recommend the barrels?"), finer and stretched along the wind: row 4 of `clouds-new.png` (session scratch folder, `clouds/mock2.py`: STRETCH 3.4, FINE 2.6).

> "For 1.6 id also like some clouds based on the atmosphere. The existing systems should feed a cloudiness level. The look shall match the minimalistic look."

`planet-state.md` once said "no clouds"; this wish replaces that.

## Cloudiness: one number per world, 0 to 1

Worked out from the state whenever it is needed, like the seas. Nothing new is remembered or saved.

    wet   = sum over water, methane and sulphur of  cover x (0.6 x open + 1.0 x vapour)
    thick = 0.8 x smooth(CO2, 150, 450 kPa)
    held  = smooth(pressure + 100 kPa x (cover x vapour of the three), 2, 40 kPa)
    cool  = 1 - smooth(surface temperature, 700, 1100 K)
    clouds = held x cool x min(1, wet + thick)

In words: open seas give some clouds, boiling seas many, frozen seas none; very thick CO2 closes the sky; clouds need air to float in and cannot exist over glowing ground. Fed by: seas (`seaState`), pressure and CO2, surface temperature. Warmth, core, volcanoes and life work through these. Magnetic field: only through the air it protects.

Calculated with the real rules (a copy of `planet_state.cpp`), after 2 minutes at normal speed unless noted:

| World | Temperature | What it has | Clouds |
|---|---|---|---|
| Mild sea world with life | 295 K | sea 67%, a fifth of it frozen | 0.32 |
| Ocean world | 297 K | sea 100%, a sixth of it frozen | 0.50 |
| Living world far from its star | 266 K | sea three quarters frozen, 530 kPa of air | 0.09 |
| Desert | 297 K | sea 10%, thin air | 0.01 |
| Ice world | 142 K | all frozen | 0 |
| Steam world, after 20 s / 2 min | 488 / 440 K | the whole sea in the sky / the star has taken the water | 0.97 / 0.02 |
| Thick greenhouse | 566 K | 374 kPa of CO2 | 0.67 |
| Methane world | 94 to 99 K | methane sea, partly frozen | 0.25 to 0.38 |
| Sulphur world, 470 K / 670 K | | hardly any air / boiled sulphur | 0.05 / 0.75 |
| Airless rock / lava world | 280 / 1,530 K | no air / too hot | 0 |
| Gas worlds | | stay as they are: the rings of giants are their clouds | none |

Hit by an icy moon (mass 0.12 on 2.2): 0.26 before, 0 while it glows, 0.73 after 10 s, 0.65 after 20 s, 0.35 when the sea has rained out after 30 s, then 0.3. No extra rule needed.
Life takes CO2 out of the air, so a thick sky does not hide living worlds. Clouds over open sea alone never pass 0.6.

## Look
Mock-ups of three options on the same four worlds (draft, in the session's scratch folder): `clouds-options.png`, and `clouds-story.png` for the hit.

| | What it is | For | Against |
|---|---|---|---|
| A Drifting patches | one more flat layer from the pattern heights, finer and stretched | same shapes as the seas | looks like land or ice; needs a second pattern per pixel |
| **B Rounded bands** | seven rows of flat bands with round ends, staggered | read as clouds at once; clean; cheapest shapes; cover equals the number | a little more to see on each world |
| C Veil | the whole disc gets paler | nearly free | reads as washed-out colours, not as clouds |

**Recommended: B.** Three bands in each row; more clouds make them longer and thicker until the sky is closed.
- **Colour:** white for water; halfway between white and the colour of the gas for methane (pale orange), sulphur (pale yellow) and thick CO2 (sand). Mixed by their parts in the formula. Through `matte`, so clouds never glow, and through the heat colour like everything else.
- **Readable:** 80% opaque, so coasts and the colour of life show through. Industry and city lights are drawn on top. Below 0.03 there are no clouds.
- **Ice:** clouds stop at the edge of the sea ice. Otherwise white lies on white.
- **Daylight and drift:** darkened on the night side, like the seas. All bands slowly together around the pole, one turn in about 3.5 minutes at normal speed, from the age of the body: stands still in pause, the same after loading.
- **Small:** below 8 pixels radius they blend into the one average colour, as seas do. Below 3 pixels, and without shaders, only the average colour.

## Only a look
First step: only a look. The simulation stays exactly as it is.
- Rain is already there: warm open seas wash CO2 into the rock.
- Clouds that cool a world would be one factor on its warmth, about 10 lines. But it moves every world: with 8% less warmth under a closed sky the mild world falls from 295 to about 288 K and its ice grows from a fifth to a third of the sea; habitable places move closer to the star. `mildAir`, the habitability layer, generated systems, Sol, all saved scenes and the check values from Planet-Lab would have to be tuned again: more work than the clouds themselves. Best decided together with "Industry warms the world" (`civ-tech-tree.md`).

## Words in the info window

One row, "Clouds", under "Air": "A few" (from 0.05), "Many" (from 0.4), "Hardly a gap" (from 0.85). No row when the sky is clear or for gas worlds. With the same 10% memory as the other rows, so that it does not flicker.

## Cost
- **Drawing:** a band is found from the row a pixel lies in: no loop, no second pattern, only on worlds with clouds. Expected to be small; measure with `tests/benchmark.py --compare`.
- **Data:** two more texels per world; 29 of 32 are used, so it fits.
- **Save files, options, hotkeys:** nothing. `OBJECT` gets `clouds` for tests.
- **Size:** about 150 lines plus tests, in `planet_state`, `world_look`, `shape_batch.cpp`, `body_renderer.cpp`, `body.frag`, `planet_words.cpp`, `inspect.cpp`. One subagent (Opus).

## Steps
1. `PlanetRules::cloudsOf(state)`: the amount and the parts by gas. Constants at the top of `planet_state.cpp`; `clouds` in `OBJECT`.
2. `WorldLook`: colour, amount and turn of the clouds, also in the average colour. Worlds that are otherwise plain (greenhouse) must then go through `addWorld`.
3. `body.frag`: the bands. Take the edge width from the pixel size, not `fwidth`: that jumps between rows and would draw thin lines.
4. The row in the info window. Pictures for the user, near and far, before merging.

## Done when
- [ ] Unit test: the worlds of the table give their values; clouds change smoothly while a sea boils and rains out
- [ ] Clouds change nothing in the simulation: `test_repeatable.py` and the check values are unchanged
- [ ] Picture tests: clouds on a mild world; none on airless, frozen, lava and gas worlds; city lights stay visible; no lines between the rows; the same picture after saving and loading
- [ ] No clear slowdown with many worlds in view
- [ ] The user has seen and approved the pictures

## Questions for the user

1. Rounded bands (B), or A or C?
2. Only a look for now, and decide about cooling together with global warming by civilizations?
3. Should the clouds drift slowly, or stand still like the seas?
4. A row "Clouds" in the info window, or only the picture?

## Answers of the user (2026-12-31)
Patches. "1. sure it can have a slight effect on climate, but dont go oberboard. In the report id like numbers on cloud impact on climate 2 yes 3 yes 4 can we also add surface gravity to the info gui?"
So: clouds shade a world slightly (one factor, a mild world at most 2 to 3 K, table with numbers in the report), a row "Clouds", slow drift, and a row "Gravity" in g. Branch `v15/worldclouds`.

## Built (2026-12-31, night), on `v15/worldclouds`, joined with gas clouds and the fix for flung bodies
3% shade under a closed sky. Without -> with: mild world 301.8 -> 299.2 K, sea ice 8 -> 13%; ocean 298.3 -> 295.3; steam 543 -> 531; greenhouse 701 -> 685; Earth in Sol 299.5 -> 296.8, ice 12 -> 17%.
48 generated systems: mild 64 / living 49 / green 30 / people 30 worlds, all the same; mean of the mild ones 284.8 -> 284.1 K.
Cost: one cloudy world filling 1920x1080 about 15% more per frame (11.3 -> 12.9 ms), many worlds about 0.3 ms.
Rows "Clouds" and "Gravity" (1 g = Earth in Sol).
