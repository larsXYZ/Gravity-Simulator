# Gravity Simulator v1.4 — Release Trailer Plan

Status: **planning ready for capture prep** (no assets captured yet). Branch `feature/v1.4`. Last updated 2026-12-27
after System Insight, Habitability layer, diagnostics/console option and options persistence landed.
Reference: 2016 trailer <https://youtu.be/2ksVjpxY5mI> — tonal/style baseline; v1.4 trailer should feel like the same
project, ten years later (same sansation font, black space, new glow/life).

## 0. Start here tomorrow

- [ ] Answer open questions in §5 (length/cuts, platforms, captions vs VO, music/licensing, caption language, 2016 callback, release links, dedicated trailer scenarios, capture build).
- [ ] Build Release x64: `cmake -S . -B build_x64 -A x64` then `cmake --build build_x64 --config Release --target Gravity-Simulator`. Post-build now copies `sansation.ttf` + `resources/shaders` next to the exe, so launch from the exe directory works directly.
- [ ] **Back up/clear `%APPDATA%/Gravity-Simulator/options.json` and `settings.txt` before capture** — options (layers, density, GUI options, Show console) now persist across launches and are also saved by UDP `SET` for option keys; scripts changing layers will otherwise leak settings into later takes and normal use. `show_console` off; reset or restore after recording.
- [ ] Reset/test OBS 1080p60 capture, UDP shot-runner script (commands in `CLAUDE.md`), and mouse-drag macro for `H`/row double-click.
- [ ] Pick 3–5 seeds for `H`; pre-record/Dump generated-system JSONs for repeatable takes; confirm diagnostics toast/badge stay hidden on clean runs (any visible warning means missing assets/error).
- [ ] Decide trailer scenarios (`scenarios/trailer_*.json`) and where captured assets/clips live.

---

## 1. Concept & goals

**Concept — "Worlds, not just orbits."** Open on a quiet habitable world, generate a whole system in one drag, then
escalate from life → cities → colony ships arcing under gravity → the invisible forces (potential, temperature,
gravity vectors, trails) made visible.

| Item | Recommendation |
|---|---|
| Primary cut | **60 s** (hard max 75 s), 16:9, 1920×1080, 60 fps, H.264 MP4 (CRF 16–18) |
| Short cut | **25 s** (9:16 1080×1920 for Shorts/Reels/TikTok, or 1:1 for feeds); same shots re-trimmed |
| Audience / platforms | YouTube (main), Steam/itch page (autoplay muted → must read with captions), Reddit r/Simulated, r/cellularautomata, r/space, GitHub README (link + short webm/GIF loop ≤ 10 s) |
| Tone | **Calm / cosmic** first 40 s (ambient pad, slow push-ins), then a controlled swell at colony ships + civ climax. Not a hype reel, not a devlog. |
| Audio | Text-only captions recommended. One licensed ambient/cinematic track (~60 s, builds around 0:29 and 0:52), soft SFX: UI tick/whoosh on layer toggles, deep boom on collision/explosion, bright chime on evolution events, radio chirp on colony-ship launch. No voiceover in v1 (keep text-only for silent autoplay). |
| Text style | White sansation (`resources/sansation.ttf`), 1 short sentence per shot, max 2 lines, soft dark pill `rgba(0,0,0,110)` matching the app's ticker; violet accent `#A05AFF` (`160, 90, 255`, launcher v1.4 color) only for version/end card. |
| Capture build | **Release x64** if available (`--skip-launcher`), else current build; 60 fps target (game caps at `FRAMERATE = 60`). |

---

## 2. What to show — feature priorities

Ranked by trailer value. Each gets **one hero shot**; everything else is supporting context.

| Rank | Feature | Hero shot | Notes / source |
|---|---|---|---|
| 1 | **Life & civilizations** (new) | Time-lapse on the generated habitable world: F4 life rings/cities grow, ticker rows fire ("reached Global" etc.), civ MST lines appear | Levels: Unicellular → Multicellular → Tribal → Global (5) → Interplanetary (6) → Colony (7); cities/stations scale with biomass; ticker shows newest 3, bottom-left, hover draws line to planet, click opens Object Info |
| 2 | **Colony ships under gravity** (new) | `Testians` ship leaves Homeworld, curves visibly around Sol, intercepts Targetia, settles without explosion; second civ line lights up | `scenarios/colonization_test.json`; ships slow, steer to intercept, retarget if destination develops a civ, ~20% colonization rate, ≤16 concurrent, colonies can settle any solid world (`f4f9b14`); natural life stays terrestrial-only |
| 3 | **Generate System tool (H)** (new) | Drag circle preview → release → star + planets + moons + asteroid belt + dust appear, already in stable Hill-spaced orbits, one world in the habitable band | `H` tool; guaranteed 298 K terrestrial world (atmo 300, ~95k biomass), 24 asteroids + 120 dust; ~30 bodies, level 5 life by ~5,200 updates |
| 4 | **Visualization layers** (new) | Same system, layers toggled in rhythm: F2 gravity potential → F3 temperature → F6 direction-colored gravity vectors → F8 long orbital trails → F4 life → **F10 Habitability** (union across atmospheres); one compact white indicator window bottom-right lists active layers comma-separated on one line | Six layers: F2/F3/F4/F6/F8/F10; `SET layer_*`, `viz_density` 0–100 (50 default, 100 = 6 px), `max_particles`; white minimal indicator window left of icon cluster; GUI must stay on (`gui 1`) for indicator/F1 hides it |
| 5 | **System Insight** (new, implemented) | 3–4 s: F9 opens live body table (default sorted by Mass descending); click column header to re-sort; filter by search/Type/Life; double-click row → camera jumps to body + Object Info opens; F5/F7 save/load beat | Columns: Name, Type, Mass, Radius, Temp, Speed, Life; header-click sorting only (no sort dropdown/asc button); Focus/Info buttons; no world-space marker; `SET system_insight 1`, `KEY F9`; double-click requires real mouse macro |
| 6 | **Trajectory predictor rewrite** (improved) | Curved predicted path wrapping past a giant, bending into a star; ship follows it | Ship tool cycles via R-Ctrl (Energy cannon / Grapple Hook / Trajectory Prediction); `pred_bodies`, `pred_mass_ratio` (0.05), `pred_corridor` |
| 7 | **Save states F5/F7** (new) | Small beat only: F5 → "State saved", F7 → state restored (paused/timestep/life preserved) | `saveStatePath()` = `%APPDATA%/Gravity-Simulator/savestate.json`; UDP `DUMP`/`LOAD` for scripted shots |
| 8 | **Launcher / v1.4** (new) | End card: dark `#141414`, underlined " GRAVITY SIMULATOR ", violet **v1.4**, logo | Launcher is 300×195 → **recreate** in editor at full res, don't upscale the window |

**Older-but-impressive staples (context, 8–10 s total):** collisions/heating/explosions with bloom, stellar
evolution (fuel burn → remnant → neutron star / black hole disc), proto-system (`G`) or random systems, orbit
building (`O` / `A` tools, rings `Q`), energy cannon / ship. **Leave out:** options menu walkthroughs, sliders,
save-file dialogs, benchmark/UDP/dev tooling, minor bugfix lists, long unaccelerated waits, mouse cursor.

---

## 3. Storyboard — primary cut (60 s, 16:9)

| Time | Shot / action | Camera & motion | Caption | Features active | Setup (scenario / tool / UDP / seed) | Why it's here |
|---|---|---|---|---|---|---|
| 0:00–0:05 | **Cold open:** a lone terrestrial world sits in black; F3 temperature layer fades in, soft habitable band hugs its orbit; a tiny life ring pulses on | Slow push-in from wide, 5–8 % over 5 s | "Every world starts empty." | F3, F4, bloom | Release build `--skip-launcher --windowed --width 1920 --height 1080 --udp-server 5555 --seed 42`; `LOAD` a generated-system dump (or pre-recorded `H` result) with habitable world focused; `SET layer_temp 1`, `SET viz_density 75`, `SET paused 1` during layer fade then unpause; `KEY F` follow world | Quiet hook; immediately shows the new "look through the simulation" idea |
| 0:05–0:11 | **Proof it's a real sim:** 4 quick 1.5 s cuts — proto-system orbits (`G`), collision → fragment explosion + bloom flash, black-hole disc, remnant | Hard cuts on SFX hits; slight punch-in each | "Gravity Simulator" (small title) → "A universe that runs on real physics." | bloom, heat, explosions, remnants | `RESET`; `ADD` scripted via UDP (sun + 2 bodies on grazing orbit), `TIMESTEP 30`, `UNPAUSE`; second take: `ADD … NEUTRONSTAR` / `BLACKHOLE` near a star | Establishes physics credibility + visual fidelity in 6 s |
| 0:11–0:19 | **Generate System (H):** drag preview circle grows, release → star, planets, moons, asteroid belt and dust pop in, already orbiting cleanly. Zoom out to reveal belt + dust | Start close on drag preview; released orbit widens to full system; slow zoom-out | "One drag. A stable system — with a habitable world." | dust, moons, belt, thermal shine | `RESET`; `KEY H` + mouse-drag macro (or pre-saved JSON via `LOAD`); `SEED <pick best of 3–5>`; `SET fuel_burn 0` for reproducible takes; `SET gui 1` so preview text/tool is readable | New headline feature + clean "it just works" beat |
| 0:19–0:30 | **Life finds a way:** time-lapse on the habitable world — life rings thicken, city/station pixels appear, ticker rows slide in at bottom-left; zoom in so the planet fills ~1/3 frame | Slow continuous push-in; jump-cut speed steps (each evolution stage) matched to music pulses | "Life emerges. Evolves. Builds cities." | F4 life drawing, civ visuals, ticker | Same generated system; `SET paused 0`, `SET timestep 60–120` or batched `STEP` (note: `STEP` blocks UDP while running; one `STEP` can cover a stage then resume); `KEY F` follow habitable world; pause for 2 s on ticker before next cut | Emotional core; shows the new life/civ visuals and ticker |
| 0:30–0:41 | **Colony ships:** cut to Sol system; `Testians` ship launches from Homeworld, arcs slowly around the star, lands on Targetia; Targetia gains life ring + joins civ lines (MST) | Follow the ship (medium zoom) with gentle drift; hold wide for settle; optional 0.5× speed ramp mid-arc | "Civilizations cross space under real gravity." | Colony ships, F4, civ MST lines, ticker ("… colonized …") | `LOAD scenarios/colonization_test.json` (seed 42, timestep 10); `SET gui 1`; let run in real time (ship is slower now → visible curvature); record 3–4 takes/seed variants, pick cleanest arc; hold `SET layer_life 1` | The "wow, they're alive" payoff and the most novel sim behavior |
| 0:41–0:51 | **See the forces:** same system paused/running, toggles in rhythm on beats: F2 potential → F3 temperature → F6 vectors (direction-colored) → F8 trails (orbits traced) → F10 Habitability (widened union band) → all stacked with F4; single compact indicator line bottom-right lists active layers; briefly show `viz_density` refine | Locked-off wide; hard cut per toggle (no dissolve, so the change reads); final 2 s slow zoom-out with trails | "Gravity potential. Temperature. Habitability. Every orbit traced." | F2, F3, F4, F6, F8, F10, indicator window | `SET layer_* 1/0` via UDP at beat times (or `KEY F2/F3/F6/F8/F10`); pre-run the system ~60–120 s (or `STEP`) so trails have loops; `SET viz_density 25` vs `100` on one toggle for a 1 s pop; `SET gui 1` for indicator window; back up `options.json` first | Shows new layer stack + shared density slider in the most legible way |
| 0:51–0:55 | **Inspect & save:** F9 opens System Insight (default Mass descending), header click re-sorts, filter/search narrows rows, double-click a row → camera jumps to that body and Object Info opens (compact window with thin corner connector line); quick F5 → "State saved" → F7 flash | Locked-off UI shot; 1 short push-in after double-click focus | "Inspect every world. Save any moment." | System Insight, Object Info, save states | `SET system_insight 1` or `KEY F9`; `LOAD` a multi-planet evolved system; mouse macro for header click + row double-click; `KEY F5`, `KEY F7`; default table sorted by Mass | Real System Insight UI + Object Info payoff; no placeholder needed |
| 0:55–1:00 | **Climax + end card:** wide pull-back on evolved multi-world civilization: trails + civ lines + ticker + bloom; cut to black on final note → end card | 2 s pull-back; 3 s static end card with subtle logo fade | End card: **GRAVITY SIMULATOR** / **v1.4 — out now** (violet) / GitHub: `[TBD URL]` · itch.io: `[TBD URL]` · "Free & open source · Windows" | All layers, bloom | Composite of best evolved-system take (generated system after full timelapse or colony scenario after 2nd colonization); end card built in editor (sansation, `#141414`, violet `#A05AFF`, `resources/logo/logo.png`) | Payoff image + clear where-to-get-it |

### Short cut (25 s, 9:16 or 1:1)
0:00–0:03 habitable world + F3 band ("Every world starts empty") → 0:03–0:07 `H` drag-release ("One drag. A stable system.") →
0:07–0:12 life/civ timelapse + ticker ("Life emerges. Builds cities.") → 0:12–0:17 colony ship arc + settle
("Civilizations cross space under real gravity.") → 0:17-0:22 layer stack flashes (F2/F3/F6/F8/F10) → 0:22–0:25 end card
(v1.4 + links). Either re-capture at `--width 1080 --height 1920` or crop/zoom 16:9 master (re-capture preferred for
life/ship shots where the subject is near frame center).

---

## 4. Production plan

### Capture approach
- **Recorder:** OBS Studio, Scene = Game/Window Capture of `Gravity Simulator` window (test Game Capture first; fall back to Window Capture; **uncheck "Capture cursor"**). Record 1920×1080 @ 60 fps, MKV (CQP/CRF ~16), remux to MP4 after. Windows Game Bar only as backup. `.claude/screenshot.py` / `PrintWindow` are for stills & thumbnails, not video.
- **Launch:** `cd <Release exe dir> && ./Gravity-Simulator.exe --skip-launcher --windowed --width 1920 --height 1080 --udp-server 5555 --seed 42`
  - Avoid `--fullscreen` (alt-tab/resolution risk). Keep Windows display scaling at 100 % or verify OBS gets true 1920×1080 pixels.
  - Fresh builds now copy `sansation.ttf` + `resources/shaders` next to the exe automatically via CMake post-build; if assets go missing, diagnostics toasts/badge + `%APPDATA%/Gravity-Simulator/last.log` reveal the issue instead of failing silently.
  - `options.json` persists layer toggles/density/other options across launches and UDP `SET` of option keys writes it; back up/reset before capture and restore afterward so takes are deterministic and the user's settings aren't left changed.
  - Optional 2560×1440 master for punch-ins if the machine holds 60 fps; otherwise push in on 1080p sparingly.
- **Determinism:** UDP automation script per shot (Python `cmd()` from CLAUDE.md): `RESET`/`LOAD`, `SET seed N`, `SET paused 1`, `SET timestep`, `STEP n`, `SET layer_* 0/1`, `SET viz_density`, `SET gui`, `SET fuel_burn 0`, `KEY F2…`, `KEY F5/F7`, `LOAD scenarios/<file>.json`, `DUMP <path>` to snapshot a good system for re-takes. `SEED n` reseeds all RNG. `STEP n` advances synchronously (blocks UDP while stepping; keep n modest in Debug, fine in Release).
- **H drag & clicks:** not UDP-exposed — drive real mouse (`SendInput` / `mouse_event` with `SetForegroundWindow` + `AttachThreadInput`, see `todo/README.md`), or bake the generated system via mouse macro once and `DUMP`/save JSON for re-takes. Record the drag preview as its own take, then the release.
- **Show/hide HUD:** `SET gui 0` (or F1) hides all TGUI **plus** ticker, event link and legends — use for pure-space beauty shots only. For ticker/legends keep `gui 1`; cropped close-ups in editor hide the left panel. Show GUI deliberately (tool dropdown, Generate System preview text) when the UI *is* the feature.
- **Editor:** DaVinci Resolve (free) or Premiere/CapCut. Captions as overlay clips with `resources/sansation.ttf` (same as app), white text on pill `rgba(0,0,0,110)`, 3–5 s each, safe margins for 9:16 crop. End card recreated (not screen-grabbed). Zoom/pan keyframes on stills/allowed takes; **speed ramps** 0.5× on colony-ship mid-arc and explosion; **hard cuts on music beats** for layer toggles, 6–10 frame dip-to-black between chapters, no flashy transitions.
- **Editing notes:** keep each shot 4–10 s; mute game audio; normalize mix to −14 LUFS (YouTube); -12 dB music duck under SFX hits; leave 0.5 s tail silence before end card. Export master 1080p60 H.264 + 25 s short + 8 s silent loop webm/GIF for README (optional: 10 s 1280×720 version for embed).

### Capture checklist / scene list (one folder per shot: `trailer/S##_<name>/`)
- [ ] Pre-req: Release x64 build ready; options.json/settings.txt backed up & reset for capture; System Insight + Habitability layer confirmed working; 3–5 candidate seeds chosen for `H` (deterministic `--seed`), trailer scenarios saved (if new: `scenarios/trailer_*.json` — to be created by capture task, not this plan).
- [ ] `S01_habitable_cold_open` — generated system, habitable world focused, F3 fade-in
- [ ] `S02a_proto`, `S02b_collision_explosion`, `S02c_blackhole`, `S02d_remnant` — physics montage
- [ ] `S03_generate_system_drag` — `H` preview + release, full system, zoom-out to belt/dust
- [ ] `S04_life_timelapse` — habitable world push-in, stages 1→5, ticker rows visible
- [ ] `S05_colony_ship_arc` (×3 takes) — `scenarios/colonization_test.json`, launch → curved flight → settle → MST line
- [ ] `S06_layers_stack` — F2 / F3 / F6 / F8 / F4 / F10 toggles + `viz_density` change, comma-separated layer indicator window visible
- [ ] `S07_system_insight` — real F9 table (default Mass sort), header click, search/filter, double-click row → camera jump + Object Info corner line, F5/F7 beat
- [ ] `S08_climax_wide` — evolved multi-world civ, trails + civ lines + ticker + bloom
- [ ] `S09_end_card` — editor-built v1.4 card
- [ ] Audio: track + license file; SFX pack; caption SRT/timings

### Assets list
- `resources/logo/logo.png` (end card/thumbnail; `.ico` for launcher icon shot), `resources/sansation.ttf` (captions/end card).
- Launcher reference: title " GRAVITY SIMULATOR " underlined, `v1.4` violet `160,90,255`, bg `20,20,20`.
- Music track (TBD, with license), SFX pack (whoosh/click/boom/chime/chirp — royalty-free or synthesized), optional end-card tagline.
- OBS scene collection + Python UDP shot-runner script + `scenarios/colonization_test.json` (plus any new trailer scenarios if approved).
- Deliverables: `trailer/gravity_simulator_v1.4_trailer_1080p60.mp4`, `..._short_25s_9x16.mp4`, `..._readme_loop.webm/.gif`, thumbnail PNG, captions `.srt`.

### Effort estimate (1 person, assumes assets/scenario ready)
| Phase | Time |
|---|---|
| Prep: OBS setup, UDP shot-runner, seed/scenario selection, mouse-drag macro | 3–5 h |
| Capture: all scenes + 2–3 re-takes of colony-ship/life timelapse | 4–6 h |
| Edit primary 60 s (cuts, captions, end card, speed ramps) | 5–8 h |
| Audio sync, mix, licensing check | 1–2 h |
| Short 25 s cut + README loop + exports | 2–3 h |
| Review/fixes | 1–2 h |
| **Total** | **~16–26 h (2–3 working days)** |

---

## 5. Open questions / decisions needed from user

1. **Length & cuts:** 60 s primary + 25 s vertical short OK, or 75 s / shorter 30 s only?
2. **Platforms & aspect ratios:** YouTube + GitHub README only, or also Steam/itch page, Reddit, Shorts/Reels/TikTok (9:16), 1:1?
3. **Tone & voiceover:** calm cinematic with text-only captions (recommended) vs VO narration vs punchier music-led edit?
4. **Music:** specific track/artist, or pick a royalty-free cinematic ambient track (~60 s build) and record its license? Budget for music?
5. **Caption language:** English only, or English + Norwegian (or subtitle file for more)?
6. **2016 callback:** include a 1–2 s "2016 vs 2026" gag/glow-up beat (fun for Reddit/GitHub), or keep it purely forward-looking?
7. **System Insight shot (resolved default):** real UI is implemented and will be captured (default Mass-desc sort, header-click re-sort, filters, double-click camera jump + Object Info). Confirm if you want any specific click path shown (e.g. sort by Temperature or Life, search/filter demo) vs the default plan.
8. **Colony rule wording (resolved):** colonies can settle any solid ROCKY/TERRESTRIAL world via tech (commit `f4f9b14`); natural life stays TERRESTRIAL-only. Captions can say "any solid world".
9. **Release links & date:** GitHub Releases URL, itch.io/Steam URL, release date/"out now" wording; is the release free/open source to state on the card?
10. **Dedicated trailer scenarios:** may the trailer work create `scenarios/trailer_*.json` (curated evolved/collision systems) and keep them in the repo, or should captures be self-contained?
11. **Capture build:** is a Release x64 build available for 1080p60 capture (Debug `STEP` is slow), and can the capture machine run 2560×1440 for punch-in masters?
12. **README:** add trailer link (and short loop) to README at release, and a short "Features" section for v1.4?
