# Worlds made of something: planetary composition

Status: **IN_PROGRESS** (2026-12-28), design. Part of v1.5, the final update. The basis for [life-and-planets.md](life-and-planets.md).

User request (2026-12-28):
> "This is the planetary composition rework. I want planets being composed of different elements, along with their atmoshperes, then i want e.g. water world, ice worlds, etc. This will serve as the basis for a life rework later (see message 3) collision between objects shall mix their composition. Different compositions shall have different rarities, i want some super rare objects to be possible (say gold world or diamond world). I want the worlds to have fun and informatiive and brief info texts."

## Requirements

- Worlds are made of different ingredients, and so are their atmospheres.
- Kinds of world follow from that: water worlds, ice worlds, and so on.
- Collisions mix the compositions of the bodies.
- Different rarities, up to super rare worlds such as gold and diamond.
- Brief info texts that are fun and informative.
- Life comes later, on top of this.

## Watch out for

- Asked-for change to the simulation, but only this: name everything that plays out differently, and keep gravity, orbits, mass and momentum as they are.
- Shedding, breakup, explosions and dust (see [roche-rework.md](roche-rework.md)) also move matter around.
- Old saves and scenarios must still load and look right.
- Touches the same files as the scenario menu and the graphics work, so start after both are merged.

User decision (2026-12-28): "As usual define the work in the todo and follow through". It is part of v1.5, the final update.

## Steps

1. **Design**: done, see [world-design.md](world-design.md). Its key facts about the present code were checked. First its "Small" package (step A), then "Medium".
2. **Branch** `v16/foundation` for the foundation, merged into `feature/v1.5`.
3. **Foundation** (one agent): composition of body and atmosphere, how it is chosen, kinds of world, mixing in collisions, shedding, breakup and explosions, save files, `OBJECT` readout. No new looks yet.
4. **Then side by side** (one agent each):
   - Looks: colours and small signs for each kind of world in `src/body_renderer.*`.
   - Words: names and info texts, Object Info, System Insight, event ticker for rare finds.
   - Worlds in play: generated systems and tools, a scenario with rare worlds.
5. **Effects on heat, atmosphere and habitability** as a separate, last step, listed for the user.
6. Review, full tests, commit after each step. Then [life-and-planets.md](life-and-planets.md).

## Interface for the next steps

The foundation (step 3) is data and rules only: nothing on screen has changed. **Everything visible below needs the user's yes first.** Use `src/composition.h` and these getters of `CelestialBody`; work out nothing twice.

| For | Use |
|---|---|
| Looks | `compositionColor(body.getComposition(), body.getTemp())`: colour without heat, life and variation. `isSuperRare(body.getWorldClass())` |
| Words | `className(c)`, `classText(c)`: 24 kinds, empty for stars, brown dwarfs and remnants, which keep `getDisplayName()`. Shares: `getComposition().body[Composition::ROCK]`, `.air[Composition::N2]`, names in `PART_NAMES` and `AIR_NAMES` |
| Rare finds | `RARE_WORLD` and `RARE_LOST` in `Space::updateRareWorlds()`. They also come after loading a file with such a world |
| Worlds in play | `setComposition(typicalComposition(WorldClass::Gold))` before `addPlanet`; `COMPOSE` over UDP; `made_*` and `air_*` in a file (missing ones count as 0, any total) |
| Life | Read `getWorldClass()`, `getComposition()`; change air with `setComposition()` |

Changed from the design: asteroids end at mass 0.1, not 1 (Mars, the Moon and most generated moons are lighter than 1); an ice giant needs only 15% gas; giants are never super rare; a cold Earth-like world counts as an ice world; airless bodies with at least 80% CO2 are deserts (Mars); air mixes by potential x mass, so that the size of the timestep does not matter for shedding.

## State (2026-12-29)

Ported with the living planets on `v15/planets`, see [planet-port.md](planet-port.md). Not ticked: looks and pictures wait for the user; same seed gives the same result, but 1000 gas giants update 16% slower on one thread; old scenes load and run, their looks are not approved.

## Done when

- [x] Every world has a composition and an atmosphere made of ingredients, and its kind follows from them
- [x] Collisions mix: the amounts of every ingredient before and after are equal (automatic test); the same for shedding and breakup
- [x] Rarities measured over many generated worlds match the design (automatic test); gold and diamond worlds exist and are super rare
- [ ] Every kind has its own look, readable as a small dot and up close, and a brief, fun and informative text
- [ ] Old saves and all scenarios load, look right and play out as before, except for what the design names
- [ ] Same seed, same result; no clear slowdown with 1000 bodies
- [ ] List of everything that plays out differently given to the user
- [ ] Pictures of every kind of world approved by the user
