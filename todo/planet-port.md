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

In the same round: "and change the fuel rate to fusion fuel consumption rate or something". The Options label "Fuel burn: 1.0x" becomes "Fusion fuel consumption: 1.0x" (shorter only if it does not fit the column: "Fusion fuel use"; since 2026-12-29 "Fusion rate" and "Life rate"). Only the label; `fuel_burn` in `SET` and files stays.

## Picks of the manager, told to the user

1. Old scenes and saves follow the new rules; planets with life get what they need to stay alive (iron, hot core, enough water).
2. Generated systems can have giants and cold air; about half of the planets dead, half with something going on (measured).
3. Pace as in the lab.

## Steps

- [x] Lab: life in places, words, tests, check values
- [x] Merge the composition foundation; three more ingredients (isotopes, methane, sulphur)
- [x] Port the rules to C++ (`check_values.json` as test); core, sea, air, field
- [x] Life in places, civilizations and colonies on top; saves; old files
- [x] Looks: basic discs with sea, ice, air ring, colour of the land
- [x] Object Info, System Insight, plain texts ([world-texts.md](world-texts.md)), words instead of percentages
- [x] Generated systems, Sol with the right kinds
- [x] Full tests, speed with 1000 bodies, long runs; list of what plays out differently; build for the user

## How it works in the code

See CLAUDE.md, "Planets".

## Final check (2026-12-29)

- All test files pass in one run. 30 minutes of play in 6 generated systems and Sol: no errors, no invalid bodies.
- 1000 bodies, update time against `feature/v1.5`: at most 8% slower on all threads; on one thread gas giants 16% slower (the planet rules run for every world in every update), stars and other worlds -1% to +5%.
- Build to play: `play_planets/` in the main folder.

Plays out differently from `feature/v1.5` in the same scene:
- Old life drew random numbers in every update, the new one does not: pieces and dust of breakups and explosions scatter differently (over 10 seeds as many bodies on average).
- Old scenes: life and civilizations come at other times (pace of the lab).
- The fragments of a dead star are worlds with hot cores: in `dying_star.json` over 300 of them get life under their ice.
- A loaded game goes on as the saved one, except for colony ships in flight (not saved, as before) and what is decided by chance.

## After the user has played it (2026-12-29)

- First life after 30 s of good conditions instead of 12; fusion burns fuel at half the rate (`BASE_FUEL_BURN_RATE` 0.00025): stars live twice as long.
- Options labels: "Life rate", "Fusion rate".
- Info window: "Life is flourishing / doing well / growing / struggling / barely hanging on" instead of the biomass in MT.
- Sentences of the kinds are true for every world of that kind ([world-texts.md](world-texts.md)).
- City lights and industry are on land. People's text says where they live now.
- Colours of life: the user wanted them more even. Star temperature limits of purple, olive, green and red land are now 2900 / 3400 / 6500 K (were 3600 / 5000 / 7500); colours and blending as before. Measure with `tools/survey_systems.py --colours`.

- A sea that boils away or dries up leaves bare floor in its shape (sand; on worlds of gold, rubies, diamond, carbon or iron a shade of their own colour); life on land covers it from the old shore inwards (75 s for a sea like Earth's), without life it stays. CLAUDE.md, "Bare sea floor".

## Forms of life (2026-12-29)

Plan and wishes: `life-forms.md` (main checkout). How it works: CLAUDE.md, "Planets".

- Four forms, one row each in `FORM_RULES`; chance by luck: 0.5 carbon, 0.2 on worlds of iron or carbon (simple life only), 0.3 methane and sulphur, 0.1 exotic. Asteroids 0.1.
- Life in the ground sleeps instead of withering away. Asteroids and pieces of broken worlds bring it to other worlds: a mild world is green about 80 to 90 s after the impact at life rate 1.
- 64 generated systems after 20 minutes, before and after: stars with green land 96% and 66%, worlds with life 107 and 67, living asteroids 0.6 and 1.4 for each belt. Life was brought to a world 4 times.
- Plays out differently in old scenes: worlds without life come alive half as often; life in the ground no longer dies out on frozen or dried worlds; carbon-based life dies on worlds of gold, rubies, diamond, sulphur or cold methane; pieces of broken worlds no longer announce their life.
- User (2026-12-29): the colours are fine; life brought to a world for another form dies at once, and life dies out, also in the ground, when its world becomes one for another form; life on asteroids is not announced.
- Bodies without an `id` in a file (or with that of another one) get one of their own; before, a dying star could multiply its pieces for ever.
- `tests/planet_check_values.json` is now written by `tools/make_planet_check_values.py`: the stories got luck 0.7, and "Random 3" has rock instead of sulphur.

## Questions for the user (collected)

- Info window: texts for lifeless worlds and for life without people were dropped, as in the lab. Right?
- System Insight: the Type column cuts off "Greenhouse world" and "Radioactive world". Widen it?
- System Insight: should the type filter list the kinds of world instead of the body types?
- Texts about real things still in the game, not changed: yellow dwarf ("A Sun-like star"), red dwarf, blue supergiant, supermassive black hole; "devestating" (typo) in the interplanetary text.
- Sol: 24,700 wide and good for about 1.5 hours of play, or about 31,500 and longer? The belt thins out after about 8 minutes.
- Looks: the colour of a civilization tints only the land now, and life keeps its own colour. Fine?
- Looks: giants have the colour of what they are made of instead of a random one, so those of one kind look alike. Fine?
- A light giant (below mass 100, also Saturn, Uranus, Neptune in Sol) turns into a small "Gas dwarf" when anything hits it, because its type then follows from its mass (old rule). Should gas worlds keep their type?
- Generated systems in big circles have many lava worlds (20% of all planets). Swap the hottest for cold ones? Costs green land there (smaller, redder star).
- Sol runs at three times normal speed, so people appear within a minute. Too fast?
- Every rocky world of a generated system is colonized within 5 to 10 minutes, also lava worlds of 3000 K ("on land" in the info window). Keep that (old rule)?
- Desert, rock and iron worlds look nearly the same. Give them more difference?
