# Gravity Simulator v1.4 — Release Trailer Plan

Status: **B-ROLL CAPTURED — full raw 1920x1080@60 b-roll ready in `trailer/captures/broll/` (28 final takes, round-3 feedback applied); edit/export next** (2026-12-27, branch `feature/v1.4-release`).
Review deck (round 2): `trailer/storyboard/Gravity-Simulator-v1.4-storyboard-round2.pptx` (+ `.pdf`; built by
`trailer/make_storyboard_r2.py`). B-roll manifest/status: `trailer/captures/broll/manifest.md` + `STATUS.md`.
Round-3 user feedback applied during capture: slower timesteps/pace, new Options Menu layer-settings GUI take
(`S06_layers_settings_ui_take1`), framing rule (deliberate close-in A or whole scene in FOV B), plus fixes for
moving-moon landing, shield blast, clean S07 and life close-up.
Reference: 2016 trailer <https://youtu.be/2ksVjpxY5mI> — same project, ten years later (same sansation font, black
space, new glow/life). Full-HD capture target: **1920×1080 @ 60 fps** (primary monitor is 1920×1080).

## Round 1 feedback applied (2026-12-27)

1. **Black hole needs more action** — new scene: star + inner worlds spiral into the 10×/Roche zone and are shredded into a huge luminous debris arc around the black hole.
2. **Moon landing must move around host planet** — new Jove (warm gas giant) + Luna (moon) orbital scene; ship lands on Luna and rides it as the moon orbits Jove (trail arc visible; frames t1/t2 show motion).
3. **Hide GUI unless relevant** — HUD hidden on S01–S06 and S08; only S07 (System Insight/Object Info) keeps HUD on. Generate System preview labels are drawn in-world; no tool/stat panels.
4. **Minimal extra information** — user writes description/links; trailer contains only simple feature headers, no links/QR/date/extra text. End card = logo + underlined title + violet v1.4 only.
5. **Remove Living Worlds shot** — cold open removed; trailer opens on an action title card and prioritises action shots.
6. **Mix up layer scenes** — close binary stars for Gravity Potential / Temperature / Gravity Vectors; white dwarf remnant for Habitability; 1:2:4 resonant planets for Trails; evolved multi-world for Life.
7. **Trails resonance timelapse** — Trails layer recorded over resonant planetary chain at **timestep 50** for long multi-orbit timelapse arcs.
8. **Title card over action** — trailer opens with minimal title/v1.4 overlay while black-hole stellar disruption (or magnetar Roche) plays behind.

## Creative brief & tone rules

- **Action-first trailer, not a changelog.** Show features through cool gameplay moments; no rule explanations, internals or feature lists.
- **Headers only:** plain functional feature headers naming what is on screen (e.g. "Physics & Stellar Evolution", "Generate System", "Colony Ships", "Visualization Layers"); **no mood/poetic captions**.
- **HUD rule:** hide all GUI (F1) for beauty/action shots; show GUI only in S07 where System Insight/Object Info is the feature. Simple layer headers are cut in edit (no HUD clutter).
- **Keep trailer text minimal:** user supplies description/release links separately; end card has no links/QR/extra text.
- Group chapters with hard cuts on beats: **Title Card → Physics → Creation → Life → Colony → Layers → Insight → End Card**.
- Calm/cosmic ambient track with a swell around colony ships; simple text headers only; no voiceover by default.
- Target: **60 s primary cut** (hard max 75 s), 16:9 1080p60 + **25 s vertical short** (9:16 1080×1920) + README loop (≤10 s webm/GIF) + thumbnail.

## What is new in v1.4 (highlight through action)

1. **Physics & stellar evolution** — collisions/explosions + bloom, black hole actively ripping a star apart, magnetar 10× magnetic Roche field shredding rocky worlds from afar, slow-cooling white dwarfs/pulsars whose habitable zone persists (Habitability/Temperature layer, no HZ rings).
2. **Player ship landing on a moon** — ship glides down and lands on Luna orbiting warm gas giant Jove, rides the moon around its host, takes off; fast impacts keep shield blast dynamic.
3. **Generate System (H)** — HUD-off live drag preview (radius, star mass, planets, habitable world) → release → stable system with star, habitable world, moons, asteroid belt, dust.
4. **Life & Civilizations** — life rings, city lights, stations, interplanetary civ connection lines; life emerges/evolves/settles new worlds.
5. **Colony Ships** — slow gravity-curved Lambert transfer arcs around star; reliable arrival founds colony; colony lights + civ links.
6. **Six visualization layers (mixed scenes)** — Gravity Potential, Temperature, Gravity Vectors (close binary stars); Habitability (white-dwarf remnant, translucent green/orange); Trails (1:2:4 resonance timelapse at timestep 50, long orbital arcs); Life (evolved multi-world civ).
7. **System Insight & Object Info** — single-row controls/count, sortable headers, selection connector line, double-click → camera jump + aligned fixed-width Object Info with brief educational description; optional F5/F7 flash.
8. **Warm worlds radiate & magnetar Roche** — large warm gas giants contribute to heat/habitability; magnetars purple magnetic Roche zone tears worlds apart.
9. **Minimal v1.4 end card** — dark `#141414`, logo, underlined " GRAVITY SIMULATOR ", violet **v1.4** only.

## Phase 1 — Scene assets (captured / to capture)

| Scene asset | Purpose / what it shows | Notes |
|---|---|---|
| `trailer_magnetar.json` | Magnetar 10× magnetic Roche shredding 10 rocky worlds into debris with bloom (HUD off) | Strong action; usable for S01 title background alt |
| `trailer_blackhole_action.json` | Black hole + doomed star + inner worlds crossing Roche zone, shredded into huge luminous debris arc | Use `r2_bh_03` or `_04` stills; HUD off; more action than static ring |
| `trailer_collision.json` | Proto-star collision / explosion + bloom | Still very bright white; tune timing/exposure |
| `trailer_remnant.json` | Slow-cooling white dwarf with Habitability/Temperature zone (no rings) | HUD off; translucent green/orange field |
| `trailer_moon_landing.json` | Warm gas giant Jove + moon Luna in orbit; ship spawns/lands on Luna and rides it (Trails layer shows orbit) | HUD off; warm Jove color found via seed=1; ship scale larger than moon (note for review) |
| `trailer_cold_open.json` | (Deprecated for round 2) Living Worlds cold open | Cut per feedback; keep for reference only |
| `trailer_hero_system.json` / `trailer_life_early/evolved.json` | Hero system + life milestones + climax wide (HUD off with Life + Trails) | Used for S04/S08 and layer Life |
| `trailer_colony.json` / `trailer_colony_clean.json` | Colony ships Lambert arcs with Trails/Life; HUD-off clean variant | S05 HUD off; final take includes colony arrival lights/link |
| `trailer_binary.json` | Close binary stars (650+800) + circumbinary planets | Mixed layer scenes: Gravity Potential, Temperature, Gravity Vectors |
| `trailer_resonance.json` | 1:2:4 resonant planetary chain around star; Trails layer at timestep 50 | Resonance/timelapse trails; HUD off |
| `trailer_moon_landing.json` / `trailer_layers.json` / `trailer_magnetar.json` | Layer/life/magnetar source scenes | All deterministic via `trailer/scenes.py` + `trailer/round2_scenes.py` |
| `r2_titlecard.png` | Title-card mockup over BH disruption action | Minimal wordmark + violet v1.4; no extra text |
| `r2_endcard_minimal.png` | Minimal end card mockup | Logo + underlined title + violet v1.4 only |

## Phase 2 — Shot list / storyboard (60 s primary cut)

| # | Time | Header | Action / look |
|---|---|---|---|
| **S01** | 0:00–0:05 | **Title card over action** | Minimal white "GRAVITY SIMULATOR" + violet v1.4 over black-hole stellar disruption (alt: magnetar Roche shredding). HUD off; no links/captions. Fades into montage. |
| **S02** | 0:05–0:13 | **Physics & Stellar Evolution** | Action montage (HUD off): black-hole star torn into debris stream → collision/explosion + bloom → magnetar magnetic Roche shredding → slow-cooling white-dwarf habitable zone (Habitability layer) → ship landing on Luna while it orbits gas giant Jove (two frames t1/t2 show orbital movement + trail). |
| **S03** | 0:13–0:20 | **Generate System** | HUD-off live `H` drag: preview circle + in-world labels (star mass, planets, habitable world, radius) → release → star, habitable world, planets/moons/asteroid belt/dust appear → gentle framing/zoom. |
| **S04** | 0:20–0:30 | **Life & Civilizations** | HUD-off push-in timelapse on habitable world: life rings → cities/stations → interplanetary civ connection line; speed-ramped; no ticker clutter. |
| **S05** | 0:30–0:40 | **Colony Ships** | HUD-off curved Lambert transfer arcs around star (Trails makes arcs readable) over time → arrival; colony lights up + civ link; optional subtle zoom/crop toward ship. |
| **S06** | 0:40–0:50 | **Visualization Layers** | HUD-off beat cuts, mixed scenes: (1) Gravity Potential on close binary stars, (2) Temperature on close binary, (3) Gravity Vectors on close binary, (4) Habitability around white dwarf remnant, (5) Trails on 1:2:4 resonance chain at timestep 50 (long timelapse arcs), (6) Life on evolved multi-world civ. **Plus round-3 new Options Menu GUI take** showing layer checkboxes toggled + layer/density response (`S06_layers_settings_ui_take1`; HUD on as UI is the feature). Simple layer-name headers in edit. |
| **S07** | 0:50–0:54 | **System Insight & Object Info** | HUD ON (UI is feature): open System Insight (single-row controls/count), header sort, selected-row cyan connector, double-click world → camera jump + Object Info (aligned rows, brief description, corner connector). Optional quick F5 "State saved"/F7 flash — decide if kept. |
| **S08** | 0:54–1:00 | **Gravity Simulator v1.4** | Wide pull-back on evolved multi-world civilization with Life + Trails + civ links + bloom (HUD off) → hard cut to **minimal end card** (logo + underlined title + violet v1.4 only; no links/extra text). |

**Vertical short (25 s, 9:16):** title card over action → magnetar/moon-landing action → Generate System → life timelapse → colony arc → mixed layer flashes → end card.
**README loop (≤10 s):** slow orbit around evolved system with Life + Trails → minimal end card.
**Additional action coverage (optional cuts):** magnetar shredding, BH disruption alternate frames, collision debris, warm giant + habitability.

## Phase 3 — Capture automation & scaffolding

- Build Release x64 (`build_x64`, latest b386f06+); launch fullscreen:
  `Gravity-Simulator.exe --skip-launcher --fullscreen --width 1920 --height 1080 --udp-server <port>`.
- Recorder: ffmpeg 8 `ddagrab` Desktop Duplication 60 fps cursor hidden, lossless yuv444p mkv:
  `ffmpeg -y -f lavfi -i "ddagrab=framerate=60:draw_mouse=0:output_idx=0" -vf "hwdownload,format=bgra" -c:v libx264 -preset ultrafast -qp 0 -pix_fmt yuv444p out.mkv`
  (do not use gdigrab ~31 fps).
- Director/scaffolding: `trailer/director.py` (UDP + SendInput + focus guard + Recorder + contact sheets/stills + review encode), `trailer/scenes.py`, `trailer/round2_scenes.py`, `trailer/storyboard_shots.py`, `trailer/round2_shots.py`, `trailer/round2_fix_shots.py`, `trailer/round2_misc_shots.py`, `trailer/make_storyboard.py`, `trailer/make_storyboard_r2.py`.
  Raw takes/stills in gitignored `trailer/captures/`; storyboard decks tracked in `trailer/storyboard/`.
- Critical capture notes: run capture scripts detached/hidden (`Start-Process python ... -WindowStyle Hidden`) and call `director.ensure_focus(hwnd)` before every real input (terminal popups steal foreground and contaminate ddagrab frames); lock options.json/settings.txt/savestate.json backup and restore; kill only your own process.
- Verify every take with ffprobe (1920×1080, 60fps) + extracted frames/contact sheets; inspect stills for stray UI/black/clipping.
- Edit/export: DaVinci/Premiere/CapCut or ffmpeg; captions/headers in `resources/sansation.ttf` white subtle pill; speed ramps 0.5× on colony arc/explosion/magnetar; end card rebuilt at full 1920×1080; outputs 1080p60 primary, 9:16 short, README loop, thumbnail, optional SRT.

## Review points for round 2 storyboard

- Ship-vs-moon scale: ship currently looks oversized compared to Luna at this zoom — accept game scale, or pick larger world/adjust framing?
- Moon orbit scene: is one still/frame pair enough, and is orbit-trail visibility good?
- Collision explosion is still very bright/white; tune timing/exposure or drop?
- Generate System result density/zoom: want richer seed/radius/zoom or keep sparse realistic look?
- Layer sequence: simple layer-name headers instead of compact indicator HUD — good?
- Keep or drop optional F5/F7 save-state flash in S07?
- End card minimal (logo/title/violet v1.4 only) — good?

## Capture checklist

- [x] Round 1 review clips (`trailer/captures/review/`)
- [x] Round 2 storyboard look-review deck (`trailer/storyboard/Gravity-Simulator-v1.4-storyboard-round2.pptx`/`.pdf`)
- [ ] Round 2 look approved; resolve review points
- [x] Proper raw capture pass at 1920×1080@60 for S01–S08 (+ end card render, settings GUI take) — `trailer/captures/broll/`
- [ ] Edit/audio/headers; exports (60 s, 25 s short, README loop, thumbnail, optional SRT)
- [ ] User provides release description/links separately (not in trailer)
- [ ] Update release notes/README with trailer link at release
