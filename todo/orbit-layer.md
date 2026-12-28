# Orbit layer

Status: **DONE** (2026-12-28), for v1.5.

User request (2026-12-28):
> "Can we add another layer that visualizes the selected objects orbit? Would fit nicely along with Lagrange point visualizations?"
>
> "Make a todo task and schedule it for 1.5"

## What it shows

- The orbit of the body selected in Object Info around its partner (the same pair as the Lagrange points, `ObjectInfo::getPartnerId()`), as a thin, quiet line that moves with the pair.
- Nothing without a selection or partner. Closing the panel removes it, the layer stays on.
- The path as if only those two bodies existed, from their present positions and speeds: a closed ellipse, or an open curve when the body flies past or escapes.
- The path runs around the common centre of the two. Only the selected body's own path is drawn, and nothing when it is too small to see.

## How

- Maths in its own file without drawing, like `src/lagrange.h`, with unit tests.
- New layer in `src/visualization.cpp` with an Options checkbox, F12, `layer_orbit`, saved setting and save files, like the others. Drawn under the Lagrange points. The Options menu grows by one row.
- Display only: nothing in the simulation changes.
- The line is divided until it is smooth on screen, and only where it is in view, so a very long orbit is exact next to the body too.
- Drawn under the bodies.

## Done when

- [x] Unit tests: circle, ellipse, almost straight fall, escape; the body itself lies on the line
- [x] Simulation test: after part of an orbit the body is still on the line drawn at the start
- [x] Looks right for star and planet, planet and moon, two equal stars, a fly-by, and very long orbits, near and far
- [x] Pictures approved by the user

## Change (user, 2026-12-28)

The partner's own path is removed ("Remove 7"): only the orbit of the selected body is drawn.

- [x] Only the selected body's own path, also when that is the heavy body (tests)
- [x] Pictures approved by the user

The pair (user, 2026-12-28): "Use the strongest pull only." No special rule for moons, in Object Info and all three layers.
