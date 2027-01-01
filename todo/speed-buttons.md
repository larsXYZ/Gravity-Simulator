# Speed buttons instead of the timestep slider

Status: **BUILT** (2026-12-31, branch `v15/speedbuttons`). The user chose B: "Lets go five button".
Then: "Can you make the gui slightly smaller? 20 percent", "Just the speed controls.." -> buttons about 25 x 19 instead of 32 x 24.

User: "Also can we consider new designs for the timestep slider? maybe play, and two levels og fast forward and a pause? that would simplify things and we could merge in the pause text to be a pause icon instead. subagent design task"

Pictures (`trailer/trailer1.5/captures/speed-buttons/`, not in git): `overview.png`, `A-`, `B-`, `C-1280x720.png`, `B-1280x720-paused.png`, `B-800x600.png`, `B-800x600-paused.png`. The buttons are drawn onto real screenshots.

## Facts (measured with the play version of 2026-12-31)
- **Today:** whole steps from 0 to 50, start 10 (called 1x here). At 0 everything stands still without the text PAUSED. One step is 3 pixels of the slider. `,` and `.` change it by 1.
- **How fast it looks** (60 updates per second, worked out from the orbits): Earth in Sol goes round in about 250 s at 10, 126 s at 20, 100 s at 25, 50 s at 50. A planet at 300 from a star of mass 1000: 21, 11, 8 and 4 s.
- **Orbits:** wide ones are exact at every speed. Two very close circular orbits (radius 18 around a planet, 40 around a neutron star), largest error in 20 rounds:

| Timestep | 1 | 10 | 20 | 25 | 50 |
|---|---|---|---|---|---|
| Distance | 0% | 0.6% | 2% | 4% | 13-14% |
| Energy | 0% | 0% | 0.05% | 0.1% | 1.2-1.5% |

  They stay in orbit, also at 50. Sol and Neighbours lose no body in 120,000 time units at 10 to 50.
- **Bodies can miss each other:** a fast small body jumps past before the next update. Head-on shots of a body of mass 1 at one of mass 5, 20 per case:

| Speed | 10 | 20 | 25 | 30 | 50 |
|---|---|---|---|---|---|
| 0.2 | 0% | 0% | 0% | 0% | 0% |
| 0.5 | 0% | 0% | 5% | 30% | 55% |
| 1.0 | 0% | 45% | 55% | 60% | 75% |

  Planets in Sol and Neighbours move at up to 0.17; near the black hole in Torn apart at 0.7. Stars were never missed (up to speed 2).
- **So the fast levels are 20 and 50.** 20 is the fastest tested one without misses at speed 0.5. 50 is today's maximum and good for waiting (life, long orbits); it is no worse than today.
- **Slow motion is worth keeping:** in Torn apart, the first planet goes from losing mass to bursting in 100 time units: 0.17 s at 10, 0.8 s at 2. The slider can do that, pause/play/fast/faster cannot.
- **Scenarios** have their own timestep: Sol 30, Life arrives 10, Neighbours 7, Torn apart 5. F7 keeps the present speed.

## The designs
All: one white strip at the top right with thin dark lines, right edge in line with the icons below, buttons 32 x 24 pixels. The chosen speed is dark. **Paused is the red pause button**, in the corner where the red text was and larger than it; the speed it goes back to is light grey. "Timestep" and "PAUSED" go.

| | A: four buttons | B: five buttons | C: pause and a number |
|---|---|---|---|
| Speeds | 10, 20, 50 | 2, 10, 20, 50 | 2, 5, 10, 20, 30, 50 with - and + |
| Good | exactly what was asked | the same, and tearing and impacts can be watched | smallest; always shows the true speed, also 0.7x |
| Less good | no slow motion | one button more | several clicks to get from slow to fastest; no play button |
| `,` and `.` | one button slower, faster | same | one step slower, faster |
| Work | small | small, A plus one icon | small |

**Keys:** no new ones. `P` pauses and goes on at the same speed. `,` and `.` while paused choose the speed but do not start, as today; clicking a speed does start. Space stays the ship's weapon key. F1 hides the strip, as today.

**A scenario or save with another timestep** keeps its exact value, so nothing plays differently. The nearest button (by ratio) is lit: Sol fast, the other three play. Pausing and going on keeps the value; choosing another button takes that button's value. Saving stores the exact value.

## Recommendation: B
It is the user's idea plus one button, and it keeps the only thing the slider does that A cannot. Leaving the slow button out later turns it into A.

## Work
Small: `space_ui.cpp`, `runsim.cpp`, `space.h`, `space_persistence.cpp`. The simulation does not change.
- The running game reads the timestep from the slider; it has to read `config.timestep_slider_value`, and the slider's limit of 50 must be kept there.
- UDP `TIMESTEP`, `SET timestep`, `STEP`, save files and the trailer scripts stay as they are. The predicted paths always use steps of 50 and do not depend on the speed.
- Tests: about 15 lines in `tests/` use the slider or the PAUSED text by name (`UI SET timestep`) and need the new buttons. New tests: each button, the keys, pause and back, a scenario with 7.

## Questions for the user
1. **Slow motion button, yes (B) or no (A)?** Recommended: yes.
2. **Fast 2x and fastest 5x?** Recommended: yes. 3x instead of 2x would match Sol exactly, but fast small bodies start to miss each other.
3. **Is the red pause button enough to notice a pause?** Recommended: yes. If not, a large pause icon could show for a moment in the middle.

User (2026-12-31): "Lets make the base speed 50% slower, and increate the max 50%?" -> play 5 instead of 10, fastest 75 instead of 50; slow 2 and fast 20 stay. Numbers above that say "normal speed" or 1x mean timestep 10. Whether 75 is sound is being measured.
Built (8bd05fd, in `play_planets/`). Measured: 60 is the highest sound timestep. At 75 the Seed misses Dune in Life arrives in 2 of 10 runs when fastest is on during the approach, a very close orbit round a heavy neutron star is flung out, a third of slow small shots miss. Sol, Neighbours and generated systems lose nothing. Suggested: fastest as three updates of 25 per picture (costs computing, exact), or 60. Waits for the user.

User (2026-12-31), after the choice between three steps of 25, 60 and 75: "I think this is good for now. Ill ask you to change it lster (perhaps)" -> stays 2, 5, 20, 75.
