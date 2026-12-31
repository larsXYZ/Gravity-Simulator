# Third play test of v1.5

Status: **IN_PROGRESS** (2026-12-29), v1.5.

User (2026-12-29):
> "1. does the generate system tool generate stuff outside the circle?! 2. Lets only have one scenario premade. It shall be called Sol. Some feedback on it: 2a: why do some of the planets have 0 mass? 2b: why do some of the objects say that they are asteroids? mercury isnt an asteroid. dont mind the relative sizes and stuff so much, the general types and feel is more important"

## A. Generated systems stay inside the circle

Yes, they do go outside: `planStableSystem` allows planets out to 1.25 x the circle, and the asteroid belt comes beyond the last planet. The smallest system needs about 1,020 (belt) whatever the drag, because the warm orbit of the lightest star is at about 370.

User, about small drags: "then just make it dynmic! adjust what is created to the circle available!" The circle shown is always the dragged one and what is made adapts to it:

| Dragged radius | What you get |
|---|---|
| click (or a drag under 5 pixels) | as before: star 600, habitable world with moon, belt (reaches about 1020) |
| under 20 | a world alone |
| 20 to 96 | a world with one moon |
| 96 to 373 | brown dwarf 595, habitable world, from about 270 a second planet |
| 373 to about 905 | star 600, habitable world (moon from 402), inner planet; no belt |
| from about 906 | star, habitable world with moon, 3 planets (4 from 2000, 5 from 5000, 6 from 10000) spread over the circle, belt at its edge |

Proto-system (G): in circles under about 60 everything is lighter, so that nothing starts outside.

- [x] Everything (planets, moons, belt, dust) starts inside the circle that is shown (H tool)
- [x] A small drag makes what fits in it; the preview text names only what will be there
- [x] Still stable over 50,000 time units, habitable world, moons and belt where they fit
- [ ] Pictures approved by the user

## B. One scenario: Sol

Masses under 1 are shown as 0 (cut off to a whole number), and a rocky body under 6 is called "Asteroid". Mercury has 0.37.

- [x] Only "Sol" comes with the game. The other seven files stay in the repository as test scenes in `scenarios/`
- [x] Every planet shows a mass, and none is called an asteroid (Mercury, Mars and the Moon: "Dwarf planet", the only other name a rocky body has)
- [x] Types and feel come first, sizes do not matter; still stable over 100,000 steps (measured in the game, Release)
- [x] Masses under 10 are shown with one decimal (user: "yes to decimals for less than 10 mass")
- [ ] Names that really fit (iron world, desert, ice giant) come with the kinds of worlds in [planet-composition.md](planet-composition.md)

## C. Masses under 10 with one decimal

- [ ] User: "yes to decimals for less than 10 mass"; "<0.1" for the smallest
