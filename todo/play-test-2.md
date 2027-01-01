# Second play test of v1.5

Status: **DONE** (2026-12-28), v1.5.

User (2026-12-28):
> "1. Does "blue supergiant info text make sense?" it is meant to be a mainline start when the player adds it with the tool 2. did the "generate system w. speed vector" make it into this version? 3. See the example breakup with a black hole and small star.. the breakup of the star lacks quite a bit of "light" and "show" I feel... Where is the bright bloom effect? Not sure anything is wrong though. See "D:\Projects\Gravity-Simulator\roche_2" 4. Should there be a way in game to delete scenarios? 5. Will the scenario GUI expand to fit more scenarios? 5. I'd like an "auto bound size" in the settings menu. 6. "The fuel consumption speed slider in settings goes way to high.. Maybe 10x is good enough 7. Id like a bit more separation between your own scenarios and the premade scenarios in the gui"

## A. Menus

- [x] Blue supergiant: the text says "nearing the end of its life", wrong for a new star. New: "A rare, extremely massive star, so bright that it uses up its fuel in a few million years."
- [x] Options: "Auto bound size" (radius, default 8000 as now), saved like the other options
- [x] Options: fuel burn goes to 10x instead of 25x
- [x] Scenario menu: clearer separation between the player's own and the ones that come with the game
- [x] Scenario menu with many scenarios: grows to 16 rows, then scrolls (check with 30 of your own, also at 800x600)
- [x] Deleting your own scenarios from the menu, never the ones of the game. The user: "Yes, with a question" (asks first, file goes to the Recycle Bin)

## B. More light when a small star is torn apart

Seen in the save file: the body was a brown dwarf (mass 400, 1,003 K), and the scene held 13,322 dust particles with a limit of 13,000. First guess: no room was left for its streams and debris, so most of the show was missing. Much of that dust is old, far away and out of sight.

- [x] Cause shown with numbers
- [x] A breakup has its dust also when the limit is reached
- [x] Brighter glow when a star or brown dwarf bursts; before and after pictures approved by the user
- [x] Halos of very hot dust (above 6,000 K) level off, so that it sparkles instead of hiding the view (user: "Option 1", "Yep looks good")

## Seen on the way

- A plain click with Proto-system (G) adds one invisible body without mass (old bug, fixed: a click makes nothing, and tiny drags make no body without mass).
