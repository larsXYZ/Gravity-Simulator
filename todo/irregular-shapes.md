# Asteroids that are not round

Status: **IN_PROGRESS** (2026-12-29: "I'd like them to look like asteroids"), v1.5, with the looks of the composition step ([planet-composition.md](planet-composition.md)).

User (2026-12-28):
> "it would be nice for asteroids and other non circular objects to be non circular.."

Real bodies become round when they are heavy enough for their own gravity to shape them, so small ones are lumpy.

## Plan

- Drawing only: gravity, collisions, tides and radius stay those of a circle (no simulation change).
- Drawn in `body.frag` / `BodyRenderer`: an uneven outline from a number that belongs to the body (its id), so a body keeps its shape and no two look alike.
- Rounder with more mass: clearly lumpy when light, round before the mass of a small planet, without a sudden change when a body grows.
- Pieces of a torn or exploded body are light, so they become lumpy too.
- Light and shadow, heat colour, life and tidal stretching must follow the outline. Clean and simple, in line with the minimal look.

## Ask the user, with pictures

- From which mass a body is round, and how lumpy the smallest are
- Whether they turn slowly, or stand still

## Done when

- [ ] Same shape after saving and loading, and in every frame
- [ ] A dot from far away looks as today; no slowdown with 1000 bodies
- [ ] Simulation unchanged; the game without shaders still draws
- [ ] Pictures approved by the user
