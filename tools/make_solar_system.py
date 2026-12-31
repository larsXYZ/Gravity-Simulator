"""Computes resources/scenarios/sol.json, one of the scenarios that come with the game (the others: make_scenarios.py).

    python tools/make_solar_system.py            write the file
    python tools/make_solar_system.py --check    also follow the orbits for 100,000 steps (a minute)

Real sizes, masses and distances do not work here: a body's radius and type follow from its mass, and
warmth and the Roche limit follow the game's own rules. What counts is that each world is the right
kind of thing, and that the whole system is small enough to look at. What decides the numbers below:

  Sun     1750 is a yellow dwarf of 5,700 K in the game.
  Earth   At 1900 it is about 25 C under 90 kPa of air. Life takes the land within a minute, people come
          in some minutes.
  Masses  A body under 5 is a lumpy asteroid, so Mercury, Mars and the Moon are 6. Earth is terrestrial
          (from 20). Venus is as light as Mars, which keeps it from throwing Mercury around.
  Mercury Much under 690 from the Sun it is hotter than 800 K all the time and glows red.
  Giants  Jupiter is over 198 to be Jupiter-like, and Saturn at least 15: dust only feels bodies of
          that mass, and its rings need it. A lighter Jupiter would hardly make the system smaller.
  Spacing As tight as it goes: found by a search over distances and angles. It holds for 100,000
          steps, also in 24 varied starts, but not for ever: after about 300,000 steps (an hour and
          a half of play) Saturn leaves its orbit. Each planet circles the common centre of all
          inside it. After a change, use --check: it is sensitive to distances and angles.
  Belt    Jupiter is so heavy and near that no belt between it and Mars lasts. This one, just outside
          Mars, loses the least: about 9 in 10 grains are still there after 30,000 steps (eight
          minutes of play), half after 100,000.
"""
import argparse
import json
import math
import random
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "resources" / "scenarios" / "sol.json"
G = 0.00667
STEPS, TIMESTEP = 100_000, 30

SUN_MASS = 1750.0
# name, type, mass, distance, angle, temperature, colour of the air or clouds
PLANETS = [
    ("Mercury", "ROCKY", 6, 690, 2.83, 764, (120, 110, 100)),
    ("Venus", "TERRESTRIAL", 6, 1090, 3.65, 696, (235, 200, 120)),
    ("Earth", "TERRESTRIAL", 20.5, 1900, 5.11, 297, (90, 160, 255)),
    ("Mars", "ROCKY", 6, 3315, 3.66, 162, (200, 110, 70)),
    ("Jupiter", "GASGIANT", 205, 7665, 3.14, 70, (185, 140, 105)),
    ("Saturn", "GASGIANT", 15, 14212, 5.89, 39, (200, 175, 120)),
    ("Uranus", "GASGIANT", 12, 19253, 5.52, 29, (130, 195, 205)),
    ("Neptune", "GASGIANT", 12, 24706, 4.42, 22, (60, 95, 200)),
]
# What they are made of (parts), core (K) and air (kPa). Isotopes keep each core about as warm as it starts, so
# that every world keeps its kind: see src/planet_state.cpp. Luck under 0.6 means no life in the giants;
# that of Earth is good enough for its life to start again.
#   Venus, Mars  A core just molten enough for the field that keeps their air, and almost no volcanoes.
#   Earth        A hot core and 5% water. Its life starts single celled in the ocean.
MADE_OF = {
    "Mercury": (dict(rock=30, iron=70, isotopes=0.04), 1700, {}),
    "Venus": (dict(rock=68, iron=32, isotopes=0.1), 2700, dict(co2=289.5, n2=10.5)),
    "Earth": (dict(rock=64.5, iron=30, water=5, isotopes=0.2), 5300, dict(n2=78, co2=12)),
    "Moon": (dict(rock=98, iron=2), 300, {}),
    "Mars": (dict(rock=76, iron=24, isotopes=0.11), 2550, dict(co2=0.95, n2=0.05)),
    "Jupiter": (dict(gas=90, water=5, rock=3, iron=2, isotopes=0.3), 7000, dict(h2=199.4, ch4=0.6)),
    "Saturn": (dict(gas=80, water=11, rock=6, iron=3, isotopes=0.3), 7000, dict(h2=199, ch4=1)),
    "Uranus": (dict(water=60, rock=18, gas=16, iron=6, isotopes=0.3), 7000, dict(h2=195.4, ch4=4.6)),
    "Neptune": (dict(water=60, rock=18, gas=16, iron=6, isotopes=0.3), 7000, dict(h2=197, ch4=3)),
}
MOON_MASS, MOON_DISTANCE, MOON_ANGLE = 6, 87.0, 3.77
BELT = dict(inner=3300, outer=3700, count=6000, size=5.0, temp=250.0, ice=1)  # ice is brighter, and drawn twice as large
RINGS = dict(inner=13.5, outer=22, count=2000, size=0.4, temp=100.0, ice=1)


def polar(r, angle):
    return r * math.cos(angle), r * math.sin(angle)


def body(name, kind, mass, pos, vel, temp, air=0.0, colour=(120, 120, 120), **more):
    return dict(name=name, type=kind, subtype="NONE", x=pos[0], y=pos[1], xv=vel[0], yv=vel[1], mass=mass, temp=temp,
                atmo_cur=air, atmo_pot=air, atmo_r=colour[0], atmo_g=colour[1], atmo_b=colour[2], **more)


def planet(name, kind, mass, pos, vel, temp, colour=(120, 120, 120), **more):
    """A body of MADE_OF."""
    parts, core, air = MADE_OF[name]
    more.update({"made_" + part: round(share / sum(parts.values()), 6) for part, share in parts.items()})
    more.update({"air_" + gas: kpa for gas, kpa in air.items()})
    return body(name, kind, mass, pos, vel, temp, round(sum(air.values()), 3), colour, core=core,
                luck=0.8 if name == "Earth" else 0.5, **more)


def make_bodies():
    bodies = [body("Sun", "STAR", SUN_MASS, (0, 0), (0, 0), 5680.0, fuel=SUN_MASS * 100)]
    for name, kind, mass, r, angle, temp, colour in PLANETS:
        # Circle the common centre of everything inside, which the heavy giants pull away from the Sun.
        inside = sum(b["mass"] for b in bodies)
        cx, cy, cxv, cyv = (sum(b["mass"] * b[k] for b in bodies) / inside for k in ("x", "y", "xv", "yv"))
        total = mass + (MOON_MASS if name == "Earth" else 0)
        speed = math.sqrt(G * (inside + total) / r)
        (x, y), (yv, xv) = polar(r, angle), polar(speed, angle)
        x, y, xv, yv = cx + x, cy + y, cxv - xv, cyv + yv
        if name != "Earth":
            bodies.append(planet(name, kind, mass, (x, y), (xv, yv), temp, colour))
        else:  # Earth and Moon circle their common centre, which circles the Sun
            (dx, dy), (dv, du) = polar(MOON_DISTANCE, MOON_ANGLE), polar(math.sqrt(G * total / MOON_DISTANCE), MOON_ANGLE)
            e, m = -MOON_MASS / total, mass / total
            bodies.append(planet(name, kind, mass, (x + e * dx, y + e * dy), (xv - e * du, yv + e * dv), temp, colour,
                                 life_level=1, life_ocean=0.1))
            bodies.append(planet("Moon", "ROCKY", MOON_MASS, (x + m * dx, y + m * dy), (xv - m * du, yv + m * dv), 283))
    # Take out the drift of the whole system, or it leaves the view.
    mass = sum(b["mass"] for b in bodies)
    for v in ("xv", "yv"):
        drift = sum(b["mass"] * b[v] for b in bodies) / mass
        for b in bodies:
            b[v] -= drift
    for i, b in enumerate(bodies):
        b["id"] = i
    return bodies


def centre(bodies):
    """Their common centre, as one body."""
    mass = sum(b["mass"] for b in bodies)
    return dict(mass=mass, **{k: sum(b["mass"] * b[k] for b in bodies) / mass for k in ("x", "y", "xv", "yv")})


def dust(centre, inner, outer, count, **look):
    """A disc of dust on circular orbits. Always the same grains."""
    chance = random.Random(1)
    grains = []
    for i in range(count):
        r = math.sqrt(inner ** 2 + (outer ** 2 - inner ** 2) * chance.random())
        angle = 2 * math.pi * i / count
        (x, y), (yv, xv) = polar(r, angle), polar(math.sqrt(G * centre["mass"] / r), angle)
        grains.append(dict(x=round(centre["x"] + x, 4), y=round(centre["y"] + y, 4),
                           xv=round(centre["xv"] - xv, 6), yv=round(centre["yv"] + yv, 6), **look))
    return grains


def write():
    bodies = make_bodies()
    named = {b["name"]: b for b in bodies}
    # Up to Jupiter, which starts to the left; the other giants come into view when zooming out.
    save = {
        "scenario": dict(title="Sol", order=1, timestep=TIMESTEP, layers="trails roche",
                         description="The Sun, eight planets, the Moon, Saturn's rings, asteroids."),
        "format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
        # The Sun would become a red giant within minutes, so it burns no fuel.
        "config": dict(gravity_enabled=1, heat_enabled=1, fuel_burn_rate=0, autobound=0, rng_seed=1),
        "camera": dict(cx=0, cy=0, w=2.1 * PLANETS[4][3], h=11300),
        "bodies": bodies,
        "particles": dust(centre(bodies[:5]), **BELT) + dust(named["Saturn"], **RINGS),
    }
    OUT.write_text(json.dumps(save, separators=(",", ":")), encoding="utf8")
    print(f"wrote {OUT}: {len(bodies)} bodies, {len(save['particles'])} grains")
    return bodies


def check(bodies):
    """The same steps as the game takes, with only gravity. Prints how far each orbit strays."""
    import numpy as np
    p = np.array([[b["x"], b["y"]] for b in bodies])
    v = np.array([[b["xv"], b["yv"]] for b in bodies])
    pull = G * np.array([b["mass"] for b in bodies])
    centre = np.array([next(i for i, o in enumerate(bodies) if o["name"] == ("Earth" if b["name"] == "Moon" else "Sun"))
                       for b in bodies])

    def acceleration():
        d = p[None] - p[:, None]
        r2 = (d ** 2).sum(-1)
        np.fill_diagonal(r2, np.inf)
        return (d * (pull / r2 ** 1.5)[..., None]).sum(1)

    a = acceleration()
    nearest, farthest = np.full(len(p), np.inf), np.zeros(len(p))
    for _ in range(STEPS):
        v += a * TIMESTEP / 2
        p += v * TIMESTEP
        a = acceleration()
        v += a * TIMESTEP / 2
        r = np.hypot(*(p - p[centre]).T)
        nearest, farthest = np.minimum(nearest, r), np.maximum(farthest, r)
    for b, lo, hi in list(zip(bodies, nearest, farthest))[1:]:
        print(f"{b['name']:8} {lo:7.1f} .. {hi:7.1f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    made = write()
    if args.check:
        check(made)
