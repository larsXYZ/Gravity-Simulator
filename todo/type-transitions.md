# How bodies change type

Status: **EVALUATED** (2026-12-30), nothing changed yet. Waits for the user's choice.

User request (2026-12-30):
> "Please also go through all "object type transitions" and evaluate if they make sense or we are missing any types or anything else weird. E.g. what happens if we increase the mass of a rocky planet until it becomes a gas giant? does it just get a lot of gas magically? what happens if we keep increasing the mass until it should begin fuse and become a star? do we change the composition magically? things like this would bother me"

Measured in the game of 2026-12-30 (`play_planets`; the sliders with the build of `v15/editor`). Pictures: `types.png` in the scratchpad of the session. Scripts: `.review/types/` in the worktree `planets`.

## Short answer

- **Nothing gets gas by magic.** What a body is made of never changes with its mass, up or down. The one exception is an exploding star, on purpose.
- **The type does not look at what it is made of**, only at the mass. That is what is weird: rock gets the size of a gas giant at 120, and burns as a star at 600.
- **Typing 600 or more blows the body up** in the next step. That is a bug.

| Earth-like world of 30 (radius 6.2, 292 K, people), typed to | Called | Type | Radius | Made of | Temperature | Life |
|---|---|---|---|---|---|---|
| 119 | "Ice world" at once, as it is cold | Terrestrial | 9.8 | same | 74 K | seas frozen, people die out (within 10,000) |
| 120 | Mega-Earth | Gas giant | **16.4** | same | 73 K | people gone in the next step, animals stay |
| 400 | Mega-Earth | Gas giant | 24.6 | same | 22 K | the same |
| 599 | Mega-Earth | Gas giant | 28.1 | same | 15 K | the same |
| 700 | Giant star, fuel 0% | Star | **179.7** | rock, not shown | 13 K | none |
| 700, one step later | white dwarf of 420, 70 hot pieces | | | | | |

Gold is the same: "Gold world" up to 599 (type gas giant, radius 8.7 at 119, 16.4 at 120), then the same burst.
Grown by collisions to 600 or more it does **not** burst: it becomes a "Red dwarf", still 65% rock (or 100% gold), with a **full tank of fuel** (60,000 for 600).

## All transitions

| From | To | Limit | What changes | Verdict |
|---|---|---|---|---|
| Asteroid | Rocky world | 5 | round, may have seas and a kind; size, mix, air stay | good |
| Rocky | Terrestrial | 20 | only the type; nothing to see | good |
| Terrestrial, solid | Mega-Earth (type gas giant) | 120 | radius x1.7 (rock), x1.9 (gold), x2.2 (iron); people end | **odd (2)** |
| Gas dwarf | Jupiter-like | 120 | radius x1.65, bands | fine, a bit sudden |
| Jupiter-like | Super-Jupiter | 305 | name | good |
| Giant, placed as brown dwarf | Brown dwarf | 400 | glows (990 K), fuel, all gas | good |
| Giant, typed or grown past 400 | stays a dark Super-Jupiter | 400 | nothing | **bug (3)** |
| Brown dwarf | Star | 600 | fuel filled up, 4x the light, radius 34 to 42 | good |
| Anything without fuel, grown | Star | 600 | full fuel, whatever it is made of | **odd (2)** |
| Any world, typed | Star | 600 | no fuel: dies in the next step | **bug (1)** |
| Star | Brown dwarf | below 600 | keeps its fuel: "Fuel 2500%" | wrong text (5) |
| Brown dwarf | Giant | below 400 | no fusion, cools; still all gas | good |
| Brown dwarf, fuel gone | Super-Jupiter | fuel 0 | 1,026 K to 31 K, radius 31 to 26; all gas | good |
| Giant | Gas dwarf, then rock | below 120, gas below 15% | shedding: gas goes first, no jump in size | good |
| Neptune-like, stripped | Mega-Earth, then Lava world | gas below 15% | 62% water, still "Mega-Earth" | fine |
| World of 5 or more | Asteroid | below 5 | life goes dormant | good, on purpose |
| Star, below 2,500 | White dwarf | fuel 0 | 60% of the mass stays | good |
| Star, 2,500 to 2,866 | white dwarf, gone one step later | fuel 0 | explodes twice, mostly nothing stays | **bug (4)** |
| Star, 2,867 to 3,299 / 3,300 on | Neutron star / black hole | fuel 0 | 20% / 40% stays | good |
| White dwarf | explosion, or 1 in 10 a neutron star | above 1,500 | | good |
| Neutron star | Black hole | above 3,300 | | good |
| Star above 4,000 | stays a star | none | brightness stops growing | fine; dies as a black hole |
| White dwarf, neutron star, black hole, typed lighter | the same type | none | temperature goes up (6) | fine, on purpose |

Gas and dust are never swallowed: dust weighs nothing. Gas only comes with bodies that are made of it.
Up and back while paused gives exactly the same body, also over 700 (30 to 700 to 30).
Shedding down has no jumps anywhere, because a shedding body keeps its density and settles later.
The tools (N, O, A) are right at both ends of every type.

## Findings, most important first

### 1. Bug: a world typed to 600 or more explodes at once
Typed mass sets the type but no fuel, so the "star" is burnt out: radius 180 for one step, then a star death, a white dwarf of 420 and 70 pieces. The same for rock, gold and a gas giant. Very likely to be met: it is the first thing one tries.
A typed mass of 1,000,000 makes so many pieces that the game stood still for two minutes; 0 and -5 are accepted (radius -3.4).
**Remedy:** the editor uses the same step as growing (fuel when a limit is passed) and ignores numbers that are not above 0. Only the editor, no rule changes. With 2 as well, rock would simply stay a heavy world.

### 2. Odd: the type ignores what a body is made of
This is the "magic" of the request. Four contradictions with one cause:
- **Size:** rock is 1.7 times larger at 120 than at 119, as it gets the density of a gas giant.
- **People:** a living Mega-Earth has land, seas and animals, but its people are gone one step after 120, without a message ("nothing to stand on" in the code). Also at a kept 292 K, and also when set in the editor. At 119 they live on.
- **Stars of rock or gold:** 600 of gold shines with full fuel, called "Red dwarf". Object Info does not say that it is gold.
- **Lists:** the type filter in System Insight shows Mega-Earths and gold worlds under "Gas giant". Iron and ocean worlds lose their name at 120, gold ones keep it.

**Remedy, one rule instead of special cases:** *only a body with enough gas can be a giant, brown dwarf or star.* "Enough" is the 15% that already makes a gas world. Without it a body stays a solid world (type Terrestrial) at any mass, with the size of its mix: rock of 120 has radius 9.9, of 700 has 17.8. Add gas (a giant falls on it, or the slider) and it becomes a giant or lights up. A body that burns goes on burning, also when it loses its gas.
- Proto-systems still make stars: of 20 I ran, 15 ended with a star, and every one held 32% gas or more. The small ones end as solid worlds of 380 to 420 as now, only smaller (10 to 12% gas).
- Changes the simulation: size, tides, heat and people of solid bodies above 120. **Needs the user's yes.**
- Fuel should stay full at the start. Fuel by share of gas looks tempting, but a star with 35% gas would be born old and swollen.

That a solid Mega-Earth exists at all is a choice already made (`world-design.md`: two Earth-likes of 60 become one). Only its size, people and burning are new questions.

### 3. Bug: a giant that grows past 400 never becomes a brown dwarf
A brown dwarf needs fuel to be one, and gets fuel only when it becomes one. 396 + 8 gives a "Hot giant" of 404 without fuel; placed at 402 it is a brown dwarf. It stays dark up to 599 and then turns into a full star. Met in every proto-system and with every pair of large giants.
**Remedy:** give the fuel when the mass passes 400, not when the type changes. A burnt-out brown dwarf that gets a little heavier stays burnt out, as now. More warm brown dwarfs in proto-systems: tell the user.

### 4. Bug: stars of 2,500 to 2,866 die twice
They leave a white dwarf of 1,500 to 1,720, which is above its own limit of 1,500 and explodes in the next step. In 8 of 9 runs nothing was left. Most "White stars" (2,300 to 2,866) are in this range.
**Remedy:** one number: neutron stars from 2,500 instead of 2,867. Changes how such stars end. **Needs a yes.**

### 5. Wrong text: "Fuel 2500%"
A star that sheds below 600, or is typed down, keeps its fuel (on purpose: losing mass never refuels), but Object Info compares it with the small tank of a brown dwarf. Seen at a black hole: star of 620, brown dwarf of 594, "Fuel 2500%"; typed down up to 9375%.
**Remedy:** show at most 100%. It really burns 25 times longer; that can stay.

### 6. Odd: typing a mass changes the temperature
The heat stays and is shared by more mass: 30 to 60 turns 292 K into 146 K, the seas freeze and the people die out within 10,000 time units (at a kept 292 K they live on); 30 to 14 gives 626 K and boils the seas. It takes about 20,000 time units to come back. A star typed from 700 to 30 becomes a gas dwarf of 65,800 K. Very likely to be met by anyone who uses the editor on a living world.
**Remedy:** the mass box keeps the temperature. One line, only the editor.

### 7. Small
- A temperature typed while paused leaves the old kind until the next step ("Ice world" at 292 K). Remedy: update the kind at once, as for the mass.
- Growing by collisions is very hot: worlds that fall together reach 5,000 to 50,000 K, so a grown Mega-Earth is a glowing ball without life for a long time. Honest, leave it. An asteroid of 1 falling on a living 118 warms it by 59 K and ends its people, before the limit of 120 matters.
- The sliders are gone for gas giants from 120 on, so a placed giant cannot be turned into rock there. Below 120 it works. On purpose; leave it.
- A gas slider at 20% makes 121 of mostly rock a "giant ball of gas without solid ground". The limit of 15% is low for that sentence. Leave it.
- `STARLIMIT` says "star ends, black hole begins" in `CONSTANTS.h`; it only ends the slider and the colours. Correct the comment.

## Numbers for "one-type-system.md"

That design counts the **amount** of gas (share x mass) for brown dwarfs and stars. Then none of the 20 proto-systems would have made a star: their 15 stars hold 219 to 593 of gas, 6 of them 400 or more (brown dwarfs). Gas giants are 90% gas, so two of 320 would not light up either.
With the 15% rule of remedy 2 all 15 stay stars. If the amount shall count, its limits have to be lower, or proto-systems need more gas.
Fuel = gas also gives such stars a third to nine tenths of today's fuel; those below 35% are born old and swollen.

## Leave alone

- Asteroid, rocky, terrestrial at 5 and 20: chosen by the user (`mass-limits.md`), no contradictions.
- Remnants keep their type when lighter; the ash of stars is new matter; a star that loses mass is not refuelled.
- Gas dwarfs growing to 1.65 times their size at 120. They really are gas; smoothing it means new sizes for all of them.
- Super-Jupiter as the name of a burnt-out brown dwarf: true, and its text fits.
- Black holes of any mass.

## Missing types

None is really needed. With remedy 2 every body has a type that fits. Ideas, only if wanted:
- **Heavy solid worlds keep their kind** (Iron world, Ocean world also above 120), and Mega-Earth is only the heavy Earth-like, after Earth-like and Super-Earth. Comes nearly free with remedy 2.
- **"Made of" for stars** in Object Info, when they hold more than gas: "Gas, some rock". Shows that nothing vanished. New text, ask first.
- **"Asteroid" in the type filter** of System Insight; they are under "Rocky" now, though the tools list them on their own.

## Suggested order

1. Editor and text only, no simulation: 1, 5, 6 and the typed temperature of 7.
2. Clear bug in the simulation: 3.
3. With the user's yes: 2 (the real answer to the request), then 4.

Every step needs its test: typed 700, grown 404, star of 2,700, people on a solid 130.
