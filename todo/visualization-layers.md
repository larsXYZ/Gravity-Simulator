# Visualization layer system

Status: **Implemented & committed** on `feature/v1.4` — expanded beyond the initial 3 layers to 6 (Gravity Potential F2, Temperature F3, Gravity Vectors F6, Life F4, Trails F8, Habitability F10), with a single compact comma-separated layer indicator; see `CLAUDE.md` for current behavior. Notes below cover the original implementation/investigation.
User request: new "layer" tool starting with three independently toggleable layers, any combination online at once, clean/expandable interface.

## Implementation result (2026-12-27)

- Added `src/visualization.h/.cpp`: `LayerContext`, `IVisualizationLayer` (id/displayName/isEnabled/setEnabled/update/drawScene/drawOverlay/legendHeight/drawLegend), `VisualizationManager` (register via `addLayer`, stacked bottom-right legends), reusable `HeatmapFieldLayer` (~24 px grid, cached, rebuilds ≤ every 3 frames while running, none while paused).
- Layers: **Gravity Potential** (F2, `layer_gravity`, |Φ| log heatmap, view-adaptive legend); **Steady-State Temperature** (F3, `layer_temp`/`layer_temperature`, ambient equilibrium `T_eq(x)` 20 K–50k K log heatmap with 273–323 K habitable band + legend); **Life Drawing** (F4, `layer_life`, life rings + civ MST · legacy alias `render_life`).
- `SimConfig`: `layer_gravity{false}`, `layer_temperature{false}`, `layer_life{true}` (replaces `render_life_always`; legacy save/UDP compat preserved).
- Options menu re-laid out as two-column 380×262 panel with the three layer checkboxes; `runsim.cpp` hooks call update/drawScene/drawOverlay/drawLegends; `space.cpp` dump/load, sync, F2/F3/F4 hotkeys; `udp_server.cpp` SET/GET keys; `CLAUDE.md` updated.
- Extra fix: loaded civ ids preserved after `loadState` (previously clobbered by `giveID`, breaking MST links after load).
- Verified via PrintWindow captures (each layer solo, all 3, all off, paused zoom resample, 58–62 FPS running with both fields), DUMP/LOAD round-trip + legacy save fallback, GUI checkbox toggles.
- Caveats: temperature field is ambient equilibrium only (no per-point greenhouse/per-body rings); gravity legend range is view-adaptive; uncommitted and mixed with concurrent system-generation edits in `space.cpp/.h` etc.

## Layers to implement

1. **Gravity potential** — spatial heatmap of gravitational potential `Φ(x) = -Σ_j G*m_j / max(dist(x, body_j), eps)` over the current view. Screen-space grid (≈48×32–64×36 cells) → `sf::VertexArray(Quads)` with per-vertex colors, log/normalized color LUT, legend. Under the planets (scene target) or translucent overlay. Cache by view center/size + iteration; must draw while paused and on view change; work at any zoom. Cost cells×N.
2. **Steady-state temperature** — model equilibrium temperature heatmap, log scale, habitable band highlighted, legend labelled as model equilibrium. Field formula: `T_eq(x) = (tempConstTwo/SBconst) * Σ_j E_j / max(dist(x, body_j), 1)` with `E_j = giveThermalEnergy(1)` (and/or `fusionEnergy()` for fusors; per-body equilibrium could optionally be added too: `T*_i = fusion_i/(SBconst*r_i²) + (tempConstTwo/SBconst)*(1+0.0008*atmoCur_i)*Σ_{j≠i} E_j/max(d,1)`). Existing helpers: `thermalEnergyAtPosition` (space.cpp ~2606), `set_ambient_temperature` (~1303), `getGoldilockInfo()`. Constants: `SBconst=0.00007`, `tempConstTwo=0.018`, `greenHouseEffectMult=0.0008`.
3. **Life drawing** — draws life rings (`Space::drawLifeVisuals`) and civilization MST/connections (`drawCivConnections`/`renderMST`) for all living worlds; integrate cleanly with existing `config.render_life_always` / `ObjectInfo` visuals so nothing double-draws; preserve existing UDP `render_life` key / save compatibility sensibly.

## Architecture findings

- Render order in `Space::runSim` (`src/runsim.cpp` ~195-255): scene target (`mainView`): `clear` → `drawPlanets` → `ship` → `drawDust` → `drawEffects` → `drawColonyShips` → `bound.render`; bloom post-process; `drawBlackHoleDiscs`; `executeFunction`; `object_info.render`; `drawEventLink`; `gui.draw`; `display`. Hook points: scene target pre-bloom for underlays/heatmaps; world-view post-bloom for crisp overlays; `window.getDefaultView()` for screen-space legends (see `drawEventLink`, space.cpp ~1837-1872 — save/restore view).
- Zoom: `click_and_drag_handler.get_zoom()` = world units per screen pixel; multiply screen-constant sizes by zoom.
- Config: `SimConfig` (`src/sim_config.h`) → options-menu widgets in `Space::initSetup` (`src/space.cpp` ~2100-2320; `optionsMenu` ChildWindow ~200×425 and nearly full — needs resize/relayout; `optionsMenu` positions in `runsim.cpp:76-78` and `space.cpp` ~end of `initSetup`) → `syncConfigToWidgets` (~470) → JSON `dumpState`/`loadState` (~168/~401) → UDP `SET`/`GET` (`src/udp_server.cpp` ~354-400). Suggested keys `layer_*`/`viz_*` (avoid existing `gravity`/`heat`/`render_life`); optional hotkeys (tool keys N,O,A,D,C,G,H,S,Q,I,F,B taken).
- New module suggested: `src/visualization.h/.cpp` with `IVisualizationLayer` interface (id, enabled, drawScene/drawOverlay hooks, refreshCache) + manager owned by `Space`; forward-declare `Space` in header. CMake globs `src/*`.
- Subagent already created `src/visualization.h/.cpp` and touched `object_info.cpp`, `sim_config.h`, `udp_server.cpp`, etc. (uncommitted).

## Future layer candidates (from investigation)

- Velocity/acceleration vector arrows (per-body, log-scaled, batched; stale while paused/gravity-off → cache).
- Gravitational field-strength heatmap (|g|), dominant-attractor/sphere-of-influence map (`strongestAttractorId` already computed).
- Goldilocks + Roche + Hill rings for all bodies (currently only for selection/tools).
- Current-temperature colormap for all bodies; mass/density/type/life color modes + legends.
- Atmosphere/greenhouse/habitability overlay (`atmoCur`, `atmoPot`, `supportedBiomass`).
- Civ/colony territory map + colony-ship routes (`colony_ships`, `renderMST`).
- Energy/fuel/luminosity overlay; collision/Roche risk cues; debug HUD (COM, momentum, escape/circular speed).
- Field lines/streamlines were judged low value/expensive for 2D N-body; skip unless asked.

## Key risks

- Label equilibrium as *model* equilibrium (1/d flux, linear cooling, no albedo, simplified greenhouse, remnants cool to 0 in theory).
- Huge temperature range (stars up to 28k K, neutron star 500k K, `MAX_TEMP 1e12`) → log color scale; existing `temperature_effect` saturates at 1500 K.
- Bloom threshold (~0.55) if drawing pre-bloom; overlays over BH discs/GUI; caching/throttling at large N; paused state; options menu space.
