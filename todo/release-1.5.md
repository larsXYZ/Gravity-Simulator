# Clean-up and release of v1.5

Features are closed (user, 2026-12-29: "this is enough features we have now, lets focus on cleaning up and creating the trailer").

- [ ] Changes from the user's play test of the planets (genesis 40%, base fusion rate 50%, labels, "Life is", class texts, city lights, texts about people)
- [x] User has seen them; `v15/planets` merged into `feature/v1.5` (4ee1ac9, 2026-12-31, "Yes to all")
- [ ] Open questions in `planet-port.md` answered
- [ ] `world-texts.md`: last texts about real things and the typo "devestating"
- [ ] Unused code, old scene files in `scenarios/`, finished worktrees and branches, `play_planets/`
- [x] Code review of everything since v1.4.0 -> review-1.5.md
- [ ] README, CLAUDE.md; release notes: draft in [release-notes-1.5.0.md](release-notes-1.5.0.md), waits for the user
- [x] Speed against v1.4: faster nearly everywhere, nothing noticeably slower -> review-1.5.md
- [ ] Full tests, camera and focus tests while the user is away from the PC
- [ ] Version 1.5 in game and launcher (`src/main.cpp`), in green (64, 214, 120), chosen by the user; installers x64 and Win32 with `make_installer.bat`
- [x] Trailer -> `trailer-1.5.md`, final: `trailer_1.5_new9.mp4`
- [ ] Push, pull request, tag, GitHub release: only when the user says so

## Flaws found while making the storyboard

- [x] With the HUD hidden (F1), Object Info still draws its lines to the invisible window
- [x] Grey industry squares near the coast reach over the sea
- [ ] The ring around the selected world has visible corners when zoomed in
- [ ] Merging pieces of a torn star: their collision rings pile up into a tangle
- [ ] Belt dust right in front of the camera becomes large white blobs
- [ ] Once: a system drag stayed active after the HUD was hidden in the middle of it (not repeated)

Found while filming:
- [ ] The land changes colour in one frame when people appear
- [x] A torn world or star loses its glow and changes colour in one frame
- [ ] The yellow dot of the common centre has a fixed world size: a large disc close up
- [ ] A moon that is mostly water looks brown instead of icy
- [ ] Timesteps below 1 give no core heat (`static_cast<int>(timestep)` in `space.cpp`)
- [ ] Bodies in a save file without `id` all get the same uninitialised id; a dying star there multiplies its pieces until the game hangs
- [x] `test_exploded_world_leaves_all_it_was_made_of` fails about 1 in 3 times when run alone (also before the dormant life change): real window events reached hidden games (fixed in v15/planets)
- [ ] A giant turns from beige to red-brown within half a second just before a planet close to it breaks (trailer shot 9)
- [x] The info window says "covered by one deep sea" while its ocean row says 75% (trailer shot 6)
- [x] Hotkey tests fail now and then, also in older builds: test_every_hotkey_works_with_one_press, test_hotkeys_work_after_using_the_panels, test_typing_does_not_use_hotkeys. Same cause, fixed

Found while filming the five versions:
- [ ] The dust of a torn blue star is blue, but its glow is orange-brown
- [x] With gravity switched off, tides still stretch worlds and pull dust off them
- [ ] With the HUD hidden, letting go of a system throw at the far left did not register (seen once; maybe the hidden tool list catches the mouse)

## Last additions and fixes (user, 2026-12-30)

- [x] Choose what a new world is made of: a dropdown at the tools N, O and A ("yes")
- [x] Three more scenarios, four in all: "keep it below 5 and make sure that the scenarios that are made actually are unique and useful"
- [x] A torn world loses its glow in one frame: "Double check that this is the case and then fix it"
- [x] No tides with gravity switched off: "Fix it"
- [x] One press of . or , is one step: "Fix it if it's an easy fix" (it is)
- Left as they are (user): land colour when people appear, white blobs of belt dust close up, corners of the selection ring, the Moon larger than Mars
- Trailer and changelog: "Okay"
- All of it is on `v15/planets` and in `play_planets/` for the user to play. Open idea: a scenario that opens zoomed in, following its main world; the user decides after playing.
- The trailer keeps its menu with only Sol: "doesnt matter".

Found on the way, not changed:
- [x] With gravity off, the predicted path still bends as if there were gravity
- [x] With gravity off, the orbit tool still draws the danger rings

Object Editor, what a world is made of (user, 2026-12-30: "Okay, recipie method sliding from none to much. And you tweakthe weighing so it makes sense"), branch `v15/editor`:
- [x] List of kinds on top, one slider per ingredient below, from none to much. Only the slider that is dragged moves; the game works out the shares. Curve and weights so that small amounts of water, isotopes and gold can be set
- [x] Picture of the panel shown to the user
- Joined into `v15/planets` (48cc48b). Found, waits for the user: the info box of New Object cuts off its second line while dragging.

Type transitions (user: "go through all object type transitions and evaluate if they make sense"): [type-transitions.md](type-transitions.md); one rule for types waits for the user: [one-type-system.md](one-type-system.md)
- [x] Typing a mass of 600 or more in the Object Editor makes the body explode (no fuel); 1,000,000 hangs the game; 0 and below are accepted
- [x] A giant that grows past 400 never becomes a brown dwarf
- [x] Stars of 2,500 to 2,866 die twice: their white dwarf is above its own limit
- [x] Object Info can show "Fuel 2500%"
- [x] Typing a mass changes the temperature

- [x] People shaped by surface gravity: flat, wide, small, armored more likely when strong; tall, big, feathered, soft when weak (user, 2026-12-31: "Sure"). Pressure and phase diagrams stay as they are: boiling already follows the air pressure
- [x] Report of a player: "found a bug with Nova, sometimes (though mainly when in orbit), a projectile can get stuck in the center, causing the center stellar object to get flung out at a high speed". The user has seen it too: "If i add an object on top of another". Looked into on `v15/nova`
- [x] Text of a white dwarf fits crushed worlds too: "A dense, hot ball of crushed matter that slowly cools." (user: "Yes of course, make the text fit..")

Found by the viewport sketch, reproduced, not changed (ask the user):
- [x] Dragging with the right button over a panel moves the main picture (`runsim.cpp`)
- [x] Panels hidden with F1 still block clicks (maybe also the lost system throw above); also the wheel. Both fixed in `v15/planets` (a42ccee)
- [x] Clicking a kind in the list "Made of" of the Object Editor does nothing (found while filming; the tests set it without a click)

## Joined on 2026-12-31 (a42ccee, in `play_planets/`)

- Faster dust and trails (`v16/groundwork`) and the two panel flaws. Debug suite: all groups passed. `same_as.py` against f9d8ce9: all dumps the same, 18 of 19 scenes the same; in the last a faint glow at a black hole is 1 of 255 brighter or darker, which also happens between two runs of the old version.
- 5,000 dust: drawing 1.4-1.7 -> 0.65 ms, updates with 100 to 1,000 bodies 6-9% faster.
- 1,000 worlds of 1-3 pixels draw in 1.2 ms: a simpler drawing for tiny worlds is not worth it.
- Not checked with a real mouse in a visible window.

## Found by the user while playing (2026-12-31)

- [x] "Radioactive world" does not fit its column in System Insight: seven type names did not fit, column 80 -> 132 px, Life 160 -> 132, smallest panel width 560 -> 584 (in `v15/planets` and `play_planets/`)
- [x] Molten asteroids far too large: a gas cloud that loses its gas to tides (or merges) stays about 3.9x too wide while it sheds and then shrinks within `SETTLING_TIME` 1500, about 2,900 time units (49 s) over 1.5x. In a proto-system of radius 600 up to 29 at once. Tried 150 for former clouds: a single body keeps the same mass and path; a proto-system plays out slightly differently (59 instead of 53 bodies left, star 609 instead of 615). Suggested: shrink ten times faster, one rule for all bodies (not tried for giants). User: "Yes, all objects". Done: `SETTLING_TIME` 150; at normal speed (timestep 10) a former cloud is near its size after about 0.8 s, a stripped giant after 0.35 s (the user was first told 8 and 3.5 s), and clouds that gather enough mass pull together faster too. All tests passed; in `play_planets/`.
- [x] User: "if i double press on a event text it jumps to that world": as a double click in System Insight. In `v15/planets` and `play_planets/`; interface, scenario_menu and unit tests passed. Not tested: with the Follow tool on, with the HUD hidden, in a small window where Object Info covers the text.
- [x] User: "Also please move the "Follow object button into the "object info" GUI": tool removed, button in Object Info; F follows the body in Object Info, or the ship when none is open, and stops following; closing Object Info stops it
  In `v15/planets` (cd3ab7e) and `play_planets/`, with the feeding gas clouds. Whole Debug suite passed.
- [ ] Found, waits for the user: the Object Editor closed with its X still counts as open; it comes back with the next object that is selected, and the pencil needs two clicks (older flaw)
- [x] User: "If you try to move the camera while following the camera shall detach": body and ship, from 3 pixels on; the wheel keeps following. In `v15/planets`; interface, unit and udp tests passed
- [x] User: "Its a bit difficult to hit small objects with the info tool": within 12 pixels of the centre, chosen at the press. In `v15/planets` and `play_planets/`; interface and unit tests passed
- [ ] Waits for the user: the same for Remove, Explode, New object in orbit, Adv orbit and Rings. Remove also goes on removing whatever moves under the held button
- [x] User: "Should the gas clouds become "gas and particle cloud"? I see in the info view that a gas cloud contained rock?" Agreed ("Like it"): "Gas cloud" from half gas on, else "Dust cloud"
- [x] User: "sure apply it to them as well": O, A and Q within 12 pixels, Remove and Explode within 6; Remove takes one object per click; Adv orbit picks one, Ctrl-click only places. O and Q pick at the press; a click beside a body without dragging does nothing
- [x] Five speed buttons, 20% smaller. All joined in `v15/planets` (f362066)
- [ ] Trailer: shots with the panels in view still show the old slider; film them again when the game is finished
- [ ] Ideas found, not asked yet: Explode on a body under mass 4 makes dust but leaves the body; O's hint says "click parent, then click orbit" but it is press, drag, release; a cloud rich in gold, gems or carbon is called "Gold asteroid" and so on
- [x] User: "fix both": Explode destroys bodies under 4 (tool only), hints of O and Rings corrected. On `v15/speedbuttons`, to be merged with the new speeds
- [x] User: yes to all three (done on `v15/speedbuttons` 407d6d0, to be merged): Explode on 4 to 8 gives one piece of the same mass; the ship's shots leave bodies under 4 alive; the hints of O and Adv orbit are never seen (the Mass line takes their place)
- [x] Edit panel: closed with its X it stays closed. The three small fixes and this are joined in `v15/planets` (737c6cd) and in `play_planets/`
- [x] The unit check `predictorAgreesAboutCollisions` failed now and then: the test predicted for another size than the body got (its mix is rolled when it is placed). Test corrected, 0 of 200 seeds fail. In the game the preview has the same small gap with "Random"
- [ ] Waits for the user: closing Object Info while the editor is open, the editor returns with the next object; should that end the editing too?
- [x] User: "Yes to both": the proto-system text says "Objects" instead of "Planets"; closing Object Info also ends the editing (`v15/planets` 8b05acb, in `play_planets/`)
- [x] Whole numbers; before, the text while dragging a system showed "1063.000000" and "499.999969"; whole numbers instead
- [x] Seas and clouds stayed too long on ground that begins to glow (side effect of the soft clouds): on `v15/soft-hot` edfd55e, to be merged with the giants
- [ ] User: "isnt it a bit weird how the planets are kind of seen from the side while gas giants are shown top down?" B chosen ("I like B") and merged; trial, pictures `trailer/trailer1.5/captures/giants/`: B bands at the tilt of the worlds (recommended, not slower), C straight, A today. Waits for the user. If B or C: a picture test, a line in CLAUDE.md, trailer shots with giants again
