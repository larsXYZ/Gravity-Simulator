# Object Info polish: stable width, educational descriptions, better layout

Status: **Implemented & committed** (`35b0026` on `feature/v1.4`, 2026-12-27) — fixed 296px client width with content-driven auto-height (dragged windows keep x/bottom), Object Editor-inspired aligned label/value rows with separators + wrapped flavor text, bold name header, and `CelestialBody::getObjectDescription()` covering all 22 variants with brief standalone educational sentences (no repeated type/display-name prefix). Verified via PrintWindow screenshots across 22 variants + temperature digits width stability; Debug build clean.

User feedback:
> Currently the object info is as small as possible which is nice (ish) but some things lack..
> 1. When the object does not have a life descriptor, the GUI width jumps as the temperature changes (since it auto adjusts to fit the content..) this is not nice..
> 2. I want all objects to have a descriptive text describing what kind of object they are. Keep it super brief, but try to still teach something. :) this should be visible in the info tooltip.
> 3. Also consider if we can improve this GUI somehow, maybe we can be inspired by the object editor?

## Current behavior findings

- `ObjectInfo::update_info_text()` (`src/object_info.cpp`) builds one `tgui::Label` string and sets the ChildWindow client size on every update to hug the label:
  `clientWidth = max(labelSize.x, kInfoMinContentWidth) + 2*kInfoTextPadding`,
  `clientHeight = labelSize.y + 2*kInfoTextPadding`, with `kInfoMinContentWidth = 120`,
  `kInfoMaxContentWidth = 420`, `kInfoTextPadding = 6`.
- Because width follows the longest line, numeric fields changing digit count (e.g. `Temperature: 298K` -> `-100°C`/`1234K`, speed/fuel/etc.) make the window width jitter every time the displayed text grows/shrinks. User notices this especially when a world has no life/flavor descriptor, so the info consists only of changing property lines.
- Info currently shows Name, Type, Radius, Mass, Speed, Temperature, optional Distance, optional Fuel, for terrestrial `Atmo` + `lifeless flavor` text, and if life exists `Biomass` + life type + `getFlavorTextLife()`.
  There is no object-kind educational description for stars/remnants/gas giants/rocky worlds without life etc. (lifeless `getFlavorTextLife()` is generic: "Lifeless planet. Either the conditions for life are not met or life has yet to evolve.").
- `ObjectInfo::render()` keeps the compact window bottom-left above the event ticker and draws the thin faint cyan connector line from the nearest window corner to the selected body. Window dragging is currently only safe while content size is unchanged (re-anchor/resize logic); width stabilization must keep this working.

## Requirements

### 1. Stable width (no horizontal jitter)
- Window width must not jump when temperature/speed/mass/radius/fuel digits or other live values change.
- Keep compact auto-height (fits content) and bottom-left anchoring above the ticker; preserve corner connector line and dragability.
- Options: fix a comfortable min width (e.g. reserve enough width for widest expected value / longest static line), remember the widest measured width while the same object is selected (only grow), or use a stable layout width per info session. Avoid growth from transient long values too if practical.
- Verify over heating/cooling/world temperature swings and switching between objects.

### 2. Brief educational description for every object kind
- Add a short (1-2 sentence max), teaching description for every body type/subtype/variant shown in Object Info:
  - ROCKY / Asteroid / Dwarf planet, TERRESTRIAL / Earth-like / Super-Earth,
    GASGIANT / Neptune-like / Jupiter-like / Super-Jupiter, BROWNDWARF,
    STAR spectral classes (red dwarf/orange/yellow/white/blue giant/blue supergiant) and red giant/red supergiant phases,
    WHITEDWARF, NEUTRONSTAR (Pulsar / Magnetar / Neutron star), BLACKHOLE (stellar/supermassive).
  - Keep it super brief but educational (what it is / one notable physical fact; e.g. "White dwarf — the dense cooling core left behind by a dying star.").
  - Show this description in the Object Info window ("info tooltip") for all objects, including when there is no life/civilization. Keep life/biomass/flavor text when life exists, harmoniously with the new object description.
  - Prefer a small helper on `CelestialBody` (e.g. `getObjectDescription()` or type/display-name switch) so text stays consistent and testable.

### 3. Consider improving the Object Info GUI (inspired by Object Editor)
- Object Editor (`src/object_info.cpp` `setup`) uses a compact key/label column + right-hand values/inputs in fixed 24px rows (label width 65, box x 70, width 120, text size 12).
- Explore a similar structured, aligned key-value layout for Object Info (e.g. labels in a left column and values aligned in a right column, optional compact section spacing, consistent row heights) while keeping it compact, white TGUI style, auto-height and the connector line.
- Keep it simple/clean and readable; don't regress compactness or introduce jitter. Optional: mild visual polish/headings between stats, object description, and life/civilization section.
- Check long flavor/description text wrapping and all temperature units (K/°C/°F), selected body vs none, window resizing/dragging, and Object Info + System Insight connector lines together.

## Verification ideas
- Select a lifeless rocky/terrestrial body and step time / heat it so temperature digits change; confirm Object Info width stays constant while height hugs content.
- Select each type/subtype (including UDP `ADD ... <TYPE> <SUBTYPE>` for PULSAR/MAGNETAR/SUPERMASSIVE) and confirm a brief description appears in Object Info.
- Screenshot checks at 800x600 and 1280x720 with Object Info + System Insight open; verify connector lines/anchoring still correct and no clipping.
