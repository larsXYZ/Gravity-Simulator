# Roche limit layer

Status: **DONE** (2026-12-28), for v1.5.

User request (2026-12-28):
> "Also add a roche limit vidualizer layer in todo, for 1.5 as well"
>
> "If it already exists, move the functionality to under it"

## Before

It exists in part: Object Info always draws the limit as a ring around the partner of the selected body (purple for magnetars). With the Roche rework there are two rings: breakup, and a fainter one for shedding.

## What to do

- New layer "Roche limit" like the others: Options checkbox, `layer_roche`, saved setting and save files, layer indicator, a hotkey if a sensible one is free.
- Move the rings out of Object Info into the layer. Object Info no longer draws them itself.
- Same pair and same selection rules as the [Lagrange points](lagrange-points.md) and the [orbit](orbit-layer.md): the selected body and its partner, nothing without a selection. Selecting the heavy body shows the same area.
- Keep the look of the rings, and take the limits from `src/roche_limit.h`, never a second copy of the rule.
- The rings shown while placing a new object belong to that tool, not to Object Info: they stay as they are.
- Display only: nothing in the simulation changes.

## To decide with the user

- On or off by default? The rings are always shown with Object Info today, so off by default hides something people are used to. Now on, also for settings and saves from before the layer. No hotkey: none is free.

## Done when

- [x] Rings appear only with the layer on and a body selected, at the distances where shedding and breakup really start (tests)
- [x] Magnetars, black holes and bodies too small to break up are shown correctly
- [x] Pictures approved by the user

## Change (user, 2026-12-28)

> "Change 3 so it shows like a danger area where it would either shed mass or be torn apart."

- [x] A danger area instead of two rings: the zone where the body sheds mass and the zone where it is torn apart
- [x] The user has chosen the look: hatching
- [x] Pictures approved by the user before it is merged

Chosen look (user, 2026-12-28): hatching ("I dig the hatching rocket layer look").
