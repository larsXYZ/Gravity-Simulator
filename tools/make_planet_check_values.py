"""Writes tests/planet_check_values.json: what the rules of the project Planet-Lab give for 25 planets.

    python tools/make_planet_check_values.py D:/Projects/Planet-Lab

The lab itself is not changed. A copy gets what the game has changed since (CHANGES), so the unit test
planetsLiveAsInTheLab still compares two programs written apart from each other. Only carbon-based life is in the
lab: no planet of the list may bring forth another form.
"""
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

CHANGES = {
    "rules.js": [
        # The game's limits of the types. The lab knows no asteroids below 5, so all planets of the list are 5 heavier (below).
        ("(mass < 100 ? 0.5 : 0.3)", "(mass < 120 ? 0.5 : 0.3)"),
        ('if (p.mass < 100) return "Gas dwarf";', 'if (p.mass < 120) return "Gas dwarf";'),
        ('if (p.mass >= 100) return "Mega-Earth";', 'if (p.mass >= 120) return "Mega-Earth";'),
        ("p.mass > 57.5", "p.mass > 70"),
        # The first life takes longer.
        ("const LIFE_START = 12 * SECOND;", "const LIFE_START = 30 * SECOND;"),
        # Carbon-based life has no place on worlds of gold, gems, diamond, sulphur or cold methane, and stays simple on
        # worlds of iron or carbon.
        ("// How far life can develop in each place now", """function carbonSuits(p) {
	const s = p.parts;
	let left = 1 - Math.max(smooth(s[GOLD], 0.20, 0.25), smooth(s[GEMS], 0.20, 0.25), smooth(s[CARBON], 0.55, 0.6));
	left -= left * smooth(s[SULPHUR], 0.06, 0.08);
	return left - left * (smooth(s[METHANE], 0.02, 0.03) * (1 - smooth(p.surface, 120, 130)));
}
function poorPart(p) { return Math.max(smooth(p.parts[IRON], 0.45, 0.5), smooth(p.parts[CARBON], 0.25, 0.3)); }
// How far life can develop in each place now"""),
        ("(1 - smooth(high, SKY_WARM, SKY_HOT));\n	return limits;", """(1 - smooth(high, SKY_WARM, SKY_HOT));
	const top = 3 + (1.8 - 3) * poorPart(p), suits = wet > 0 ? carbonSuits(p) : 0;
	return limits.map(function (limit) { return Math.min(limit, top) * suits; });"""),
        ("LARGE, lifeLimits, landCover,", "LARGE, carbonSuits, lifeLimits, landCover,"),
        # The size of a world depends on what it is made of. How well it holds air and heat (sizeOf) does not.
        ("function sizeOf(p) {", """const DENSITY = [1, 2.7, 0.65, 0.8, 0, 3, 1, 1, 0.5, 0.7];
const EARTH_PARTS = [64.5, 30, 5, 0.1, 0, 0, 0, 0.25, 0, 0.2];
function meanDensity(parts) {
	let weight = 0, volume = 0;
	for (let i = 0; i < PARTS; ++i) if (parts[i] > 0) { weight += parts[i]; volume += parts[i] / (i === GAS ? meanDensity(EARTH_PARTS) : DENSITY[i]); }
	return weight / volume;
}
function worldRadius(p) {
	return radiusOf(p.mass) * (p.mass < 120 ? Math.cbrt(meanDensity(EARTH_PARTS) / meanDensity(p.parts)) : 1);
}
function sizeOf(p) {"""),
        ("const radius = radiusOf(p.mass), size = sizeOf(p);", "const radius = worldRadius(p), size = sizeOf(p);"),
        ("copyPlanet, radiusOf,", "copyPlanet, radiusOf, worldRadius,"),
        # Whether life starts by itself is a matter of luck.
        ("	if (!before.some(function (v) { return v >= SINGLE; })) {",
         "	if (!before.some(function (v) { return v >= SINGLE; }) && (isGasWorld(p) || p.luck > 1 - (0.5 + (0.2 - 0.5) * poorPart(p)))) {"),
        # Life in the ground goes dormant instead of withering away.
        ("			p.life[i] = settle(v, limit * wither, wither, dt);",
         """			const asleep = i === GROUND && v >= SINGLE && !isGasWorld(p) && p.surface <= 700 && carbonSuits(p) >= 0.5 ? Math.max(0, Math.min(v, 0.3) - limit) / place.wither : 0;
			p.life[i] = settle(v, limit * wither + asleep, wither, dt);"""),
        # Clouds shade the ground a little.
        ("// The temperature towards which the surface moves\n", """function cloudsOf(p) {
	if (p.mass < 5 || isGasWorld(p)) return 0;
	const pressure = airTotal(p), sky = [SEA_WATER, SEA_METHANE, SEA_SULPHUR].map(function (sea) { return seaState(p, sea, pressure); });
	const some = sky.reduce(function (sum, s) { return sum + s.cover * (0.6 * s.open + s.vapour); }, 0) + 0.8 * smooth(p.air[CO2], 150, 450);
	const steam = sky.reduce(function (sum, s) { return sum + s.cover * s.vapour; }, 0);
	return smooth(pressure + 100 * steam, 2, 40) * (1 - smooth(p.surface, 700, 1100)) * Math.min(1, some);
}
// The temperature towards which the surface moves
"""),
        ("Math.min(MAX_TEMP, (warmth + coreWarmth(p))", "Math.min(MAX_TEMP, (warmth * (1 - 0.03 * cloudsOf(p)) + coreWarmth(p))"),
    ],
    "words.js": [
        ("amount(R.radiusOf(p.mass))", "amount(R.worldRadius(p))"),
        ('"gold", "rubies", "isotopes"', '"gold", "gems", "isotopes"'),
        ('f.n === 2 ? "a little " : "some "', 'f.n === 3 ? "some " : name === "gems" ? "a few " : "a little "'),
        # Words that say less than they did, so that they are always true.
        ('(warmth > 120 ? "Boiling away" : "Boiled into the sky") : capital(name) + " boiled into the sky"',
         '(warmth > 120 ? "Evaporating" : "Evaporated") : "Evaporated " + name'),
        ('level(memory, "melt", rock.open,', 'level(memory, "melt", rock.open + rock.vapour,'),
        (": 0, [0.04]);", ": 0, [0.04, 0.5]);\n	const drowned = level(memory, \"drowned\", water.cover * (1 - water.vapour) / (1 - water.cover * (1 - water.vapour) + 1e-6), [99]);"),
        ('poles ? "Solid, ice at the poles" : "Solid"',
         '(drowned ? "Under water" : "Solid") + ["", ", ice at the poles", ", sea mostly frozen"][poles]'),
        ('["Solid", "Partly molten", "Molten"][level(memory, "core"',
         '[memory.melt > 0 && !R.isGasWorld(p) ? "Solid, not hot enough to melt" : "Solid", "Partly molten", "Molten"][level(memory, "core"'),
        ('(dying ? ", dying out" : "")', '(!dying ? "" : i === R.GROUND && !R.isGasWorld(p) && p.surface <= 700 && R.carbonSuits(p) >= 0.5 ? ", dormant" : ", dying out")'),
    ],
    # The luck that the planets of the list need for the life that they had without it. The gas giant and the worlds that stay
    # dead keep theirs.
    "stories.js": [
        ("R.makePlanet(story.mass,", "R.makePlanet(5 + story.mass,"),
        ("story.life ? R.starLight(story.star) : 0, story.luck)", 'story.life ? R.starLight(story.star) : 0, story.id === "io" || story.id === "titan" ? 0 : 0.7)'),
    ],
    "tests.js": [
        ('add("Living rock", R.makePlanet(0.3,', 'add("Living rock", R.makePlanet(5.3,'),
        ('add("Venus", R.makePlanet(1.8,', 'add("Venus", R.makePlanet(6.8,'),
        ("isotopes: 0.006 }), [], 100, 4000), 90)", "isotopes: 0.006 }), [], 100, 4000, null, 0, 0.7), 90)"),
        ("for (let i = 0; i < 6; ++i) add(", "for (let i = 0; i < 6; ++i) { add("),
        # The third random world is a living one with much sulphur, where carbon-based life no longer has a place: rock instead.
        ('{ add("Random " + (i + 1), randomPlanet(),',
         '{ const p = randomPlanet(); p.mass += 5; if (i === 2) { p.parts[R.ROCK] += p.parts[R.SULPHUR]; p.parts[R.SULPHUR] = 0; }\n\t\tadd("Random " + (i + 1), p,'),
        ("[50, 150, 250, 300, 500, 1200][i]);", "[50, 150, 250, 300, 500, 1200][i]); }"),
    ],
}


def class_texts():
    """The sentences about the kinds, from composition.cpp."""
    text = (ROOT / "src/composition.cpp").read_text(encoding="utf8")
    return dict(re.findall(r'^\t\t\{ "([^"]+)", "([^"]+)", &', text, re.M))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with tempfile.TemporaryDirectory() as folder:
        for file in Path(sys.argv[1]).glob("*.js"):
            shutil.copy(file, folder)
        for name, changes in CHANGES.items():
            path = Path(folder) / name
            text = path.read_text(encoding="utf8").replace("\r\n", "\n")
            for old, new in changes:
                if text.count(old) != 1:
                    sys.exit(f"{name} has {text.count(old)} times: {old}")
                text = text.replace(old, new)
            if name == "words.js":
                for kind, sentence in class_texts().items():
                    text = re.sub(rf'^(\t"{re.escape(kind)}": )"[^"]*"', lambda m: f'{m[1]}"{sentence}"', text, flags=re.M)
            path.write_text(text, encoding="utf8")
        # Its other tests are about the lab as it is, so their result does not matter here.
        subprocess.run(["node", "tests.js", "--write"], cwd=folder, stdout=subprocess.DEVNULL)
        shutil.copy(Path(folder) / "check_values.json", ROOT / "tests/planet_check_values.json")


if __name__ == "__main__":
    main()
