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
