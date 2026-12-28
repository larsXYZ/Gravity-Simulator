# Roche limit: sudden jump, and smooth stretching

Status: **IN_PROGRESS** (2026-12-28), v1.5. Follows [roche-rework.md](roche-rework.md).

User (2026-12-28):
> "It seems something is wrong with the roche limit sim.. When an object flies towards the roche limit, the limit suddenly becomes much smaller..."
> "i see that the "stretch state" of the planets can change very fast. we should probably save it as a state of the object so transitions between stretch states are smooth and take time"

The user's scene (star 2518, gas giant of mass 100 in the shedding zone) and two pictures are in `roche_bug/` in the main checkout, not committed.
First guess, to be checked: 100 is a type limit. The planet sheds a little, becomes a denser type, its radius drops at once and the limit with it.

## Done when

- [ ] Cause of the jump shown with numbers (mass, type, radius, limits per step)
- [ ] The limit changes gradually while a body sheds, with a test that fails without the fix
- [ ] The stretch is a state of the body: it follows the tide over time, whatever the timestep, and is saved with the scene
- [ ] Mass and momentum still conserved, same seed gives the same result
- [ ] The user is told what plays out differently
