# Third play test of v1.5

Status: **IN_PROGRESS** (2026-12-29), v1.5.

User (2026-12-29):
> "1. does the generate system tool generate stuff outside the circle?! 2. Lets only have one scenario premade. It shall be called Sol. Some feedback on it: 2a: why do some of the planets have 0 mass? 2b: why do some of the objects say that they are asteroids? mercury isnt an asteroid. dont mind the relative sizes and stuff so much, the general types and feel is more important"

## A. Generated systems stay inside the circle

Yes, they do go outside: `planStableSystem` allows planets out to 1.25 x the circle, and the asteroid belt comes beyond the last planet. The smallest system needs about 1,020 (belt) whatever the drag, because the warm orbit of the lightest star is at about 370.

- [ ] Everything (planets, moons, belt, dust) starts inside the circle that is shown
- [ ] What is made adapts to the circle, also a small one (user: "then just make it dynmic! adjust what is created to the circle available!"): fewer planets, no belt, a dimmer centre, at last the centre alone. The preview text says only what will be there
- [ ] Still stable, one habitable world, moons and a belt (existing tests)
- [ ] Pictures approved by the user

## B. One scenario: Sol

Masses under 1 are shown as 0 (cut off to a whole number), and a rocky body under 6 is called "Asteroid". Mercury has 0.37.

- [ ] Only "Sol" comes with the game. The other seven files stay in the repository as test scenes in `scenarios/`
- [ ] Every planet shows a mass, and none is called an asteroid
- [ ] Types and feel come first, sizes do not matter; still stable over 100,000 steps
- [ ] Names that really fit (iron world, desert, ice giant) come with the kinds of worlds in [planet-composition.md](planet-composition.md)

## C. Masses under 10 with one decimal

- [ ] User: "yes to decimals for less than 10 mass"; "<0.1" for the smallest
