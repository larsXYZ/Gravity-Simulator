# trailer/ — v1.4 release trailer scaffolding

Capture tooling for 1920x1080@60 raw footage (Windows, ffmpeg 8 `ddagrab`, fullscreen Release x64 build).

| File | Purpose |
|---|---|
| `director.py` | Reusable toolkit: UDP command client (`cmd`, `load_scenario`, `dump_scenario`, `get_object`, ...), Win32 `SendInput` mouse/keyboard helpers (`click`, `double_click`, `drag`, `wheel`, `key_tap`, `pan_right_drag`, `move_to`), window focus guard (`get_game_hwnd`, `focus_window`, `ensure_focus`), `Recorder` (ddagrab 60 fps cursor-hidden lossless mkv), `probe`, `still`, `mean_luma`, `contact_sheet`, `encode_review`, `launch`/`stop` (only touches its own PID). CLI: `python trailer/director.py probe|still|cmd ...`. |
| `scenes.py` | Deterministic scene builders -> `scenarios/trailer_*.json`: hero/life/layers (from `hero_base.json` H-drag dump), magnetar, remnant, landing, collision, blackhole, colony. Run `python trailer/scenes.py [names...]`. |
| `review_capture.py` | Review test-clip runner (clips 01-06) writing raw `.mkv` + MP4 + contact sheets + `captures/review/manifest.json`. Run from a hidden process: `Start-Process python -ArgumentList "trailer/review_capture.py" -WindowStyle Hidden -RedirectStandardOutput log`. |
| `finalize_review.py` | ffprobe verification table for review MP4s and raw takes -> `captures/review/verification.json`. |
| `hero_base.json` | Raw Generate-System dump (radius 600, 28 bodies) used as the deterministic base for hero/life/layer scenes. |
| `captures/` | **gitignored**. `raw/` lossless takes, `review/` playable H.264 review MP4s + manifest, `stills/` verification stills + contact sheets in `stills/sheets/`. |
| `.backup/` | **gitignored**. Original `%APPDATA%/Gravity-Simulator` files (options.json, settings.txt, savestate.json), game PID, scratch logs. |

## Critical capture notes
- Run every capture script as a **hidden/detached process** (`Start-Process python ... -WindowStyle Hidden`). A normal shell
  command opens/activates a terminal window that steals foreground from the fullscreen game and contaminates ddagrab frames.
- Call `director.ensure_focus(hwnd)` immediately before every real mouse/keyboard action and abort the take if it fails.
- `LOAD <abs path>` must use absolute paths (the game's cwd is the exe folder). `load_scenario`/`dump_scenario` already
  resolve repo-relative paths to absolute.
- `SET layer_*` / option keys write `%APPDATA%/Gravity-Simulator/options.json`; `LOAD` applies the scene's layer flags
  (but keeps the session's paused state and timestep). Back up and restore `options.json`, `settings.txt`, `savestate.json`.
- Magnetar shredding: `SET paused 1` before `LOAD`, start recorder, then `SET paused 0` so the intact scene is recorded
  before the first simulation step disintegrates every body inside the 10x zone.
- System Insight panel @1920x1080: x 1260..1900, y 70..419; controls row y~108 (search 1270..1438, type 1444..1570,
  life 1576..1702, count ~1840); header row y~140 (Mass header x~1578); data rows start y~165, pitch ~21.2 px.
  After clicking "Mass" (ascending), row 11 is Itaxaxo at y~378. Double-click a row -> camera jump + Object Info.
- Ship landing: `S` then click at world offset 80 units (camera w=640 -> screen x=1200, y=540); falls ~2.9 s, landing
  lock 60 frames (~1 s), then hold `Up` to take off.
