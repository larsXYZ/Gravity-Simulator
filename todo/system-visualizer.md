# System Visualizer (object browser GUI)

Status: **sketched only** — not implemented; open design questions below.

## Concept

A floating/dockable TGUI window listing every body in the sim in a sortable, filterable table. Selecting a row highlights that body in the world. Selecting an object in the GUI indicates where it is in the sim.

```
┌─ System Visualizer ─────────────────────────────────────────── [x] ─┐
│ [Search name/civ…      ]  Type: [All ▾]  Life: [Any ▾]  ☐ Moons only │
│ Sort: [Name ▾] [▲/▼]   Refresh: auto (4 Hz)   Showing 14 / 58        │
├──────┬────────────┬──────────┬────────┬────────┬─────────┬──────────┤
│ Name │ Type       │ Mass     │ Radius │ Temp   │ Parent  │ Life     │  ← click header to sort
├──────┼────────────┼──────────┼────────┼────────┼─────────┼──────────┤
│ Sol  │ Star       │ 1800     │ 180    │ 5778 K │ —       │ —        │
│ Terra│ Terrestrial│  42.1    │  7.0   │ 298 K  │ Sol     │ Civ (5)  │ ← selected
│ Luna │ Rocky(moon)│   0.8    │  1.9   │ 255 K  │ Terra   │ —        │
└──────┴────────────┴──────────┴────────┴────────┴─────────┴──────────┘
```

## UI plan (TGUI)

- New `tgui::ChildWindow` "System Visualizer", draggable/resizable like Options/Object Info. Open/close via a small toggle button near the Options cog and/or hotkey (e.g. `V` — not used by tool hotkeys).
- `tgui::ListView` already supports multi-column rows: `addItem(std::vector<tgui::String>)`, `onItemSelect`, `deselectItems`, column widths — ideal table widget. It has no clickable column headers; use a separate sort `ComboBox` + asc/desc button, or a header row of `Button`s/Labels calling the same sort code.
- Controls: search `EditBox` (name/civ substring), Type `ComboBox`/multi-select, Life filter (Any / Lifeless / Living / Civilization), "Moons only" / "Habitable" (`supportedBiomass > 0`) checkboxes; "Showing N / total" counter; auto-refresh throttled (~4 Hz) while open.
- New module `src/system_visualizer.h/.cpp` owned by `Space` like `ObjectInfo`/`ObjectTracker`; `setup(Space&, tgui::Gui&)`, `update()`, `render(Space&, sf::RenderWindow&)`.

## Data model

- Snapshot from public `Space::getPlanets()`: `id`, `name`, `getDisplayName()` (Asteroid/Rocky/Terrestrial/Super-Earth/Gas Giant/Brown Dwarf/Star/White Dwarf/Neutron Star/Black Hole), `mass`, `radius`, `density`, `temp` (formatted with selected unit via `Space::temperature_info_string`), `speed = hypot(vx, vy)`, parent name (`getStrongestAttractorId()`), distance to parent, `life` level/biomass/civ, `atmosphere`/`atmoPot`, `fuelFraction`.
- Keep selected `id` across re-sorts/refreshes; clear selection if object destroyed. Use stable sort with id tie-breaker; avoid rows jumping if values refresh every tick.
- Optional rows for player spaceship and colony ships (not in `planets`).

## Selection → indication in the world

- Highlight marker: brackets/ring around the selected body drawn world-space post-bloom (reuse `object_info.cpp:381-391` indicator-square pattern and `drawEventLink`/`mapCoordsToPixel` for screen mapping), maybe with name label.
- Off-screen pointer: clamp marker/arrow to nearest screen edge pointing at the body, distance/direction; optional faint line from panel to object.
- Actions: single click highlights (optionally also `object_info.activate(id)`); double-click or Focus button pans `mainView` to body (one-shot) or Follow toggles `object_tracker.activate(id)`.
- Hooks: `object_info.activate(id)` (`object_info.cpp:42`), `object_tracker.activate` (`object_tracker.cpp:17`, centers view each frame), `Space::findPlanetPtr`.

## Sort & filter criteria

- **Sort:** Name, Type, Mass, Radius, Density, Temperature, Speed, Distance to parent, Life level, Biomass, Atmosphere, Fuel %, ID.
- **Filter:** name/civ search, type enum, life state (Any/Lifeless/Living/Civilization), "Moons only", "Habitable" (`supportedBiomass > 0`), optional "In current view".

## Open questions (resolve before implementation brief)

1. Panel placement: free-floating `ChildWindow` (simplest, consistent with existing windows) vs. docked right-side panel that shrinks the viewport?
2. Single-click behavior: highlight only, or highlight + open Object Info?
3. Include player spaceship / colony ships in the list, or only gravitating bodies?
4. Off-screen edge arrow needed, or is the marker only shown when object is in view?

## Suggested build order

1. `SystemVisualizer` skeleton: `ListView` table + snapshot/refresh + open/close button.
2. Sort/filter controls.
3. World highlight marker + off-screen pointer + focus/follow.
4. Follow-ups: colour swatches per type, life icons, two-way selection sync (click in world selects row).

## Concurrency note

Touches `space.h/.cpp` and `runsim.cpp` — wait until the two in-progress subagents (system generation, visualization layers) have finished and their changes are reviewed/committed.
