# Scenario menu

Status: **PLANNED** (2026-12-28). Player feature, after the v1.5 foundation.

User request (2026-12-28):
> "Add a task there to expose the scenarios to the user via a GUI menu. It shall have an icon in the bottom right of the simulator and contain a few pre-made scenarios. One of the scenarios shall be a 'recreation of the solar system'"

## Requirements

- An icon in the bottom right of the simulator, in the row with the clear, System Insight, edit and options icons.
- The icon opens a menu with a few pre-made scenarios.
- One scenario is a recreation of the solar system.
- Choosing a scenario replaces the current simulation.

## What we can build on

- Scenarios are save files, which `Space::loadStateFromFile` already loads. The trailer scenes in `trailer/scenes/` and the files in `scenarios/` are candidates: figure eight, flower, dying star, colony.
- Icons and spacing: `setupBottomRightIconButton`, and the positions set in `src/runsim.cpp` (they shift when the edit icon is hidden, and the layer indicator sits beside them).

## Design notes

- Ship player scenarios in `resources/scenarios/`, found through `diag::resolveResourcePath`, so they are in the installer. Do not load from `trailer/`.
- Loading keeps the user's saved options (as `LOAD` does today).
- Known bug to fix with this: after loading, dragging the view is mis-scaled, because `loadState` sets the view but not the `ClickAndDragHandler` zoom.

### Solar system

- Real sizes and distances do not work in this simulator: a body's radius follows from its mass, and heat falls off by its own rule. Aim for recognisable: Sun, eight planets in order with their names, Earth with the Moon, Saturn with rings, an asteroid belt, Earth habitable.
- Distances and masses compressed, orbits near circular, each planet outside the Sun's Roche limit.

## Open questions for the user

- Ask before replacing a simulation in progress, or replace at once?
- Which scenarios besides the solar system?

## Done when

- [ ] Icon and menu work at 1280x720 and 1920x1080, without covering other icons
- [ ] Every scenario loads from an installed copy, not just from the repository
- [ ] Solar system: after 100,000 steps no planet is lost and the order is unchanged (automatic test)
- [ ] The user has approved the look of the menu and each scenario
