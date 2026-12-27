# Gravity Simulator v1.4 — Release Trailer Plan

Status: **LOOK REVIEW READY — storyboard presentation with scene screenshots; proper footage capture awaits approval** (2026-12-27, branch `feature/v1.4-release`).
Review deck: `trailer/storyboard/Gravity-Simulator-v1.4-storyboard.pptx` (+ `.pdf`; built by `trailer/make_storyboard.py` from `trailer/captures/storyboard/*.png`). Includes new **ship landing on a moon** shot (Jove gas giant + Luna moon, `scenarios/trailer_moon_landing.json`).
Reference: 2016 trailer <https://youtu.be/2ksVjpxY5mI> — same project, ten years later (same sansation font, black
space, new glow/life). Full-HD capture target: **1920x1080 @ 60 fps** (primary monitor is 1920x1080).

## Creative brief & tone rules

- **This is a trailer, not a changelog.** Show the new features; never explain balance numbers, controls, internals or
  a feature list. Let gameplay visuals carry the feature.
- **No mood/poetic captions.** Use simple plain feature headers naming what the viewer is looking at (e.g. "Living Worlds",
  "Physics & Stellar Evolution", "Generate System", "Life & Civilizations", "Colony Ships", "Visualization Layers",
  "System Insight & Save States"). Keep them short/functional, not pretentious. Use `resources/sansation.ttf`, white text
  on a subtle dark pill; violet `#A05AFF` (v1.4) only on the version/end card.
- Group into chapters with hard cuts on beats: **Worlds -> Life -> Civilizations -> Layers -> Insight -> End card**.
- Calm/cosmic ambient track with a swell around colony ships; simple text headers only by default.
- No UI walkthroughs/sliders/dialogs; show UI only when the UI *is* the feature (short, clean shots).
- Target: **60 s primary cut** (hard max 75 s), 16:9 1080p60 + **25 s vertical short** (9:16 1080x1920) +
  GitHub README loop (<=10 s webm/GIF) + thumbnail.
- Platforms (assumed defaults): YouTube, GitHub, Steam/itch, Reddit/Shorts.

## What is new in v1.4 (hero features to highlight)

1. **Living worlds & civilizations** — life rings, city lights, orbiting stations, interplanetary civ connection lines,
   event ticker; life emerges/evolves/settles new worlds.
2. **Colony ships under real gravity** — Lambert orbital-transfer arcs around the star/moons; slow curved flight that
   reliably reaches targets and founds colonies (not teleporting); colony lights + civ links appear.
3. **Generate System (H)** — one drag releases a complete stable system: star, habitable Earth-like world, planets,
   moons, asteroid belt, dust; clean orbital spacing/barycentre recoil.
4. **Six visualization layers** (any combination, compact comma-separated indicator, shared density):
   Gravity Potential (F2), Temperature (F3), Gravity Vectors (F6), Habitability (F10, union over atmospheres),
   Trails (F8), Life (F4).
5. **System Insight** — live sortable/filterable body table: compact single-row controls (search/type/life/count),
   header-click sort, single-click selection with thin cyan connector line, double-click jumps camera + opens Object Info.
6. **Object Info rework** — compact fixed-width aligned rows, bold name, brief educational description of every object
   kind (no repeated type), life/flavor text, corner connector line.
7. **Physics & stellar evolution showcase** — collisions/heat/explosions with bloom, black holes, proto-systems,
   magnetar **10x magnetic Roche limit** tearing worlds apart from afar (purple ring), slow-cooling white dwarfs /
   pulsars whose habitable zone persists (shown via Habitability/Temperature layers, never rings).
8. **Player ship** — glides down and **lands on a moon/rocky world** when slow enough (new agreed shot: ship landing on
   moon **Luna** beside gas giant **Jove**; HUD-off beauty look plus HUD-on alt with bottom-center tool text); rides
   the surface, Up to take off; fast contacts keep the shield blast dynamic; tractor/grapple/energy-cannon/trajectory tools.
9. **Warm worlds radiate** — large warm gas giants/terrestrials contribute to heat/habitability fields (habitable
   pockets around warm giants); layers reflect it continuously.
10. **Save states + polish** — F5 "State saved"/F7 load beat, clean launcher/end card v1.4 violet, clear/reset icon,
    persistent options, in-memory diagnostics (not a trailer feature).

## Phase 1 — Scene planning (pre-production)

Create reusable, deterministic scene states so every trailer shot is repeatable and can be retaken. Prefer saved
scenarios (`scenarios/trailer_*.json`) created via gameplay + UDP `DUMP`/hand-tuning; use fixed seeds; restore
`%APPDATA%/Gravity-Simulator/options.json` and `settings.txt` afterward.

| Scene asset | Purpose / what it shows | How to create / capture | Needed scaffolding |
|---|---|---|---|
| `trailer_hero_system.json` | Hero system: stable star + habitable Earth-like world (298 K) + moon(s) + planets + asteroid belt; used for cold open, life, layers, insight, climax | Generate with `H` drag in Release, `DUMP` snapshot; pick 3-5 good seeds (e.g. 42, etc.); camera framed so habitable world is clear; keep HUD on when UI needed, off for pure beauty | UDP seed/load helper; camera script; saved scene(s) |
| `trailer_early_life.json` / `trailer_life_evolved.json` | Life timelapse states: early unicellular -> complex -> cities/stations/civ lines; ticker rows; final evolved civilization for climax | Start `trailer_hero_system`, run at timestep 50 / `STEP` chunks while recording; save milestones via `DUMP` at life levels 1-3 and 5-7; maybe use `colonization_test.json` for Testians quickly reaching level 5 | Deterministic seed; timed stepping; saved milestones |
| `trailer_colony.json` | Colony ship transfer: source Global civ level 5 launching a slow curved Lambert arc around the star to a target world; arrival lights up colony + civ links + ticker | Hand-author or reuse `scenarios/colonization_test.json` variant (Homeworld Global + Targetia/Primordia/Outpost/Farpoint); frame so arc + star + target world visible; run at timestep 10-50 with layer Trails optional; capture long arc take then cut/ramp | Scenario with known geometry; long-take recorder; optional trail layer |
| `trailer_generate_live.json` | Generate System drag preview -> release -> system appears orbiting cleanly | Live UI: select `Generate system (H)` (click tool list or hotkey), drag from empty space to suitable radius, hold for preview (star mass/planets/habitable world labels), release; then zoom out slowly | SendInput mouse drag macro; fixed screen coords; camera zoom helper |
| `trailer_remnant.json` / `trailer_magnetar.json` | Slow-cooling white dwarf/pulsar with Habitability/Temperature layer persisting around it; magnetar with huge purple magnetic Roche field shredding asteroids/rocky worlds into particles/explosion bloom | Author temp scenarios via UDP `ADD`/JSON: WD/NS + terrestrial at HZ distance; magnetar mass 600 + cluster of small rocky/asteroid bodies at 60-120u inside 10x zone; camera close on magnetar; capture slow-motion/shredding; enable Habitability/Temperature for remnant shot | Scenario builder via UDP/JSON; selection/preview ring screenshot if needed |
| `trailer_landing.json` / `trailer_moon_landing.json` | Player ship slowly touches down on a moon/rocky world, sits/rides surface, takes off; optional fast pass shield blast | **New agreed shot:** moon landing on **Luna** (large terrestrial moon, mass 95) beside warm gas giant **Jove**; select Spawn ship (S), click left side of Luna, let landing snap, capture HUD-off beauty still/clip + HUD-on alt with bottom-center tool text. `trailer_landing.json` remains rocky-world lander; separate fast-pass take: stationary ship + fast rocky body sweeping shield radius -> shield blast/planet explosion | Spawn ship click macro; `trailer_moon_landing.json`; slow/fast scenario pairs; `STEP`/timing; screenshot verification |
| `trailer_collision.json` | Collision/explosion/heat + bloom montage beat | Proto-system (G) or two bodies on collision course via UDP `ADD`/scenario; capture impact + explosion + dust bloom; 0.5x edit speed ramp planned | Scenario with timed impact; close camera |
| `trailer_layers_*.mkv` | Layer rhythm: same system, hard-cut flashes of Gravity Potential, Temperature, Gravity Vectors, Habitability, Trails, Life, indicator line updates, density pop | Load hero/life system, fix camera; toggle each layer via `KEY F2/F3/F6/F10/F8/F4` or UDP `SET layer_*`; record 2-4 s per layer sequentially + combined; keep GUI on for layer indicator; maybe show density 25->100 pop on one layer | Layer toggle runner; camera fixed; restore options |
| `trailer_insight.mkv` | System Insight + Object Info + save beat | Load evolved hero system; `F9` open Insight; click Type/Life filter or search; header click re-sort; single-click row connector; double-click world -> camera jump + Object Info (educational description, aligned rows, connector); `F5` save flash / `F7` load flash | Click/double-click macros on known rows/headers; window size 1920x1080 coordinates; save backup/restore |
| `trailer_endcard` | v1.4 end card: dark `#141414`, underlined " GRAVITY SIMULATOR ", violet **v1.4**, logo, links/QR | Generate at 1920x1080 with PIL/ffmpeg using `resources/logo/logo.png` + `resources/sansation.ttf`; optionally capture launcher look; links/date placeholders until release info confirmed | End-card generator script; final links/date from user |

## Phase 2 — Storyboard (60 s primary cut)

| Time | Scene asset / shot | Action | Header |
|---|---|---|---|
| 0:00-0:05 | `trailer_hero_system` + Temperature layer | Cold open: lone habitable world in black; Temperature layer fades around it; life ring pulses softly | **Living Worlds** |
| 0:05-0:12 | Physics montage: `trailer_collision`, `magnetar`, `trailer_remnant`, `trailer_moon_landing` | Hard quick cuts on beats: proto/collision explosion + bloom; black-hole disc; magnetar purple field shredding a world; white dwarf/pulsar with habitable zone (Temperature/Habitability layer); player ship touching down on moon **Luna** beside gas giant Jove (HUD-off; HUD-on alt available) | **Physics & Stellar Evolution** |
| 0:12-0:20 | `trailer_generate_live` | `H` drag preview circle/labels -> release -> star, habitable world, planets, moons, asteroid belt, dust appear; slow zoom-out | **Generate System** |
| 0:20-0:31 | `trailer_early_life` -> `trailer_life_evolved` | Life timelapse: push-in on habitable world; life rings/cities/stations grow; ticker rows slide in; speed-ramped | **Life & Civilizations** |
| 0:31-0:42 | `trailer_colony` | Colony ship leaves source world and follows a slow gravity-curved transfer arc around the star; arrives at target world; colony lights up + civ connection lines + ticker; optional 0.5x speed ramp | **Colony Ships** |
| 0:42-0:52 | `trailer_layers_*` | Beat-cut layer rhythm on same system: Gravity Potential -> Temperature -> Gravity Vectors -> Habitability -> Trails -> Life; compact indicator line updates; optional density pop; slow-cooling remnant HZ beat if pacing allows | **Visualization Layers** |
| 0:52-0:56 | `trailer_insight` | System Insight opens with single-row controls/count; header re-sort; select row (thin connector); double-click world -> camera jumps + Object Info with educational description; F5 "State saved" / F7 flash | **System Insight & Save States** |
| 0:56-1:00 | `trailer_life_evolved` wide -> `trailer_endcard` | Wide pull-back on evolved multi-world civilization with Life/Trails/bloom/civ lines -> hard cut to end card: **GRAVITY SIMULATOR** / **v1.4 — out now** / links | **Gravity Simulator v1.4** |

**Vertical short (25 s, 9:16 1080x1920, reframe/crop or dedicated 9:16 scene layout):**
habitable world + Temperature -> Generate System -> life timelapse -> colony ship arc -> layer flashes -> magnetar/landing quick beat -> end card.

**README loop (<=10 s webm/GIF):** slow orbit around evolved habitable system with Life + Trails layers, subtle zoom; title/v1.4 end card last ~1.5 s.

## Phase 3 — Capture automation & scaffolding

- **Build:** Release x64 (`cmake --build build_x64 --config Release --target Gravity-Simulator` or fresh
  `build_trailer`); CMake copies `sansation.ttf` + `resources/shaders` next to exe.
- **Launch:** `Gravity-Simulator.exe --skip-launcher --fullscreen --width 1920 --height 1080 --udp-server <port>`;
  fullscreen gives exact 1920x1080 capture on the 1920x1080 primary monitor, no window chrome.
- **Recorder:** ffmpeg 8 `ddagrab` Desktop Duplication at 60 fps, cursor hidden:
  ```powershell
  ffmpeg -y -f lavfi -i "ddagrab=framerate=60:draw_mouse=0:output_idx=0" `
    -vf "hwdownload,format=bgra" -c:v libx264 -preset ultrafast -qp 0 -pix_fmt yuv444p out_raw.mkv
  ```
  (`gdigrab` only reached ~31 fps; do not use.)
- **Director/scaffolding layout (allowed to create):**
  - `trailer/` — `director.py` (UDP + SendInput mouse/keyboard + ffmpeg recorder + frame verifier + timeline), scene/scenario builders, end-card generator, edit/export scripts later.
  - `trailer/captures/raw/` — lossless per-shot `.mkv` takes (`S01_cold_open_take1.mkv`, ...); `trailer/captures/stills/` verification frames; `trailer/captures/manifest.md` (take/commands/fps/duration/notes).
  - `scenarios/trailer_*.json` — deterministic reusable trailer scenes (hero system, life evolved, colony, remnant, magnetar, landing, collision).
  - Keep raw captures out of git / untracked (large); track scripts/scenarios where useful.
- **Control:** UDP commands (`LOAD`, `RESET`, `SEED`, `SET layer_*`, `SET paused 1`, `STEP`, `KEY F*`, `DUMP`, `EVENTS`);
  real mouse/keyboard via Win32 `SendInput`/`mouse_event` + `SetForegroundWindow`/`AttachThreadInput` for `H` drag,
  System Insight header/row clicks, double-click, tool selection and ship spawn (S + click).
- **Determinism & safety:** backup/restore `%APPDATA%/Gravity-Simulator/options.json` + `settings.txt`; close/avoid
  notifications and other overlays (ddagrab captures whole screen); use fixed seed/scenario; only kill your own test
  process; verify every take by extracting frames (`ffmpeg -ss T -i raw.mkv -frames:v 1 still.png`) and visually
  checking composition/no black frames/no stray UI; retake when wrong.
- **Stills/verification:** extract 2-3 frames per take into `trailer/captures/stills/`; assistant can inspect them with
  the Read tool and send retake notes.

## Phase 4 — Edit, audio, export

- **Edit:** assemble 60 s cut on hard cuts/beats (DaVinci Resolve/Premiere/CapCut or ffmpeg/Python); apply 0.5x speed
  ramps on colony arc/explosion/magnetar shredding; subtle push-ins on stills; layer hard cuts; **simple feature
  headers** in `resources/sansation.ttf` white on a subtle dark pill (no poetic captions); end card generated at full
  1920x1080 (not upscaled).
- **Audio:** licensed ambient cosmic track with swell around colony ships; subtle bloom/impact/landing SFX; mix under
  headers; no voiceover by default.
- **Exports:** primary 1920x1080 60 fps H.264 MP4 + optional master; 1080x1920 9:16 short; README loop webm/GIF;
  thumbnail 1920x1080; optional `.srt` with the same simple feature headers.
- **Assets needed from user:** music choice/license, final release date/links/QR, whether Steam/itch/Reddit nice-to-have,
  any brand/launcher assets beyond `resources/logo/logo.png` + `resources/sansation.ttf`.

## Capture checklist

- [ ] Trailer plan reviewed/locked (this document)
- [ ] Release x64 build ready; `options.json`/`settings.txt` backed up; fullscreen ddagrab + director tested
- [ ] Scaffolding: `trailer/director.py` UDP/input/recorder, scene builders, manifest, end-card generator
- [ ] Scenes saved: hero system, early/evolved life, colony, remnant, magnetar, landing, collision, layer takes
- [ ] Review storyboard presentation with screenshots (`trailer/storyboard/Gravity-Simulator-v1.4-storyboard.pptx`/`.pdf`) — pending approval
- [ ] First-pass raw takes collected at 1920x1080@60: S01 cold open, S02 physics montage (collision/BH/magnetar/remnant HZ/ship landing on moon), S03 Generate System drag, S04 life timelapse, S05 colony ship arc + colony, S06 six-layer rhythm + indicator, S07 System Insight + Object Info + connector + F5/F7, S08 climax wide
- [ ] Review stills / retake weak shots
- [ ] End card + simple feature headers + audio + edit; exports 1080p60 primary, 9:16 short, README loop, thumbnail, optional SRT
- [ ] Release links/date/README trailer section

## Open questions / defaults until user answers

1. **Length/cuts:** 60 s primary + 25 s vertical short (default; hard max 75 s).
2. **Platforms:** YouTube/GitHub + Steam/itch/Reddit/Shorts as available.
3. **Tone/audio:** simple feature headers only, no mood captions (default), ambient track; no voiceover.
4. **Music:** royalty-free ambient chosen during edit unless user supplies a track.
5. **Header language:** English only by default (optional Norwegian/subtitles later).
6. **2016 callback:** optional 1-2 s comparison beat if timing allows; not blocking capture.
7. **Dedicated trailer scenarios:** keep `scenarios/trailer_*.json` in repo for repeatability (default).
8. **Release links/date:** placeholders in end card until user supplies; "out now" wording; free/open-source line TBD.
9. **README:** add trailer/loop link + short feature section at release.
