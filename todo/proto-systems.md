# Better proto-systems, found by a search

Status: **SEARCHING** (2026-12-31), outside the game.

User: "I want us to try to optimize the mass / speed / component distributions somewhat. I want most of the mass to remain within the "system" (not get thrown out), and have many interesting bodies to remain after having run the simulation for a while."
On counting interesting objects: "actually i dont think we need this, it will happen organically".
"id like us to not stray too far from a proto-system as well. So maybe we can add a penaly term or control the limits of the search so it still looks like a protosystem at the start?"

Measured today (feeding clouds in): mass kept after 5 minutes 92 to 100%, but 82 to 100% of it in the centre. Speeds are the same at every distance: 30% of a round orbit in small circles, 135% at the edge of large ones.

Draft
- Score after 1 and 5 minutes: mass kept; mass in orbit (15 to 30%). Worlds and variety are only reported.
- Must: a star forms (not in small circles); plenty of collisions in the first minute.
- Limits (today): clouds 65-90% (75), centre 20-50% (33-50), objects 0.4-0.8 per radius (0.55), total mass 1-1.5x, heaviest around the centre 5% (2), speed 60-105% of a round orbit at every distance (30-135), variation at least 10%.
- Of two about equal the one closest to today's. The user sees start and end of the best three beside today's and chooses.
- The start states are built from outside; the game changes only after that choice.

User: "during the simulation i want a report, and at the end i also want a report (brief) with graphs and images". Stage 1: about 100 recipes on 16 systems, report. Stage 2: refine, new seeds, pictures of the best three beside today's, report.

User (2026-12-31, during stage 1): "can you add a score for producing life (the optimization task), higher live stage the better". Third part of the score, about equal weight: the highest life level reached in the system.

## Stage 1 (2026-12-31): 128 recipes on 16 systems, times at timestep 10
Graphs, scripts and raw results: `trailer/trailer1.5/captures/protosearch/` (not in git; the recipe is in `proto.py`).
- 125 of 128 score better than today's (0.40; best 0.65; noise 0.023). Held up on 16 new systems.
- Today after 5 minutes: 89% kept, 4% in orbit, highest life so far 0.66. Best (r49): 93%, 19%, 1.53. Radius 1200 today keeps only 55 to 66% (my earlier 92% was with fuel burn 0).
- What matters: speed 90-97% of a round orbit at every distance; total mass not above today's; rocks a little further out. The rest hardly matters.
- r49: mass x1.03, centre 44%, 0.78 objects per radius, 68% clouds, rock 1.8x a cloud, speed 97% +-24%, places a bit further out, rocks outside.
- Stars that grow above about 1,100 die within 5 minutes, at 15 minutes nearly all are dead: gas that falls in adds mass but no fuel (read in the code). Question for the user: should it add fuel?
- Life: 15 minutes is not better than 5. Score "highest so far" instead of "now".
- Stage 2, suggested: stricter limit on heavy bodies at the start, mass also below today's (0.7 to 1.1), then pictures of the best three.

User (2026-12-31) on "should gas that falls into a star count as new fuel?": "yes and give me a playable version to test asap". Being built in `v15/planets`; stage 2 of the search follows with that game.

## Star fuel measured (81a03a1), 6 systems each, times at timestep 5
Mean death of the star: radius 600 at 14.8 -> 16.4 minutes, radius 1200 at 10.2 -> 12.6 minutes. At 10 minutes (180,000 units) radius 1200 keeps 91% instead of 74%. All stars are dead by 30 minutes, with and without. Clouds of 18% gas only make up for the faster burning. Lasting longer needs slower burning (`BASE_FUEL_BURN_RATE`, all stars) or the player's Fuel burn option. A gas giant of 320 that falls into a dying star of 1000 keeps it alive about ten times as long; its size jumps at once.
Stage 2 of the search started with this game.
