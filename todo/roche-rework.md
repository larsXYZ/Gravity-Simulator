# Roche limit rework: tidal shedding and breakup

Status: **IN_PROGRESS** (2026-12-28), for v1.5. First version merged; the user's feedback below is being worked in.

User decisions (2026-12-28):
> "could a potential feature be a roche limit rework?"
>
> "In general I prefer spectacle to hard realism"
>
> "Lets add a todo task on this rework, id spec it for 1.5."

## Today

`src/roche_limit.h`: limit = (sum of radii) x 1.5, x 3 for white dwarfs, neutron stars and black holes, x 10 for magnetars. The victim must have less than 30% of the other's mass, except against compact remnants. Bodies under mass 4 do not break up. A body goes from whole to pieces in one step (`Space::disintegratePlanet`).

## New rule

    limit = k x victim radius x cbrt(heavy mass / victim mass)

Physical value for a fluid body: k = 2.44. Tuned up for spectacle, with two zones:

- **Shedding**, k = 4.5: the body loses its outer layers as a stream.
- **Breakup**, k = 3.5: what is left bursts.

Both are constants to tune by eye. Magnetars keep their own 10x rule (magnetism, not tides).

Calculated from the game's masses and radii, not yet tried in the game:

| Situation (masses) | Today | Shedding | Breakup |
|---|---|---|---|
| Rocky world (40), star (1000) | 90 | 90 | 70 |
| Gas giant (300), star (1000) | 113 | 150 | 116 |
| Rocky world (40), black hole (4000) | 74 | 143 | 111 |
| Rocky moon (5), gas giant (300) | 39 | 60 | 47 |

## What the user sees, in build order

1. **Shedding:** a glowing stream leaves the body, curves inwards and trails along the orbit. Stronger the deeper the body is. A body that only grazes the zone survives, smaller.
2. **Breakup:** a line of fragments along the path instead of a round cloud.
3. **Stretching:** the body turns egg-shaped, pointing towards the heavy body. Drawing only.
4. **Aftermath:** debris spreads into an arc, then a ring. Hot and glowing near compact remnants.

Follows the minimal look in [v1.5-graphics.md](v1.5-graphics.md).

## Reuse existing systems (user requirement, 2026-12-28)

> "I want the feature to reuse as far as possible existing systems, particles, etc"

No new particle type, effect class or renderer. Checked in the code:

| Need | Existing piece |
|---|---|
| Stream, arc, ring | Dust particles (`Space::addParticle`). They already feel gravity and heat from every body above mass 15, so the stream should bend by itself. No scripted paths. |
| Glow | Particles above 500 K already get a glow; pass the temperature in when spawning, as `disintegratePlanet` does |
| Debris landing | Particles already vanish at a body's surface |
| Dust limit | `max_particles`, with the same free-room check as the other spawners |
| Fragments | `disintegratePlanet`: same pieces, ignore lists and grace period. Change only where the pieces start, along the orbit instead of in a disc |
| Star breaking up | `addStarshineFade`, already used there |
| Mass moving over | `incMass` and `collision` (keeps momentum), as when bodies merge |
| Where the stream leaves | The point facing the heavy body, L1. Share the maths with [lagrange-points.md](lagrange-points.md) |
| Stretching | Scale and rotate the body's existing `sf::CircleShape` |
| Tests | `HISTORY` (add a `SHEDDING` event), `METRICS`, `sim.sheet` |

New code should be little more than the formula, a small "shed" step next to the breakup in `Space::update()`, and the constants.

Catches found in the existing code:

- A particle that starts inside a body is removed at once, so spawn just outside the surface.
- `incMass` refills a star's fuel when the mass change alters its type. A star that sheds down to a brown dwarf, or a brown dwarf fed up to a star, must not be refuelled by accident.
- Only bodies above mass 15 pull on dust, so a small shedding moon will not hold on to its own.

## Watch out for

- **One rule everywhere:** simulation, trajectory predictor, placement preview and the Object Info ring all use the Roche limit and must agree. Decide how Object Info shows two zones.
- **Mass:** shed mass leaves the body, and part of it lands on the heavy one. Dust particles carry no mass, so account for it explicitly.
- **Moons:** generated systems must not place moons inside the shedding zone.
- **Dust:** a separate budget within `max_particles`, so streams do not starve explosions.
- **Mass difference rule (30%):** check whether the formula makes it unnecessary, and what two near-equal bodies should do.
- **Speed:** a cube root per pair in the main loop. Precompute per body.
- **Existing scenes and saves** will play out differently. Compare before and after.

## Done when

- [x] Unit tests for both limits, and for magnetars
- [x] Mass is conserved through shedding and breakup (automatic test)
- [x] A grazing pass leaves a smaller survivor, a deep pass breaks the body up (automatic test)
- [x] Moons in generated systems keep their mass over a long run (automatic test)
- [x] Same seed still gives the same result
- [x] Update time with many bodies compared with today
- [ ] Before/after picture series approved by the user: star, black hole, gas giant with moon

## Feedback on the first version (user, 2026-12-28)

> "1. It looks like the particles stem from outside the planet.. (maybe spawn them within the elliptical streched object, but outside the circular collision detection?) Just an idea.. 2. The color between the object and the particles are too different. Maybe stretching the object should spawn a lot of heat and the particles should inherit the the same heat / color? This might need a rework?"

- [ ] The stream grows out of the body: no gap, no separate blobs
- [ ] Stretching heats the body (a wanted change to the simulation), and it visibly glows before and while it sheds
- [ ] Dust leaves with the temperature and colour of the body, so body and stream read as one thing
- [ ] Pictures approved by the user
