# Holistic temperature model: slow interiors, fast climates, no hard floor

Status: **design proposal, not implemented** (investigation only). Note: [remnant-habitable-zones.md](remnant-habitable-zones.md) was implemented in simplified form (`8fd5a9d`: 400x slow remnant cooling with no floor + visible HZ rings, still single-temperature); this layered core/surface/climate proposal remains future work.
Companion to `todo/remnant-habitable-zones.md`. That note proposed a 50x cooling slowdown plus an
80%-of-initial floor. This note explains why the floor is the wrong tool and proposes a layered model
that makes remnant cooling slow *without* a floor while making worlds/biospheres recover quickly.

## TL;DR (recommended model)

Use **two active thermal degrees of freedom per body**, drawn from three named layers:

| Layer | Used by | What it is | Time constant at 1x |
|---|---|---|---|
| **Core / interior** `T_core` | STAR, BROWNDWARF, WHITEDWARF, NEUTRONSTAR | slow reservoir whose temperature drives luminosity / HZ | remnant: **18-25 h**; star: fusion-held (unchanged) |
| **Surface skin** `T_surface` | ROCKY, TERRESTRIAL, GASGIANT | thin fast ground/ocean skin; absorbs flux + damage; drives thermal visuals | fast mode **0.7-1.2 s** (m=16-100) |
| **Atmosphere / climate** `T_climate` | ROCKY, TERRESTRIAL, GASGIANT | atmosphere + ocean/mixed layer + biosphere; drives life, atmosphere, Info primary temp | slow mode **28-51 s** at 300 kPa; **10-18 s** at 0 kPa; **46-84 s** at 600 kPa |

- Remnants cool by a real exponential with a large interior heat capacity (`400 x` current), no floor:
  WD600 tau = 18.1 h, NS600 tau = 22.3 h at 1x. Their HZ shrinks slowly for hours.
- A world's **surface skin** takes impact heat instantly (visible flash, ~1 s), while the **climate
  box** is buffered by atmosphere/ocean heat capacity and drives life. A collision that would have
  been a +100 K shock in the old single-temperature model becomes roughly +50 K climate, still regrows
  biosphere in ~1 min.
- `getTemp()` keeps its old public meaning ("the temperature the game is about"): **core** for
  emitters, **climate** for worlds. A planet in an old save/scenario (`temp: 298`) loads as climate
  298 K, surface 335 K.

## 1. Current model: verified facts and why it fails

Relevant code:

- `src/sim_objects/SimObject.h:15-16,29-35,42-51,60-69` - one scalar `tEnergy`, `tCapacity = 1`,
  `getTemp() = tEnergy/(mass*tCapacity)`, finite/zero-mass guard, clamp `[0, MAX_TEMP]`.
- `src/sim_objects/celestial_body.cpp:273-281` - `coolDown(t)`: `tEnergy -= t*SBconst*r^2*T; tEnergy += t*fusionEnergy(); clamp`.
- `celestial_body.cpp:283-287` - `absorbHeat(e)`: `tEnergy += e*(1 + 0.0008*atmoCur)`.
- `celestial_body.cpp:289-292` - `giveThermalEnergy(t) = t*SBconst*r^2*T`.
- `space.cpp:606-620,706-710,768-770` - every emitter contributes power
  `tempConstTwo * r_i^2 * E_j / max(dist,1)`, `E_j = SBconst*r_j^2*T_j`; `absorbHeat` receives
  `accumulatedHeat * timestep` in phase 3; `update_planet_sim` then calls `coolDown`, `setColor`,
  `updateAtmosphere`, `updateLife` (`space.cpp:893-894`, `celestial_body.cpp:299-322`).
- `celestial_body.cpp:898-924` - atmosphere grows `0.05/unit` when `200 < T < 600`, decays
  `0.1/unit` otherwise; greenhouse `1 + 0.0008*atmoCur` (max 1.48).
- `celestial_body.cpp:926-954`; `Life.cpp:80-154` - `supportedBiomass = 100000/(1 + 0.003*(T-298)^2
  + 0.0002*(atmo-300)^2) - 5000`, clamped >= 0. Natural life needs `S > 0` (T approx 218-378 K at
  atmo 300). Below level 6, `S == 0` sets level 0 and biomass 0 in that update; level 5 devolves as
  soon as `S < 1800` (`T` approx 230-366 K). Level 6/7 use `TECH_COLONY_SUPPORT_FLOOR = 2000`.
- `celestial_body.cpp:1000-1005` - `getGoldilockInfo` uses `tempConstTwo*r^2*T / {323.15, 223.15}`
  (no greenhouse). `space.cpp:52-70,1430-1460` - `generatedStarModel` places the habitable world at
  base temperature `298/(1+0.0008*300) = 240.32 K`, so climate equilibrium is 298 K.
- `celestial_body.cpp:388-394` - `initializeRemnantTemperature` only sets WD/NS initial temp if
  current temp `< 1 K`; UDP `ADD ... WHITEDWARF` with mass >= 600 constructs a star-like temp first
  (`udp_server.cpp:184-195`), so that path can skip the initial remnant temperature today.
- `object_info.cpp:329,411,458` - one Temperature line; HZ ring only when `fusionEnergy() > 0`.
  `user_functions.cpp:500` - placement preview ring only for `STAR`.
- `visualization.cpp:317-426` - Steady-State Temperature layer uses `giveThermalEnergy(1)` and shows
  a habitable band; `kHabitableColdK = 273.15` (`visualization.cpp:166`) does not match
  `outer_goldi_temp = 223.15` (`CONSTANTS.h:157`) despite the comment.
- `space.cpp:194-259,323-390` - saves only `"temp"`; load reads `"temp"` via `setTemp`.
  `scenarios/colonization_test.json` uses the old single-temp format.

Derived facts:

- **World thermal time constant (old):** `tau_world = m/(SBconst*r^2)` sim units; density 0.5 and
  `r = cbrt(m)/0.5` give `tau_world = r/(8*SBconst)`. At 1x (`timestep 10`, 60 fps = 600 sim units/s):
  **15.0 s** (m=16) to **27.6 s** (m=100). So ordinary world temperature is already "quick"; the
  remnant is the slow-vs-fast mismatch.
- **Emitter equilibrium (old):** `fusion = SBconst*r^2*T` -> star target unchanged. Worlds settle at
  `T_eq = tempConstTwo * r_rem^2 * T_rem / dist * (1 + 0.0008*atmo)`, independent of planet radius/mass.
- **Remnant tau (old, c_core = 1):** WD600 (mass 600, `r = 9.371`) `tau0 = 162.7 s`; NS600 (mass 600,
  `r = 8.434`) `tau0 = 200.8 s`; WD1500 `tau0 = 220.8 s`.
- **50x without a floor does not solve it:** at 1 h WD600 cools to 154.7 K (atmo 0, biosphere 0);
  NS600 to 208.5 K (S=0). The old 50x recommendation only worked because the 0.8 floor held the
  planet at 238.3 K forever (S=3559). Without the floor, decaying remnants eventually pass below the
  biosphere band. To keep a world alive for hours, the exponential time constant must be hours, not
  minutes.

## 2. Design requirements

1. Remnants/pulsars cool slowly for many gameplay hours at 1x, with no fake floor, and keep a slowly
   shrinking but reachable habitable zone. `T_rem(t) = T0*exp(-t/tau_core)` is acceptable.
2. Worlds respond quickly to changing flux and to damage; `supportedBiomass` rebounds in seconds to
   ~1 min after a disturbance, not in hours.
3. Separate **emitter luminosity** from **biosphere/atmosphere temperature**; optionally separate
   fast **radiative surface** from buffered **climate/atmosphere**.
4. Keep `getTemp()`, old saves/scenarios, UDP consumers and existing equilibrium/HZ formulas working.
5. Deterministic, cheap per update, safe at `MAX_TIMESTEP = 50`, no NaN/overflow paths.
6. Keep it understandable: a player/designer should be able to say "stars/remnants have a huge hot
   interior; planets have a thin hot surface and a thicker atmosphere/ocean that life lives in".

## 3. Candidate models

### A. Single scalar + per-type inertia (status-quo extension; not recommended)

Keep one temperature. For WD/NS, multiply heat capacity by `F` (or divide cooling by `F`); optionally
floor at `fraction*T_initial`.

- `dT/dt = fusion/C - (SB r^2/C) T`, `tau = F*m/(SB r^2)`.
- Pros: minimal diff, no save/UI change; planets keep current 15-28 s response.
- Cons: `F=50` is insufficient without floor (table in section 5); `F=400` is essentially our
  "core" for remnants but still one planetary temp. Any impact heat hits the biosphere temperature
  directly, so level-5 life dies above an old-equivalent `+67.6 K` jump. A floor is artificial and
  creates a permanently frozen remnant at 20,800 K (WD) / 400,000 K (NS) with a fixed HZ. Does not
  answer the atmosphere/surface question.

### B. Two temperatures: Core + Climate (no separate skin)

- Emitters: slow `T_core` as in section 4.
- Worlds: one `T_climate`; heat capacity depends on atmosphere, e.g.
  `C_world = m*(0.30 + 0.004*atmo) + m*0.55` so `tau_world` is 10-50 s; all absorbed flux, collision
  heat and radiation act on `T_climate`; life/atmo/visuals/Info all use it.
- Pros: only one extra field vs today; exact scalar ODE possible; fixes remnant cooling with no
  floor; a 1.5-2x atmosphere heat capacity already attenuates impacts somewhat (because the same
  energy raises a larger thermal mass) and gives quick recovery.
- Cons: "surface" is not separate from "atmosphere"; a collision instantly raises the same temp
  life sees (no hot-skin flash decoupled from climate), and thermal glow/visuals use the life temp.
  The atmosphere helps only through capacity, not through a separate fast skin. It solves ~80-90%
  of gameplay with fewer moving parts; it is the natural first implementation phase (section 9).

### C. Core + Surface skin + Atmosphere/Climate (recommended)

Three named layers, **two active temperatures per body**:

- Emitters: only `T_core` is active. Photosphere/surface/climate accessors return `T_core`; there is
  no useful "planet climate" on a star.
- Worlds: `T_surface` (thin fast skin) and `T_climate` (atmosphere + ocean/mixed layer + biosphere).
  `T_core` is inactive (no geothermal term); `getTemp()` is climate. `T_surface` is the radiative
  ground/ocean skin; it takes impact heat first and shows the flash; `T_climate` is buffered and
  drives life and `atmoCur`.

Pros: directly matches the user's "split atmo temp and surface temp" intuition plus the needed
emitter core split; no floor; fast surface flash with buffered biosphere; both surface and climate
are meaningful UI/layer values; atmo amount controls both greenhouse and buffering; exact 2x2
implicit solve is trivial and stable. Cons: one more field and call-site audit; save migration and
Info/legend work; tuning `K`, `C_a` (section 4). This is the recommended target.

**Why not split only surface vs atmosphere (without core)?** That would buffer life against impacts
but leave remnant cooling unchanged (the remnant is its own emitter). A core split is mandatory for
requirement 1. Once the core exists, the world side is best modeled with two boxes (skin + climate)
to get the buffer and visuals cleanly.

## 4. Recommended model (C) in detail

### 4.1 Layers and state

| Field | Meaning | Active on |
|---|---|---|
| `coreTemp` | interior/effective temperature; sets luminosity `L*T_core` and HZ | emitters |
| `surfaceTemp` | fast ground/ocean skin temperature; impact flash; thermal visuals | worlds |
| `climateTemp` | atmosphere/ocean/biosphere temperature; life support, atmosphere, Info primary | worlds |

Emitter predicate: `STAR`, `BROWNDWARF`, `WHITEDWARF`, `NEUTRONSTAR`. `BLACKHOLE` is non-thermal
(`giveThermalEnergy = 0`, no HZ; see section 6.6). Worlds: `ROCKY`, `TERRESTRIAL`, `GASGIANT`.

`L = SBconst * r^2` is the linear radiative conductance (same units as the old cooling formula).

### 4.2 Emitters: slow core, luminosity-driven

```
C_core = c_core(type) * m
dT_core/dt = (fusionEnergy() - L * T_core) / C_core
```

- `c_core`: `1.0` for STAR/BROWNDWARF (preserves the current star equilibrium; fusion pins
  `T_core = fusion/L`), `400.0` for WHITEDWARF and NEUTRONSTAR. No `fusionEnergy()` for remnants ->
  pure exponential decay `T_core(t) = T0*exp(-t/tau_core)`, `tau_core = c_core*m/(SBconst*r^2)`.
  `400` yields **WD600 18.1 h, WD1500 24.5 h, NS600 22.3 h, NS573-660 22-23 h** at 1x
  (half-lives 12.5-17 h). Tune in 300-500; this is a single constant, not per-object state.
- `BLACKHOLE`: no thermal core; not an emitter.
- Emission: `giveThermalEnergy(t) = t * L * T_core` for emitters (0 otherwise). This is what
  `Space::update`, `thermalEnergyAtPosition`, `visualization.cpp` temperature layer and
  `generatedStarModel` already consume.
- `getEmissionTemp() = T_core`; `getGoldilockInfo()` uses `T_core` (with the same 323.15/223.15
  constants). `getTemp()/getCoreTemp()/getSurfaceTemp()/getClimateTemp()` all return `T_core` for
  emitters, so star color, thermal shine, Info and old `temp` semantics are untouched.
- Star death/creation sets `T_core` to `INITIAL_TEMP_WHITEDWARF`/`INITIAL_TEMP_NEUTRONSTAR` (forced,
  not conditional on `< 1 K`). Giant-phase radius/fusion changes continue to move the equilibrium
  through the same ODE; with `c_core=1` and exact/implicit update the star behaves as before.

### 4.3 Worlds: surface skin + radiating climate/atmosphere

```
C_s = c_s * m                                  c_s = 0.35
C_a = m * (c_a0 + c_a1 * clamp(atmoCur, 0, maxAtmo))
                                                 c_a0 = 0.30, c_a1 = 0.0040 per kPa
k   = K_sa * L                                  K_sa = 8.0

C_s dT_surface/dt = Q_abs + Q_damage + k*(T_climate - T_surface)
C_a dT_climate/dt = k*(T_surface - T_climate) - L*T_climate
```

- `Q_abs`: external radiative power accumulated by `Space::update` (already includes
  `1 + greenHouseEffectMult*atmoCur` in `absorbHeat`; see below). Incoming starlight is deposited in
  the surface skin, then exchanged with the climate box. `Q_damage`: impacts, explosions, missiles
  via `increaseThermalEnergy`.
- **Only the climate box radiates to space** (`L*T_climate`). This is the standard greenhouse
  two-box abstraction: surface skin is warmer than the radiating atmosphere/ocean mixed layer; it
  transfers heat upward through `k`. Under constant absorbed power `Q_abs` the exact steady state is:

```
T_climate = Q_abs / L
T_surface = T_climate * (1 + L/k) = T_climate * (1 + 1/K_sa) = 1.125 * T_climate   (K_sa = 8)
```

  So climate equilibrium is **exactly the old equilibrium** (`Q_abs/L`); all existing habitable-orbit
  formulas (`generatedStarModel`, `set_ambient_temperature`, `thermalEnergyAtPosition`) remain
  valid. Surface is 12.5% hotter at steady state (298 K climate -> 335.25 K skin).
- **Heat capacities and timescales.** Two real eigenvalues: fast surface/climate exchange
  `tau_fast ~ (C_s/k)*tau0 = (0.044)*tau0 = 0.7-1.2 s` (m=16-100); slow climate mode
  `tau_climate ~ (C_a + C_s)/L = (0.65..3.05)*tau0`:

| atmoCur | C_a/(m) | (C_a+C_s)/(m) | tau_climate for m=20 (`tau0=16.2 s`) | m=100 (`tau0=27.6 s`) |
|---|---|---|---|---|
| 0 | 0.30 | 0.65 | 10.5 s | 18.0 s |
| 300 | 1.50 | 1.85 | 29.9 s | 51.1 s |
| 600 | 2.70 | 3.05 | 49.3 s | 84.3 s |

  `tau0 = m/L` is the old single-temperature time constant. Atmosphere is now a literal thermal
  buffer (thicker atmosphere = more buffer) as well as a greenhouse blanket.
- **Impulse response.** A damage impulse `E` added to the surface skin jumps `T_surface` by
  `E/C_s = 2.86` times the old single-temperature jump, but the skin exchanges with the climate box
  in ~1-3 s (and glows/flashes). `T_climate` rises by at most `E/(C_a+C_s) = 0.54` times the old jump
  (a bit less because some radiation leaves during exchange), then cools with `tau_climate`. This is
  the "quick recovery with buffered biosphere" behavior.
- **Atmosphere** uses `T_climate`: `if 200 < T_climate < 600 && atmoCur < atmoPot`, `atmoCur +=
  0.05*t`, else `atmoCur -= 0.1*t` (clamped >= 0). Growth 300 kPa takes 10 s at 1x; decay takes 5 s.
  When atmoCur changes, `C_a` changes (and greenhouse changes) immediately in the next step. This is
  a deliberate positive feedback near the 200/600 K edges; it is approximate (changing C_a does not
  exchange latent heat), which is fine for this game and documented as a simplification.
- **Life** uses `T_climate` and `atmoCur` in the unchanged `supportedBiomass` formula. Tech level
  6/7 floor unchanged. Natural biomass growth/shrink and genesis rules unchanged (`Life.cpp`), so
  supportedBiomass rebounds as soon as climate returns, biomass catches up with ~5.6 s growth
  time constant, and dead single-cell life can re-emerge randomly when `S > 0` (expected ~0.35 s at
  S=95k, ~18 s at S=1800). Level 5 survives an event only if `S` never drops below 1800; see
  section 5.3.

### 4.4 What reads which temperature

| Consumer | Uses | Why |
|---|---|---|
| `giveThermalEnergy`, `Space` heating loop, `thermalEnergyAtPosition`, temperature layer | emitter `T_core` (via `getEmissionTemp()`) | luminosity and ambient field |
| `getGoldilockInfo()`, HZ rings/preview | emitter `T_core` | HZ tied to emitted luminosity |
| `supportedBiomass`, `updateLife`, `updateAtmosphere` | world `T_climate` | biosphere/atmosphere live in the buffered box |
| `setColor` tint, `draw_gas_planet_atmosphere`, `draw_thermal_shine` for worlds, shrapnel/dust visual temp | world `T_surface`; emitters `T_core` | hot-skin flash and color |
| `getTemp()` (Info primary, system insight temp column, save `temp`, scenario, UDP existing) | emitters `T_core`; worlds `T_climate` | preserves "temperature of the world" semantics |
| `getSurfaceTemp()`, `getClimateTemp()`, `getCoreTemp()`, `getEmissionTemp()` | explicit layers | new diagnostics/UI/UDP |
| `collision()`, `increaseThermalEnergy` | emitters: `T_core`; worlds: `T_surface` | impact energy lands on skin, then exchanges; compact remnant core barely heats |
| `thermalEnergy()` | emitters `C_core*T_core`; worlds `C_s*T_surface + C_a*T_climate` | energy transfer in collisions |

`getTemp()` for `BLACKHOLE` returns 0 (non-thermal). `getGoldilockInfo()` is only meaningful for
emitters; expose `hasGoldilocksZone()` (STAR, BROWNDWARF, WHITEDWARF, NEUTRONSTAR; not BLACKHOLE).

### 4.5 Why no floor is needed and why this is physical enough

- A white dwarf / neutron star is modeled as a large hot interior with a luminosity proportional to
  its core temperature; its heat capacity is 400x the old toy value, so the same exponential law
  now has an hours-long time constant. There is no clamped minimum temperature: it keeps cooling,
  and the HZ genuinely evolves.
- A planet's biosphere sits in the atmosphere/ocean box, whose heat capacity is ~1.85x the old
  crust value at 300 kPa, not 400x. It therefore tracks the remnant's slow luminosity with a ~30 s
  lag, and after a disturbance it recovers in tens of seconds. The fast surface skin is only a thin
  radiative layer, so impact energy produces a visible transient without instantly sterilizing the
  climate box (unless the impact is truly sterilizing, e.g. the missile heat in section 5.3).
- The two time scales are decoupled by construction: **hours** live in emitter interiors, **seconds**
  live in world skins/climates.

## 5. Balance numbers

Reference setup unless stated: 1x (`timestep 10`, 60 fps), isolated WD600 (mass 600, `r=9.371`,
`T0=25000`) or NS600 (mass 600, `r=8.434`, `T0=500000`); terrestrial planet m=20, `r=5.429`,
atmoCur=atmoPot=300, initially climate=298 K, surface=335.25 K, life level 5, supportedBiomass
95000. Orbits are the **initial** life-optimal distance (old/current equilibrium 298 K):
WD600 `d=164.45`, orbital speed 0.15858; NS600 `d=2664.09`, speed 0.03940. Roche limit for this
planet: 44.4 (WD) / 41.6 (NS). Constants: `c_core(rem)=400`, `c_s=0.35`, `c_a0=0.30`,
`c_a1=0.0040`, `K_sa=8`. All values below are simulated with the discrete model (dt=10).

### 5.1 Slow remnant + world over time (recommended model)

WD600 (`tau_core = 18.1 h`):

| time @1x | T_core (K) | T_climate (K) | T_surface (K) | atmo | supportedBM | level 5 sustainable? |
|---|---|---|---|---|---|---|
| 0 | 25,000 | 298.00 | 335.25 | 300 | 95,000 | yes |
| 1 min | 24,977 | 297.76 | 334.97 | 300 | 94,983 | yes |
| 10 min | 24,771 | 295.31 | 332.21 | 300 | 92,872 | yes |
| 1 h | 23,654 | 282.00 | 317.24 | 300 | 51,565 | yes |
| 4 h | 20,037 | 238.87 | 268.72 | 300 | 3,704 | yes (barely) |
| 8 h | 16,059 | 154.40 | 173.69 | 0 | 0 | no (frozen) |

NS600 (`tau_core = 22.3 h`):

| time @1x | T_core (K) | T_climate (K) | T_surface (K) | atmo | supportedBM | level 5 sustainable? |
|---|---|---|---|---|---|---|
| 0 | 500,000 | 298.00 | 335.25 | 300 | 95,000 | yes |
| 1 min | 499,627 | 297.79 | 335.01 | 300 | 94,987 | yes |
| 10 min | 496,279 | 295.80 | 332.76 | 300 | 93,568 | yes |
| 1 h | 478,086 | 284.96 | 320.56 | 300 | 61,206 | yes |
| 4 h | 417,941 | 249.11 | 280.24 | 300 | 7,238 | yes |
| 8 h | 349,350 | 208.22 | 234.24 | 300 | 0 | no (below 218 K threshold) |

- Level-5 threshold is `S >= 1800` (T approx 230-366 K at atmo 300); natural life threshold is `S > 0`
  (approx 218-378 K). At 8 h NS is 208 K so `S=0` and life level 0, even though atmosphere has not
  yet decayed (it holds while `200 < T < 600`); WD crosses 200 K earlier, atmosphere then decays fast
  and adds greenhouse loss.
- HZ (`getGoldilockInfo`, inner-outer) stays well outside Roche during the whole biosphere lifetime:

| time | WD600 HZ | NS600 HZ | WD/NS Roche (m=20) |
|---|---|---|---|
| 0 | 122-177 | 1980-2867 | 44.4 / 41.6 |
| 10 min | 121-175 | 1967-2848 | " |
| 1 h | 116-168 | 1894-2743 | " |
| 4 h | 98-142 | 1656-2398 | " |
| 8 h | 79-114 | 1384-2005 | " |

  WD HZ touches Roche only around ~25 h (factor 0.25); NS HZ stays outside Roche much longer, but
  the world freezes first. This is the desired "slowly evolving HZ, no fake floor". At 1h the WD
  HZ shrinks only ~5% and the world is at 282 K with 52k supported biomass.

### 5.2 Comparison at 1 h (and 1 min/10 min) against old and 50x proposals

Planet is at the same initial orbit; all models start at 298 K, atmo 300, S=95,000.

| Model, WD600 | 1 min | 10 min | 1 h | 4 h | Notes |
|---|---|---|---|---|---|
| Old single T | 227.7 K / S 1,319 | 6.7 K / 0 | 0 K / 0 | 0 | level>3 fails at 1 min, extinct by 10 min |
| 50x + 0.8 floor | 296.3 K / 94,131 | 277.3 K / 38,680 | 238.3 K / 3,559 | 238.3 K / 3,559 | floor reached ~30-37 min; fixed HZ forever |
| 50x no floor | 296.3 K / 94,131 | 277.3 K / 38,680 | 154.7 K / 0 (atmo 0) | frozen | fails without floor |
| Recommended | 297.8 K / 94,983 | 295.3 K / 92,872 | 282.0 K / 51,565 | 238.9 K / 3,704 | continues evolving; 8 h frozen |

| Model, NS600 | 1 min | 10 min | 1 h | 4 h | Notes |
|---|---|---|---|---|---|
| Old single T | 239.4 K / 3,854 | 13.2 K / 0 | 0 / 0 | 0 | level 5 fails at 1 min |
| 50x + 0.8 floor | 296.6 K / 94,413 | 281.1 K / 48,785 | 238.3 K / 3,559 | 238.3 K / 3,559 | floor holds |
| 50x no floor | 296.6 K / 94,413 | 281.1 K / 48,785 | 208.5 K / 0 | frozen | fails without floor |
| Recommended | 297.8 K / 94,987 | 295.8 K / 93,568 | 285.0 K / 61,206 | 249.1 K / 7,238 | still level 5 at 4 h |

Why recommended beats the 50x floor proposal: it has the same "essentially stable on a 10-min
timescale" behaviour, but (a) the remnant is on a genuine cooling curve (5-7% in the first hour,
not pinned), (b) it keeps a real HZ that slowly shrinks, (c) at 1 h the world still supports
52-61k biomass instead of only 3.6k, and (d) it does not create a suspicious fixed-temperature
remnant. Cost: the world freezes eventually (8-10 h at 1x / ~1.6-2 h at max timestep); if longer
is desired, raise `core_mult` to 500-600, which extends the lifetime proportionally (the model
shape is unchanged).

### 5.3 Damage/recovery example (terrestrial m=20, climate 298, atmo 300)

An impulse of energy `E` is applied instantly to the world (`increaseThermalEnergy`). "Old jump
`dT_old`" means `E = m*dT_old`, i.e. the temperature jump the old single-temperature model saw.
All values simulated at 1x; `T_s` peak is the immediate (t=0+) skin jump; `T_climate` peaks about
2.3 s later after exchange.

| Old jump `dT_old` (E) | Old peak / min S | New skin peak | New climate peak | New min S | Outcome / recovery |
|---|---|---|---|---|---|
| +25 K (500) | 323 K / 29,783 | 406.7 K | 310.5 K | 63,245 | level 5 survives; S > 94k by 60 s |
| +50 K (1,000) | 348 K / 6,765 | 478.1 K | 322.9 K | 29,947 | level 5 survives; S 91k at 60 s |
| +100 K (2,000) | 398 K / **0** (extinct) | 621.0 K | 347.8 K | 6,839 | **level 5 survives**; climate 305.4 K / S 81k at 60 s; ~77 s to S>=90k |
| +120 K (2,400) | 418 K / **0** | 678.1 K | 357.8 K | 3,530 | level 5 survives; S 94.6k at 120 s |
| +200 K (4,000) | 498 K / **0** | 906.7 K | 397.6 K | 0 | natural life extinct; S>0 again by ~10 s, 55k at 60 s; new life can re-emerge, old civ lost |
| Missile heat 45,000 (+2250 K) | 2548 K / 0 | 6764 K | 1473 K (peak ~2.3 s) | 0 | sterilizing; atmo drops out >600 K then regrows; S 4.9k at 60 s, 81k at 120 s; climate near 298 by ~146 s |

- The old-equivalent impact tolerance for a level-5 civ rises from **67.6 K to 135.7 K** (2.0x)
  because climate heat capacity is 1.85x and exchange/radiation remove some energy during the
  ~2 s redistribution. Skin flash is larger and shorter than the old temperature spike (621 K vs
  398 K at t=0, down to ~430 K by 1 s); only the climate box is fed to `supportedBiomass`.
- Atmosphere is a buffer: at atmo 0 `C_a+C_s` is only 0.65m (tau 10.5 s at m=20), so the same +100 K
  impulse would hit climate ~2.5-3x harder (roughly +140 K instead of +50 K); at atmo 600 the buffer
  is 3.05m (tau 49.3 s at m=20) and the climate peak is ~0.6x the 300 kPa case. There is no free
  lunch: thicker atmosphere slows both damage heating and recovery.
- Recovery of a temporary flux disturbance (orbital migration, star dimming/brightening) follows
  `tau_climate`: ~30 s (300 kPa, m=20), ~28-51 s across m=16-100. That is "quick" next to remnant
  cooling (hours). Surface skin follows in ~1 s. If climate falls below 200 K, atmosphere decays
  at 60 kPa/s; once climate is back in 200-600 K it regrows at 30 kPa/s (300 kPa in 10 s).
- Tech colonies at level 6/7 keep their `TECH_COLONY_SUPPORT_FLOOR` behavior (they do not collapse
  merely because natural supportedBiomass is 0). A level-5 or lower biosphere still dies if climate
  stays outside ~218-378 K; that is intended, and recovery from that state is re-genesis, not
  resurrection of a civilization.

## 6. Concrete implementation plan

### 6.1 Constants (`src/CONSTANTS.h`)

```cpp
// Layered thermal model
const double REMNANT_CORE_CAPACITY_MULT = 400.0;   // WD/NS; ~18-25 h tau at 1x (tune 300-500)
const double STAR_CORE_CAPACITY_MULT = 1.0;        // unchanged star behaviour
const double WORLD_SKIN_CAPACITY = 0.35;           // C_s / m
const double WORLD_CLIMATE_BASE_CAPACITY = 0.30;   // C_a / m at atmo 0
const double WORLD_CLIMATE_ATMO_CAPACITY = 0.0040; // C_a / m per kPa (atmo 300 -> +1.20)
const double WORLD_SURFACE_EXCHANGE = 8.0;         // k = K_sa * L
// steady-state T_surface/T_climate = 1 + 1/WORLD_SURFACE_EXCHANGE = 1.125
const double HABITABLE_BAND_MIN_K = 223.15;        // unify with outer_goldi_temp
const double HABITABLE_BAND_MAX_K = 323.15;        // unify with inner_goldi_temp
```

Keep `SBconst`, `tempConstTwo`, `greenHouseEffectMult`, `maxAtmo`, `inner_goldi_temp`,
`outer_goldi_temp` as they are. If you do not want to rename goldilocks constants, make
`HABITABLE_BAND_*` aliases and fix `visualization.cpp:166-167` to use `outer_goldi_temp` /
`inner_goldi_temp`.

### 6.2 `CelestialBody` fields and API (`src/sim_objects/celestial_body.h/.cpp`)

Add fields (initialized in-class to 0.0, and set explicitly in constructor/load):

```cpp
double coreTemp = 0.0;       // K; emitters
double surfaceTemp = 0.0;    // K; worlds
double climateTemp = 0.0;    // K; worlds
```

Do **not** use `SimObject::tEnergy`/`tCapacity` for `CelestialBody` anymore. Keep the base members
for non-celestial objects/compatibility, but override every thermal virtual used on bodies:
`getTemp`, `setTemp`, `increaseThermalEnergy`; add non-virtual helpers. `SimObject::clampTemperature`
must not be called on a CelestialBody (it only sees the stale base scalar). Suggested methods:

```cpp
[[nodiscard]] bool isThermalEmitter() const noexcept;   // STAR, BROWNDWARF, WHITEDWARF, NEUTRONSTAR
[[nodiscard]] bool hasGoldilocksZone() const noexcept;  // STAR, BROWNDWARF, WHITEDWARF, NEUTRONSTAR
[[nodiscard]] bool isWorld() const noexcept;            // ROCKY, TERRESTRIAL, GASGIANT

[[nodiscard]] double getCoreTemp() const noexcept;      // emitter: core; else 0.0
[[nodiscard]] double getSurfaceTemp() const noexcept;   // world: surface; emitter: core
[[nodiscard]] double getClimateTemp() const noexcept;   // world: climate; emitter: core
[[nodiscard]] double getEmissionTemp() const noexcept;  // emitter: core; else 0.0
[[nodiscard]] double getTemp() const noexcept override; // emitter: core; world: climate; BH: 0
[[nodiscard]] double getSupportedBiomass() const noexcept; // existing accessor (climate-derived)

void setCoreTemp(double t) noexcept;
void setSurfaceTemp(double t) noexcept;
void setClimateTemp(double t) noexcept;
void setTemp(double t) noexcept override; // emitter: core=t; world: climate=t, surface=t*1.125
void increaseThermalEnergy(double e) noexcept override; // emitter: core += e/(c_core*m); world: surface += e/C_s
void absorbHeat(double e, int t) noexcept; // emitter: core += e/C_core (no greenhouse); world: surface += e*(1+G*atmoCur)/C_s
void coolDown(int t) noexcept;               // emitter: scalar core update; world: 2x2 implicit update
[[nodiscard]] double thermalEnergy() const noexcept; // emitter C_core*T_core; world C_s*T_s+C_a*T_a
[[nodiscard]] double giveThermalEnergy(int t) const noexcept; // emitter t*L*T_core; else 0
void initializeRemnantTemperature(bool force = false) noexcept; // force seed on creation paths
void syncThermalStateForType(BodyType prevType) noexcept; // type transitions
void clampThermalState() noexcept;            // finite + [0, MAX_TEMP] for all active fields
```

Implementation notes:

- All setters/adders must reject non-finite inputs and clamp to `[0, MAX_TEMP]`; sanitize
  `mass`, `radius`, `atmoCur` (finite, non-negative; clamp atmo to `[0, maxAtmo]` only for C_a and
  greenhouse computations). If `mass <= 0` or `radius <= 0`, set active temps to 0 rather than
  dividing by zero.
- `getTemp()`, `getSurfaceTemp()`, etc. must be safe for all `BodyType`s including BLACKHOLE
  (return 0).
- `syncThermalStateForType(prev)`: emitter -> world (e.g. brown dwarf fuel exhausted becomes
  GASGIANT, `update_planet_sim:314-315`): `climateTemp = coreTemp; surfaceTemp = 1.125*climateTemp`.
  world -> emitter (accretion across STAR threshold in `incMass`): `coreTemp = prev climateTemp`
  (then star fusion moves it to equilibrium). emitter -> emitter: keep core. Newly created remnants
  call `initializeRemnantTemperature(true)` after setting type.
- `initializeRemnantTemperature(true)`: for WD/NS always set `coreTemp` to
  `INITIAL_TEMP_WHITEDWARF` / `INITIAL_TEMP_NEUTRONSTAR`; `false` only fills when `<= 0` or
  non-finite. Use `true` in star-death (`space.cpp:929-939`), UDP ADD type override
  (`udp_server.cpp:184-196`), and any user-triggered type change; load must set saved values after
  type is chosen (section 6.4).

### 6.3 ODE updates (`coolDown`, `absorbHeat`, update order)

The current update order in `Space::update` is kept: phase 3 calls `absorbHeat(accumulatedHeat *
timestep, timestep)`; later `update_planet_sim` calls `coolDown(timestep)`, then `setColor`,
`updateAtmosphere(timestep)`, `updateLife(timestep)` (`space.cpp:768-770,893-894`). `absorbHeat`
adds its energy directly to `surfaceTemp` (surface box) before `coolDown`; `coolDown` then relaxes
both boxes.

For emitters use the exact scalar exponential (or the equivalent implicit form; exact is cleaner
for hours-long constants):

```
L = SBconst*r*r; C_core = c_core*m;
T_eq = (L > 0) ? fusionEnergy()/L : 0;
T_core = T_eq + (T_core - T_eq) * exp(-t * L / C_core);   // t>0 guard
```

For a remnant with `fusionEnergy()==0` this is exactly `T0*exp(-t/tau_core)`; it never reaches a
hard floor and never goes negative. `t` is the existing `timestep` (sim units, 10-50).

For worlds use implicit Euler on the 2x2 linear system (unconditionally stable, positive matrix,
handles `MAX_TIMESTEP=50`, deterministic):

```
t = timestep; if (!(t > 0)) return;
L = SBconst*r*r;
C_s = m*WORLD_SKIN_CAPACITY;
C_a = m*(WORLD_CLIMATE_BASE_CAPACITY + WORLD_CLIMATE_ATMO_CAPACITY*clamp(atmoCur,0,maxAtmo));
k = WORLD_SURFACE_EXCHANGE * L;

a = C_s/t + k;      b = -k;
c = -k;             d = C_a/t + k + L;
det = a*d - b*c;                      // > 0 always
rhsS = (C_s/t) * surfaceTemp;
rhsA = (C_a/t) * climateTemp;
newS = (rhsS*d - b*rhsA) / det;
newA = (a*rhsA - c*rhsS) / det;
if finite both and >= 0: surfaceTemp=newS; climateTemp=newA; else clamp/fallback 0;
```

Implicit Euler matches the reference values in section 5 within 0.1-0.4 K at 10 min for dt=10-50
(dt=50 gave 294.93 K vs 295.31 K at 10 min); the slow mode is what matters and it is accurate. If
more precision is desired, the same 2x2 matrix can be exponentiated analytically, but it is not
necessary. `absorbHeat` uses the existing greenhouse convention:
`world: surfaceTemp += e*(1 + greenHouseEffectMult*atmoCur)/C_s`; emitters add `e/C_core` without
greenhouse. `increaseThermalEnergy(e)` adds to `surfaceTemp` for worlds and `coreTemp` for emitters
(impact heat bypasses the surface-to-climate exchange until the next `coolDown` step). Negative
non-finite `e` values are ignored.

`updateAtmosphere` and `updateLife` need only switch from `getTemp()` to `getClimateTemp()`
(they are identical for worlds, but being explicit prevents future misuse of surface); for
TERRESTRIAL `200 < T_climate < 600` and `atmoCur<atmoPot` as before. `getColor` visual uses
`getSurfaceTemp()`; `draw_thermal_shine` uses `getSurfaceTemp()` for worlds and `getCoreTemp()` for
emitters; `draw_gas_planet_atmosphere` uses `getSurfaceTemp()`.

### 6.4 Call-site change list

| File / location | Change |
|---|---|
| `celestial_body.cpp:52-57` constructor | for emitter set `coreTemp = fe/L`; worlds default 0 (set later by callers); never touch `tEnergy` |
| `celestial_body.cpp:273-281` `coolDown` | replace with emitter/world update above; `update_planet_sim` calls it only when `heat_enabled` |
| `celestial_body.cpp:283-287` `absorbHeat` | surface skin add for worlds, core add for emitters; greenhouse clamped/finite |
| `celestial_body.cpp:289-292` `giveThermalEnergy` | `t * L * getEmissionTemp()`; 0 if not emitter |
| `celestial_body.cpp:388-394` `initializeRemnantTemperature` | force-capable, use core field |
| `celestial_body.cpp:488-515` `incMass`/`collision` | `collision` can stay: `increaseThermalEnergy` routes correctly; add sync on type change in `incMass` path; `p.thermalEnergy()` now returns layered total |
| `celestial_body.cpp:531-557,559-586,819-896` visuals | `getTemp()` -> `getSurfaceTemp()` for worlds; emitters use core (`getTemp()` still works) |
| `celestial_body.cpp:898-924,926-954` | use `getClimateTemp()` (explicit) and existing formulas |
| `celestial_body.cpp:1000-1005` `getGoldilockInfo` | use `getEmissionTemp()`; guard non-finite/radius; `hasGoldilocksZone()` predicate |
| `space.cpp:837,1658,1773...` visual dust/ejecta temps | use `getSurfaceTemp()` for visual temperature where appropriate (core if emitter) |
| `space.cpp:194-259` dump | keep `"temp"` = `getTemp()`; add per-body `"core_temp"`, `"surface_temp"`, `"climate_temp"` when applicable; bump `"version":2` (loader does not gate on it) |
| `space.cpp:365-366` load | migration below; new fields override; never call `setTemp` after loading new fields |
| `space.cpp:52-70` generatedStarModel, `1430-1460` generator, `1552-1556` ambient | formulas unchanged; `setTemp` keeps climate equilibrium; habitable planet becomes climate 298/surface 335.25 when stepped, supportedBM unchanged; `set_ambient_temperature` unchanged |
| `space.cpp:2949-2965` thermalEnergyAtPosition | unchanged (emitters use core, BH 0) |
| `object_info.cpp:293,329` | primary temp = `getTemp()`; for worlds show `Surface: <getSurfaceTemp()>` (formatted with selected unit) and optionally `Core: <getCoreTemp()>` for remnants; edit box `setTemp` still edits climate/core |
| `object_info.cpp:411,458`; `user_functions.cpp:500` | replace `fusionEnergy() > 0` / `== STAR` with `hasGoldilocksZone()`; WD/NS rings now shown; BH excluded |
| `visualization.cpp:166-167,317-426` | HZ band constants alias `outer_goldi_temp`/`inner_goldi_temp` (223.15-323.15) and legend text; field computation unchanged because `giveThermalEnergy` carries core |
| `system_insight.cpp:531,597-599` | primary `tempK`/display stays `getTemp()`; no format break; optionally add secondary detail later |
| `Spaceship.cpp:524` | visual shrapnel temp: `getSurfaceTemp()` (or getTemp, non-critical) |
| `udp_server.cpp:184-196` ADD type override | call `initializeRemnantTemperature(true)` for WD/NS; current mass>=600 remnant ADD can otherwise keep a star temp |
| `udp_server.cpp:317-335` GET_OBJECT | keep existing 9 fields (`... type temp`); add `GET_THERMAL <id>` returning `id temp surface climate core emission atmo supportedBiomass` (and document in `CLAUDE.md`); alternatively append fields to GET_OBJECT only if existing clients tolerate it |
| `CLAUDE.md` | document GET_THERMAL, layered temp semantics, new save fields, HZ rings for remnants, legend band |

### 6.5 Save/load migration and backward compatibility

New DUMP body (example world):

```json
"temp": 282.0, "climate_temp": 282.0, "surface_temp": 317.24
```

Emitter example: `"temp": 23654.3, "core_temp": 23654.3`. `temp` is always kept as the primary
`getTemp()` so older readers, scripts and scenarios still see the meaningful world temperature.
Do not need to save inactive fields; or save all three for simplicity (inactive zeros) - pick one
and document. Loader order: required fields + type + subtype + radius -> new thermal fields if
present (`jsonNumberAt` finite, set via explicit setters) -> else legacy `"temp"` via `setTemp`.

Legacy mapping (`temp` only; old saves, `colonization_test.json`, hand-authored scenarios):
- emitter: `coreTemp = temp` (do not re-seed initial remnant temp; preserve cooled state);
- world: `climateTemp = temp`, `surfaceTemp = temp * (1 + 1/WORLD_SURFACE_EXCHANGE)` (1.125x slow
  manifold). This makes an old 298 K habitable world immediately have climate 298 K and S=95k, and
  avoids a 1 s transient on load. `temp=0` stays 0.
- `version`: old loaders ignore unknown keys/version in this codebase; bump to 2 for clarity. New
  loader accepts both version 1 and 2. If a new save has only `"temp"` (scenario), legacy path applies.
- Non-finite/negative values: reject/ignore and clamp; `loadState` already rejects non-finite body
  fields; keep `temp` finite-check. `atmoCur` clamp for capacity only.

### 6.6 Type changes, black holes, and initialization pitfalls

- `updateRadiAndType` / type transitions must call `syncThermalStateForType(prevType)` whenever
  `planetType` changes; add this before/after `updateVisualProperties`/`updateRadius`. Brown dwarf
  -> gas giant (fuel exhausted, `update_planet_sim:314-315`) is the main in-sim emitter->world
  transition; world->star accretion via `incMass` is the reverse.
- Star death (`space.cpp:896-946`) creates a new `CelestialBody` remnant; force-set its core temp
  and initialize surface/climate fields to safe values. `initializeRemnantTemperature` currently only
  fires when temp < 1 K; with new fields it must not depend on stale base `tEnergy`.
- UDP `ADD ... WHITEDWARF/NEUTRONSTAR` with mass >= 600 currently builds a STAR first and ends with
  star-like temp; call force init after type override so tests and players get 25,000/500,000 K core.
- Black holes: recommend `isThermalEmitter() == false` for BLACKHOLE, `emitsHeat` false (or
  thermal output 0), `giveThermalEnergy` 0, `hasGoldilocksZone` false, `getTemp` 0/0 fields. This
  removes their leftover star-like temp/negligible luminosity from the temperature layer and
  prevents any BH HZ ring. If preserving the old visual temperature is required, keep `getTemp`
  cosmetic only, but still emit 0 heat and no HZ; do not give BH a core reservoir.
- `initial star` constructor: if mass maps to STAR, `setTemp(fe/L)` sets core; if mass maps to
  world, temps start 0 and callers use `set_ambient_temperature`/scenario values as today.
- `heat_enabled == false`: `Space::update` already skips `absorbHeat` and `update_planet_sim` skips
  `coolDown`; keep that freeze semantics. Collision/missile `increaseThermalEnergy` still modifies
  surface as before; if a fully frozen simulation is wanted, gate those too (separate decision).
- `fuel_burn_rate`/giant phase affects stars only; remnant decay independent of fuel setting.
- `tCapacity` remains 1 and unused for bodies; remove `CelestialBody::thermalEnergy()`'s old
  `tEnergy` return. Check no code relies on `getTCap()` for bodies (grep only SimObject today).

### 6.7 UI / Info / layers / UDP details

- Object Info panel (subject to concurrent GUI work by the other subagent; coordinate edits in
  `object_info.cpp`):
  - Emitter: `Temperature: 23,654K` (same position/format as today; optionally annotate "core").
  - World: `Temperature: 282K` (climate, primary); if surface differs by more than 1 K, add
    `Surface: 317K`; technical readouts should use the currently selected K/C/F unit and
    `Space::temperature_info_string` for both. `system_insight` keeps `getTemp()` in its
    Temperature column.
  - Edit box "Temp (K)" maps to `setTemp` (climate for worlds; core for emitters); add read-only
    labels or leave surfaces read-only; do not silently edit skin only.
- HZ rings: `hasGoldilocksZone()` for the selected body and its parent; show placement preview ring
  for STAR/BROWNDWARF/WD/NS (not only STAR); exclude BLACKHOLE. `getGoldilockInfo` unchanged
  constants 323.15/223.15 (no greenhouse). Note: planets surviving at the progenitor's orbit are
  much farther out than the remnant's own HZ; the fix keeps the remnant HZ visible/reachable, as
  in the prior note.
- Temperature layer (`TemperatureLayer`): no physics change needed; `giveThermalEnergy(1)` now
  comes from slow core, so the ambient heatmap and habitable band remain around remnants for hours.
  Fix legend/band mismatch: use 223.15-323.15 or define a consistent habitable band constant and
  update `kHabitableColdK/WarmK`, `temperatureStops`, and legend text (`visualization.cpp:164-195,
  329-357`). The layer's field is ambient equilibrium without greenhouse/per-body offsets, as
  documented in its comment; optionally add a per-body tooltip later.
- UDP:
  - `GET_OBJECT` response unchanged: `<id> <x> <y> <xv> <yv> <mass> <radius> <type> <temp>` with
    `<temp>` = primary `getTemp()`.
  - Add `GET_THERMAL <id>` -> `OK <id> <temp> <surface> <climate> <core> <emission> <atmo> <supportedBiomass>`
    (or without `OK` to match GET_OBJECT style; pick consistently); document in `CLAUDE.md`.
  - DUMP/LOAD use new fields; scenarios remain compatible. `STEP` still advances `n` updates at
    current timestep; note 1 min at 1x = 3600 updates (`STEP 3600`), 1 h = 216000 updates (split
    into <=100000 chunks because of the UDP limit).
  - Optional diagnostics: `GET temp_model` version; not required.

### 6.8 Performance, determinism, numerical safety

- Per body per tick: emitters one `exp`; worlds one 2x2 solve (no matrix lib). That is negligible
  next to the O(n^2) heat/gravity pass; memory +3 doubles per body. No OpenMP/RNG changes, no new
  global state, so determinism/seed reproducibility is preserved.
- Implicit Euler is unconditionally stable for dt in `[1, 50]`; det > 0 by construction because
  `C_s/t, C_a/t, L, k > 0`. Guard `t <= 0`, non-finite mass/radius/atmo/temps, atmo clamped for
  coefficients. Clamp temps to `[0, MAX_TEMP]`. Greenhouse factor should use finite atmo; consider
  clamping atmo to `[0, 2*maxAtmo]` inside thermal math to avoid absurd `object_info`/scenario
  values producing `inf`, while leaving `atmoCur` storage behavior otherwise unchanged.
- Underflow: `exp(-t*L/C_core)` eventually underflows to 0 for remnants after many time constants;
  that is fine (no NaN, no floor). HZ radius then tends to 0; `getGoldilockInfo` should finite-guard
  and `hasGoldilocksZone()` can additionally hide rings once `T_core` is negligible if desired.
- `atmoCur` capacity coupling is not energy-conserving when atmosphere is created/destroyed (T is
  held while C changes). Document as an accepted simplification; no latent heat term in this scope.

## 7. Risks / pitfalls

1. **Semantic drift of `getTemp()`**: lots of call sites use it for different meanings today. The
   recommended rule (emitters core, worlds climate) keeps life/Info/save/scenario/UDP stable, but
   every visual call site must be audited to use `getSurfaceTemp()` or the impact flash will be
   missing (or, conversely, surface spikes will tint life/Info incorrectly).
2. **Save/load field order**: `setType` before loading thermal fields; new fields must not be
   overwritten by legacy `temp` afterwards; old saves must map only once. Test both old and new.
3. **UDP ADD remnant init bug**: `initializeRemnantTemperature` today conditional on `<1 K`; with
   mass>=600 WD/NS ADD can retain star temp. Force init on creation paths.
4. **Type transitions**: BD->GASGIANT and mass-crossing world->STAR need explicit sync; otherwise a
   former BD is a world with climateTemp=0 and instantly freezes, or a new star core stays 0.
5. **HZ visibility vs Roche**: WD HZ reaches Roche around ~25 h at 1x (planet already frozen at
   ~8 h); NS HZ lasts much longer than the biosphere. Do not promise forever-habitable zones; this
   model gives hours, not permanent floor. Tune `REMNANT_CORE_CAPACITY_MULT` if longer sessions are
   desired (500-600 gives proportionally longer).
6. **Collision threshold**: +136 K old-equivalent still allows level 5, but missile heat (45,000)
   and large impacts still sterilize; only tech colonies (level 6/7) persist via support floor. Be
   clear in release notes that "quick recovery" means conditions and new biosphere, not revival of
   dead civilizations.
7. **Atmosphere edge feedback**: at T_climate near 200/600 K, atmosphere decays/regrows at 60/30
   kPa/s while capacity and greenhouse change; this can create rapid freeze/thaw transitions. The
   values in section 5 already include this; test T around 200/600 and atmo 0/600.
8. **HZ legend constant mismatch**: current `kHabitableColdK=273.15` vs `outer_goldi_temp=223.15`;
   fix while touching this area so temperature layer and ring agree.
9. **Black hole policy change**: removing BH from thermal emitters/HZ changes old behavior and old
   saves (BH temp ignored). Confirm with user; at minimum never draw a BH HZ ring.
10. **Concurrent GUI edits**: another subagent is editing source; implement later with coordination.
    This design does not touch source now.
11. **Scenario/visual tests**: old `colonization_test.json` has `temp` only; it must load with
    climate 298 and S=95k. Temperature visual tests/screenshots may change for warm worlds because
    surface is 335 K vs old 298 K; check color thresholds (`temperature_effect` is small at these
    values: r/g/b offsets ~67/11/1, mostly hue unchanged) and hot glow threshold 700 K.

## 8. Test plan (UDP / STEP / DUMP)

Setup: build Debug target; launch with `--skip-launcher --windowed --udp-server 5555`; use harness
`cmd()` from `CLAUDE.md`. `RESET` before each scenario; `SET paused 1` during setup; note IDs keep
incrementing after RESET. Because UDP ADD cannot set atmosphere/life, use a scenario JSON in a temp
location (not in `scenarios/` unless adding a permanent regression scenario) loaded with `LOAD`.
At 1x (`timestep 10`), 1 wall-second = 60 updates = 600 sim units: `STEP 3600` = 1 min,
`STEP 36000` = 10 min, `STEP 100000` x2 + `STEP 16000` = 1 h. `SET fuel_burn 0` for stable stars;
remnants unaffected.

Scenarios / assertions (new model expected values from section 5):

1. **Legacy scenario migration**: load `scenarios/colonization_test.json` (old `temp` only); check
   `GET_THERMAL` ids: habitable world climate ~298, surface ~335.25, supportedBM ~95000; no temp
   jump/freeze after `STEP 600`; DUMP has new fields and `"temp"` = climate; old `GET_OBJECT`
   format unchanged.
2. **WD600 + terrestrial** (old-format or new-format save: WD mass 600, planet m=20 at
   d=164.45, vy=0.15858, atmo_cur=atmo_pot=300, life_level=5, temp=298): `STEP 3600`,
   `STEP 36000`, `STEP 100000` etc.; compare section 5.1 rows (1 min 297.8/94,983; 10 min
   295.3/92,872; 1 h 282.0/51,565; 4 h 238.9/3,704; 8 h 154.4/0, atmo 0). Check `GET_THERMAL`
   temperature/surface/climate/core/atmo/supportedBM and DUMP; check `EVENTS` shows no premature
   life collapse.
3. **NS600 + terrestrial** d=2664.09, vy=0.03940: same times; 1 h 285.0/61,206; 4 h 249.1/7,238;
   8 h 208.2/0 with atmo 300. Check HZ ring visible in screenshot when NS selected and HZ radii
   approx 1980-2867 -> 1894-2743 at 1 h.
4. **50x no-floor regression rationale** (optional comparison branch): confirms 1 h WD 154.7 K /
   S=0; documents why `core_mult=400` is required.
5. **Damage/recovery**: generate an impulse equivalent to old +100 K (E=2000) via a small body
   collision configured to give `450000*dV^2*p.mass = 2000` (p.mass=1, dV=0.0667), or via a
   dedicated collision test; check `GET_THERMAL`: immediate surface ~621 K, climate peak ~348 K
   around 2-3 s, supportedBM never below ~6.8k, climate 305 K / S 81k at 60 s, ~298.9/94.8k at
   120 s, level remains 5. Repeat old +200 K (E=4000): surface ~907 K, climate peak ~398 K, S=0,
   then S>0 by ~10 s and ~94k at 120 s; level resets to 0 as expected. Missile heat 45,000: climate
   peak ~1473 K, atmo 0 then 300, S recovers by ~60-120 s; civ does not survive.
6. **Atmospheric buffer**: same +100 K impulse at atmo_cur=0 vs 300 vs 600; expect larger climate
   peak and faster/slower recovery at 0/600 respectively; check atmosphere regrowth/decay rules.
7. **Orbital migration / temporary freeze**: start planet too far (cold) or too hot with atmo 300;
   after climate leaves 200-600 K, atmosphere decays; move/restore flux (edit save and LOAD, or
   compare two runs with restored flux) and verify climate returns in tens of seconds, atmo
   regrows (if climate back in band), S rebounds. Check threshold T atmo ~200/600.
8. **HZ/temperature layer/legend**: select WD/NS; screenshot green ring (new); set `layer_temp 1`,
   `viz_density 50`; confirm ambient warm band around remnant persists at 1 h/4 h; confirm band
   color boundaries match `outer_goldi_temp`/`inner_goldi_temp` after fix; BH selected shows no
   ring and no heat source. Check placement preview around WD/NS (if included).
9. **Type transitions / init**: `ADD 0 0 0 0 600 WHITEDWARF` -> core ~25,000 K; NS -> 500,000 K;
   black hole -> 0 heat/HZ; run a brown dwarf star with `SET fuel_burn 10` until it becomes a gas
   giant: climate/surface initialized to core, no instant zero/freeze bug. `incMass`/Chandrasekhar
   paths if exercised.
10. **Save/load round-trip and determinism**: DUMP to temp path, RESET, LOAD; temperatures continue
    from same state (within one step); DUMP after fixed `STEP` from same seed/load should be
    byte-identical across two runs (layered update is deterministic, no RNG). Test `heat 0` freezes
    all temp changes (including climate) while atmo/life still update; `SET timestep 50` `STEP`
    stability (no negatives/NaN; compare 10 min values to dt=10 within ~0.5 K).
11. **UI**: Info shows climate primary + surface secondary for worlds with K/C/F; emitter shows core;
    edit box sets climate/core; system insight column matches `getTemp`; temperature units work.
12. **Regression**: existing gravity/lineage/Roche/collision tests; star equilibrium/fuel/giant
    phase unchanged; particle heat visuals; `spaceship` projectile behavior.

## 9. Suggested phased implementation

- **Phase 0 (design approval)**: confirm recommended layer semantics, whether BLACKHOLE is removed
  from thermal emitters, target remnant lifetime (`core_mult` 400 vs 500), and UI labels. Coordinate
  with the concurrent GUI subagent before touching `object_info.cpp`/`space.cpp` GUI regions.
- **Phase 1 - core split + HZ visibility (biggest user win, low risk)**: add fields/accessors and
  emitter core ODE; migrate save/load; force remnant init on creation/ADD; HZ predicate + rings for
  WD/NS and placement preview; legend constant fix; temperature layer picks up slow core
  automatically; leave worlds on old single `getTemp` behavior initially (or implement model B
  climate with atmo capacity). Verify remnant tables and old scenario.
- **Phase 2 - world skin + climate boxes**: implement `surfaceTemp`/`climateTemp` 2x2 implicit
  update, atmo capacity, updateAtmosphere/updateLife on climate, visual call sites on surface,
  Info secondary surface line, save fields, `GET_THERMAL`, update CLAUDE.md. Verify damage and
  recovery tables, old save migration.
- **Phase 3 - polish/tests**: type-transition edge cases (BD->gas giant, accretion), BH policy,
  UI/units, screenshots, regression/perf checks, permanent test scenarios if desired. Optional
  later extensions: per-remnant emissivity/subtype thermal luminosity, ocean variable distinct
  from atmosphere, per-body temperature layer tooltip, latent heat on atmosphere change.

## 10. Open decisions / small follow-ups

- Tune `REMNANT_CORE_CAPACITY_MULT`: 400 gives WD600 18.1 h / NS600 22.3 h and ~8 h biosphere at
  1x; 500-600 extends time proportionally at the cost of slower HZ evolution. Avoid `F=50` unless
  a floor is reintroduced (not recommended).
- Decide whether the Info primary line should read `Temperature: 282K` plus `Surface: 317K`, or
  label it `Climate: 282K` / `Surface: 317K`; keep `system_insight` and UDP `<temp>` consistent
  with `getTemp()` either way.
- Decide whether collision/missile heat should be partially split into climate (e.g. 20%) or stay
  100% surface skin; current recommendation is 100% skin for maximum buffering and visual flash.
- Decide whether level 6/7 tech colonies should also be affected by climate (currently support
  floor protects them); no change proposed here.
