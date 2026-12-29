# The state of a planet: surface, ocean, core, magnetic field

Status: **DESIGN** (2026-12-29), v1.5. Designed in a separate project first, `D:/Projects/Planet-Lab`. Builds on [planet-composition.md](planet-composition.md); see also [temperature-model.md](temperature-model.md).

User (2026-12-29):
> "I think we should not think to much about resources for the civs at this point. In general i like your thoughts. I like if we can store some some state of the planets: like surface state, ocean state, whther it has a core - magnetic field strength.. just throwing out ideas"

Decided so far: ingredients are materials (rock, iron, water ...), not chemical elements. No uranium or other resources for civilizations now.

> "I like the uranium idea since it heats the planet, thats cool (maybe just call it radioactive isotopes or something) can we have oceans of other things than water (and lava i gyess)"

## Being discussed

- **Remembered:** core heat (slow), surface heat (fast), water (can be lost to space). **Worked out:** surface (molten, solid, frozen), ocean (none, frozen, open, boiling), core (molten, solid), magnetic field (none, weak, strong) from a molten iron core and size. A field protects the air from the star.
- **Isotopes** as an ingredient (wanted by the user): heat a world from the inside and slowly decay into rock. Not a resource for civilizations.
- **Seas of other things** (wanted by the user): one rule, each ingredient has a melting and a boiling point, and a sea needs air above it. Methane 91 to 112 K, ammonia 195 to 240 K, water 273 to 373 K, sulphur 388 to 718 K, gold from 1,337 K, rock from about 1,300 K, iron from 1,811 K (at normal pressure).

## Decided

> "Yeees it should grow green 😎😎 otherwise i really like it. Create a simulation in a separate project to design the simulation, then we'll port it into the real game. (After ive gotten around to testing the latest version)"

- Seas: water, methane, sulphur, molten rock, iron and gold. Not ammonia.
- Ten ingredients: rock, iron, water, carbon, gas, gold, gems, isotopes, methane, sulphur.
- Worlds change by themselves, both ways: they can slowly dry out and die, and come alive and grow green.
- `Planet-Lab` holds the rules for one planet, to try and tune. They come into the game only after the user has tested the present version and approved the lab.

## The lab is built (2026-12-29)

`D:/Projects/Planet-Lab` (own repository): `rules.js` has the rules, `README.md` explains them and lists what would change in the game, `check_values.json` is for testing the C++ version. 19 numbers per planet; new compared with the composition work are core heat, isotopes, methane, sulphur and greenness.

Asked the user: pace, how long a good planet lives, whether life always starts, old scenes and saves, how much of the look goes into the game.

## Words instead of percentages (decided 2026-12-29)

User: "i see that you say 5 % of earth is water. does that match the real world?" (no: the oceans are 0.02 % of the mass; the game exaggerates on purpose) and "I think i really like using words instead of numbers yes".

- What a world and its air are made of is shown in words, in Object Info and in the lab: "Made of: rock and iron, a little water", "Air: mostly nitrogen, some oxygen". Largest first, at most three or four, traces only when they matter (gold, isotopes).
- Cover is shown as what one sees: "Ocean: covers 70%".
- The shares stay as they are behind the scenes. The info text of Earth-like worlds (0.02 % water) then no longer contradicts anything.

## Changes to the lab wanted by the user

- [ ] Words instead of percentages (above)
- [ ] "I think we should be a bit kinder wrt how strong a magnetic field must be for it to protect the atmosphere" (2026-12-29)
- [ ] "I want you to generate the "info window" in the planet lab so i can see how it will look": the game's Object Info window, true to its look, with the new lines
