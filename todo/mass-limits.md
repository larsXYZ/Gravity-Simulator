# New mass limits

Status: **BUILT** (2026-12-29), v1.5, on branch `v15/planets` (97db33b), all tests pass. The user tests it when there is time. Asked for by the user:
> "Maybe asteroid 0.01 - 5, rocky up to 20, terrestial 20-120?" and, after hearing that most worlds of generated systems are lighter than 5:
> "Id still prefer my asteroid limits, change the lump logic so it becomes circular at the new limit. I like if its circular its rocky world.. Also make the other changes. No big deal having to change to sol scenario a bit"

| Type | Until now | New |
|---|---|---|
| Asteroid | below 0.01 | below 5, lumpy, round exactly from 5 |
| Rocky | to 15 | 5 to 20 |
| Terrestrial | 15 to 100 | 20 to 120 |
| Gas giant | 100 to 400 | 120 to 400 |

- Lumpy = asteroid, round = world. The outline gets rounder towards 5.
- So that systems stay as rich as now, generated planets and habitable moons weigh 5 or more; what is lighter is an asteroid.
- Pieces of torn worlds (1 to 4) are asteroids now, and carry life as such.
- Sol: adjust the masses where needed (Earth stays Terrestrial).
- Trailer scenes with planets lighter than 5 have to be changed and filmed again.

As built: full lumps up to 0.3, a little lumpy at 3, round from 5. Generated systems: as many planets, none lost, as much life as before; planets sit a bit closer
together, moons and planets circle their common centre. Sol: Earth 20.5, Mercury and Venus a little closer to the Sun, stable for 100,000 steps.
Saved gas giants between 100 and 120 stay giants until something hits them. Ships can land on worlds up to 120.
Open question: pieces of gas giants below 5 are lumpy but called "Gas dwarf".
