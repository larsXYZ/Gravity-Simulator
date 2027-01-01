# Civilizations doing battle

Status: **DESIGN** (2026-12-28), part of v1.5. Read-only investigation.

User (2026-12-28):
> "The idea is that we can create several solar systems circling eachother and have the civs fight eachother. [...] 2. one subagent to investigate new function where civs do battle"
> "i want interplanetary weaponry (from simple small missiles to nukes and planet exploding deathrays)"

Which weapon is available when: [civ-tech-tree.md](civ-tech-tree.md).

## Investigation (2026-12-28)

Read-only: from reading the code; nothing was built or run. [F] = read in the code, [C] = calculated by hand, [P] = proposal. Seconds are at timestep 10 and 60 fps: **600 time units = 1 second of play** (3,000 per second at the maximum timestep of 50).

**In short**
- Much exists already: homing missiles (only against the player's ship), colony ships that fly between worlds, planet explosions, civilization colours, connection lines and the ticker.
- Three things are missing: a number that says how damaged a civilization's world is, a reason to fight, and saving of anything in flight.
- **Today's life rules make damage useless.** On a comfortable homeworld biomass grows back in about 0.2 s, and heat cannot kill a level 6 civilization. War needs its own "strength" per world, or the population from the tech tree.
- Recommended first step: two civilizations fight with small missiles until worlds are captured or peace comes.

### What was asked, and what needs a yes
**Asked:** several systems circling each other; civilizations that fight; weapons from small missiles through nukes to planet-exploding death rays.

**Not asked, needs the user's yes:** everything below marked [P], above all why wars start, capture and peace, world strength, the switch, looks and ticker texts, the player's part, and any change to colony ships or life.

### 1. What exists today
| Thing | Facts [F] | Where |
|---|---|---|
| Levels | 5 global, 6 interplanetary (needs a colony ship that arrived), 7 colony. A colony above 1,000 biomass becomes level 6 and expands too | `Life.cpp:80-154`, `colony.cpp:1019` |
| Civilization | No object of its own: only an id, name, text and colour copied to every world. The id is the home planet's id | `Life.h:9`, `celestial_body.cpp:181`, `:656` |
| Colour | Three random numbers 0-255, so it can be nearly black or like a rival's | `Life.cpp:12` |
| Colony ships | At most 16; level 6 every 12,500 units, level 7 every 30,000, level 5 every 5,000 or 15,000; give up after 80,000 | `colony.cpp:614`, `:759`, `:1035`, `CONSTANTS.h:158` |
| Target of a ship | Nearest solid world below level 4. Never a rival's world | `colony.cpp:577` |
| Missiles | Level 6+ worlds shoot at the player's ship within 5,000, one chance in 301 per update. Speed up to 0.4, life 3,000 units, **no gravity**. A hit on a world gives 45,000 heat | `space.cpp:627-749`, `CONSTANTS.h:193` |
| Player's ship | Energy cannon explodes worlds below mass 100 x power²; its shots destroy missiles; a shield takes missile hits | `Spaceship.cpp:654`, `:900`, `:960`, `space.cpp:729` |
| Explosions | `explodePlanet` = flash + dust + `disintegratePlanet`: pieces of mass 4 to 8 with random speed | `space_planets.cpp:379`, `:191` |
| Dust | `dustRoom()` keeps to `max_particles`; colony ships do not check it | `space_planets.cpp:182`, `colony.cpp:984` |
| Ticker | Built by comparing levels each update; 12 kept, 3 shown | `space.cpp:530`, `space_ui.cpp:245` |
| HISTORY | No events about civilizations | `inspect.cpp:41` |
| Saving | Level, biomass, name, colour and id are saved. **Colony ships, missiles and launch times are cleared on load** | `space_persistence.cpp:118`, `:454-466` |

**Findings that matter for war**
1. **Damage heals at once** [C]. A level 6 homeworld (mass 30) settles at about 3,100 biomass, but grows by about 28 per time unit when below that (`Life.cpp:126-133`). On a poor world it takes about 3,300 units (6 s).
2. **Heat does not kill level 6 and 7.** Their support never falls below 2,000 (`celestial_body.cpp:638`). Levels 1 to 5 die at once when support is 0, above about 380 K [C].
3. **Today's missile is a monster** [C]: 45,000 heat is +1,500 K on a world of mass 30 and +6,400 K on mass 7. Do not copy that number.
4. **Two civilizations can share an id.** A world whose colony died keeps the old id (`Life::kill`, `Life.cpp:156`). New life there would count as the old civilization. Fix this before wars.
5. **Below mass 4 nothing explodes**: `disintegratePlanet` returns early and the world stays (`space_planets.cpp:202`). Many colonized asteroids are that light.
6. **Explosion flashes are huge**: 10 x size² (`Effect.h:59-63`). Size 15 lights up a radius of 2,250. Many small hits would make the screen flicker, so small hits need size 3 or less.
7. The scenario "Colonizing civilization" speaks of three civilizations, but its file gives all three worlds the same id and name. They could not fight.

### 2. Flying between moving worlds, and between two systems
**The present planner mostly does not work between two systems.** It looks for a common central body by following "what pulls me hardest" upwards, and stops when that body is not heavier (`colony.cpp:95-137`). A star is often pulled hardest by its own planet, or by a star of the same mass: then there is no common centre. If the other star is heavier, the path is planned around that star alone and ignores the home star's pull.

**What happens instead** [F]: "direct mode" (`colony.cpp:737-751`, `:884-907`). The ship aims ahead of the target in a straight line and corrects every update. Gravity still acts on it. It probably arrives often, but nothing keeps it away from stars, and the steering (0.00025) is weaker than a star of mass 1,000 within about 160 units [C]. Not tested.

**Recommendation for weapons** [P]: no orbital transfers. Missiles are fast and powered:
- Start with the speed of the launching world plus a cruise speed of 0.3 to 1.5, chosen so that a flight takes 1,000 to 3,000 units (2 to 5 s). Orbital speeds are only about 0.1 [C].
- Feel gravity as colony ships do, and use the same aiming as direct mode, with steering of about 0.001. It then beats a star of mass 1,000 beyond about 80 units; its radius is 53 [C].
- Do not fire when a star is in the line to the target (`PhysicsUtils::segmentIntersectsCircle`, `physics_utils.h:78`). This works the same inside one system and between two, and gives natural pauses as worlds pass behind their star.
- Use the swept hit check of colony ships (`colony.cpp:988-1010`), so nothing jumps through a world at large timesteps.

**Colony ships between systems** are a separate matter. A better planner needs no central body: predict the bodies with the existing small simulation (`colonyBuildTargetTrack`, `colony.cpp:181`), fly a test ship through it, and correct the start speed by the miss. This changes the simulation: ask first.

**Two circling systems** [C]: two stars of mass 600, 2,000 apart, circle once in about 200,000 units (5.5 minutes). With 4,000 it takes about 16 minutes. The lightest stars and small distances suit this best, because the habitable orbit is then only about 370 wide.

### 3. The weapons [P]
| | Small missile | Nuke | Death ray |
|---|---|---|---|
| Look | Short dash in the civilization's colour, fading streak | White dot with coloured glow, slower | Thin straight beam, white core, coloured edge |
| Rhythm | 3 per world every 1,200 units (2 s) | 1 per world every 6,000 (10 s) | One per civilization every 60,000 (100 s), after 2,000 of visible charging |
| Aim | Lead and correct | Lead and correct | Straight at the world. Waits until nothing is in the way |
| Strength of the target | -4% | -25% | Destroyed |
| Heat (`setTemp`) | None | +150 K, whatever the size | Heats to a glow for about 300 units first |
| Air (`setAtmosphere`) | None | Leaks by the existing rule above 600 K (`celestial_body.cpp:613`) | Gone |
| Mass | None | None | World breaks up: `explodePlanet` |
| Can be stopped | By the player's shots, as today | The same | No |

- Four nukes make a world glow. It cools over about 11,000 units (18 s) [C], a clear after-effect from existing rules. Simple life on it dies.
- The pieces of an exploded world fly on and can hit others. That is existing behaviour, and a good reason to use the ray rarely.
- A world below mass 4 cannot break up. Recommended: the ray only burns it clean of life.

### 4. Who fights whom, and why [P]
A player should understand it by watching. Four states per pair of civilizations, one simple number (tension, 0 to 100):

1. **Contact:** both are level 6 or higher and two of their worlds are within 5,000 (today's missile range).
2. **Tension** rises while they are near: war after about 10,000 units (17 s). It rises three times faster when no free world is left to settle. So they race for worlds first, then fight over them.
3. **War:** each armed world shoots at the nearest enemy world it can see. A weaker world shoots more slowly.
4. **Peace:** when one side has no worlds left, or after 60,000 units (100 s) of exhaustion. Then at least 60,000 units of truce.

**World strength**, 0 to 100%, kept by the war code. Life's own growth rules stay as they are. It heals fully in 30,000 units (50 s). When the tech tree brings a real population, strength becomes the share of people left.

**At 0%:** beaten by missiles, the world is captured (`CelestialBody::colonize`, which exists). Finished by a nuke, its life dies out (level 0). Hit by the ray, it is gone.

**Pacing** [C]: one world against one takes about 15,000 units (25 s). Three against one takes about 6 s. A war between two systems should last 20 s to 2 min. These are starting values, to be tuned by watching.

**Tech tree connection:** battles ask one question, "which weapons does this world have?", and report one thing, "this world lost this share". Until the tech tree exists: level 6 and 7 have missiles, and nukes and rays come in their own steps. Government can later change how fast tension rises.

### 5. How it looks [P]
- Colours of the civilizations only. Sizes grow with zoom as for colony ships (`colony.cpp:1059`), otherwise shots vanish when zoomed out.
- The life ring around a world (`drawLifeVisuals`, `space_render.cpp:93`) becomes an arc showing the strength left. A full ring means healthy, so peace looks as today.
- No new window and no numbers on the map. Ticker lines only for: war, world captured, world destroyed, peace.
- Streaks are drawn as lines, not dust, so battles do not use up the dust limit.
- Rival colours must be bright and different. That changes how new civilizations look: ask.

### 6. What must be kept
- **Repeatability:** war runs in the serial part of `Space::update()`, after `launchColonyShips()`. Choices follow from state (nearest, lowest id, time), so almost no random numbers are needed. Any that are needed get their own stream in `rng.h`, so other events do not shift. The composition work also wants a new stream: agree on the list.
- **Time:** all rhythms in time units, not in updates. Today's missiles use a chance per update, so they depend on the timestep.
- **Mass and momentum:** projectiles have none, like colony ships. Missiles and nukes change neither. Breakup keeps mass, but `explodePlanet` gives the pieces random speeds and so keeps momentum only roughly. For the ray, subtract the average added speed from all pieces.
- **Limits:** 96 projectiles in all, 24 per civilization. With 100 bodies that costs about as much as one gravity pass [C].
- **Saving:** a `war` block after the particles, with relations, strength and projectiles. Old files without it load as peace. Loading restarts the random numbers from the seed (`space_persistence.cpp:512`), so two loads of one file match, but a loaded battle need not match the one that was never saved.
- **Clearing** in both places: `full_reset` (`space_planets.cpp:109`) and `loadState` (`space_persistence.cpp:453`).
- **Player's ship:** missiles against it stay exactly as they are.

### 7. Switch and starting a war [P]
- A check box "Civilizations at war" in the Options menu, `SET civ_wars 0|1`, saved like the others. The menu must still fit 800x600 (`test_roche_layer.py` checks this).
- UDP `WAR <civ> <civ>` and `PEACE <civ> <civ>` for tests. A button for the player is an extra idea, not planned.

### 8. Steps, each playable by itself
| Step | Content | Files | Size | Main risk |
|---|---|---|---|---|
| **1. Missile war** | Relations, strength, missiles, capture, peace, switch, saving, id fix, one scenario with two rivals | New `war.h/.cpp`; `space.h/.cpp`, `space_render.cpp`, `space_planets.cpp`, `space_persistence.cpp`, `Life.cpp`, `space_ui.cpp`, `sim_config.h`, `udp_server.cpp`, `inspect.cpp` | About 700 lines + tests | Pacing; many shared files, so one agent |
| **2. Nukes** | Heat, air loss, extinction | `war.cpp`, `space_render.cpp` | About 150 | Flashes too bright |
| **3. Two systems at war** | After [moving-systems.md](moving-systems.md): range, stars in the way, a scenario. Better colony ships only with a yes | `war.cpp`; perhaps a shared planner moved out of `colony.cpp` | 100, or 400 with the planner | Planets thrown out of close systems |
| **4. Death ray** | Charging, beam, breakup, light worlds | `war.cpp`, `space_render.cpp`, `space_planets.cpp` | About 250 | Debris destroys the winner too |
| **5. Tech tree** | Weapons by tech level, population instead of strength, government | `war.cpp`, `Life` | Depends on that plan | Both plans change `Life` |

Step 3 can be tried early: a scenario file can place two circling systems without the new H and G tools.

**Tests** (new `tests/test_war.py`): a missile hits a moving world, also around another star and at timestep 1 and 50; no shot through a star; a war ends within a set time; captured worlds change id and colour; same seed gives the same war with 1 and many threads; mass and momentum unchanged by missiles; the ray keeps both; the limit holds with 20 worlds; save and load in mid-battle; with the switch off, a fixed scene plays out as before; one picture per weapon.

### Done when (step 1)
- [ ] Two rival civilizations in one system go from contact to war to an end without help, in 20 s to 2 min at timestep 10
- [ ] Missiles hit moving worlds at timestep 1, 10 and 50, and none is fired through a star
- [ ] A beaten world is captured: id, name, colour and connection line change, and the ticker says so
- [ ] Peace comes when one side has lost or both are exhausted, and the truce holds
- [ ] New life on a dead colony is a civilization of its own (test fails without the fix)
- [ ] Same seed, same war, with 1 and many threads; total mass and momentum unchanged by missiles
- [ ] Never more than 96 projectiles; update time measured with `tests/benchmark.py`
- [ ] Save and load in mid-battle keeps relations, strength and missiles; old files still load
- [ ] With the switch off, a fixed scene gives the same result as before
- [ ] Missiles at the player's ship behave as before
- [ ] The user has seen a picture sheet and a running battle, and approved looks and pacing

### Questions for the user
1. **Why should wars start?** Recommended: tension between neighbours, faster when no free worlds are left. Alternative: only when you start them.
2. **What happens to a beaten world?** Recommended: missiles capture, nukes kill all life, the ray destroys the world.
3. **On or off by default?** Recommended: on, with a check box in Options. Only civilizations of level 6 and higher that meet a rival are affected.
4. **May the life ring show the strength left, and may rivals always get bright, clearly different colours?** Recommended: yes to both.
5. **May colony ships get a better planner for flights between systems?** Recommended: yes, but as its own task, since it changes existing flights.
6. **Build missiles before the tech tree?** Recommended: yes, with level 6 as "has missiles". The tech tree then takes over the weapon list.
