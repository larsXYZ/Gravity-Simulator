"""Computes resources/scenarios/solar_system.json.

    python tools/make_solar_system.py            write the file
    python tools/make_solar_system.py --check    also follow the orbits for 100,000 steps (a minute)

Real sizes and distances do not work here: a body's radius follows from its mass, and warmth and
the Roche limit follow the game's own rules. What decides the numbers below:

  Sun     The lightest star is best: its warm zone and Roche limits are close in, which keeps the
          whole system small enough to see. 950 puts the warm zone where Earth can keep a Moon.
  Earth   At 620 it is about -13 C under 110 kPa of air. That is just good enough for life: it stays
          simple for many minutes before anybody builds ships. Closer in, the Moon would be lost.
  Moon    Farther than RocheLimit::STRETCH_K (src/roche_limit.h) x its radius x cbrt(Earth / Moon).
  Giants  Heavier or closer together, they throw Mars and each other out of their orbits. Dust only
          feels bodies of 15 and up, so Saturn needs that much to hold its rings.
  Angles  Where the planets start decides how they disturb each other. These kept the
          planets apart for 150,000 steps, also in 36 runs with everything moved a little. After a change of
          masses or distances, use --check and try other angles if a planet strays.
"""
import argparse
import json
import math
import random
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "resources" / "scenarios" / "solar_system.json"
G = 0.00667
STEPS, TIMESTEP = 100_000, 20

SUN_MASS = 950.0
# name, type, mass, distance, angle, temperature, air (kPa), colour of the air or clouds
PLANETS = [
    ("Mercury", "ROCKY", 0.2, 230, 1.41, 650, 0, (120, 110, 100)),
    ("Venus", "TERRESTRIAL", 0.8, 410, 3.98, 530, 600, (235, 200, 120)),
    ("Earth", "TERRESTRIAL", 1.2, 620, 4.14, 260, 110, (90, 160, 255)),
    ("Mars", "ROCKY", 0.2, 824, 1.88, 180, 0, (200, 110, 70)),
    ("Jupiter", "GASGIANT", 20.0, 1603, 2.88, 105, 0, (185, 140, 105)),
    ("Saturn", "GASGIANT", 15.1, 2559, 0.15, 65, 0, (200, 175, 120)),
    ("Uranus", "GASGIANT", 1.2, 3774, 4.43, 50, 0, (130, 195, 205)),
    ("Neptune", "GASGIANT", 1.2, 5026, 0.69, 40, 0, (60, 95, 200)),
]
MOON_MASS, MOON_DISTANCE, MOON_ANGLE = 0.3, 18.5, 1.81
BELT = dict(inner=940, outer=1120, count=6000, size=2.0, temp=250.0, ice=1)  # ice is brighter, and drawn twice as large
RINGS = dict(inner=12, outer=21.5, count=1500, size=0.35, temp=100.0, ice=1)


def polar(r, angle):
    return r * math.cos(angle), r * math.sin(angle)


def body(name, kind, mass, pos, vel, temp, air=0.0, colour=(120, 120, 120), **more):
    return dict(name=name, type=kind, subtype="NONE", x=pos[0], y=pos[1], xv=vel[0], yv=vel[1], mass=mass, temp=temp,
                atmo_cur=air, atmo_pot=air, atmo_r=colour[0], atmo_g=colour[1], atmo_b=colour[2], **more)


def make_bodies():
    bodies = [body("Sun", "STAR", SUN_MASS, (0, 0), (0, 0), 3070.0, fuel=SUN_MASS * 100)]
    inside = SUN_MASS  # what pulls the next planet towards the middle
    for name, kind, mass, r, angle, temp, air, colour in PLANETS:
        total = mass + (MOON_MASS if name == "Earth" else 0)
        speed = math.sqrt(G * (inside + total) / r)
        (x, y), (yv, xv) = polar(r, angle), polar(speed, angle)
        xv = -xv
        if name != "Earth":
            bodies.append(body(name, kind, mass, (x, y), (xv, yv), temp, air, colour))
        else:  # Earth and Moon circle their common centre, which circles the Sun
            (dx, dy), (dv, du) = polar(MOON_DISTANCE, MOON_ANGLE), polar(math.sqrt(G * total / MOON_DISTANCE), MOON_ANGLE)
            e, m = -MOON_MASS / total, mass / total
            bodies.append(body(name, kind, mass, (x + e * dx, y + e * dy), (xv - e * du, yv + e * dv), temp, air, colour,
                               life_level=1, life_biomass=2000.0))
            bodies.append(body("Moon", "ROCKY", MOON_MASS, (x + m * dx, y + m * dy), (xv - m * du, yv + m * dv), 240))
        inside += total
    # Take out the drift of the whole system, or it leaves the view.
    mass = sum(b["mass"] for b in bodies)
    for v in ("xv", "yv"):
        drift = sum(b["mass"] * b[v] for b in bodies) / mass
        for b in bodies:
            b[v] -= drift
    for i, b in enumerate(bodies):
        b["id"] = i
    return bodies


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
    height = 2 * named["Saturn"]["x"] * 1.08  # Uranus and Neptune appear when zooming out
    save = {
        "scenario": dict(title="Solar system", order=1, timestep=TIMESTEP, layers="trails roche", enlarge=2, names=1,
                         description="The Sun and its planets, the Moon, Saturn's rings and the asteroid belt."),
        "format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
        # The Sun would become a red giant within minutes, so it burns no fuel.
        "config": dict(gravity_enabled=1, heat_enabled=1, fuel_burn_rate=0, autobound=0, rng_seed=1),
        "camera": dict(cx=0, cy=0, w=height, h=height),
        "bodies": bodies,
        "particles": dust(named["Sun"], **BELT) + dust(named["Saturn"], **RINGS),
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
    a = np.zeros_like(p)
    nearest, farthest = np.full(len(p), np.inf), np.zeros(len(p))
    for _ in range(STEPS):
        v += a * TIMESTEP / 2
        p += v * TIMESTEP
        d = p[None] - p[:, None]
        r2 = (d ** 2).sum(-1)
        np.fill_diagonal(r2, np.inf)
        a = (d * (pull / r2 ** 1.5)[..., None]).sum(1)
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
