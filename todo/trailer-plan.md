# Gravity Simulator v1.4 — Release Trailer Plan

Status: **planning ready for capture prep** (no assets captured yet). Branch `feature/v1.4`. Updated 2026-12-27 after v1.4 polish (colony ships, remnant cooling/HZ, ship landing, single-row System Insight).
Reference: 2016 trailer <https://youtu.be/2ksVjpxY5mI> — same project, ten years later (same sansation font, black
space, new glow/life).

## Trailer tone rules

- **This is a trailer, not a changelog.** Show the new features; never explain rule changes, balance numbers,
  internal mechanics, controls or implementation details.
- Captions are short mood lines (1 sentence, max 2 lines), not documentation. Let gameplay visuals carry the feature.
- Group features into chapters with hard cuts on beats: **Worlds → Life → Civilizations → Layers → Insight → End card**.
- No UI walkthroughs/sliders/dialogs; show UI only when the UI *is* the feature (short, clean shots).
- Target: **60 s primary cut** (hard max 75 s), 16:9 1080p60 + **25 s vertical short** (9:16 1080×1920).
  Calm/cosmic ambient track with a swell around colony ships; text-only captions; violet `#A05AFF` (v1.4) only on
  the version/end card. Platforms: YouTube, Steam/itch, Reddit, GitHub README loop (≤10 s webm/GIF).

## What to show (hero moments)

1. **A living universe** — life rings, cities/stations and civilization links growing on a habitable world; event ticker.
2. **Colony ships under real gravity** — a slow gravity-curved transfer arc reliably reaches another world and lands a colony; civilizations spread.
3. **Generate System (H)** — one drag releases a complete stable star system: star, planets, moons, asteroid belt, dust.
4. **Visualization layers** — the invisible made visible: Gravity Potential, Temperature, Gravity Vectors, long orbital
   Trails, Life, and the new **Habitability** layer; one compact indicator line lists active layers.
5. **System Insight** — live sortable/filterable body table with single-row controls (search/type/life/count); sort by
   column, double-click a world → camera jumps to it and Object Info opens with its thin corner line.
6. **Save states** — quick F5 “State saved” / F7 restore beat.
7. **Physics showcase (context)** — collisions, heat/explosions with bloom, black holes, proto-systems, **magnetar
   magnetic Roche field tearing apart an asteroid/planet from afar**, **player ship landing on a rocky world** (with
   shield impact on a fast pass), and **slow-cooling white dwarfs/pulsars whose habitable zone persists and slowly
   shrinks** (shown via the Habitability/Temperature layers, not rings).
8. **v1.4 end card** — recreated launcher look: dark `#141414`, underlined “ GRAVITY SIMULATOR ”, violet **v1.4**, logo,
   links/QR placeholders.

## Storyboard — 60 s primary cut

| Time | Shot / action | Caption | Why it's here |
|---|---|---|---|
| 0:00–0:05 | **Cold open:** lone habitable world in black; Temperature layer fades in around it, life ring pulses | “Every world starts empty.” | Quiet hook + new look |
| 0:05–0:11 | **Physics montage:** quick cuts — proto-system orbits, collision/explosion + bloom, black-hole disc, magnetar shredding a world from afar, slow-cooling white dwarf/pulsar habitable zone (Habitability/Temperature layer), player ship touching down on a rocky world | “A universe that runs on real physics.” | Credibility, visual punch |
| 0:11–0:19 | **Generate System (H):** drag preview → release → star, planets, moons, asteroid belt and dust appear orbiting cleanly; zoom out | “One drag. A whole system.” | Headline toy feature |
| 0:19–0:30 | **Life timelapse:** push-in on the habitable world; rings/cities grow, ticker rows slide in | “Life emerges. Evolves. Builds cities.” | Emotional core |
| 0:30–0:41 | **Colony ship:** slow transfer arc curves around the star and reliably reaches its target world; new colony lights up + links appear | “Civilizations cross space under real gravity.” | Most novel simulation payoff |
| 0:41–0:51 | **Layer rhythm:** same system, hard cuts on beats: Gravity Potential → Temperature → Gravity Vectors → Habitability → Trails → Life; indicator line updates; density pop; optional slow-cooling remnant HZ beat | “See the forces behind every orbit.” | Shows the layer toolkit at a glance |
| 0:51–0:55 | **Inspect & save:** System Insight opens with its compact single-row controls + count, header click re-sorts, double-click a world → camera jumps + Object Info with corner line; F5/F7 flash | “Inspect every world. Save any moment.” | Real UI feature payoff |
| 0:55–1:00 | **Climax + end card:** wide pull-back on evolved multi-world civilization with trails/civ lines/bloom → cut to end card | **GRAVITY SIMULATOR** / **v1.4 — out now** / links | Payoff + release call to action |

**Short cut (25 s, 9:16):** habitable world + temperature → Generate System → life timelapse → colony ship → layer flashes → end card.

## Production notes

- **Capture (automated, 1920×1080 @ 60 fps):** no OBS needed — ffmpeg 8 `ddagrab` Desktop Duplication source captures the full 1920×1080 screen at ~60 fps (`-f lavfi -i "ddagrab=framerate=60:draw_mouse=0:output_idx=0" -vf hwdownload,format=bgra`), tested 119 frames in 2 s. Run release x64 fullscreen (`--skip-launcher --fullscreen --width 1920 --height 1080 --udp-server <port>`) since primary monitor is 1920×1080; launch/control via a Python director script using UDP + SendInput/mouse macros, record per-shot lossless intermediates (`libx264 -preset ultrafast -qp 0 -pix_fmt yuv444p` → `captures/raw/S*.mkv`), extract frames for visual verification, then edit/export with ffmpeg. (`OBS` window capture is optional fallback; `gdigrab` only reached ~31 fps.) Release x64 build:
  (`cmake -S . -B build_x64 -A x64`, `cmake --build build_x64 --config Release --target Gravity-Simulator`).
  Fresh builds copy `sansation.ttf` + `resources/shaders` next to the exe automatically.
- **Before capture:** back up/reset `%APPDATA%/Gravity-Simulator/options.json` and `settings.txt`. Options persist across
  launches and UDP `SET` for option keys writes `options.json`; restore afterward. Clean launches show no diagnostics.
- **Shot runner:** Python UDP helper (`CLAUDE.md`) for `LOAD`/`RESET`/`SET layer_*`/`SET viz_density`/`SET gui`/`KEY F*`/
  `STEP`/`DUMP`; mouse macros (`SendInput`/`mouse_event` with foreground focus) for `H` drag, header click, row
  double-click. Pre-save generated systems via `DUMP` for repeatable takes; pick 3–5 good seeds.
- **HUD:** `gui 0`/F1 for pure-space beauty shots; keep `gui 1` when showing ticker, layer indicator, System Insight or Object Info.
- **Edit:** DaVinci Resolve/Premiere/CapCut; captions in `resources/sansation.ttf` white on soft dark pill; hard cuts for
  layers, 0.5× speed ramp on colony arc/explosion, subtle push-ins on stills; recreation of launcher/end card at full
  res (not upscaled). Export 1080p60 H.264, 9:16 short, README loop, thumbnail, captions `.srt`.
- **Assets:** `resources/logo/logo.png`, `resources/sansation.ttf`, licensed ambient track + SFX, OBS scene/UDP script,
  optional `scenarios/trailer_*.json` snapshots, end-card links/QR.
- **Effort:** ~16–26 h total (prep 3–5 h, capture 4–6 h, edit 5–8 h, audio 1–2 h, short/exports 2–3 h, review 1–2 h).

## Capture checklist

- [ ] Release x64 ready; `options.json`/`settings.txt` backed up & reset; OBS + UDP runner tested
- [ ] Seeds/scenes chosen (`scenarios/colonization_test.json` + dumped generated system snapshots)
- [ ] S01 cold open, S02 physics montage (incl. slow-cooling remnant habitable zone via layer + ship landing/shield), S03 Generate System drag, S04 life timelapse, S05 colony ship transfer arc + colony
- [ ] S06 layer rhythm (all six layers + indicator line), S07 single-row System Insight + Object Info corner line + F5/F7, S08 climax wide
- [ ] Music + SFX + captions; S09 end card; exports (60 s, 25 s short, README loop, thumbnail)

## Open questions for tomorrow

1. **Length/cuts:** 60 s primary + 25 s vertical short, or different?
2. **Platforms:** YouTube/GitHub only, or Steam/itch/Reddit/Shorts too?
3. **Tone/audio:** calm text-only captions (recommended), voiceover, or music-led punchy cut?
4. **Music:** choose royalty-free track vs specific track/budget?
5. **Captions language:** English only or English + Norwegian/subtitles?
6. **2016 callback:** include a 1–2 s “2016 vs 2026” glow-up beat?
7. **Dedicated trailer scenarios:** keep `scenarios/trailer_*.json` in repo or self-contained captures?
8. **Release links/date:** GitHub Releases, itch/Steam, “out now” wording, free/open-source line?
9. **README:** add trailer/loop link and short feature section at release?
