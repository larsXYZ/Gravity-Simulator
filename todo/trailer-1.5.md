# Trailer v1.5

Status: DRAFT 3 after talking with the user (2026-12-29), 90 s. First b-roll filmed.

User: planets and life are two parts; show planets changing over time (freezing over, turning to lava); life starting in several
places with different characteristics; a desert turning green, then city lights, stations and colonies; dramatic slow motion of
elliptical planets and objects torn apart; the new looks, layers and own systems too; the Earth scenario (Sol); the info window.
Opening (user): zoom in on a star system and its desert planet, it turns green and develops life, then the title card.

Colour of 1.5 (user): green (64, 214, 120), for the title line, "v1.5", header lines, end card and thumbnail; title on dark sky beside the planet.

Rules from the 1.4 trailer: no shot starts static, cuts on the beat, shots of about 5 s or longer, golden-section framing,
no panels unless the panel is the feature, headers "You can now ..." (new) or "... has been improved" (existed before).
Plain wording, no real-world facts. Tools: `trailer/trailer1.5/` (README there). 90 s, 1920x1080 at 60 fps.

| # | Time | Header | What is seen | Shown with it |
|---|---|---|---|---|
| 1 | 0:00-0:14 | (none), then GRAVITY SIMULATOR 1.5 | One take: a whole star system, the camera falls towards a desert planet, land turns green, the first city lights come on; title on the beat | none |
| | | **Planets** | | |
| 2 | 0:14-0:19 | Planets have been reworked | Sea, ice, lava, diamond and giant worlds, one per beat pair, same framing | none |
| 3 | 0:19-0:26 | Worlds now change over time | A sea world drifts away from its star and freezes over from the poles | none |
| 4 | 0:26-0:33 | (same header) | A sea world too close to its star: the sea boils away, the ground melts and glows | none |
| 5 | 0:33-0:39 | You can now read the story of every world | An icy moon hits a dry world; the rows of the info window change while it happens | Object Info |
| | | **Life** | | |
| 6 | 0:39-0:46 | Life can now start in many places | An ice world, a sea world and a giant; the info window names the place of the life | Object Info |
| 7 | 0:46-0:49 | Life takes its colour from its star | Purple, olive, green, red, one per beat | none |
| 8 | 0:49-0:57 | Civilizations spread from world to world | Back at the planet of the opening: full of lights, stations around it, ships leave, a neighbour lights up as a colony | none |
| | | **Destruction** | | |
| 9 | 0:57-1:05 | Tidal forces have been improved | Slow motion: a planet turns egg-shaped, streams of dust leave both tips, it is torn into an arc | none |
| 10 | 1:05-1:12 | (no header) | A star torn open beside a black hole that bends the picture, then a supernova on the strongest beat | none |
| | | **Your own systems** | | |
| 11 | 1:12-1:18 | New layers: Orbit, Roche limit, Lagrange points | One system, one layer per bar | one at a time |
| 12 | 1:18-1:22 | You can now throw whole systems | Ctrl-drag sends a generated system through another | Trails |
| 13 | 1:22-1:27 | You can now save your own scenarios | Scenario menu, Sol is chosen, the camera glides in on Earth | menu |
| 14 | 1:27-1:30 | end card | Logo and 1.5 over the living Earth | none |

Slow motion is the real simulation at a small timestep, so it stays smooth. Shots 1, 3, 4 and 8 are the real simulation sped up.
Spare shots: magnetar tearing a ring of worlds, a dying star swelling over its planets.

To decide with the user: music (same track or a new one), length, order, which shots to drop.
Next: one still per shot from the real game for a picture storyboard, then a rough cut, then recording (takes over the PC for a while).
Recording waits until the planets are merged and the looks are final.

## Picture storyboard (2026-12-29), waiting for the user

`trailer/trailer1.5/storyboard-1.5.pdf`, made by `shots15.py` and `storyboard.py`; every shot works in the real game. Shot 1 works live in one take:
life rate 7, timestep 15 while the camera falls, then 50, then 6 once there are people; city lights after about 10 s.

Proposed improvements (not yet approved):
- Many shots show a ball of the same size at the same place. Go closer, vary size and side, let some worlds run out of the picture. Larger headers.
- 2: gold or ruby instead of diamond, which looks like ice.
- 5, 6: larger info window, so that its words can be read on a phone.
- 7: the star at the edge of the picture, else its colour is not seen.
- 11: closer crop, fewer lines. 13: from the menu almost straight to Earth.

## B-roll, first round (2026-12-29, build ca6ec13)

All 14 shots filmed in hidden games: `python trailer/trailer1.5/takes.py <shot>`, scenes in `trailer/trailer1.5/scenes/`, log in `takes_log.json`.
Bodies come out the same in every take. Film again: 4, 5, 9 with the bare sea floor; 11 (small crosses, extra lines); 13 (Earth without life).
Cut on the beat where a world or star bursts (its glow changes in one frame there).

New opening (user, 2026-12-29): the camera follows an asteroid with life through the star system until it hits the desert; the land turns green evenly,
then city lights and title. Waits for `life-forms.md` and `irregular-shapes.md`; then every shot with asteroids or life is checked again.
Music: the user looks for a new track.

## Filming stopped (user, 2026-12-29), until the new mass limits are in

Round 3 (build 86c7612) is half done: new opening (shot01_take5, take6), shot08_take3, forms of life (shot15_*). Not filmed: shot 5 with the new impact.
Next time, with the new limits (`mass-limits.md`): planets lighter than 5 would be lumpy asteroids, so the scenes need heavier ones and new measuring.

## First cut (started 2026-12-29)

User: "Move everything related to our new trailer to that folder and begin with the first version of the final version's trailer."
Everything is in `trailer/trailer1.5/` (tools, scenes, clips in `captures/`), the old trailer in `trailer/trailer1.4/`. Filmed with `v15/planets` b6c10a9 or later.
`tests/` in `v15/planets` still names `trailer/scenes/`: use `trailer/trailer1.4/scenes/` when it is merged.

Music: "Cozy Coffeehouse", Lunar Years (bensound.com), 110.4 s, 90 BPM exactly: beat 0.66667 s, bar 2.66667 s, first downbeat 0.074 s (`music.py`).
Builds up over song bars 0-4, full from 5, quiet in 17-19, full again from 20, last note at bar 40 (106.7 s). The credit and licence code for the
video description are in `copyright_song.txt` (not in git).
Song bars used: 0-15, then 12-28 (four bars again, so that the quiet part lies under the tearing), then the end 38-40.

| Bars | Shot | Header |
|---|---|---|
| 0-5 | 1: asteroid flies through the system, hits the desert, land turns green, city lights | title and "1.5" from bar 4 |
| 5-7 | 2: four kinds of worlds, two beats each | Planets have been reworked |
| 7-9 | 3: a sea freezes over | Worlds now change over time |
| 9-11 | 4: seas boil away, the ground melts | (same) |
| 11-14 | 5: impact with the info window | You can now read the story of every world |
| 14-16 | 6: life in the ice, the sea, the clouds | Life can now start in many places |
| 16-17 | 7: purple, olive, green, red, one beat each | Life takes its colour from its star |
| 17-18 | 15: life on methane, sulphur, gold, ruby worlds, one beat each | Life now comes in different forms |
| 18-21 | 8: lights, stations, colony ships, a neighbour lights up | Civilizations spread from world to world |
| 21-24 | 9: slow motion, a planet stretched and torn (quiet music) | Tidal forces have been improved |
| 24-26 | 10: star torn at a black hole; supernova on bar 25 | none |
| 26-28 | 11: Orbit, Roche limit, Lagrange points | New layers |
| 28-30 | 12: a whole system thrown | You can now throw whole systems |
| 30-32 | 13: scenario menu, Sol, Earth | You can now save your own scenarios |
| 32-end | 14: end card over the living Earth, last note | logo, 1.5 |

About 92 s.

First cut made (2026-12-30): `python trailer/trailer1.5/edit/cut.py [--preview]`, `edit/check.py`; 93.6 s. All shots filmed again with b6c10a9
(`captures/broll15/best.json`). Changed from the table: shot 15 has methane, sulphur and gold, two beats each (ruby looks grey), shot 8 bars 18.5-21,
hole 2 s, supernova burst on bar 25, the three layers 2 s each.
User: no text about asteroids carrying life in the opening ("nope").

## Five versions of each shot (user, 2026-12-30, for the night)

User: "prepare a few differtent takes of the shots well use in the trailer, then ill select the best ones ... slight alterations between the
alternatives. Give me 5 of each shot." The first cut "looks great" otherwise.

- A is the shot of the first cut, filmed again with the newest build (collisions inside, sizes by content). B to E differ slightly: camera
  (closer, wider, other side, another drift), the world (pattern of its seas, colours, moon), timing, or place of the event. Same idea, same header,
  same length, moments on the same beats, so every version fits into the cut.
- Shots with several clips (2, 6, 7, 11, 15): a version is a whole set.
- To choose: one video per shot with A to E one after the other, letter in the corner, and one overview picture.
- Rules as before: no static start, golden section, no panels or layers unless they are the subject, no new texts, no changes of the game.

Done (2026-12-30, build 824d376), waiting for the user's choice. In `trailer/trailer1.5/captures/`: `choices/shot01.mp4` to `shot15.mp4`,
`choices/overview.png`, `trailer/preview_A.mp4` (all A) and `trailer/preview_mine.mp4` (our picks). Shot 10 is chosen in two parts, 10a (hole) and 10b (supernova).
Our picks: 1C 2E 3B 4B 5B 6B 7B 8D 9B 10aB 10bC 11D 12E 13E 14D 15C.

To cut a choice: `python trailer/trailer1.5/edit/cut.py --pick "1C 2E 10aB" --name NAME [--preview]` (A for the rest), then `edit/check.py --name NAME`.

- The desert of 1D and 1E has other lakes than the world in 8, 13E and 14B: with those, use 1A, 1B or 1C.
- 7: only A and E show the stars, with small worlds; 7E fails the header check (header on grey starlight).
- 11: L4 or L5 is close to the edge in some versions.
- The game used for filming is kept in `captures/film_final` (not in git); `common.py` looks for it in the scratchpad unless `TRAILER_GAME` is set.
- `captures/broll15/quick` (3.6 GB) holds only small tries and can go once the trailer is done; `raw/` has 18 GB.

## The user's choice (2026-12-30)

Chosen: 1C 2D 6A 7E 8A 10aE 10bE 11A 12A 14D, 4E, 5C. To make or film again:
- 3: five more versions with the info window in the empty space.
- 4E: also a version with the info window.
- 5C becomes part of the theme of 3 and 4: header "Worlds now change over time" instead of "read the story of every world".
- 6A and 15: info window shown, the rows about life (15: the kind of life) emphasised. Only in the edit, not in the game.
- 9: the air of a world that is losing mass must go first (change in the game, asked for by the user); then film again.
- 13: the menu clip stays; the second clip shows the window for saving a scenario being used.

Air first (2026-12-30): in `v15/planets` (`AIR_SHEDDING`); shot 9 is filmed again with `captures/film_air`. `play_planets/` has it too.

New versions filmed (2026-12-30), waiting for the user: 3F-J, 4F, 5C with the new header, 6F-H, 9F-J, 13F-H, 15F-H (`captures/choices/new_shotNN.mp4`,
`overview_new.png`). Whole cut: `captures/trailer/preview_choice.mp4` = 1C 2D 3F 4F 5C 6H 7E 8A 9G 10aE 10bE 11A 12A 13G 14D 15H.
Open: the header over 7E lies on the glow of the star (check.py reports it).

User (2026-12-30): "I love your version, but please tweak the world on 00:29 the small ocean is a bit confusing - otherwise that version looks great."
-> 5K: as 5C, the desert has no lake before the impact. Final picks: 1C 2D 3F 4F 5K 6H 7E 8A 9G 10aE 10bE 11A 12A 13G 14D 15H.
Rendered: `captures/trailer/trailer_1.5_final.mp4` (1080p60, 28 MB).

## Filming again with the new features (user, 2026-12-31, for the night)

User: "If you have more time before tomorrow you can begin reshooting the trailer, and decide if we need more shots for the new features".
After clouds on worlds, gas clouds and the fixes are joined and tested: film the chosen versions again with that game (1C 2D 3F 4F 5K 6H 7E 8A 9G 10aE 10bE 11A 12A 13G 14D 15H), same framing and beats. Candidates for new shots: gas clouds merging into a star; choosing and mixing what a world is made of (list and sliders). The first final version (`trailer_1.5_final.mp4`) stays.

Filmed again (2026-12-31, game 519c1e8, `captures/film_15`): `captures/trailer/trailer_1.5_new.mp4`, 104.3 s, `preview_new.mp4`; takes with the suffix 2 (1C2 ...). New: 16C "Gas clouds now grow into giants and stars" after the supernova, 17B "You can now make your own worlds" after the layers; the throw is two beats shorter. Better 17C (list, then sliders) once the click on the list works. Only the header over 7E fails the check (accepted by the user).
Newest: `trailer_1.5_new2.mp4` with 17C2 (list, then sliders) and 13G3. Waits for the user: `trailer_1.5_final.mp4` (approved, 93.6 s, without clouds) or this one.

User (2026-12-31): "the shots where objects are torn apart, like by the black hole and the tidal effect shot, could we make them a bit longer … 50% longer perhaps".
-> `trailer_1.5_new3.mp4`, 109.6 s, `preview_new3.mp4`: tidal shot 8 -> 12 s (filmed again as 9G3), black hole 2 -> 3.3 s (more of 10aE2). The first jump in the song goes back to bar 10 instead of 12; the supernova is on the same strong beat. Waits for the user, who has not listened to the new join at 0:42.7 yet.

User (2027-01-01): "please start on the trailer?" -> cut new4: as new3, all shots with panels in view filmed again with the finished game (speed buttons instead of the slider, Follow in Object Info), and 16 (gas clouds, their rule has changed). Game folder `captures/film_15c` = Release build of 3198d22.
User, on showing a real proto-system in shot 16 without making the film longer: "Do that" -> second version 16P, cut new4P beside new4; the user picks.
-> Done (2027-01-01): `trailer_1.5_new4.mp4` (16 filmed again) and `trailer_1.5_new4P.mp4` (16P: a proto-system of radius 400, seed 6, its star on the beat), both 109.6 s. Filmed again with film_15c: 3, 4, 5, 6, 13, 15, 16, 17. The old slider was never in the picture. Recommended: new4P. Clips for the phone: `shot16_new4.mp4`, `shot16P_new4.mp4`. check.py: only the header over 7E. Waits for the user: 16 or 16P; music at 0:42.7.

User (2027-01-01), after new4P: "Redo the first shot with a differen planet  2 the shot where the roche limit and tidal forces are shown allocate more time to showing what happens after its been torn apart instead of lingering so long before". -> cut new5 from new4P (16P stays, no objection): shot 1 with three other planets to choose from; shot 9: same length, the breakup on the bar at beat 92 instead of 96, so about 5 s before and 7 s after it.
-> new5 made (2027-01-01), waits for the user: `trailer_1.5_new5.mp4` = new4P with 1F (red world with a blue sea, turns green), 9K (bursts on beat 92; arc, ring round the giant, a piece falls in on beat 101) and, so that the world of the opening comes back as before, 8F and 13K. To choose: 1F, 1G (gold, red dwarf, purple life), 1H (ice caps, blue-white star, red life); with 1G or 1H, 8 and 13 have to be filmed again. In 9K the world is lighter and its orbit rounder than in 9G3 (scene data only), or the ring would not close within the shot. Clips: `shot1F_new5.mp4`, `shot1G_new5.mp4`, `shot1H_new5.mp4`, `shot9_new5.mp4`; pictures `openings_new5.png`, `shot9_new5.png`.

User (2027-01-01), after new5: "Things look fine 1. You can cut the scene of the black hole eating the olanet (right after tidal forces scene) 2. Does "rubies" make sense? Could we call it something else?" -> picks of new5 are final (1F, 16P), new6 without 10a. If the slider "Rubies" gets another name, shot 17 has to be filmed again.
-> new6 made (2027-01-01): `trailer_1.5_new6.mp4`, `preview_new6.mp4`, 109.6 s, same music as new5. The hole (10a) is out: shot 9 goes on for 2 more beats (9K2), the star swells on four beats before the burst (10bE3). Clip: `supernova_new6.mp4`. Waits for the user: music and swelling; the word for "Rubies" (then shot 17 again).

User (2027-01-01): "Gems" instead of "Rubies": "Sure do it." (branch `v15/gems`; shot 17 again). And: "In the opening shot as the asteroid hits there is a sudden jump in the clouds, could this be smoothed out somehow?" -> looked for in the game itself (branch `v15/soft-clouds`), then shot 1 again.
-> new7 made (2027-01-01), waits for the user: `trailer_1.5_new7.mp4`, `preview_new7.mp4` = new6 with 1F2 (clouds and ice change evenly over 1.7 s after the impact, no jump) and 17C4 ("Gems" on the slider), game `captures/film_15d`. Clips: `opening_new7.mp4`, `own_worlds_new7.mp4`. No other take has such a jump. Open: in 17 the list still says "Ruby world" (the game's name for that kind); in the game, a world that tides heat fast shows seas and clouds while it already glows.

User (2027-01-01), after new7: "When we show of the supernova it does not seem to grow evenly? Is there a reason for that? Alos isnt it a bit weird how the planets are kind of seen from the side while gas giants are shown top down?" -> new8: the star grows in one even, faster and faster swell instead of a step on each beat. Giants: trial with bands seen from the side (branch `v15/giant-bands`), pictures first; if the user takes it, all shots with giants are filmed again.
-> new8 made (2027-01-01), waits for the user: `trailer_1.5_new8.mp4`, `preview_new8.mp4` = new7 with 10bE4 (one swell, faster and faster up to the burst, from gold to warm white). Clip: `supernova_new8.mp4`; old and new as a graph: `star_growth_new8.png`.

User (2027-01-01): "I like B, and try to finish up the trailer.. I am running out of tokens." -> new9 = new8 with 2, 6, 9 and 11 filmed again (giants from the side, game `captures/film_15e`): `trailer_1.5_new9.mp4`, `preview_new9.mp4`. check.py: only the header over 7E. Waits for the user: final?

User (2027-01-01) on new9: "It's final". The film to publish is `trailer_1.5_new9.mp4` (`trailer_1.5_final.mp4` is an older cut).
