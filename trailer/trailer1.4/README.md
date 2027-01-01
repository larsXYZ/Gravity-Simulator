# trailer - golden b-roll for the v1.4 trailer

Symmetric scenes composed on the golden section. The focal body sits at 0.618 of the frame width
(0.36 when a panel is on the right), so the open side is free for a header. Orbit spacing is phi,
ring populations are Fibonacci numbers, scattered worlds use the golden angle. All takes are 1920x1080@60.

    python trailer/trailer1.4/scenes.py            write scenes/*.json
    python trailer/trailer1.4/preview.py "life|20|1,5,10"    background preview (scene|timestep|seconds)
    python trailer/trailer1.4/capture.py [take..]  record fullscreen (takes over mouse and keyboard)
    python trailer/trailer1.4/encode.py [take..]   raw -> captures/mp4 + captures/sheets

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

`edit/cut.py` renders the trailer (`--preview` for a fast 540p version) to `captures/trailer/trailer1.4/`; `edit/check.py v2` checks it:
cut frames against the drum hits, music joins, loudness, flash safety and motion at the start of every shot. Shots are placed
in beats of `bensound-keepitreal.mp3` (102 BPM, `edit/music.py`). `captures/trailer/trailer1.4/cut_v1.py` is the first edit.
Rules: every cut on a beat; no shot starts static; no other layers during Generate System; headers read
"You can now ..." for new features and "... has been improved" for ones that already existed in v1.3.

Tests: `tests/manual/camera.py` (CAM commands), `tests/manual/focus.py` (input is ignored while another window is in front).

Staging notes: collapse removes the star and adds a black hole in the same instant via UDP. Most scenes
are hand-placed initial conditions; everything after the first frame is the normal simulation. Heat is
switched off in the star-choreography, flower, collapse, landing and shield scenes.
The black hole and magnetar takes in ../trailer/captures/broll are still good for the title card.

## archive/

The first round of trailer work (storyboards, b-roll scripts and raw captures), kept for reference. Its scripts expect to sit directly in `trailer/trailer1.4/`, so they do not run from there.
