# Improved "Generate system" tool (H key)

Status: **Implemented & committed** (v1.4, on `feature/v1.4`) — built and runtime/numerically verified; notes below are the original implementation report (line numbers are historical).
Entry point: `GenerateSystemFunction` (`src/user_functions.cpp:850-944`) → `Space::generateStableSystem()` (`src/space.cpp:1207-1296`).

## Implementation result (2026-12-27)

- Shared analytic plan `Space::StableSystemPlan` / `Space::planStableSystem(...)` + `generatedStarModel` so drag preview and generation share fitted star mass/goldilocks/habitable orbit without consuming RNG.
- Star shrunk in 0.7× steps until habitable orbit fits inside `0.4 × systemRadius` (min mass 600).
- Habitable orbit: `baseTarget = 298/(1+0.0008*300) ≈ 240.32 K` → `≈0.929*goldi.max_rad`; guaranteed TERRESTRIAL planet mass 16..clamp(0.035M,22,55), `atmoPot=atmoCur=300`, `temp=298 K` → supported biomass ≈ 95,000, no orbit jitter.
- Stability: mutual Hill-radius spacing (`K=4.2`), slots filled alternately inward/outward, planet count capped by available stable slots; speed `sqrt(G*(M_star+m_planet)/r)`; star gets recoil velocity to keep barycentre at rest; outer orbit limit `max(1.25*systemRadius, 1.05*habitableOrbit)` fixes reversed-clamp bug.
- Moons: habitable planet always gets one (`mass 0.25–1.2`); other planets ≥1.2 mass get 55% chance; moon orbit 0.18–0.28 × parent Hill radius, clamped ≥2.8×(r_p+r_m), skipped if >0.30×Hill; relative circular velocity.
- Asteroid belt: 24 small `ROCKY` bodies (`mass 0.005–0.03`, displayed "Asteroid") beyond outermost planet, clearing by 3.5×Hill and avoiding low-order resonances; 120 visual dust particles per system in the belt (lifetime 10× `DUST_LIFESPAN`, capped by `MAX_N_DUST_PARTICLES`).
- UX: preview shows fitted star mass, actual planet count, mentions habitable world/moons/asteroids; hint text updated (auto-sized TextArea).
- Files: `src/space.h` (`StableSystemPlan`, `planStableSystem`), `src/space.cpp` (`generatedStarModel`, new `planStableSystem`/`generateStableSystem`), `src/user_functions.cpp` (GenerateSystemFunction).
- Verification: Monte Carlo 120/120 planet-only runs pass 60,000 steps; full-system harness 10 radii × 2 seeds, 30,000 steps: 0 planet/moon losses, asteroid survival 75–100%; Debug runtime drag ~950: star+3 planets+2 moons+24 asteroids+120 dust=30 bodies; habitable planet reaches life level 5 by ~5,200 updates; 10,200 updates still 30 bodies/120 particles. No commit made.
- Caveats: belt can lie outside dragged circle for small drags; planet count is a ceiling (small drags may get 2 planets); occasional asteroid–asteroid merges over very long runs; small moons around small planets display as "Asteroid" (type stays `ROCKY`); RNG draw order changed vs old generator (still seeded/deterministic).

## Goals

1. **Habitable world guarantee**: at least one generated planet must sit in the habitable zone and be able to support life (ideally evolve quickly).
2. **More stable systems**: long-term stable orbits, no immediate ejections/collisions, sensible spacing.
3. **Moons**: 1–2 natural satellites around suitable planets, on stable orbits inside the parent's Hill sphere.
4. **Asteroid field**: small rocky bodies ("Asteroid" display name = `ROCKY` with mass < `ROCKYLIMIT * 0.4` = 6) on near-circular star orbits, optionally plus visual dust particles via `Space::addParticle`/particle container.
5. Update the tool explainer/preview text if appropriate (the TextArea now auto-sizes to wrapped text, commit `c323a55`).

## Current implementation & known bugs (from investigation)

- Tool params: `starMass = clamp(MASS_MULTIPLIER * cbrt(rad), GASGIANTLIMIT, STARLIMIT*0.9)` = `clamp(130*rad^(1/3), 600, 3600)`; `numPlanets = clamp(int(log2(max(rad,1))*0.4), 1, 6)`.
- Star shrink loop: tries `bestMass *= 0.7` up to 10 times until probe `goldi.max_rad < systemRadius*0.7`; clamps to `GASGIANTLIMIT` (600) so all generated stars are `STAR`.
- Orbit builder: `innerEdge = max(3*starRadius, 0.3*goldi.min_rad)`, `outerEdge = systemRadius`, `goldiCenter = clamp((min+max)/2, innerEdge, outerEdge)`, `logRatio = ln(outerEdge/innerEdge)/max(numPlanets+1, 2)`.
- **Bug 1:** orbit list starts at `goldiOrbit = goldi.max_rad` (outer edge, ~223 K) while fill loops start from `goldiCenter`; ±10% jitter puts the "goldilocks" planet at 203–248 K where `supportedBiomass` is 0 or tiny.
- **Bug 2:** greenhouse ignored in placement; planet `atmoPot` is random 0..600; without atmosphere even 298 K gives max supportedBiomass 263 (genesis possible but never evolves past level 1).
- **Bug 3:** small drag radii: if `innerEdge > outerEdge` (systemRadius < ~126 for star mass 600) bounds of `std::clamp` are reversed and `logRatio` is negative → nonsense orbits. For `rad < ~574` the goldilocks zone doesn't fit inside `0.7*rad`.
- Planets: circular speed `sqrt(G*bestMass/orbitRadius)`, random angle; mass rules: goldi planet `uniform(15,100)`, others t<0.4 `1..10`, t<0.7 `5..60`, else `1..8`.
- Initial temp: `fusionEnergy()/(r²*SBconst) + starThermalOutput/max(orbitRadius,1)*tempConstTwo/SBconst` (no greenhouse).
- Star is placed at rest; `set_ambient_temperature(star)` includes radiation from any pre-existing nearby emitters (guarantee assumes isolated spawn).

## Life / habitability rules (current code)

- Type from mass: `ROCKY <15`, `TERRESTRIAL <100`, `GASGIANT <400`, `BROWNDWARF <600`, `STAR >=600`. Radius = `cbrt(mass)/0.5` for rocky/terrestrial.
- Atmosphere: only `TERRESTRIAL`; if `200 < T < 600`: `atmoCur += t*0.05` capped at `atmoPot`; else decays at `t*0.1`. `ROCKY` forces 0.
- **Life restricted to `TERRESTRIAL` only** (recent uncommitted fix): `supportedBiomass = max(0, 100000 / (1 + 0.003*(T-298)^2 + 0.0002*(atmoCur-300)^2) - 5000)`.
- `Life::update` (`src/Life.cpp:80-154`): genesis roll `random(0..2,000,000) < supportedBM` per update; evolution to level 2+ needs `supportedBM > 900*level` (max level 5 via evolution; level 6 requires colony ship); devolve if `supportedBM < 450*(level-1)`; 0 resets.
- Constants (`src/CONSTANTS.h`): `G=0.00667`, `SBconst=0.00007`, `tempConstTwo=0.018`, `greenHouseEffectMult=0.0008`, `maxAtmo=600`, `LIFE_PREFERRED_TEMP=298`, `LIFE_PREFERRED_ATMO=300`, temp/atmo multipliers 0.003/0.0002, goldilocks temps 323.15/223.15 K.
- Heat: star output `E = giveThermalEnergy(1) = SBconst*R²*T_star`; absorbed `t*tempConstTwo*r_p²*E/dist*(1+0.0008*atmoCur)`; cool `t*SBconst*r_p²*T`. Equilibrium `T_eq = tempConstTwo*R_star²*T_star/dist*(1+0.0008*atmoCur)`. `getGoldilockInfo()`: `min_rad = C/323.15`, `max_rad = C/223.15`, `C = tempConstTwo*R²*T` (no greenhouse).

## Recommended habitable-planet recipe

- `desiredAtmo = LIFE_PREFERRED_ATMO` (300); greenhouse factor `1 + 0.0008*300 = 1.24`; `baseTarget = 298/1.24 ≈ 240.3 K`.
- `habitableOrbit = C / baseTarget ≈ 1.345*goldi.min_rad ≈ 0.929*goldi.max_rad` (inside the goldilocks ring).
- Seed orbit list at `habitableOrbit`, fill other orbits inward/outward with uniform log spacing from it.
- Guaranteed planet: mass ~20–80 (`TERRESTRIAL`), no ±10% orbit jitter (or clamp to band and recompute temp), `atmoPot = 300`, `atmoCur = 300`, `T = baseTemp*(1+0.0008*300) ≈ 298 K` → `supportedBiomass ≈ 95,000`, rapid genesis/evolution.
- Check exact setter names in `src/sim_objects/celestial_body.h` (`setAtmospherePotensial`, `setAtmosphere`, `setTemp`, etc.).

## Moons & asteroid field notes

- All bodies are planets in the same N-body `planets` vector; a moon = small planet with position/velocity relative to parent (`r_moon` inside Hill sphere `r_Hill ≈ a*cbrt(m_p/(3*M_star))`, well above planet radius/Roche limit; velocity = parent velocity + `sqrt(G*(m_parent+m_moon)/r_moon)` tangential).
- Consider parent orbital speed `sqrt(G*(M_star + m_planet)/a)` for stability.
- Asteroid belt: modest count (e.g. 40–100) of small `ROCKY` bodies (mass ~0.05–1.5 → displayed as "Asteroid"), placed in a belt radius range separated from planet orbits (between or outside planets), near-circular star orbits with slight scatter. Watch O(N²) gravity cost; `Space::update` parallelizes with OpenMP when N > 50. Dust particles are non-gravitating/transient visual particles (`addParticle`, `MAX_N_DUST_PARTICLES`).
- Determinism: all randomness via `uniform_random`/`simrng` (adding draws shifts later random stream).

## Verification expectations

- Build; launch Debug exe, generate a system (H + drag), observe over many steps: at least one terrestrial world near 298 K with high supportedBiomass, life evolves; no body escapes/falls into star/collides quickly; moons stay bound; asteroid belt remains in its ring; FPS reasonable.
- No test-only code left in final diff; no commit unless asked.
