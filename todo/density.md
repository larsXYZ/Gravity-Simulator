# Size of a world depends on what it is made of

Status: BUILT (2026-12-30), `v15/planets` 824d376. The user saw the sizes ("Perfect"). Gas-rich bodies keep their old size.
Plays out differently: habitable worlds around brown dwarfs are no longer oceans (they would be torn there); the Moon in Sol is larger than Mars.

User: "shouldnt the content of a planet impact the density?"; "a nice first version would be just a different size, i dont think thats too much".

- Only the radius of rocky and terrestrial bodies, asteroids included. Gas giants, brown dwarfs, stars and remnants stay as they are.
- Each ingredient has one density (relative to rock); the volumes of the shares are added up. Earth's mix keeps today's size (density 0.5).
  Start: rock 1, iron 3, gold 3, gems 1, carbon 0.8, sulphur 0.7, water 0.45, methane 0.35, gas as the giants have it.
  Iron world of mass 12: radius about 4.0 (today 4.6); ocean world about 5.
- One place: `CelestialBody::updateDensity`, and the same function in the generator, placement preview and predictor.
- What follows from the radius follows by itself (collisions, tides, Roche limit), no special rules. `swelling` keeps working.
- To check: size changes smoothly when the mix changes; generated systems lose no more worlds; Sol stays stable; old saves load;
  trailer shots with ice, gold, sea, methane and sulphur worlds.
- Then "A dense world made mostly of metal" is true and stays (`info-texts.md`).
