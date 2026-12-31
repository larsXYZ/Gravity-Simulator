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
- [ ] The user has played it and decided
