# Magnetar magnetic Roche limit (tears objects apart from afar)

Status: **Implemented & committed** (`afc67ee` on `feature/v1.4`, 2026-12-27) — `RocheLimit::MAGNETAR_DIST_MULTIPLIER = 10.0`; `aggressorIsMagnetar` optional parameter (magnetar precedence over remnant 3×; mass-ratio semantics preserved); `CelestialBody::isMagnetar()`; applied to `Space::update` Roche checks, trajectory predictor (`SimBody::subtype`), orbit-placement preview, and Object Info parent ring; magnetar rings are purple (`190,110,255`) instead of orange. Verified magnetar mass 600 shreds rocky victim mass 10 at 110u (<10× ~127) while plain NS/Pulsar/WD/BH/star at 110 survive; plain NS at 30u (<3× ~38) still disintegrates; normal star/rocky behavior unchanged. Earlier user request context below.

User request:
> "would it be fun if the magnetars had large roche limits to indicate that the magnetic field tears objects apart from afar?"
> "Yes lets do it. Id like it in 1.3 seems small" (interpreted as current v1.4 release branch; doing on `feature/v1.4`).

## Current findings

- `src/roche_limit.h`:
  - `DIST_MULTIPLIER = 1.5` normal, `REMNANT_DIST_MULTIPLIER = 3.0` compact remnants.
  - `calculateLimitRadius(radiusSum, aggressorIsRemnant)` / `isBreached(distance, radiusSum, victimMass, aggressorMass, aggressorIsRemnant)` only know compact-remnant vs normal; no subtype.
  - `checkMassRatio(victimMass, aggressorMass, aggressorIsBlackHole)` requires victim/aggressor < 0.3 unless aggressor is black hole.
- Magnetar is `NEUTRONSTAR` + `subType == MAGNETAR` (20% roll for NS remnants in `Space` / `udp_server` subtypes; `CelestialBody::getDisplayName()` returns "Magnetar"; `draw_magnetar_glow()` gives a large purple glow).
- Call sites to update for subtype-aware Roche:
  - `Space::update()` phase 2 gravity/Roche loop (`space.cpp` around line 906) passes `type == BLACKHOLE || type == NEUTRONSTAR || type == WHITEDWARF` for `aggressorIsRemnant`.
  - `predict_trajectory()` (`user_functions.cpp` around line 218) uses `PhysicsBody` struct (only `BodyType type`, no subtype) — add `StellarSubType subtype` (or bool) so predictions know magnetars.
  - `NewObjectInOrbitFunction::execute()` placement preview (`user_functions.cpp` around 527-529) computes Roche ring with `target->isCompactRemnant()`.
  - `ObjectInfo::render()` parent Roche ring (`object_info.cpp` around 603) uses `target_parent->isCompactRemnant()`.
  - Maybe `draw`/ring visuals around magnetar.

## Intended design

- Add `MAGNETAR_DIST_MULTIPLIER` (e.g. **8-10×** radiusSum, tune for fun: compare normal 1.5×, compact remnant 3×; magnetar NS radius ~8-15 + planet radii, so ~100-350 unit disruption zone; NS habitable zone ~2,000+ units stays safe).
- Add `CelestialBody::isMagnetar()` helper (`planetType == NEUTRONSTAR && subType == MAGNETAR`) or subtype-aware Roche helper `RocheLimit::aggressorMultiplier(BodyType, StellarSubType)` / bool `aggressorIsMagnetar`.
- Keep existing `isBreached` signatures compatible or add overload/parameter default; only magnetar subtype gets large multiplier (pulsar/plain NS/WD/BH keep 3× or BH behavior unchanged); mass-ratio check still protects stars (magnetar only tears bodies with mass < 30% of it).
- Update all call sites (sim update, trajectory predictor, placement preview ring, Object Info parent Roche ring) consistently.
- Optional visual cue: make the magnetar's Roche ring purple/magenta when parent is magnetar (or a faint magnetic field boundary matching glow) and ensure placement preview/Object Info ring expands visibly; existing huge purple `draw_magnetar_glow` already suggests field. Keep rings subtle/not cluttered.
- Keep save format unchanged (subtype already saved).
- Verify: UDP `ADD ... NEUTRONSTAR MAGNETAR` + nearby asteroids/planets; magnetar shreds within new radius, plain neutron star/pulsar at same distance doesn't (or uses 3×); orbit placement preview ring enlarged; trajectory predictor shows disruption; no regression to normal stars/planets/BH; no RNG/determinism change.
