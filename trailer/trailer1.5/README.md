# Trailer 1.5

Plan and notes: `todo/trailer-1.5.md`. Music: `bensound-cozycoffeehouse.mp3` (licensed, not in git).

## Filming a take again

The takes of the 1.5 trailer are filmed in a hidden game, picture by picture, so the PC stays free and the movement is even
however long a picture takes (about 0.1 s each, 0.3 with four games at once; all takes together take about 25 minutes).

    python trailer/trailer1.5/takes.py 9          films shot 9 (or a clip: 7_red); --quick for a half-size try
    python trailer/trailer1.5/review.py           small versions with the mouse drawn, and a check for jumps
    python trailer/trailer1.5/review.py --same shot10_hole_take1 shot10_hole_take2      compares two takes picture for picture

- **Build**: a Release build in a folder of its own, named by `TRAILER_GAME`: `<folder>/game` (exe, dlls, `resources`, and a
  `commit.txt` with its commit) and `<folder>/tests/sim.py` from the same commit. The first takes use ca6ec13, those from the
  reshoot (4, 4b, 5, 9, 11, 13) 9bed4f0, with which shot 1 still came out the same picture for picture;
  the third round (new 1, 5, 6, 8, 15) uses 86c7612, with which all other shots look the same.
  The fourth round (all shots, for the first cut) uses b6c10a9. New in it: worlds of the new mass limits (no round world
  below 5, giants from 120), shot 1 hits at 6.6 s and has its lights at 12 s, so it can be used from its first picture; in 5 the icy moon weighs 7.5
  (above 30% of the dry world, else tides tear it first) and both start so that the merged world stays on a round orbit and its sea open; 8 shows the
  neighbour before it lights up; 9 keeps the whole arc in the picture.
  The fifth round (`versions.py`, five versions of each shot) uses 824d376, kept in `captures/film_final`, now the default: the size of a world depends on what it is made of.
- **Which take to use**: `captures/broll15/best.json` (clip, take, length, seconds of useful moments). `takes.py` can run several times at once
  (3 or 4), one clip each; two runs must not film the same clip.
- **What makes a take**: its file in `scenes/` and `takes.py` (seed, timestep, life rate, camera, mouse, length). Each clip
  starts its own game, so nothing is left over from an earlier one. `scenes15.py` writes the scenes placed by hand,
  `takes.py --prepare` those that come out of the game (`neighbours`, `earth_people`, `sol_alive`, `throw`, `sol`).
- **Another build**: if rates have changed, run `takes.py --measure` and put what it prints into `PLAN`, then `--prepare`.
- **Clips**: `captures/broll15/raw/<clip>_take<n>.mkv`, never overwritten, not in git. `takes_log.json` (in git) has a line for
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

## Five versions of each shot, to choose from

    python trailer/trailer1.5/versions.py -j 4 5B 8         films version B of shot 5 and all of shot 8 (four at a time); --list, --quick, --scenes
    python trailer/trailer1.5/choices.py [5 8]              captures/broll15/choices.json, a video of A to E per shot and overview.png in captures/choices/
    python trailer/trailer1.5/edit/cut.py --pick "1C 2E 10aE 10bB" --name preview_mine --preview       the cut with these versions, A for the rest
    python trailer/trailer1.5/edit/check.py --name preview_mine

A is the shot of the first cut, B to E are slightly different with the same moments at the same seconds (what is different: `choices_text.json`).
Shot 10 is two: `10a` the hole, `10b` the supernova. Takes are called `<clip>_<version>_take<n>`; the newest finished one counts.
For another build: `takes.py --measure`, `PLAN`, `takes.py --prepare`, `versions.py --scenes`; the times in the scenes of B to E are measured by
themselves and kept in `scenes/v_times.json`. A world that stands close to another needs more than 30% of its mass, else tides tear it.
Without `--pick`, `cut.py` works with `best.json` as before.

Second round, after the user's choice: 3F-J, 4F (info window in the empty space), 6F-H and 15F-H (rows of the info window emphasised), 13F-H (saving a
scenario): `choices.py --new` makes `new_shot03.mp4` ... and `overview_new.png`. Shots 3, 4 and 5 now share the header "Worlds now change over time",
which stays in one place when their pictures allow it. The emphasis (`EMPHASIS` in `versions.py`: a green frame, other rows faded, rows lifted out and
enlarged) is made in the edit only; `cut.py` takes the places of the rows from `rows` in the `.frames.json`, where the take writes them for every picture.
In 13F-H the title is typed letter by letter in the second hidden game, by messages to its own window.
9F-J (the framings of 9A-E) are filmed with `captures/film_air`, where the air of a torn world goes first: `TRAILER_GAME=.../captures/film_air`.

## Filmed again with clouds and gas clouds, and two new shots (2026-12-31)

    set TRAILER_GAME=<...>/trailer/trailer1.5/captures/film_15        (519c1e8; without it the older film_final is used)
    python trailer/trailer1.5/versions.py -j 4 3F2 16 17              -j counts games: a clip with a window, menu or layer takes two
    python trailer/trailer1.5/edit/cut.py --name NAME [--preview] --pick "1C2 2D2 3F2 4F2 5K2 6H2 7E2 8A2 9G2 10aE2 10bE2 11A2 12A2 13G3 14D2 15H2 16C 17C2"
    python trailer/trailer1.5/choices.py --again                      new_features.mp4 (16 and 17, A to C) and reshoot_overview.png (old and new takes)

- `C2`, `D2` ... are the chosen versions filmed again; `C`, `D` ... are still there with their old takes. `trailer_1.5_new2.mp4` is the cut above, `trailer_1.5_new.mp4` the same with 13G2 and 17B, `trailer_1.5_final.mp4` the one before.
- Clouds go by the age of a world, one turn in 126,000 time units (`TURN` in `versions.py`): the age in the scenes of 3, 4, 9 and 14 puts them where they do not hide the story.
- 3 to 6 and 13 have smaller or higher windows, because the info window has the rows Gravity and Clouds and the menu has four scenarios. 12A2 goes faster after the throw.
- **16, gas clouds**: 190 clouds almost at rest, nothing else. The seed is one with which a star is born after about 4 s; its moment is measured, with the same steps as in the take.
- **17, a world of one's own**: the mouse drags the sliders of the Object Editor in the second hidden game, and the world in the picture gets the same mix for every picture (`COMPOSE`).
  In 519c1e8 a click with the mouse on the list "Made of" changes nothing, so 17C sets the kind by `UI SET` at the moment of the click: use 17C2 instead, where the mouse chooses it.
  17C2 and 13G3 (the mouse does not cross the scenarios of the game, so no descriptions show) are filmed with `captures/film_15b` (f9d8ce9), where the list works; nothing else differs from film_15.
- **The longer cut**: with 16 or 17 in `--pick`, `use_long()` in `cut.py` changes the part after the supernova: 16 on beats 103-111 (star on beat 108), layers 111-120, 17 on 120-130, throw 130-136 (two beats
  less), saving 136-144, end card from 144; 104.3 s. The song jumps from bar 16 to 12 as before and from 24 to 30 at beat 112. Without them the cut is as it was.
- **More time for what is torn apart** (`trailer_1.5_new3.mp4`): the same picks with `9G3` instead of `9G2`; `9G3` in `--pick` switches this on (`use_long(2)`). 9G3 is the scene and framing of 9G2 filmed with
  smaller timesteps from the first streams on (`slow` in `versions.py`, `captures/film_15b`): 18 beats instead of 12, breakup on beat 96. The black hole has 5 beats instead of 3: the same take 10aE2 from the moment the
  star is torn open. All later shots are 8 beats later, 109.6 s. The song goes back from bar 16 to 10 instead of 12, so the supernova (beat 108) and all after it have the same music as before.
- **The finished game** (`trailer_1.5_new4.mp4`, `trailer_1.5_new4P.mp4`, game `captures/film_15c`, 3198d22): new3 with every shot that shows a window filmed again (3F3 4F3 5K3 6H3 13G4 15H3 17C3: Object Info
  has the button Follow) and 16C2 (clouds become part of heavier bodies). The same scenes and cameras; all other shots came out the same and keep their takes.
  `cut.py --name NAME [--preview] --pick "1C2 2D2 3F3 4F3 5K3 6H3 7E2 8A2 9G3 10aE2 10bE2 11A2 12A2 13G4 14D2 15H3 16C2 17C3"`; with `16P` instead of `16C2` it is new4P.
  16P is a proto-system made with the tool of the game (`proto` in `versions.py`, seed 6, radius 400): with radius 600 the centre is so heavy that it is a star after 200 to 700 time units, before there are arms.
- The first takes of 13 typed the title by messages to the window; games from b1697fd on ignore those, so it is typed with `KEYDOWN` now.
- **Another first world, and more of what comes after the breakup** (`trailer_1.5_new5.mp4`, game `captures/film_15c`): new4P with `1F 8F 9K 13K` instead of `1C2 8A2 9G3 13G4`; all other takes and cuts are the same.
  1F, 1G, 1H (`NEW_WORLDS` in `versions.py`) have the story, camera and beats of 1C: a red world that turns green, a golden one under a red dwarf that turns purple, a grey one with wide ice caps under a blue-white star
  that turns red. Less than 20% gold or gems colours the ground only; the colour of life comes from the star. Belts stand far enough from the world that their dust does not drift through the picture later.
  Years are short near a red dwarf: in 1G the light goes round the world once while life spreads.
  8F and 13K are 8A2 and 13G4 with the world of 1F: `versions.py --after 1F` writes their scenes (the end of the opening). For 1G or 1H: `--after 1G`, then `settlers("G")` and a `saved(...)` like 13K.
  9K: bursts on beat 92 (`BREAKUP_BEAT` in `cut.py`), a piece hits the giant on beat 101. The world has half the mass of that in 9G3 and a rounder orbit (90 to 46 instead of 420 to 48): from the old orbit
  the remains fly out to 400 and come back only after 12,000 time units, so no ring would be seen.
  `cut.py --clip 9 --pick "..." --name NAME` makes only one shot and a second of the next, 720p with music.
- **Without the black hole** (`trailer_1.5_new6.mp4`, game `captures/film_15c`): new5 with `9K2 10a- 10bE3` instead of `9K 10aE2 10bE2`; `10a-` leaves shot 10a out (`use_long(3)`). Same length and music: the 5 beats
  go to shot 9 (2 more, cut on the bar at beat 104) and to the star before its burst (4 beats instead of 1, burst on beat 108 as before). 9K2 is 9K filmed 1.3 s longer. 10bE3 (`swelling` in `versions.py`) is the star of 10bE
  with more fuel left: still small, it swells in a step on each beat, flares white, turns gold and bursts. The steps are only the speed of the simulated time.
  Do not run `versions.py --scenes` for a new scene only: it writes all scenes again, for minutes. `cut.py --clip 10 --part 66-75 --pick "..." --name NAME` makes a clip of these seconds of the film.
- **No jump of the clouds at the impact, and "Gems"** (`trailer_1.5_new7.mp4`, game `captures/film_15d`, 915c752): new6 with `1F2 ... 17C4` instead of `1F ... 17C3`; all other takes, cuts and music are the same.
  In this game clouds, ice and seas follow an impact within about 150 time units. 1F2 is 1F with another pace of time after the hit (`SOFT` in `versions.py`; `after` and `go` in `takes.py`): the change is spread evenly over
  1.7 s (at most 2% of it from one picture to the next, in 1F all at once), and time speeds up 0.25 s later but to 205 instead of 190, so that the land turns green and the lights come on at the same moments.
  The other takes have no such jump and stay; 9K2 filmed with this game would show seas and clouds on a world that already glows. `TRAILER_GAME` must be set for every command: without it the old `film_final` is used.
  `cut.py --name NAME [--preview] --pick "1F2 2D2 3F3 4F3 5K3 6H3 7E2 8F 9K2 10a- 10bE3 11A2 12A2 13K 14D2 15H3 16P 17C4"`
- **The star grows in one swell** (`trailer_1.5_new8.mp4`, game `captures/film_15d`): new7 with `10bE4` instead of `10bE3`; all other takes, cuts and the music are the same. 10bE4 (`growing` in `versions.py`) is the star and
  camera of 10bE3 without the steps: the take first measures the radius of the star over simulated time and then chooses the steps so that its size on the screen is an exponential curve, 130 to 403 pixels in the 2.7 s before the burst.
  The star has its full size when a tenth of its fuel is left; that last part (240 time units) runs within the picture of the burst. The white flare of 10bE3: the fusion of a dying star grows up to 16 times while it is still small
  and cannot give off the heat (10,000 K), then the large surface cools it to 5,300 K. With the fuel option at 10x (`fuel_burn_rate` in the scene) there is no time for that: 5,200 to 6,850 K, from gold slowly to a warm white.
  `cut.py --name NAME [--preview] --pick "1F2 2D2 3F3 4F3 5K3 6H3 7E2 8F 9K2 10a- 10bE4 11A2 12A2 13K 14D2 15H3 16P 17C4"`
