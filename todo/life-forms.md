# Forms of life, chance of life, and asteroids that carry it

Status: **IN_PROGRESS** (2026-12-29), v1.5, on branch `v15/planets`.

User (2026-12-29, by voice): forms of life in 1.5; asteroids that seed life in 1.5; life "a bit more rare" than 7 in 10; carbon and iron worlds
lower and simple life; "a type of life that's called exotic life, and it can live on gold, diamond and ruby worlds"; living asteroids have
"some specks of color" and asteroids look like asteroids, not circles; "life in ground should be quite robust" and may survive an impact;
pieces of a torn living planet carry life; the land turns green evenly, not from the crater; a message when an asteroid brings life;
"a civilization should be possible on all kinds of life ... carbon-based more likely, and the others less likely, with exotic life being the least likely".
Keep it simple: many simple systems working together.

## Forms: one row each

A world has one form at a time. What the world is made of decides which one can live there.

| Form | Worlds | Lives with | Starts by itself | How far | People |
|---|---|---|---|---|---|
| Carbon-based | rock, sea, ice, desert, radioactive, carbon, iron | water, as today | 5 in 10; carbon and iron worlds 2 in 10 | as today; on carbon and iron worlds simple life only | as today |
| Methane-based | methane worlds | methane seas, very cold, slow | 3 in 10 | large life | about 3 times rarer |
| Sulphur-based | sulphur worlds | sulphur, hot ground, thin air is enough | 3 in 10 | large life | about 3 times rarer |
| Exotic | gold, ruby, diamond worlds | needs no sea and no air | 1 in 10 | large life | about 10 times rarer |

- Chance: the world's `luck` decides whether life starts by itself. Seeding does not ask for luck.
- Giants keep their rule. Asteroids: single-celled life in the ground, rare.
- The form is shown in the info window in plain words.

## Life travels

- Life in the ground is robust: cold, dryness and airlessness only put it to sleep. Only strong heat kills it.
- A body with life in the ground that falls on another one brings its life, if the impact does not burn it. It wakes up when its form can live there,
  and spreads from the ground as life does today. It never replaces a form that is alive there already.
- Pieces of a torn, exploded or hit living world carry its ground life.
- Message: "An asteroid brought life to <name>".

## Looks

- Asteroids are lumpy: [irregular-shapes.md](irregular-shapes.md). With life they have a few specks in its colour.
- Land life of the three new forms has its own colour, chosen with pictures by the user; carbon-based keeps the colours by star.

## Decided after the first version (user, 2026-12-29)

- Colours approved: methane orange, sulphur pink, exotic turquoise. Exotic life covers the whole world like the others: "lets keep it simple no special rules here".
- "Non-interplanetary life (civ stage) shall not be able to live on other worlds. In that case they die." Life brought to a world of another form dies at once.
- Life on asteroids is not announced; that an asteroid brings life to a world is.

## Dormant life on asteroids (agreed and built 2026-12-29, `v15/planets` b6c10a9; not played by the user yet)

User: life in asteroids not "single cells"; "its not really alive, but it can become alive.. then we dont have it in the "alive list" either";
then chose the sleeping state for it: "could we use this for the asteroids? and not show it in the list?" - "yep! go ahead".

- On asteroids (mass below 5, also pieces of a torn living world) life is always dormant. Object Info: "Dormant life, in the ground";
  no "Life is" row, no text about cells.
- System Insight shows and filters it as lifeless; `life_level` is 0; the Life layer draws nothing on it.
- It wakes up when the asteroid falls on a world that suits it (message as before), or when the asteroid grows to 5 or more.
- On bigger worlds the word "asleep" becomes "dormant"; they stay in the Living list.
- Below 5 life exists only in the ground, also on gold, ruby and diamond asteroids: no land life and no native people there.
- Unchanged: faint specks, how rare it is, seeding. Colonies on asteroids stay; on gold ones with life they get their full food at once.
- The Object Editor keeps calling such life "Unicellular" (user, 2026-12-29). "First life on <name>" appears when an asteroid grows to 5.
