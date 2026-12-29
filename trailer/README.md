# trailer - golden b-roll for the v1.4 trailer

Symmetric scenes composed on the golden section. The focal body sits at 0.618 of the frame width
(0.36 when a panel is on the right), so the open side is free for a header. Orbit spacing is phi,
ring populations are Fibonacci numbers, scattered worlds use the golden angle. All takes are 1920x1080@60.

    python trailer/scenes.py            write scenes/*.json
    python trailer/preview.py "life|20|1,5,10"    background preview (scene|timestep|seconds)
    python trailer/capture.py [take..]  record fullscreen (takes over mouse and keyboard)
    python trailer/encode.py [take..]   raw -> captures/mp4 + captures/sheets

`captures/` and `.backup/` are gitignored. Capturing changes %APPDATA%/Gravity-Simulator/options.json:
back it up first and restore it afterwards.

| Take | Header | Visible layers | What develops |
|---|---|---|---|
| sunflower | Physics | none | 55 worlds in sunflower order sink into a magnetar and burst in waves. Bright full-frame flash about 7-8 s in |
| triple | Physics | none | Three gas giants waltz inward and merge into a star |
| landing | Physics | Trails | Ship lands on a moon and rides it around a ringed giant while tides pull the rings into spirals |
| shield | Physics | Trails | Six worlds break on the ship's shield one after another |
| generate_s7 (alt s21, s34) | Generate System | Habitability, Life | Drag, release, a habitable world appears inside the green zone and comes alive |
| life | Life & Civilizations | Habitability, Life | One living world becomes a civilization and settles its neighbours |
| colony | Colony Ships | Life, Trails | Opens riding along with one world, pulls back 5-18 s in to reveal the system, then a slow push-in |
| eight_gravity | Layer: Gravity Potential | Gravity Potential | Figure-eight three-star choreography |
| triad_temperature | Layer: Temperature | Temperature | Three stars on a rotating Lagrange triangle |
| triad_vectors | Layer: Gravity Vectors | Gravity Vectors | Same triangle, direction field as a colour wheel |
| flower | Layer: Trails | Trails | Eight orbits draw an eight-petalled flower |
| eight_trails | Layer: Trails (alt) | Trails | Three stars trace a figure eight |
| menu | Visualization Layers | one at a time | Options menu on the left, star in the clear; each layer on, held, off. Cursor visible |
| insight | System Insight | Life | Table opens, row selected, double-click jumps to the world and opens Object Info. Cursor visible |
| collapse | Finale | Life, Trails | 5 + 8 + 13 linked worlds; slow push-in, the star is swapped for a black hole about 6.5 s in, and the camera pulls back as the rings fall in turn |

The earlier still-camera versions of colony and collapse are in captures/mp4/still. Camera moves use the UDP
`CAM` commands and are listed in capture.py. Hands off the mouse while recording: capture.py warns about stray planets.

## Edit

`edit/cut.py` renders the trailer (`--preview` for a fast 540p version) to `captures/trailer/`; `edit/check.py v2` checks it:
cut frames against the drum hits, music joins, loudness, flash safety and motion at the start of every shot. Shots are placed
in beats of `bensound-keepitreal.mp3` (102 BPM, `edit/music.py`). `captures/trailer/cut_v1.py` is the first edit.
Rules: every cut on a beat; no shot starts static; no other layers during Generate System; headers read
"You can now ..." for new features and "... has been improved" for ones that already existed in v1.3.

Tests: `tests/manual/camera.py` (CAM commands), `tests/manual/focus.py` (input is ignored while another window is in front).

Staging notes: collapse removes the star and adds a black hole in the same instant via UDP. Most scenes
are hand-placed initial conditions; everything after the first frame is the normal simulation. Heat is
switched off in the star-choreography, flower, collapse, landing and shield scenes.
The black hole and magnetar takes in ../trailer/captures/broll are still good for the title card.

## v1.5: filming a take again

The takes of the 1.5 trailer are filmed in a hidden game, picture by picture, so the PC stays free and the movement is even
however long a picture takes (about 0.1 s each; all takes together take about 25 minutes).

    python trailer/v15/takes.py 9          films shot 9 (or a clip: 7_red); --quick for a half-size try
    python trailer/v15/review.py           small versions with the mouse drawn, and a check for jumps
    python trailer/v15/review.py --same shot10_hole_take1 shot10_hole_take2      compares two takes picture for picture

- **Build**: a Release build in a folder of its own, named by `TRAILER_GAME`: `<folder>/game` (exe, dlls, `resources`, and a
  `commit.txt` with its commit) and `<folder>/tests/sim.py` from the same commit. The first takes use ca6ec13, those from the
  reshoot (4, 4b, 5, 9, 11, 13) 9bed4f0, with which shot 1 still came out the same picture for picture;
  the third round (new 1, 5, 6, 8, 15) uses 86c7612, with which all other shots look the same.
- **What makes a take**: its file in `v15/scenes/` and `takes.py` (seed, timestep, life rate, camera, mouse, length). Each clip
  starts its own game, so nothing is left over from an earlier one. `scenes15.py` writes the scenes placed by hand,
  `takes.py --prepare` those that come out of the game (`neighbours`, `earth_people`, `sol_alive`, `throw`, `sol`).
- **Another build**: if rates have changed, run `takes.py --measure` and put what it prints into `PLAN`, then `--prepare`.
- **Clips**: `captures/broll15/raw/<clip>_take<n>.mkv`, never overwritten, not in git. `v15/takes_log.json` (in git) has a line for
  each: game, scene file and its hash, seed, settings, hashes of the scripts. To repeat an old take exactly, check out the
  `takes.py`, `recorder.py` and scene file with those hashes.
- The mouse is not in the clip: its place in each picture is in `<clip>_take<n>.frames.json`, together with the camera and bodies.
  The info window (5, 6) and the scenario menu (13) come from a second hidden game in step with the first, laid over enlarged.
- Shot 1: `incoming` in `scenes15.py` finds the start of the asteroid by going back from the impact, so it hits the desert at `FLIGHT` and just
  misses the moon (`CAIRN`). After a change there: `takes.py --measure 1`.
- Shot 7 has gravity and heat off, so that a world can stand close to its star. 12 is filmed at 1280x720 and enlarged,
  because lines and small words have a fixed size in pixels. In 11 the layer comes from a second small game: its picture with the
  layer less one without it, enlarged and added, so the lines the game draws for the selected body are left out.
- Two takes with the same files are the same picture for picture (tested with shot 1). With a black hole a few pictures differ by
  up to 6 of 255: the glow around it fades per drawn picture, not per update. The simulation is the same.

## archive/

The first round of trailer work (storyboards, b-roll scripts and raw captures), kept for reference. Its scripts expect to sit directly in `trailer/`, so they do not run from there.
