# Worlds made of something: planetary composition

Status: **REQUESTED** (2026-12-28). Version not decided. The basis for [life-and-planets.md](life-and-planets.md). A read-only agent is writing the design.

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
