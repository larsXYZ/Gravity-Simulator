# Gas clouds become part of close objects (trial)

User (2026-12-31): "I dont want them in the system insight list. Also, I dont want them "permanently" floating around - but i dont want to lose the mass, energy, or composition.. Can we make it so the gas clouds slowly "become part of close objects"? Say a 30x radius distance, transfer speed scaled by distance?" Then: "yep go ahead, and id like a report afterwards with images (brief)".

Branch `v15/cloudfeed`. Not in 1.5 before the user has played it and said yes.

- A gas cloud gives itself, bit by bit, to the body that pulls hardest on it, when that is within 30 x that body's radius. Also to a heavier cloud.
- Faster when closer: about 10 s (600 time units) when very close, about 5 minutes (18,000) at the edge.
- Mass, momentum and composition are kept, its heat goes along (`splitOff` + `becomeAbsorbedBy`, as with tides).
- Only seen as the cloud getting smaller. No stream, no text.
- Clouds are not in System Insight, nor in its count.

## Done when
- [ ] Tests: mass, momentum, composition; range; speed with distance; System Insight
- [ ] Proto-systems compared with and without: stars, worlds, clouds left, living worlds
- [ ] Brief report with pictures
- [x] The user has played it and decided: the speed stays (2026-12-31)

## Trial built (2026-12-31, f847200 on `v15/cloudfeed`, playable in `play_clouds/`)

NORMAL SPEED IS TIMESTEP 10: 600 time units are 1 second. The times above were meant as seconds at timestep 1, so the trial is ten times faster than the user was told: about 1 s near, 30 s at the edge. (The same mistake was made for `SETTLING_TIME` and the cooling after collisions; the user has been told.)

16 proto-systems, same seeds: without / as built / 10x slower
- star at 40,000: 16 / 16 / 16. Clouds at 10,000: 467 / 67 / 499; at 160,000: 183 / 28 / 163
- solid worlds at 40,000: 103 / 61 / 106. Living worlds at 160,000: 30 / 7 / not counted. Gas dwarfs at 40,000: 47 / 4 / 33
- (10x slower was measured before a fix of the momentum)

A cloud of 3 near a living world of 21 boils its seas for a while; life survives. A small world of 7 becomes a gas dwarf. Scenarios and generated systems: the same, they have no clouds. Cost: 0.3 ms per update with 300 clouds. Debug suite passed, one test in `types` corrected afterwards and run alone.
Suggested: three times slower (`TIME_NEAR` 1,800, `TIME_FAR` 54,000), to be measured. Pictures: `trailer/trailer1.5/captures/cloudfeed/`. The branch does not have the double click on events yet.

User (2026-12-31): "please merge them. i only need one "playtest version"". Merged into `v15/planets`, as built; `play_clouds/` goes away. The speed is still open.
