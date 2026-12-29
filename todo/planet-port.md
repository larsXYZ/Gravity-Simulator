# Living planets in the game

Status: **IN_PROGRESS** (2026-12-29), v1.5. Overnight, on branch `v15/planets`; `feature/v1.5` stays as it is until the user has played it and said yes.

User (2026-12-29): "id like to get the prototyping with planet lab done so i can go to bed and let you port it into the game while i sleep"

## Life in places (replaces flora and fauna)

> "I am not super hyped about the flora and fauna split either, i want to keep the "single celled, multi cellular, large multicellular" wording - but maybe we should add some few words about where they are based on the planet? say "under the ice", or "in the ocean", "in the atmosphere", "in ground", maybe we can even have multiple such "lifeforms" at once?"
> "I love this! Lets keep the most advanced ones at the top of the list, and sort it.."

| Place | Needs | At most |
|---|---|---|
| In the ground | some warmth, a little water | single celled |
| In the ocean | an open sea | large multicellular |
| Under the ice | a frozen sea over a warm core | multicellular, rarely large |
| On land | air, a sea, mild weather | large multicellular |
| In the atmosphere | thick air, also giants | single celled, rarely multicellular |

- One number per place. Life starts in one (ocean or ground mostly) and spreads to its neighbours, land last. Disasters hit land first, the ground last; from what survives it spreads again.
- Object Info: a "Life" row, most advanced first, one line per place: "Large multicellular, on land".
- Life on land gives the land its colour, by the light of the star (as in the lab).
- Civilizations grow from large multicellular life on land and then work as today.

## Life and civilizations belong together

> (to "only life on land changes the planet's colour. Everything else is told in the info window") "expept for civilizations - remember to tie it up with the civilization part."

- One ladder on land: single celled, multicellular, large multicellular, then today's civilization stages (tribal, global, interplanetary) with all they have today: city lights, industry, stations, life rings, connection lines, colour, name and text, ticker messages, colony ships, missiles.
- In Object Info the civilization is the top line of "Life", because it is the most advanced: "Global civilization, on land", then the other places below it.
- A civilization lives from its world: it falls back or dies when life on land does. Advanced ones (interplanetary, colonies) can live on dead worlds, as today.
- A colony is a civilization on land of its new world, also where there is no other life. It does not make the world alive; places keep their own life.
- When a civilization dies out, the other places go on, and a new one can grow later (with an id of its own, see [civ-tech-tree.md](civ-tech-tree.md)).
- System Insight's Life column and filter, the ticker and the Life layer use the same highest stage.

## Life development rate

> "by the way, we should probably have a "life development rate" slider in the options.."

Options slider "Life development rate", 0x to 10x in steps of 0.1, default 1x (the pace of the lab), saved, in scene files and `SET life_rate` like fuel burn. It speeds up how life starts, spreads and develops, including the stages of civilizations. Life dies at the normal speed, whatever the rate.

In the same round: "and change the fuel rate to fusion fuel consumption rate or something". The Options label "Fuel burn: 1.0x" becomes "Fusion fuel consumption: 1.0x" (shorter only if it does not fit the column: "Fusion fuel use"). Only the label; `fuel_burn` in `SET` and files stays.

## Picks of the manager, told to the user

1. Old scenes and saves follow the new rules; planets with life get what they need to stay alive (iron, hot core, enough water).
2. Generated systems can have giants and cold air; about half of the planets dead, half with something going on (measured).
3. Pace as in the lab.

## Steps

- [x] Lab: life in places, words, tests, check values (Planet-Lab 6e8ff2e)
- [ ] Merge the composition foundation; three more ingredients (isotopes, methane, sulphur)
- [ ] Port the rules to C++ (`check_values.json` as test); core, sea, air, field
- [ ] Life in places, civilizations and colonies on top; saves; old files
- [ ] Looks: basic discs with sea, ice, air ring, colour of the land
- [ ] Object Info, System Insight, plain texts ([world-texts.md](world-texts.md)), words instead of percentages
- [ ] Generated systems, Sol with the right kinds
- [ ] Full tests, speed with 1000 bodies, long runs; list of what plays out differently; build for the user
