# Lagrange point visualizer

Status: **PLANNED** (2026-12-28). **Committed for v1.5**, after the foundation.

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

## Limits to show honestly

- Exact only for two bodies on near-circular orbits. Fade the markers when the orbit is eccentric or a third body disturbs strongly.
- L4 and L5 hold objects only when the heavy body is more than about 25 times the lighter one. L1, L2 and L3 never hold them for long. Show the difference, for example filled and hollow markers.

## First version (v1.5)

Markers and labels for L1 to L5 of the body selected in Object Info and its strongest attractor. Contour lines and showing every planet at once are left for later.

## Done when

- [ ] Unit tests: net force in the rotating frame is zero at all five points
- [ ] Simulation test: a light body placed at L4 stays near it for many orbits, one at L1 drifts away
- [ ] Pictures of a star and planet and of a planet and moon approved by the user
