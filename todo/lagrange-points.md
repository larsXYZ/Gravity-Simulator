# Lagrange point visualizer

Status: **DONE** (2026-12-28), first version for v1.5. The pictures wait for the user's approval.

User request (2026-12-28):
> "would it be possible to have an 'lagrange point' visualizer?"
>
> "Id like a version of that in 1.5"

## Idea

A visualization layer that marks the five points L1 to L5 of a pair of bodies: small, thin markers with labels, moving with the pair. Follows the minimal look in [v1.5-graphics.md](v1.5-graphics.md).

## How

- The pair (user decision, 2026-12-28): the body selected with the Object Info tool, paired automatically with its strongest attractor (`getStrongestAttractorId`). Object Info already draws its line, Roche ring and orbit against that same body, so they always agree.
  - No body selected, or no attractor: draw nothing.
  - Closing the Object Info panel removes the points (user decision, 2026-12-28). The layer itself stays on, so they return with the next selection.
  - The heavier of the two is the primary, whichever one was selected. Selecting the star therefore shows its pair with the planet that pulls it most.
  - Moons: the star can pull a moon harder than its planet does, and the pair would then be moon and star. Test with generated moons; if it happens in practice, fix the choice of attractor for Object Info as well, not only here.
  - Avoid flicker when two attractors are nearly equal: switch only when the new one stays stronger for a moment.
- L1, L2, L3: on the line through both bodies, found numerically from their masses and distance. L4, L5: the corners of equal-sided triangles, 60 degrees ahead and behind.
- Turning direction of the orbit decides which corner is L4 (ahead) and which is L5.
- Put the maths in its own file without drawing, so unit tests can check it.
- New layer in `src/visualization.cpp`, with an Options checkbox, `SET layer_lagrange` and a saved setting, like the others.

### Points-based approach (user suggestion, preferred to try first)

> "would it be possible to calculate the l-points via a similar method as currently done with the gravity vectors? a points based approach instead of an objects based approach?"

1. Pick the pair as above. It sets the centre (centre of mass) and the rotation speed (from their relative position and velocity).
2. Sample a grid like the Gravity Vectors layer: pull of **all** bodies, plus the centrifugal term of the rotating frame.
3. Cells where both components change sign can hold a zero point. Refine each with a few Newton steps, so markers do not jump between grid cells.
4. Label the points by position relative to the pair. Check them against the two-body formulas above, which stay as the reference in the unit tests.

Gains: includes disturbances from other bodies, and gives the contour lines nearly for free. Costs: points near a small planet can fall between grid cells, so L1 and L2 may need a finer grid there; other bodies near the pair create extra zero points that must be left out.

### Outcome: tried, two-body points kept (2026-12-28)

The points-based version was tried in a prototype: field of all bodies in the turning frame, started at the two-body points and refined with Newton steps (three ways of choosing the turning speed). Light bodies were then dropped at both kinds of points, in 12 random arrangements each. Orbits until they had left, average of L1..L5:

| Scene | Two-body points | Zero points of all bodies |
|---|---|---|
| Star and planet, 2 other planets | 0.6, 0.7, 1.6, 1.1, 1.3 | 0.4, 0.5, 1.0, 0.9, 1.1 |
| Star and light planet, 3 others | 0.4, 0.5, 0.5, 0.5, 0.5 | 0.3, 0.3, 0.4, 0.4, 0.3 |
| Planet and moon, star nearby | 0.6, 0.8, 3.6, 4.6, 5.4 | 0.4, 0.4, 0.7, 0.6, 0.5 |
| Star and planet that has a moon | 0.2, 0.3, 0.6, 1.2, 0.5 | 0.2, 0.3, 0.5, 0.9, 1.5 |

- The two-body points say better where things stay. L1 and L2 differ by about 1% of the distance or less, mostly too little to see. L3 to L5 of the disturbed field swing around by 5 to 60% of the distance, or do not exist: the pull there is so even that a small push moves the zero far, while a real body only feels the average.
- No grid: the places are known, so there is nothing to search for. It would be needed again for contour lines.
- The field of all bodies is still used, at the five points only: the more the others disturb there, compared with the pull of the pair, the more the marker fades.
- The points use the masses and distance, not the measured turning speed. On a circular orbit that is the same; on an eccentric one the five points keep their shape and grow and shrink with the distance. Speed gives the turning direction and the fading.

### Moons and their attractor

- Generated systems (16 of them) and the scene files: the planet pulls its moon 5 to 13 times harder than the star, so the pair was always right.
- Hand-made moons of light planets (below about 1/1000 of the star, or far out): the star pulls harder and the moon still stays for 10 orbits or more. So this does happen.
- Fixed in one place, `src/orbit_partner.h/.cpp`, used by Object Info (line, Roche ring, distance) and this layer: a body bound to a planet and within 0.6 of its Hill radius belongs to that planet. A new partner must stay stronger for half a second.
- Removed again (user, 2026-12-28): "Use the strongest pull only." The partner is the body that pulls hardest, also for moons. The half second stays.

## Look (user, 2026-12-28)

> "Lets make the indicator 'red crosses' 1px wide, a bit bigger than the current circle. The orientation should be relative to the objects"

> "L4 and l4 could be oriented a bit better, maybe one axis along the orbit, one axit towards the main object?"

At every point one arm lies towards the centre the pair turns around (practically the heavy body) and one along the orbit. This replaces the filled and hollow circles.

## Limits to show honestly

- Exact only for two bodies on near-circular orbits. Fade the markers when the orbit is eccentric or a third body disturbs strongly.
- L4 and L5 hold objects only when the heavy body is more than about 25 times the lighter one. L1, L2 and L3 never hold them for long. Show the difference, for example filled and hollow markers.

## First version (v1.5)

Markers and labels for L1 to L5 of the body selected in Object Info and its strongest attractor. Contour lines and showing every planet at once are left for later.

## Done when

- [x] Unit tests: net force in the rotating frame is zero at all five points
- [x] Simulation test: a light body placed at L4 stays near it for many orbits, one at L1 drifts away
- [ ] Pictures of a star and planet and of a planet and moon approved by the user
