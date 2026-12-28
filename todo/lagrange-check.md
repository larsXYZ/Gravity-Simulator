# Are the Lagrange points right?

Status: **READY_NEXT** (2026-12-29), v1.5. A report, no changes. Starts as soon as one of the three running agents is done.

User (2026-12-29):
> "Id like you to note down a todo that we need to verify that the lagrange points actually are working in the simulation. a subagent shall run some experiments and report back with a report on the lagrange points simulation and whether the points we show actually are the mathematical lagrange points"

How they are made: [lagrange-points.md](lagrange-points.md), `src/lagrange.h/.cpp`, UDP `LAGRANGE`.

## Questions to answer

1. **Mathematics.** Are the five points shown the ones where gravity and the turning of the pair balance, by the game's own law of gravity (check its force law and any softening)? Worked out independently of `src/lagrange.cpp`, for mass ratios from 1:1 to 1:100,000 and for orbits that are not circular. Differences in units and in pixels.
2. **Simulation.** Does a nearly massless body, placed at rest in the turning frame on each point, behave as theory says?
   - L4 and L5: stays when the lighter body is under 1/25 of the pair (3.85 %), and leaves above it.
   - L1, L2, L3: leaves slowly; the time it takes to drift away compared with theory.
   - Also with a real planet and moon, a third body nearby, and heat and tides on.
3. **Steps.** What do timestep 1, 10, 30 and 50 and the `float` positions do to it?
4. **What is shown.** Do the crosses sit on the points while everything moves, or a frame behind? Do they fade when the points no longer mean anything? Does `stable` match what happens?

## Done when

- [ ] A report with numbers, a few clear pictures and a plain answer: right, or where it is wrong and by how much
- [ ] Faults found are listed as tasks, not fixed on the way
