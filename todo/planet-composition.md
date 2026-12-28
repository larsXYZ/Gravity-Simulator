# Worlds made of something: planetary composition

Status: **IN_PROGRESS** (2026-12-28), design. For v1.6, on branch `feature/v1.6`. The basis for [life-and-planets.md](life-and-planets.md).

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

User decision (2026-12-28): "As usual define the work in the todo and follow through". The manager chose v1.6, so that v1.5 is not held up.

## Steps

1. **Design** (read-only agent, running): ingredients, kinds of world, rarities in numbers, mixing rules, texts, tests. The manager reviews it, saves it here and sends it to the user.
2. **Branch** `feature/v1.6` from `feature/v1.5`, once the scenario menu and the effects are merged there.
3. **Foundation** (one agent): composition of body and atmosphere, how it is chosen, kinds of world, mixing in collisions, shedding, breakup and explosions, save files, `OBJECT` readout. No new looks yet.
4. **Then side by side** (one agent each):
   - Looks: colours and small signs for each kind of world in `src/body_renderer.*`.
   - Words: names and info texts, Object Info, System Insight, event ticker for rare finds.
   - Worlds in play: generated systems and tools, a scenario with rare worlds.
5. **Effects on heat, atmosphere and habitability** as a separate, last step, listed for the user.
6. Review, full tests, commit after each step. Then [life-and-planets.md](life-and-planets.md).

## Done when

- [ ] Every world has a composition and an atmosphere made of ingredients, and its kind follows from them
- [ ] Collisions mix: the amounts of every ingredient before and after are equal (automatic test); the same for shedding and breakup
- [ ] Rarities measured over many generated worlds match the design (automatic test); gold and diamond worlds exist and are super rare
- [ ] Every kind has its own look, readable as a small dot and up close, and a brief, fun and informative text
- [ ] Old saves and all scenarios load, look right and play out as before, except for what the design names
- [ ] Same seed, same result; no clear slowdown with 1000 bodies
- [ ] List of everything that plays out differently given to the user
- [ ] Pictures of every kind of world approved by the user
