# Heat effects on worlds

Status: **PLANNED for v1.5** (2026-12-28). The look of hot worlds is part of v1.5, see [v1.5-graphics.md](v1.5-graphics.md).

User (2026-12-28):
> "another thing ive been thinking about is how high heat should affect objects"
>
> "Lets split it up as you say. part in 1.5 part in 1.6"

## Today

Above 600 K a terrestrial world loses its atmosphere, and heat ends life. Nothing else happens, however hot a world gets.

## Scope (changes the simulation)

First guesses, to tune:

| Roughly | Rocky and terrestrial worlds | Gas giants |
|---|---|---|
| 600 K | Atmosphere leaves as a faint trail | Swells slightly |
| 1,500 K | Molten (look: v1.5) | Puffs up and starts leaking gas |
| 3,000 K | Boils: streams vapour, slowly loses mass | Strong stream away from the star, like a comet's tail |
| 6,000 K and up | Evaporates | Stripped down to a small rocky core |

- Reuse existing systems, as in [roche-rework.md](roche-rework.md): its "shed mass" step and the dust particles. There gravity gives the direction; here the stream leaves away from the heat source.
- In line with the user's preference for spectacle over hard realism.

## Watch out for

- Runaway loss: a smaller body holds less heat. Vapour must carry heat away.
- Fragments from breakups start at 3,500 to 6,000 K. Only sustained heat may cost mass, or they all evaporate.
- `incMass` refills fuel when a body changes type.
- Where evaporated mass goes: dust carries no mass, so decide whether it leaves the simulation.
- [temperature-model.md](temperature-model.md) (fast surface, slow climate) would suit this well, but is not required.

## How deadly (user decision, 2026-12-28)

> "disappear slowly enough that you get to watch it happen."

A planet too close to a star does disappear, as a visible process and never as a sudden pop. The end should be visible too: a last puff of dust, not a dot that vanishes.

Time from first boiling to gone, at normal speed (timestep 10, 60 fps), to tune:

- Close to the hottest blue stars: about 10 seconds, and never less.
- Close to cooler stars: up to about 60 seconds.

Why so fast: at 1x fuel burn a star of mass 4000 lives only about 20 s and one of 3500 about 34 s (worked out from the formulas, not measured, and before the fusion rate was halved: now twice as long), so a close planet should be gone before the star explodes. Star lifetimes stay as they are (user decision, 2026-12-28: "lets speed up the evaporation. the user can always tweak the timestep and fuel burn rate").

Evaporation runs on simulation time, so the timestep speeds up star and planet alike. `Fuel burn` changes only the star's lifetime.

## Done when

- [ ] Automatic tests: sustained heat costs mass, a brief peak does not, fresh fragments survive
- [ ] Evaporation takes the intended time, also for very hot and very small worlds (automatic test)
- [ ] A close planet of a mass 4000 star is gone before the star explodes, at 1x fuel burn (automatic test)
- [ ] A dying star strips its inner planets (scenario test)
- [ ] Worlds in generated systems keep their mass over a long run
- [ ] Before/after picture series approved by the user
