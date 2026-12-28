# Worlds made of something, and kinds of life on top of it
  
  Design report, 2026-12-28, branch `feature/v1.5`. Read-only: nothing was changed, built or run in the game. Suggested for v1.6 or later.
  
  **How to read it.** **[F]** = fact read in the code. **[C]** = calculated from the code's formulas in a small script outside the game, not measured in the game. Everything else is an idea, and all proposed numbers are first guesses to tune.
  
  **In short**
  - Store what a body is made of as shares that add up to 1. Mass then stays conserved by itself, and collisions need one weighted average.
  - Build it first as look, names, texts and mixing, with no change to gravity, heat, size or life.
  - Two facts shape everything after that. Generated systems never contain gas giants, and cold worlds cannot keep an atmosphere. Without changing both, most exotic life would never be seen.
  - Recommended: **Small** package first, then **Medium**.
  
  ---
  
  ## 1. How it works today
  
  ### Worlds
  | Topic | Today [F] | Where |
  |---|---|---|
  | Type | Mass only: rocky < 15, terrestrial < 100, gas giant < 400, brown dwarf < 600 (gas giant once its fuel is gone), then star | `celestial_body.cpp:477` |
  | Radius | cbrt(mass) / density. Rocky and terrestrial 0.5, gas giant 0.3 | `:491-546` |
  | Names, texts | From type and mass: Asteroid < 6, Dwarf planet, Earth-like, Super-Earth > 57.5, Neptune-like, Jupiter-like > 198, Super-Jupiter > 298 | `:86-174` |
  | Atmosphere | One number, `atmoCur`, growing towards `atmoPot` (random 0 to 600 kPa) | `celestial_body.h:22` |
  | Who has one | Terrestrial only, and it grows only between 200 and 600 K. Rocky is forced to 0; a new gas giant stays at 0 | `celestial_body.cpp:601` |
  | Greenhouse | Absorbed heat x (1 + 0.0008 x atmoCur) | `:361` |
  | Colour | Rocky brown, terrestrial blue-grey, gas giant its random `atmoColor`; heat colour from 450 to 1,100 K | `body_renderer.cpp:47` |
  | Collision | Momentum, heat and fuel are combined. The absorber's atmosphere and life stay as they were; those of the absorbed body are lost | `:442`, `:581` |
  | Pieces | Pieces of a breakup or explosion are new bodies: random atmosphere, no life | `space_planets.cpp:241` |
  
  ### Life
  Stages 0 to 7: none, unicellular, multicellular, complex, tribal, global, interplanetary, colony.
  
  - **Home:** natural life only on terrestrial worlds. Every other type is wiped each update, except rocky worlds with a level 6 or 7 civilization (`celestial_body.cpp:626`). [F]
  - **Supported biomass:** `S = 100000 / (1 + 0.003 (T-298)² + 0.0002 (atmo-300)²) - 5000`, at least 0. [F]
  - **Appearing:** each update, a random number from 0 to 2,000,000 must be below S. **Evolving:** a random number from 0 to 3,500,000 x level must be below biomass - 900 x level, up to level 5 (`Life.cpp:80`). Neither chance depends on the timestep, although biomass growth does. [F]
  - **Falling back:** a level is lost when S < 450 x (level - 1). At S = 0, natural life dies at once. [F]
  - **Level 6** needs a colony ship that arrives. Ships settle the nearest rocky or terrestrial world below level 4, replacing any simple life there (`colony.cpp:577`, `:1012`). Civilizations and colonies live anywhere solid thanks to a support floor of 2,000. [F]
  
  What that means in play, at timestep 10 and 60 updates per second [C]:
  
  | World | S | Chance of life per update | Average wait for life | Median time to level 5 |
  |---|---|---|---|---|
  | 298 K, 300 kPa | 95,000 | 4.8% | 0.35 s | 10 s |
  | 298 K, 200 kPa | 28,333 | 1.4% | 1.2 s | 27 s |
  | 298 K, 100 kPa | 6,111 | 0.3% | 5.5 s | about 2.5 min |
  | 298 K, 0 or 600 kPa | 263 | 0.013% | 2 min | never (stays at level 1) |
  
  At 300 kPa life needs 219 to 377 K, and level 5 needs 231 to 365 K. [C]
  
  **Saved** [F]: level, biomass, civilization name, description, colour and id, both atmosphere numbers. Not saved: the atmosphere's colour, so gas giants change colour when loaded.
  **Drawn** [F]: green tint, civilization tint, city lights, industry, stations, life rings, connection lines. Cities are never drawn on gas giants.
  
  ### What stands in the way
  1. **Generated systems are uniform** [F]. They have one terrestrial world tuned to 298 K; every other planet has mass 0.6 to 8 (rocky), plus moons and 24 asteroids. No gas giants, ever.
  2. **No cold atmospheres** [F]. Below 200 K the atmosphere decays, so a Titan is impossible. The outer planet of a generated system sits at about 82 K. [C]
  3. **A solid world above mass 100 becomes a gas giant** [F]. Two worlds of 60 merge into a "Neptune-like" giant: radius 7.8 becomes 16.4 [C], and life is wiped.
  4. **Life appears almost at once**, so rarity cannot come from waiting time alone.
  5. **The save reader is simple** [F]. It ends the body list at the first `]` and a body at the first `}`. New fields must be flat numbers, never lists.
  6. **No automatic test** covers life appearing, evolving or dying. Only colony ships are tested. [F]
  
  ---
  
  ## 2. The composition rework
  
  ### 2.1 Ingredients
  **Body:** `rock`, `iron`, `water` (ice, sea or steam by temperature), `carbon`, `gas` (hydrogen and helium), `gold`, `gems` (ruby and sapphire). Seven shares, sum 1.
  
  **Atmosphere:** `N2`, `CO2`, `O2`, `CH4`, `H2` (with helium). Five shares, sum 1. How much there is stays `atmoCur`. Steam follows from water and temperature and is not stored.
  
  **Why shares and not amounts:** amount = share x mass. When mass changes in the many existing places, nothing else needs to change. The atmosphere stays outside the body's mass, as today.
  
  ```cpp
  // src/composition.h (new, no graphics, no Space)
  struct Composition { std::array<float, 7> body{}; std::array<float, 5> air{}; bool known = false; };
  Composition mixed(const Composition& a, double massA, double airA,
                    const Composition& b, double massB, double airB);
  Composition takeOuter(Composition& from, double mass, double taken);           // gas, then water, then the rest evenly
  Composition piece(const Composition& whole, int index, int count);
  Composition chooseComposition(double mass, std::optional<double> placeTemp);   // the rarity tables
  WorldClass worldClass(const Composition&, double mass, BodyType, double temp, double air, WorldClass before);
  const char* className(WorldClass);   const char* classText(WorldClass);
  sf::Color compositionColor(const Composition&, double temp);
  ```
  `CelestialBody` gets `getComposition()`, `setComposition()`, `getWorldClass()`.
  
  ### 2.2 How a body gets its composition
  **One place:** `Space::addPlanet`, for any body whose composition is not yet `known`. It must not happen in the constructor, because tools build preview bodies every frame.
  
  | Source | How |
  |---|---|
  | Object tools, UDP `ADD` | Rolled from the table for its place. In empty space (below about 20 K from outside) the zone itself is rolled, so the player gets variety and not only ice |
  | Generated and proto-systems | The generator passes the place temperature. It must: a new star is still in `pending_planets`, and `thermalEnergyAtPosition` does not see it [F] |
  | The guaranteed habitable world | 75% Earth-like, 25% ocean. Nothing else, so the promise holds |
  | Pieces | From the parent, see 2.3 |
  | Stars, brown dwarfs | All gas. Remnants and black holes: nothing stored or shown |
  | Old saves and scenarios | No fields: a fixed default from type, temperature and saved id, the same on every load, never a rare one. Terrestrial worlds with life or at 250 to 350 K become Earth-like |
  
  **Random numbers:** add a third stream, `simrng::Stream::Composition`. The simulation's own sequence is then untouched, so in the Small package old seeds should still give the same orbits and life.
  
  **Chances.** Place temperature is without greenhouse.
  
  | Mass | Hot > 330 K | Mild 190 to 330 K | Cold < 190 K |
  |---|---|---|---|
  | 15 to 100 | Desert 60, iron 30, carbon 10 | Earth-like 45, ocean 25, desert 20, iron 5, carbon 5 | Ice 65, rock 20, carbon 10, iron 5 |
  | 1 to 15 | Rock 62, iron 30, carbon 8 | Rock 65, icy or watery 20, iron 10, carbon 5 | Ice 65, rock 20, carbon 10, iron 5 |
  | below 1 | Stone 70, metal 22, dark 8 | the same | Icy 55, stone 25, dark 12, metal 8 |
  | Gas giants | below mass 198: ice giant 70, gas giant 30. Above: gas giant 90, ice giant 10 | the same | the same |
  
  **Super rare**, rolled first: diamond 1 in 600, ruby 1 in 800, gold 1 in 1,000. Together **1 in 255** for bodies of mass 1 or more, and ten times rarer for asteroids.
  
  Each recipe varies by about ±10 points. Typical values:
  
  | Recipe | Made of |
  |---|---|
  | Earth-like | rock 65, iron 30, water 5 |
  | Ocean, ice | rock 40, iron 15, water 45 |
  | Iron | iron 70, rock 30 |
  | Carbon | carbon 40, rock 35, iron 15, water 10 |
  | Diamond | carbon 85, rock 10, iron 5 |
  | Gold | gold 40, rock 35, iron 25 |
  | Ruby | gems 40, rock 40, iron 20 |
  | Gas giant | gas 90, rock 4, iron 2, water 4 |
  | Ice giant | water 55, gas 25, rock 15, iron 5 |
  
  **What the player would see** [C]: average number per generated system, 60,000 simulated systems, zones as above.
  
  | Drag radius | Planets, moons | Rock | Ice or water | Iron | Earth-like | Carbon | Ocean | A super rare body |
  |---|---|---|---|---|---|---|---|---|
  | 500 | 2, 1 | 1.3 | 0.04 | 0.5 | 0.75 | 0.15 | 0.25 | 1 in 77 systems |
  | 1,500 | 3, 1.4 | 1.6 | 0.9 | 0.6 | 0.75 | 0.3 | 0.25 | 1 in 55 |
  | 4,000 | 4, 1.6 | 2.3 | 1.0 | 0.9 | 0.75 | 0.4 | 0.25 | 1 in 45 |
  
  (The table leaves out the 24 asteroids, except in the last column.) Desert, greenhouse, gas dwarf and giant worlds appear only through the tools until step G below.
  
  ### 2.3 How matter moves
  Mass, momentum, heat and fuel rules stay exactly as they are.
  
  | Event | Composition | Where |
  |---|---|---|
  | Collision | Average weighted by mass; air weighted by `atmoPot` x radius². The amount of air stays the absorber's, as today | One call in `CelestialBody::collision`, which runs before the mass is added [F] |
  | Shedding | Outer layers first: gas, then water, then the rest evenly. A gas giant can be stripped to its core | `splitOff` |
  | Breakup, explosion of a world | Half of each piece is the parent's average, half is a slice from core to surface. Some pieces are iron, some stony, some icy; together exactly the parent. Carbon, gold and gems are spread evenly, or every torn carbon world would leave diamonds | `disintegratePlanet` |
  | Star explodes | **The one named exception:** fragments are not gas but "star ash" (rock 45, iron 30, carbon 15, water 10), because fusion made it. 1 fragment in 3,000 is gold | `killBurntOutStars`, `checkChandrasekharLimit` |
  | Dust landing | Nothing. Dust carries no mass, and shed mass has already moved | none |
  | Object Editor, mass changed | Shares stay | none |
  
  A dying star of mass 1,000 leaves 100 fragments, one of 3,000 leaves 600 [C]. So gold appears in about 1 of 30 small and 1 of 5 large supernovae: a small treasure hunt.
  
  ### 2.4 World classes, looks and texts
  **Rules, first match wins.** Shares in percent.
  
  1. gold ≥ 25: gold. gems ≥ 25: ruby. carbon ≥ 60: diamond.
  2. gas ≥ 30: gas dwarf below mass 100. Otherwise ice giant if water > gas, hot giant above 800 K, else by mass.
  3. mass ≥ 100 and solid: mega-Earth.
  4. hotter than 1,000 K: lava.
  5. mass below 1: icy (water ≥ 40), metal (iron ≥ 50), dark (carbon ≥ 30), else stony asteroid.
  6. water ≥ 30: ice below 273 K, steam above 373 K, else ocean.
  7. iron ≥ 50: iron. carbon ≥ 30: carbon.
  8. CO2 ≥ 60, air ≥ 400 kPa, above 350 K: greenhouse.
  9. terrestrial, water ≥ 3, 250 to 350 K: Earth-like (above mass 57.5 Super-Earth).
  10. has air: desert. Otherwise rock.
  
  Ice, water and steam are therefore free: water plus temperature. A class changes only after passing a temperature limit by 10 K (`before` in the call), so names do not flicker. Colours blend smoothly.
  
  **Texts**, for the existing description line in Object Info:
  
  | Class | Looks like | Text |
  |---|---|---|
  | Asteroid | Brown, as today | A leftover building brick from the birth of the planets. Some assembly was required. |
  | Metal asteroid | Grey, reddish | The iron heart of a small world that got smashed. Iron meteorites come from bodies like this. |
  | Icy asteroid | Pale blue-white | A dirty snowball. Bring one close to a star and it would grow a tail. |
  | Dark asteroid | Dark violet-grey | Blacker than coal and rich in carbon, the stuff that pencils and people are made of. |
  | Rock world | Brown | Bare rock, no air, no weather. Footprints here would last for millions of years. |
  | Desert world | Sand | Thin air and endless dust. Mars looks like this, rusty and very quiet. |
  | Earth-like | Blue-grey, as today | Rock, a little water and air to breathe. Earth is only 0.02% water, yet it looks blue. |
  | Super-Earth | The same | Like Earth, but heavier. The most common kind of planet we find, and our own system has none. |
  | Ocean world | Clear blue | Water all the way round, and no beach anywhere. The sea may be hundreds of kilometres deep. |
  | Ice world | Pale blue | Frozen hard outside, but a warm ocean may hide below. Europa is thought to have one. |
  | Steam world | Milky white | Its oceans have boiled into the sky. A sauna the size of a planet. |
  | Iron world | Dark steel | Nearly all core. Mercury is close to this, perhaps because a collision stole its crust. |
  | Lava world | Glowing, as today | So close to the heat that the ground is an ocean of melted rock. Do not land. |
  | Greenhouse world | Yellow haze | Thick CO2 traps the heat. That is how Venus got hotter than Mercury. |
  | Carbon world | Dark, violet tint | More carbon than oxygen went in, so the mountains may be graphite and the lakes tar. |
  | Mega-Earth | Its own ingredients, no bands | Solid, yet as heavy as a giant. It should not exist, but collisions do not read textbooks. |
  | Gas dwarf | Soft, few bands | Too small for a giant, too puffy for an Earth. A little core in a big coat of gas. |
  | Ice giant | Blue-green bands | Called an ice giant, but inside it is a hot, slushy ocean. Neptune's winds beat the speed of sound. |
  | Gas giant | Banded, as today | A ball of hydrogen and helium with no ground to stand on. Jupiter could swallow 1,300 Earths. |
  | Hot giant | Bands, reddish | A giant that wandered in too close to its star. A year here can last just a few days. |
  | Super-Jupiter | Banded, as today | A heavyweight giant. A few times more mass and it would start to glow like a brown dwarf. |
  | **Diamond world** | Icy white, slow glint | Carbon squeezed until it became diamond. Worth more than everything on Earth, and worthless if you sold it. |
  | **Gold world** | Warm yellow, slow glint | Gold is forged when stars die or collide. All the gold ever mined would fit in a few swimming pools. |
  | **Ruby world** | Deep red, slow glint | Rubies are aluminium oxide with a dash of chromium. Its clouds may rain gemstones. |
  
  The texts state real-world facts from general knowledge. One quick fact check before release is worth it.
  
  **Look in the minimal style**
  - One flat colour per world, mixed from its ingredients. A small share of water already counts strongly, so Earth-like worlds keep today's blue-grey. `heated_color` still goes on top.
  - Suggested base colours: rock (130,108,95), iron (112,98,104), sea (48,105,175), ice (205,225,240), carbon (84,78,92), diamond (200,240,255), gold (255,200,60), ruby (200,40,80). Carbon is lighter than real carbon, so its dot stays visible on black.
  - Super rare worlds get a small slow glint, using the existing `GLOW` kind. A steady glow would look like heat, and yellow gold would look like a hot world.
  - Air colour follows its gases, still soft: N2 blue, CO2 yellow, CH4 orange, O2 clear blue.
  
  ### 2.5 Fun collisions, and rare worlds that stay rare
  Mixed values are calculated from the recipes above.
  
  | Collision | Result [C] |
  |---|---|
  | Desert (40) + icy body (14) | 16% water: Earth-like if warm enough. You brought the sea |
  | Desert + ice, equal | About 23% water. One more hit makes an ocean world |
  | Ocean + iron, equal | 42% iron, 23% water: no longer an ocean world |
  | Gold (6) into Earth-like (30) | 7% gold: only "Gold 7%" in Object Info |
  | Gold + desert, equal | 20% gold: just lost. Careful! |
  | Diamond + carbon, equal | 62% carbon: still a diamond world |
  | Carbon + carbon | 40% carbon: never becomes diamond |
  | Two Earth-likes of 60 | Mega-Earth |
  | Gas giant shedding for long | Gas dwarf, then a bare core |
  
  - **Rare stays rare:** ordinary worlds contain no gold or gems, so mixing only dilutes. Diamond needs 60% carbon, and ordinary carbon worlds have about 40%.
  - **Noticed:** one ticker line per super rare body ("A diamond world: Venorden", in gold; clicking jumps to it as today). Another when a rare world is lost or when a collision changes the class of a body of mass 1 or more. Ordinary worlds stay silent, and the existing cooldown applies.
  - **System Insight:** the Type column shows the class, since it already uses `getDisplayName`. Add "Rare" to the Type filter. No new column.
  - **Object Info:** a "Made of" row (top three, "Rock 62%, iron 30%") and an "Air" row. `kInfoMaxRows` is 10 and must become 12.
  
  ### 2.6 What plays out differently
  
  | Step | Changes | Stays exactly the same |
  |---|---|---|
  | **A. Look, names, texts, mixing** | Colours, names, texts, ticker, saves. "Asteroid" now ends at mass 1 instead of 6 | Type by mass, radius, Roche limits, heat, atmosphere amount, life, colonies, old seeds |
  | **B. Heat** | Greenhouse strength by gas. Cold worlds keep N2 and CH4 air (today lost below 200 K). Greenhouse worlds may keep air above 600 K | Fusion, cooling, orbits |
  | **R. Radius** (optional) | Density by ingredients, for example iron x 1.15, water x 0.85, gas dwarf x 0.6. Solid worlds above mass 100 stay solid | Mass |
  | **G. Generator** | Sometimes an outer giant and heavier cold worlds | The habitable world |
  | **L. Life** | Section 3 | |
  
  **Step B numbers.** Gas strengths N2 0.5, O2 0.5, CO2 2.5, CH4 4, H2 1. Young Earth-like air (75% N2, 24% CO2, 1% CH4) then gives 1.015 times today's effect: 298.9 K instead of 298 [C]. Today's habitable worlds stay put. A 600 kPa CO2 world in the same place reaches about 520 K. [C]
  
  **Step R warning.** Radius decides collisions, Roche limits and warming speed, and the generator assumes a density of 0.5 (`space_generation.cpp:27`). It is the riskiest step for the least visible gain. Leave it last, or out.
  
  ### 2.7 What life needs, exactly
  Life **reads** `getComposition()`, `getWorldClass()`, `getTemp()`, `getCurrentAtmosphere()`, `getMass()`.
  Life **writes** through one function only: `convertAir(AirPart from, AirPart to, double share)`. It keeps the sum at 1.
  Optional: `getSpark()`, a saved number from 0 to 1 drawn once per body (section 3).
  
  ### 2.8 Files, saves, speed
  - **Saves:** flat keys such as `made_rock` and `air_n2`, plus `spark`. Older versions ignore keys they do not know, because the reader only looks up names [F]. Saving `atmoColor` too would fix the gas giant colour change.
  - **UDP:** `OBJECT` gets `class`, `made_of`, `air`. New `COMPOSE <id> <class>` or `COMPOSE <id> rock=60 iron=40` for tests and scenarios.
  - **Speed:** 48 bytes per body and nothing in the pair loop. The class is worked out once per body and update. Expected to be far below the 6.7 ms update of 1,000 bodies; check with `tests/benchmark.py`.
  
  ### 2.9 Open questions for the agent doing the rework
  1. Should the glint appear on a one-pixel dot, or only from about 2 pixels?
  2. Does any script or scenario rely on the name "Asteroid" up to mass 6?
  3. Proto-system bodies are given their temperature before their centre exists in `planets`, so they probably start cold. Bug or intended? Leave it, but report it.
  4. Should `scenarios/` and `trailer/scenes/` get hand-picked compositions, or the defaults?
  
  ---
  
  ## 3. Kinds of life
  
  **How rarity works.** Conditions alone are not enough: everything suitable would fill up within seconds. Each world therefore has its `spark`. Together with the kind's number it decides, once and repeatably, whether that kind can ever start there. After that the existing chance rule applies.
  
  **How far it gets** needs no new rule. A lower cap on supported biomass stops evolution, since reaching level 2, 3, 4 or 5 needs more than 900, 1,800, 2,700 or 3,600. [F, C]
  
  | Kind | Home and conditions | Can start on | Cap: top level | Typical time to top [C] | Special in play |
  |---|---|---|---|---|---|
  | **Green life** | Earth-like, today's formula unchanged | 100% | 95,000: civilization | 10 s | Makes oxygen |
  | **Ocean life** | Ocean world, 273 to 350 K | 100% if habitable by design, else 60% | 8,000: civilization | 1.7 min | Slow; survives thin air |
  | **Under-ice life** | Ice world or moon, 40 to 273 K, mass ≥ 0.1 | 15% | 2,600: complex | 3 min | Needs no star. Wakes up as ocean life if the ice melts |
  | **Rock eaters** | Asteroids, airless rock and iron, 30 to 400 K | 0.5%; 2% from mass 1 | 1,700: multicellular | 1.5 min | Spores survive breakups and spread by impact |
  | **Cloud drifters** | Gas and ice giants, gas dwarfs, 120 to 400 K | 10% | 5,000, held at complex | 1 min | The only life on giants. Lost when the gas is stripped |
  | **Methane life** | Cold world with ≥ 5% CH4, 70 to 130 K (needs B) | 15% | 3,400: tribal | 5 min | Dies from warmth, even 200 K |
  | **Ember life** | Lava world, 1,000 to 2,500 K | 4% | 2,600: complex | 3 min | Dies when the world cools |
  | **Crystal minds** | Diamond or ruby below 700 K; carbon | 50%; carbon 3% | 12,000: civilization | 1 min | Civilization that needs neither air nor water |
  | **Machines** | Any solid body | Never born. 5% when a level 6 civilization dies | 20,000: civilization | 40 s | Settles airless worlds at full strength |
  
  Times are at timestep 10 and full comfort. Cloud drifters and a few others need an explicit top level as well, because their cap would allow more.
  
  **Looks and texts**
  
  | Kind | As a dot | Close up | Text |
  |---|---|---|---|
  | Green | Green tint, as today | As today | It eats sunlight and breathes out oxygen. Good for everyone who comes later. |
  | Ocean | Turquoise tint | Soft light points at night | Everything here swims. Fire was never invented, for obvious reasons. |
  | Under-ice | No change, only the ring | A few fine blue lines | It has never seen a star and does not know that it lives inside a snowball. |
  | Rock eaters | Faint rust tint | A few rust specks | Eats rock, sleeps for centuries, does not mind the vacuum. |
  | Drifters | One lighter band | Small pale dots drifting along a band | Living balloons, big as cities. Falling is the only danger. |
  | Methane | Orange-violet tint | Dark specks | Drinks liquid gas at -190 degrees. To them, ice is a kind of rock. |
  | Ember | A darker mark in the glow | Slow dark spots | They find 1,000 degrees pleasant and are afraid of winter. |
  | Crystal | Slow glint in its own colour | Tiny points of light | One thought takes a year. It has been thinking about you since you arrived. |
  | Machines | Cold white tint | White, regular city lights | Their makers are gone. The maintenance schedule is not. |
  
  **How often a player meets them** [C], in a generated system with step A alone (no B or G). "Session" means ten large systems.
  
  | Kind | Radius 1,500 | Radius 4,000 | Per session |
  |---|---|---|---|
  | Green | 75% of systems | 75% | about 7 or 8 |
  | Ocean | 25% | 25% | 2 or 3 |
  | Under-ice | 10% | 12% | about 1 |
  | Rock eaters | 5% | 5% | 1 in 2 sessions |
  | Ember | 0% (inner world too cold) | 4% | 1 in 3 sessions |
  | Crystal | 0.9% | 0.8% | 1 in 12 sessions |
  | Drifters, methane | 0% | 0% | Tools only, until B and G |
  
  If step G puts a giant in 40% of systems and those giants are within 120 to 400 K, drifters would appear in about 4%.
  
  ---
  
  ## 4. Life that changes its world
  
  - **Oxygen.** Green life slowly turns CO2 into O2, to about 21%. With step B the greenhouse weakens and the world cools from 298.9 to **274.6 K**; supported biomass falls from about 95,000 to 33,000 [C]. The civilization survives, but it is a real ice age, much like Earth's own.
  - **Industry.** Level 5 and up slowly adds CO2, which warms the world again. Too much makes a greenhouse world.
  - **Chain of events:** icy impact, sea, green life, oxygen, cooling, civilization, warming. Each link is one existing number.
  - **Colonies on foreign worlds:** a colony on a class that suits its kind grows as today. Elsewhere it uses the support floor of 2,000 that already exists. Machines count everywhere as at home.
  - **Terraforming** (Large): old colonies slowly move the air towards their own kind's favourite.
  - **Meeting:** today settlers silently erase simple life [F]. Idea: a foreign kind keeps living beside them when their needs do not overlap, such as settlers above and under-ice life below. Start with only a ticker line.
  - **Spores:** pieces of a world with rock eaters keep them, and an impact can pass them on. That also shows the player why asteroids matter.
  
  ---
  
  ## 5. What the player sees
  
  - **Object Info:** "Life" shows kind and stage ("Under-ice life, complex"). The kind's text replaces the general stage text up to level 3. The stage texts stay from level 4.
  - **System Insight:** the Life filter adds the kinds. The Life column shows the stage, as today.
  - **Ticker:** "First life on X" becomes "Something swims under the ice of X". Common kinds as today, rare kinds in gold.
  - **Life layer:** ring colour by kind up to level 4, then the civilization's colour as today.
  - **Habitability layer:** today it maps green life only (`visualization.cpp:369`). Options:
  
  | Option | For | Against |
  |---|---|---|
  | a) Follow the selection: a selected living world shows the map for its kind, otherwise green life | No new controls, same look | Must be discovered |
  | b) All kinds at once, one colour each | Everything visible | Cluttered |
  | c) A dropdown in Options | Clear | More interface |
  
    Recommended: a), with the kind in the layer's name ("Habitability: under-ice life").
  
  - **Scenarios:** *Bring the water* (throw ice at a desert), *The golden needle* (find the gold world in a proto-system), *Europa* (move a moon until the ice melts), *Sky whales* (strip an inhabited giant), *The seed* (break up a rock-eater world above lifeless ones), *After us* (a dying civilization leaves machines).
  
  ---
  
  ## 6. Packages
  
  Start after the graphics-effects and scenario branches are merged: both touch the same files.
  
  | | **Small** | **Medium** | **Large** |
  |---|---|---|---|
  | Content | Step A | Small + B + G + green, ocean, under-ice, rock eaters, drifters | Medium + methane, ember, crystal, machines, oxygen and industry, spores, meeting, scenarios. R optional |
  | Files | About 12 changed, 2 to 3 new | About 8 more, new `life_kinds.h/.cpp` | About 6 more, mostly the same ones |
  | Simulation | Unchanged | Greenhouse, cold air, generator, life | Also air changed by life |
  | Main risk | Colours hard to tell apart as dots | Habitable worlds drift; giants disturb generated orbits | Feedback loops, balance, too many messages |
  
  **Order and parallel work, Small**
  1. One agent: `composition.h` with the final names, the fields in `CelestialBody`, the random stream. Everyone else builds on this.
  2. Then side by side, no shared files:
     - **Rules and texts:** `composition.cpp`, unit tests.
     - **Flow:** `celestial_body.cpp`, `space.cpp`, `space_planets.cpp`, `space_generation.cpp`, `space_persistence.cpp`, `udp_server.cpp`, `inspect.cpp`.
     - **Look:** `body_renderer.cpp`, picture sheet.
     - **Interface:** `object_info.cpp`, `system_insight.cpp`. The ticker lines in `space.cpp` belong to Flow.
  3. The manager merges, runs all tests, and shows the user one picture of every class, near and as a dot.
  
  **Medium:** B and G are separate agents (`celestial_body.cpp` against `space_generation.cpp`). `life_kinds` can be written meanwhile, and is connected in `updateLife` after B.
  **Large:** new kinds are mostly rows in a table. Oxygen, spores and machines are done one after another, since all touch `Life` and `celestial_body.cpp`.
  
  **Automatic tests**
  
  | Package | Proof |
  |---|---|
  | Small | Shares always sum to 1. Amount of each ingredient (share x mass) is the same before and after collision, shedding, breakup and world explosion; star death is the named exception |
  | Small | 100,000 rolls match the tables within tolerance; two carbon worlds never make diamond |
  | Small | Every class has a name and a text, and each fits Object Info |
  | Small | Old scene files load twice with the same classes and no rare ones; save and load keeps everything |
  | Small | **A fixed scene gives the same positions, temperatures and life as before the change.** The most important test: it proves the simulation is untouched |
  | Small | `test_repeatable.py` with composition included, also with one thread |
  | Medium | The generated habitable world stays at 298 K ± 5 and reaches level 5; systems with a giant keep their planets over 60,000 steps |
  | Medium | Each kind appears under its conditions, not outside them, and stops at its top level; spark share over many seeds |
  | Large | Oxygen rises and the world cools as calculated, without swinging; spores survive a breakup; machines only follow a dead civilization |
  
  **Recommendation:** Small first and on its own. It is what message 6 asks for, it is visible at once, and it leaves the simulation alone. Then Medium. Take ideas from Large one at a time.
  
  ---
  
  ## 7. Decisions for the user
  
  1. **First version only look, names, texts and mixing, with the simulation untouched?** Recommended: yes.
  2. **How rare should gold, diamond and ruby be?** Recommended: together 1 in 255 worlds, so about one large generated system in 45. Easy to change later.
  3. **May generated systems get gas giants and heavier cold worlds?** Recommended: yes, as a separate step. Otherwise life on giants is only seen in worlds you place yourself.
  4. **May different gases warm differently, and cold worlds keep their air?** Recommended: yes, tuned so that today's habitable worlds stay as they are.
  5. **Should green life stay as fast as today (civilization in about 10 seconds)?** Recommended: yes. The new kinds are the slow and rare ones.
  6. **Should all kinds be able to become civilizations?** Recommended: no. Only green, ocean, crystal and machines, so the others keep their own character.
