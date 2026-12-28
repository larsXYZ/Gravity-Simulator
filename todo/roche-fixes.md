# Roche limit: sudden jump, and smooth stretching

Status: **DONE** (2026-12-28), v1.5, except the gap at breakup (last section). Follows [roche-rework.md](roche-rework.md).

User (2026-12-28):
> "It seems something is wrong with the roche limit sim.. When an object flies towards the roche limit, the limit suddenly becomes much smaller..."
> "i see that the "stretch state" of the planets can change very fast. we should probably save it as a state of the object so transitions between stretch states are smooth and take time"

The user's scene (star 2518, gas giant of mass 100 in the shedding zone) and two pictures are in `roche_bug/` in the main checkout, not committed.

## Cause (measured on the user's scene, timestep 10)

| Step | Type | Mass | Radius | Shedding | Breakup | Distance |
|---|---|---|---|---|---|---|
| 62 | Gas giant | 100.00 | 15.47 | 204 | 159 | 204 |
| 63 | Terrestrial | 99.97 | 9.28 | 122 | 95 | 203 |

The limit is k x cbrt(heavy mass) / density of the victim, and the density changes at the type limits: at 100 from 0.3 to 0.5 (limit x 0.60), at 400 from 0.25 to 0.3 (x 0.83), at 600 from 0.2 to 0.25 (x 0.80, more for a dying giant star). Rocky and terrestrial are the same.

## Solution

- A body that sheds keeps its density through a type limit, so its limits stay. When it no longer sheds it shrinks to its normal size within about 1500 time units (2.5 s at timestep 10).
- The shape follows the tide within about 100 time units and turns along with the orbit.
- Bodies that do not shed keep the sizes they had.

## Done when

- [x] Cause of the jump shown with numbers (mass, type, radius, limits per step)
- [x] The limit changes gradually while a body sheds, with a test that fails without the fix
- [x] The stretch is a state of the body: it follows the tide over time, whatever the timestep, and is saved with the scene
- [x] Mass and momentum still conserved, same seed gives the same result
- [x] The user is told what plays out differently

## Gap at breakup (user, 2026-12-28)

> "In the final image here i see a gap between the particles and the body.. why the hard gap? It looks bad"

Cause (from the code): `addStream` stops the moment the body bursts, and its dust keeps moving away from the two tips. `disintegratePlanet` then puts the pieces and their dust in a new cloud along the *path*, not along the *stretched shape*, so nothing joins the cloud to the streams.

- [ ] The debris takes over the stretched shape, reaches into both streams, and thins out evenly; its dust near the tips moves with the stream
- [ ] Only dust changes: pieces, mass and momentum as before
- [ ] No gap in a picture series around the breakup: the user's scene, a small moon, a black hole, timestep 1 and 10
- [ ] Approved by the user

Pieces too (user, 2026-12-28), a wanted change to the simulation:
> "in my mind it would be logical that the disintegrating pieces are torn apart the same direction as the particles.."

- [ ] Pieces start in the stretched shape, from tip to tip, and move apart like the dust; mass and momentum kept
- [ ] They still become an arc and a ring; share swallowed or escaping compared with before
