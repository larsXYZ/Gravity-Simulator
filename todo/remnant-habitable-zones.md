# Slower remnant cooling + habitable zones around pulsars / white dwarfs

Status: **Implemented & committed** (`8fd5a9d` on `feature/v1.4`, 2026-12-27; ring-rendering part reverted — see below) — single-temperature fix: WD/NS radiative cooling divided by `REMNANT_COOLING_SLOWDOWN = 400` (no floor, ~18-22 h tau at 1x), UDP ADD force-seeds remnant temperatures, temperature-layer habitable band aligned to 223.15–323.15 K. **Do NOT restore goldilocks ring rendering in Object Info / placement preview — the Habitability layer (F10) already visualizes habitable distance; user explicitly rejected the rings.** Companion deeper layered-model design (not implemented) is in [temperature-model.md](temperature-model.md).
Problem: surviving planets on close orbits around a stellar remnant cool/freeze far too quickly; white dwarfs and neutron stars/pulsars should cool slowly (like reality) and keep a habitable zone.

## Current model findings

- Remnants: `WHITEDWARF` (mass 0.6×progenitor, 360–1500 after Chandrasekhar), `NEUTRONSTAR` (0.2×, 573–660; subtypes PULSAR 35% / MAGNETAR 20% / NONE 45% are visual-only), `BLACKHOLE` (0.4×, 1320–1600; currently left with star-like temp ~4700 K and `emitsHeat()` true but negligible luminosity).
- Initial temps: `INITIAL_TEMP_WHITEDWARF = 25000 K`, `INITIAL_TEMP_NEUTRONSTAR = 500000 K`.
- Radius: WD `cbrt(m)/0.9` → 7.9–13.2; NS `cbrt(m)/1.0` → 8.3–14.9; BH `0.004453*m`. `tCapacity` always 1.
- `fusionEnergy()` = 0 for all remnants; `giveThermalEnergy(t) = t * SBconst * r² * T`.
- Cooling: `coolDown` subtracts `t * SBconst * r² * T` → exponential `T(t)=T0*exp(-t/τ)` with `τ = m/(SBconst*r²)` sim time units. At 1x (timestep 10, 60 fps = 600 sim units/s):
  - WD600: r≈9.37, τ≈97.6k sim ≈ **163 s** (2.7 min) wall
  - WD1500: τ≈132.5k ≈ 221 s
  - NS600: r≈8.43, τ≈120.5k ≈ **201 s**
- `heat_enabled=false` freezes all temps; `fuel_burn_rate` doesn't affect cooling; timestep only scales wall-clock.
- Planet equilibrium: `T_eq = tempConstTwo * r_rem² * T_rem / dist * (1 + 0.0008*atmo)`; planet time constant ~15–28 s at 1x, so it tracks remnant cooling directly.
- A planet at the initial life-optimal orbit (T_eq 298 K, atmo 300, supportedBiomass ≈95k) drops below the natural-life band (needs T ≈ 218–378 K; < ~218 K ⇒ supportedBiomass 0 ⇒ level ≤5 life dies next update) within ~60–90 s for a WD/NS. Remnant HZ (`getGoldilockInfo`: `tempConstTwo*r²*T / {323.15, 223.15}`) shrinks inside the Roche radius (≈46–67 units) after ~2–6 min, leaving no reachable habitable zone at all.
- Habitable-zone rings are only drawn when `fusionEnergy() > 0` (`object_info.cpp:411,458`, `user_functions.cpp:500`), so remnants never show their green zone. `generateStableSystem` never creates remnants (only from star death / UDP / mergers). At stellar lifetimes (star 600 burns out in ~9.6 min at 1x), old cooling τ swallowed all post-death gameplay.

## Recommended fix

### A. Slow remnant cooling (`CelestialBody::coolDown`, `src/sim_objects/celestial_body.cpp:273-281`)
Add constants in `CONSTANTS.h`:
```cpp
const double REMNANT_COOLING_SLOWDOWN_WHITEDWARF   = 50.0;
const double REMNANT_COOLING_SLOWDOWN_NEUTRONSTAR  = 50.0;
const double REMNANT_MIN_TEMP_FRACTION_WHITEDWARF  = 0.80;
const double REMNANT_MIN_TEMP_FRACTION_NEUTRONSTAR = 0.80;
```
In `coolDown`: divide the cooling term by per-type slowdown and clamp temp to `initialTemp * minTempFraction` floor (only for WD/NS; leave STAR, BROWN DWARF, BLACK HOLE, planets untouched). Keep `giveThermalEnergy` unchanged so planet equilibrium / goldilocks stay consistent. No RNG/save format change. (Alternative: raise `tCapacity` per remnant type, but must set before every `setTemp` path incl. death, Chandrasekhar, loadState, incMass — higher risk.)

Why floor 0.8: planet temp at floor scales to `0.8 × 298 = 238 K`, still inside life band (supportedBiomass ≈3,500, level-5 civ survives); HZ stays outside Roche for all WD/NS masses. Floor 0.5 would leave planets at ~149 K → extinction. With F=50, τ_eff ≈ 2–3 h at 1x; reaches floor in ~30–40 min at 1x (~6–8 min at max timestep 50), then stable forever.

Before/after (WD600, planet at d=164.4, atmo 300):
| time @1x | before T_rem / planet | before life? | after T_rem / planet | after supportedBM |
|---|---|---|---|---|
| 0 | 25,000 / 298 | yes 95k | 25,000 / 298 | 95,000 |
| 60 s | 17,288 / 206 | **no** | 24,580 / 293 | ~80k |
| 180 s | 8,267 / 99 | no | 23,753 / 283 | ~57k |
| 600 s | 625 / 7 | no | 23,222 / 277 | ~38k |
| 1800 s | 0.2 / 0 | no | 20,037 / 239 | 3,695 |
| ≥3600 s | 0 / 0 | no | 20,000 / 238 | 3,579 (stable) |

### B. Habitable zones for remnants
- Show green goldilocks ring for WD/NS (e.g. change `fusionEnergy() > 0` guards to include `WHITEDWARF`/`NEUTRONSTAR`, exclude `BLACKHOLE`; include in placement preview too). Optionally fix legend cold-band constant mismatch (`kHabitableColdK=273.15` vs `outer_goldi_temp=223.15`).
- Pulsar/magnetar automatically benefit via NS cooling since subtypes are visual-only. If subtype-specific luminosity is wanted, add a single `thermalEmissivity()` used consistently by `giveThermalEnergy` and `getGoldilockInfo`.
- Note: planet surviving at progenitor's habitable orbit is ~4–23× farther out than the remnant's HZ; the real fix is keeping the remnant's own HZ stable/visible, not matching progenitor orbits.

### C. Pitfalls / interactions
- Level 6/7 tech colonies ignore natural supportedBiomass (tech floor), so test natural extinction with level ≤5 life.
- Planet atmosphere decays below 200 K / above 600 K; floor 0.8 keeps planet at 238 K (>200) so atmosphere holds.
- Roche limit for compact remnants: distance < `3*(r_planet+r_remnant)` with mass ratio <0.3 disintegrates; floor keeps HZ outside Roche.
- Save/load: temp/subtype already saved; no new fields needed with coolDown approach.
- Verification: UDP scenario with WD600/NS600 + terrestrial at life orbit, `SET fuel_burn 0`, `STEP 3600/36000/108000`; check temps/life; test `heat 0`, DUMP/LOAD, UDP `ADD ... WHITEDWARF/NEUTRONSTAR PULSAR/BLACKHOLE`.
