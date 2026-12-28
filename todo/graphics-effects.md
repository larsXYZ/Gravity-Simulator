# Graphics 2: black holes, supernovae, trails

Status: **DONE** (2026-12-28). Round 3 of v1.5, after [graphics-light.md](graphics-light.md). Items 4-6 of [v1.5-graphics.md](v1.5-graphics.md), whose direction, exclusions and limits apply.

## Done when

- [x] Black hole: thin bright ring, gentle bending of what is behind it, a faint disc only while matter falls in
- [x] Supernova: one clean expanding ring and a coloured cloud that fades
- [x] Trails: even width at every zoom, smooth fade
- [x] Without shaders the game still draws: no bending, simpler ring and disc
- [x] `tests/benchmark.py --compare` shows no clear slowdown in drawing
- [x] Before/after pictures of the same scenes, near and far
- [x] One trail system: the blue dot trail of the selected body is gone
- [x] Pictures approved by the user

User request (2026-12-28), about the cyan dots behind the body selected in Object Info:
> "Id like us to replace the "blue dot trail" with the new trail system"
>
> "Behaviour will be the same both layer and "selected object trail" but the "selected object trail" will be using the new system instead"

## How

- `ShapeBatch` (`src/shape_batch.h/.cpp`): one batch for bodies and effects.
- Black holes: `bloom_combine.frag` bends the picture up to 6 radii around at most 16 holes, also with bloom off. The disc comes and goes with `Space::matterFallingInto`: dust or a small body within 4.5 radii whose path ends in the hole; what only circles does not count.
- What shows values is not bent: heatmaps, orbit and Roche limit (`isExact` of a layer; gravity vectors and Lagrange points are drawn after the bending). With a hole in view they are also drawn into a picture of their own, and `bloom_combine.frag` takes their bent colours out and puts the right ones in, as far as nothing covers them.
- Explosions and star deaths (`src/Effect.h/.cpp`): flash, ring and a cloud with the blackbody colour of its falling temperature. All flashes together take at most a quarter of the brightness of the screen. Effects age once per `Space::update()`, so they no longer pile up during `STEP`.
- Trails: ribbons of a fixed width in pixels (`src/ribbon.h`), all in `TrailsLayer`. When and for which body they show is as before; the selected body keeps its own cyan one of the last 1,200 updates, which covers its line of the layer.
- Display only: DUMP hashes are the same as before for all scenario files and eight more scenes.
