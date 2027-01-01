# From single cells to interplanetary war

Status: **DESIGN** (2026-12-28), part of v1.5. Read-only draft.

User (2026-12-28):
> "3. A subagent to draft how we can expand the "tech tree for civilizations" (read only) (all the way from single cell life to interplanetary battle between civs. i want interplanetary weaponry (from simple small missiles to nukes and planet exploding deathrays)
> 3a) I guess we'd expand on the "state of the life" not just biomass and a randomly generated string, but maybe tech level, government form, etc)
> 3b) population level (how many individuals)
> 3c) living standard"

Builds on [planet-composition.md](planet-composition.md) and [life-and-planets.md](life-and-planets.md). Battles themselves: [civ-battles.md](civ-battles.md).

## Draft (2026-12-28)

### In short
- **A ladder, not a tree.** Three steps of life, then five ages. Each age is visible on the planet and gives at most one weapon. The player watches civilizations and does not steer them, so a tree of small bonuses would never be noticed. Variety comes from three branches: kind of life, what the world is made of, and government.
- **Four things describe a civilization:** age, people, living standard, government. Each changes something the player can see.
- Existing levels 0 to 7 stay as they are in the code and in save files. The ages are a new number beside them.

### Life today
| Topic | Today [F] | Where |
|---|---|---|
| Levels | None, single cells, multicellular, complex, tribal, global, interplanetary, colony | `CONSTANTS.h:16` |
| Supported biomass S | Best at 298 K and 300 kPa: 95,000. World size does not count | `celestial_body.cpp:631` |
| Growth | Towards S; shrinks about 33 times faster than it grows | `Life.cpp:91` |
| Rising | Chance per update, up to level 5. The chance ignores the timestep, growth does not | `Life.cpp:86`, `:98` |
| Falling back | One level lost when S < 450 x (level - 1); dead at once at S = 0 | `Life.cpp:107` |
| Level 6 | A level 5 world whose colony ship arrives | `colony.cpp:1019` |
| Colony | Starts at biomass 100, becomes level 6 above 1,000: about 3.6 s on airless rock [C] | `Life.cpp:18`, `:143` |
| Ships | Level 5 tries every 5,000 time units, or 15,000 after a launch. Level 6 every 12,500, colonies every 30,000. At most 16 in flight. They go to the nearest solid world below level 4 | `colony.cpp:614`, `:759`, `CONSTANTS.h:155` |
| Name, description | Three random word parts each, drawn at level 4 ("Slimy birds in caves") | `Life.cpp:168`, `:194` |
| Object Info | Biomass, Life, and a text per level | `object_info.cpp:523`, `celestial_body.cpp:242` |
| System Insight | Life column with short stage and name; Life filter | `system_insight.cpp:46`, `:401` |
| On the planet | Tint, industry, city lights, stations | `body_renderer.cpp:47`, `:420`, `:437`, `:454` |
| Ticker | New record level, colony, collapse, extinction, lost with its planet | `space.cpp:530` |
| Weapon | Level 6 and 7 shoot missiles at the player's ship within 5,000 | `space.cpp:627` |
| Collision | The larger body keeps its life, the smaller one's is lost. Impact heat then changes S | `celestial_body.cpp:581` |
| Other types | All life is wiped, except levels 6 and 7 on rocky worlds | `celestial_body.cpp:643` |
| Saved | Level, biomass, name, description, colour, civilization id | `space_persistence.cpp:135` |
| Not saved | Ships in flight, launch timers | `space_persistence.cpp:465` |

**Things in the way**
1. **Heat cannot kill a level 6 or 7 civilization [F].** Its support never drops below 2,000, at any temperature (`celestial_body.cpp:638`). The "uninhabitable" branch at `Life.cpp:116` is therefore never reached. Weapons that heat a world would do nothing to it.
2. **Biomass falls from 95,000 to about 3,100** when a mass 30 home world goes from level 5 to 6 (`Life.cpp:128`) [C]. Counting people straight from biomass would show a mass death at the moment of triumph. The formula below uses S instead.
3. **Civilization ids are reused [F].** The id is the founder planet's, and `kill()` keeps it (`Life.cpp:156`). A new people on that planet shares the id with colonies of the old one, and would count as the same side in a war.
4. Life counts time in whole numbers (`updateLife(int t)`), so growth stops below timestep 1. New rules should use the real timestep.

### The ladder
Times are at timestep 10 and 60 updates per second: 600 time units = 1 second of play.

| Step | Needs | Base time | What you see or read | Weapon |
|---|---|---|---|---|
| 1 Single cells | As today | today: about 10 s for steps 1 to 5 on the best world | Light green tint | - |
| 2 Multicellular | As today | | Greener | - |
| 3 Complex life | As today | | Full green | - |
| 4 **Tribes** | As today | | A few warm lights; name and first text | - (spears) |
| 5 **Rocket Age** (today's "Global") | As today | | City lights, industry; ships leave, as today | Small missiles |
| 6 **Atomic Age** | 10 million people; metal | 60,000 (100 s) | Brighter, whiter lights | Nukes |
| 7 **Fusion Age** | 100 million people; two worlds | 120,000 (200 s) | Blue-white lights, more stations | Lasers that shoot missiles down |
| 8 **Stellar Age** | 1 billion people; three worlds; a living star | 240,000 (400 s) | A thin ring of mirrors around the star, in the civilization's colour | **Death ray** |

- **"Interplanetary" and "Colony" are no longer steps** but say how far a people has spread. A colony has the age of its civilization.
- The weapon follows from the age alone: one function, `weaponOf(age)`, is all [civ-battles.md](civ-battles.md) needs. How weapons work belongs there.
- A lonely world without a second world to settle stops at the Atomic Age. Expansion therefore matters.
- "Metal" means iron ≥ 10% on one of its worlds.

**What throws a civilization back** (one rule each):
- **Too few people.** Below the number its age needs, it slides back at the speed it would have climbed, to the age it can support. The Rocket Age needs 1 million.
- **Unrest.** Living standard below 25 breaks the state (see Government).
- **Lost worlds or a dead star.** Progress stops, but nothing is forgotten.
- **Climate.** Works through people: worse climate, less room, fewer people.
- Below level 5, today's rules stay.

### The state of a civilization
**People** (per world). They grow towards the room there is:

`room = D x land x comfort`, with `land = (mass / 30)^(2/3)` and `comfort = S / 95,000` (S at least 2,000 from level 6, as today).

| Age | Tribes | Rocket | Atomic | Fusion | Stellar |
|---|---|---|---|---|---|
| D | 5 million | 3 billion | 8 billion | 12 billion | 20 billion |

- These follow Earth: about 5 million before farming, about 3 billion in 1960, 8 billion today.
- Growth is the usual S-curve, one e-fold per 2,000 time units (3.3 s). The exact solution is used, so large timesteps are safe. A new age fills up in about half a minute instead of jumping.
- A colony starts with 10,000 settlers. Weapons take people away directly.
- "Biomass" remains the rest of nature.

**Living standard** (0 to 100, per world). It moves slowly, over about 6,000 time units (10 s), towards:

`20 + 30 x sqrt(comfort) + 10 x age + 10 x metals + government` (Tribes 0 to Stellar 4; metals = iron / 30%, at most 1)

- **Raises it:** good climate, higher age, metals. **Lowers it:** bad climate, and blows. Losing 30% of the people takes away 30 points at once, and recovery is slow.
- **What it does:** speed of progress, x 0.5 at 0 and x 1.5 at 100; unrest below 25.
- Words beside the number: miserable, poor, decent, good, golden age.

**Government** (one per civilization, chosen on entering the Rocket Age)

| Form | Progress | Living | You notice |
|---|---|---|---|
| Republic | x 1.25 | +10 | Reaches the next age first. Never starts a war |
| Empire | x 1 | -5 | Sends ships twice as often. Starts wars |
| Hive | x 0.8 | -10 | 1.5 times the people, and never any unrest |
| Broken states | none | 0 | No ships, no weapons. Ends when living standard is back above 30; then a new form is chosen |

**Progress** = `(0.5 + living / 100) x (people in billions)^(1/4), kept between 0.5 and 1.5, x government`. It uses all people of the civilization and their average living standard. Time for an age = base time / progress.

**Checked by hand on three home worlds** [C]. This counts the home world only, once it is full of people, and assumes the other needs are met:

| | A: generated home world | B: large, thin air | C: ocean world |
|---|---|---|---|
| Mass, S, iron | 30; 95,000; 30% | 60; 28,333; 15% | 20; 8,000; 15% |
| Government | Republic | Empire | Hive |
| People as Tribes | 5 million | 2.4 million | 0.5 million |
| People, Rocket / Atomic / Fusion | 3 / 8 / 12 billion | 1.4 / 3.8 / 5.7 billion | 0.29 / 0.77 / 1.16 billion |
| Living standard | 80 / 90 / 100 | 46 / 56 / 66 | 34 / 44 / 54 |
| To Atomic / Fusion / Stellar | 47 / 76 / 142 s | 95 / 135 / 229 s | 204 / 285 / 465 s |
| Rocket Age to death ray | **4.4 min** | **7.6 min** | **16 min** |

At timestep 50 it is five times faster. An airless rock colony of mass 4 holds about 16 million in the Rocket Age.

**How they affect each other:** climate and size give people, people and living standard give progress, progress gives more people and a better life. War and climate break the circle, and Broken states are the bottom of it.

### Kinds of life and of worlds
Civilizations come only from the four kinds allowed in [world-design.md](world-design.md). Differences follow from the numbers above, plus one habit each.

| Kind | Pace | Usual government | Special |
|---|---|---|---|
| Green | Fast | Republic or Empire | None: the yardstick |
| Ocean | Slow, few people | Hive or Republic | Survives thin air |
| Crystal minds | Slow, few people | Hive | Diamond worlds have too little iron: no nukes until they settle an iron world |
| Machines | Fast, even on dead rock | Hive | Start in the Rocket Age; bad climate does not matter |

- **Iron worlds** give a better life and quicker weapons. **Ice, carbon and diamond worlds** are poor in metal, a reason to settle an iron asteroid. **Gold worlds** give fame (a text), no power.
- All other kinds stay animals, and can be wiped out by the wars of others.

### Texts in place of the random string
Two short sentences: who they are (by kind and world), then what they are up to (by age, or government when it matters). Picked by civilization id, so they stay the same.

| When | Text |
|---|---|
| Green, Tribes | They have discovered fire. Opinions about it differ, mostly between the cooks and the neighbours. |
| Ocean, Tribes | They sing across whole oceans. Whales on Earth do that too, but these take minutes of the meeting. |
| Rocket Age | Their first rocket flew for two minutes. Ours, in 1926, flew for two and a half seconds. |
| Atomic Age | They split the atom, and now everyone is very polite to each other. |
| Fusion Age | They have a small star in a bottle. It took them thirty years, as it always does. |
| Stellar Age | They wrapped mirrors around their sun. One day they will point them all the same way. |
| Colony on rock | No air, no water, a wonderful view. Rent is still too high. |
| Republic | They voted on the name of their planet. It took nine years. |
| Empire | The Emperor owns everything you can see from here. That is why there are so many telescopes. |
| Hive | One mind, three billion bodies. Nobody has ever been late for dinner. |
| Broken states | Forty-one governments, all of them the only real one. |

Real-world facts need one check before release, as for the world texts.

### Data, saves, chance, cost
- **Per world, in `Life`:** `people`, `living`. **Per civilization, in `Space`:** `std::map<int, Civilization>` with `age` (0 to 4, with the progress as decimals), `government`, `since`. Rules in a new `src/civilization.h/.cpp` without graphics or `Space`, so unit tests can use them.
- **Saves:** the reader needs flat values, so every body carries its civilization's numbers: `civ_people`, `civ_living`, `civ_age`, `civ_gov`, `civ_since`. Loading rebuilds the map from the bodies.
- **Old files:** level 4 becomes Tribes, 5 to 7 the Rocket Age. People = room, living standard = its target, government from the id. Saved descriptions are kept.
- **Ids:** a new people gets a new number when it reaches Tribes. That solves finding 3.
- **Chance:** progress has none. Only government and texts do. They use their own random stream beside `simrng::Stream` (`rng.h:26`; the engine array there grows with it). Removing today's description draw shifts the simulation's own sequence, so an old seed plays differently after level 4. Drawing and ignoring the numbers avoids that.
- **Cost:** two numbers per body, one pass over the bodies per update, nothing in the pair loop. Check with `tests/benchmark.py`.

### Order of building
After composition and kinds of life. Each step is worth having alone.

| Step | Content | Files | Size | Tests |
|---|---|---|---|---|
| **1. A people** | People, living standard and government, shown in Object Info and saved. Everyone from level 5 is in the Rocket Age. No effect on anything yet | new `civilization.*`, `Life`, `celestial_body`, `space`, `space_persistence`, `inspect`, `object_info` | about 400 lines | Unit: worlds A to C. Save and load. Old scenes. Simulation unchanged |
| **2. Texts** | Texts in place of the random string | new `civ_texts.*`, `Life`, `celestial_body` | about 200 | Every case has a text that fits |
| **3. Ages** | Progress, needs, falling back, ticker lines | `civilization`, `space`, `system_insight` | about 300 | World A reaches each age in the calculated time; falls back when people die; lonely world stops |
| **4. Looks** | Lights by age, mirrors around the star | `body_renderer` | about 200 | One picture per age, near and as a dot |
| **5. Government that matters** | Ship rate, unrest, Broken states | `civilization`, `colony` | about 200 | Empire sends twice as many; unrest starts and ends |
| **6. War** | Weapons by age; heat can kill | with [civ-battles.md](civ-battles.md) | there | there |

Object Info has room for 10 rows (`object_info.cpp:30`), and composition needs 12. With "Population" in place of "Biomass" from Tribes on, this needs 14. Check it at 800x600.

### What was asked, and what needs a yes
**Asked for:** the ladder up to planet-destroying weapons, tech level, government, population, living standard, texts instead of the random string.

**Ideas that need the user's yes**
- *Visible:* lights that change by age, mirrors around the star, the word beside the living standard, new ticker lines, "Population" replacing "Biomass", "Rocket Age" replacing "Globalized civilization".
- *Simulation:* Broken states, Empires sending ships twice as often, needing two or three worlds, heat that can kill civilizations, new ids for new peoples.
- *Later:* ages in the Object Editor, uranium.

## Done when (step 1)
- [ ] Object Info shows population, living standard and government for every world from Tribes on; other worlds look as before
- [ ] Worlds A, B and C give the numbers in the table (unit test)
- [ ] Population grows smoothly, also at timestep 0.5 and 50, and is never negative
- [ ] Becoming interplanetary does not make the population drop
- [ ] Saving and loading keeps all values; all old scenes load with believable ones
- [ ] The same seed gives the same civilizations, on any number of threads
- [ ] A fixed scene has the same positions, temperatures, life levels and ships as before
- [ ] Everything fits at 800x600; a picture was shown to the user

## Questions for the user
1. **A ladder with branches instead of a true tech tree?** Recommended: yes.
2. **Is 4 to 16 minutes from first rockets to the death ray right** (at the default speed)? Recommended: yes. It leaves time for wars with missiles and nukes. One number changes it.
3. **Should heat be able to kill advanced civilizations?** Today it cannot, so nukes and falling moons only warm them. Recommended: yes. Their life support would weaken from 400 K and fail at 700 K.
4. **Should the later ages need two and three worlds?** Recommended: yes. It gives a reason to expand, and to fight.
5. **Uranium?** The composition design has none. Recommended: use iron first. Later, perhaps, make one solid world in four "rich in uranium", with the Atomic Age three times slower without one. That would be a good reason for a war.
6. **Are three governments plus "Broken states" enough?** Recommended: yes. More would not be noticeable.

## Sketch agreed with the user (2026-12-29)

Replaces the ages above where they differ. Texts follow [world-texts.md](world-texts.md): plain, nothing about the real world, no jokes. Built after the user has played life in places ([planet-port.md](planet-port.md)).

- Ladder on land: large multicellular, tribal, global, interplanetary, **stellar** (several worlds, very many people; a thin ring around their star). User: "Sure".
- Three things describe a civilization: population, living standard, government (republic: faster, starts no wars; empire: more ships, starts wars; hive: more people, no unrest, slow). When living standard is too low the government collapses for a while.
- Order: population, living standard and government; then the stellar stage; then war. No resources for now.
- **Colonies can split off** (user: "it would be cool if colonies could split off from their main empire"):
  - more likely when the colony is large, far away or around another star, lives badly, or the home world falls; rarely under a hive, more often under an empire
  - it becomes a people of its own: new id, name of its own, a colour related to the old one; its own colonies nearby may follow
  - the connection line to the old empire goes; the ticker says so
  - later: a split can lead to war; a colony that lost its home world carries on alone

### Disasters

> "and civilizations should be able to have disasters befell them. things like "disease", "nuclear war", "biological war", etc.."

Idea: a disaster has a cause in the state of the civilization, chance only decides when. It hits people, living standard and sometimes the world itself. Most are survived; the ticker and the Life lines tell it. To be tuned so that they are rare on a good world.

| Disaster | More likely when | Does |
|---|---|---|
| Disease | many people, low living standard; travels with colony ships | loses part of the people, then passes; survivors are safer for a while |
| Famine | climate gets worse, land life declines | people fall to what the land can feed |
| Civil war | very low living standard | government collapses; colonies split off |
| Nuclear war | global stage or later, empire or collapsed state | most people die, the land is scorched, warms up, air suffers; can fall back to tribal or die out |
| Biological war | interplanetary or later | kills people and animals, spares land and cities; can spread to colonies |
| Climate collapse | industry over a long time | more CO2, warmer; a republic turns it around more easily |
| Machine revolt | stellar stage | the people are replaced by a new one (hive) |

What survives in the ground, the ocean or under the ice goes on, and a new people can rise.

## Simple systems (user, 2026-12-29; this comes before everything above)

> "hmm. lets keep it simple. i prefer many simple systems working together. which systems will be a part of the civilization simulation?"

Each system is one number or one rule. Proposed set:

| System | Is | Reads | Changes |
|---|---|---|---|
| Population | a number per world | how good the world is, stage | development, splitting |
| Living standard | a number per world | how good the world is, disasters | development, splitting, disasters |
| Development | the stage, with progress | population, living standard, life rate | what they can do, population |
| Government | one of three | chosen at the global stage | small factors on the others |
| Expansion | colony ships, as today | stage | new worlds |
| Splitting | one chance | distance, population, living standard | a new people |
| Disasters | one rule, three kinds: disease, nuclear war, biological war | population, living standard, stage | population, living standard, the world |
| War | later | contact with another people | population, living standard, the world |

Dropped: famine, civil war and climate collapse as systems of their own (they come out of the others), machine revolt.

### Governments

> "Government: id like some sort of religious government as well. And maybe split between liberal and fascist, etc. there are some fun possibilities here.."

Still one simple system: a government is a row in a table of factors, nothing else. First set (replaces republic, empire, hive):

| Government | Development | Living standard | Starts wars | Colonies split off | Its own twist |
|---|---|---|---|---|---|
| Liberal democracy | fast | high | never | often, in peace | recovers quickly |
| Fascist state | normal | low | often | rarely, then with war | falls suddenly when living standard gets very low |
| Theocracy | slow | normal | against peoples of another faith | rarely | hardly changes in bad times; splits by faith |
| Empire | normal | normal | sometimes | often when far away | sends more ships |
| Commune | normal | even everywhere | rarely | seldom | many people, few ships |
| Hive | slow | does not matter | rarely | never | most people, no unrest |
| Machine rule | very fast | does not matter | rarely, but to the end | never: all colonies are one mind | the people dwindle, the lights stay on; needs no air, sea or life |

- One change rule: when living standard stays very low, the government falls and another takes over; which one depends on what came before and on chance.
- A colony that splits off picks its own.
- **Machine rule** (user, 2026-12-29: "Lets have one of the governemnt types in the civ update be post ai takeover"; the details are a proposal):
  nobody starts with it. An advanced civilization has a small chance of a takeover, larger while it develops fast and lives badly.
  Afterwards the state does not fall to unrest, and it survives the end of life on its world.

### Industry warms the world

> "i really like the idea of globalized civilizations producing co2 and global warming.."

One rule: a global civilization adds CO2 to its air, by its population. The rest comes from the rules of the planet (greenhouse, rain that washes CO2 out, melting ice, seas): no climate system of its own.

- Interplanetary and later: clean, adds none; rain takes it back slowly.
- Factor per government (democracy less, fascist state and empire more, hive little).
- On a cold world warming is a gain: ice melts, more room. On a mild one it goes too far: fewer people, lower living standard, until they become interplanetary, fall back or die out.
- To tune: most make it, some do not.
