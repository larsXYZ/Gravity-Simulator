# Orbit layer

Status: **PLANNED** (2026-12-28). **Committed for v1.5.**

User request (2026-12-28):
> "Can we add another layer that visualizes the selected objects orbit? Would fit nicely along with Lagrange point visualizations?"
>
> "Make a todo task and schedule it for 1.5"

## What it shows

- The orbit of the body selected in Object Info around its partner (the same pair as the Lagrange points, `ObjectInfo::getPartnerId()`), as a thin, quiet line that moves with the pair.
- Nothing without a selection or partner. Closing the panel removes it, the layer stays on.
- The path as if only those two bodies existed, from their present positions and speeds: a closed ellipse, or an open curve when the body flies past or escapes.
- Both turn around their common centre. The partner's own small path is drawn fainter, which matters for double stars.

## How

- Maths in its own file without drawing, like `src/lagrange.h`, with unit tests.
- New layer in `src/visualization.cpp` with an Options checkbox, F12, `layer_orbit`, saved setting and save files, like the others. Drawn under the Lagrange points. The Options menu grows by one row.
- Display only: nothing in the simulation changes.
- A first version is on branch `v15/orbit-wip`. It builds, but is untested, unreviewed and made before the Roche rework.

## Done when

- [ ] Unit tests: circle, ellipse, almost straight fall, escape; the body itself lies on the line
- [ ] Simulation test: after part of an orbit the body is still on the line drawn at the start
- [ ] Looks right for star and planet, planet and moon, two equal stars, a fly-by, and very long orbits, near and far
- [ ] Pictures approved by the user
