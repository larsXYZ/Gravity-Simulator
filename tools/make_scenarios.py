"""Computes three of the scenarios that come with the game, in resources/scenarios/ (Sol: make_solar_system.py).

    python tools/make_scenarios.py
"""
import json
import math
from pathlib import Path

from make_solar_system import G, body, centre, dust, polar

FOLDER = Path(__file__).resolve().parent.parent / "resources" / "scenarios"
PARTS = ("rock", "iron", "water", "carbon", "gas", "isotopes")
AIR = ("n2", "co2", "o2", "ch4", "h2")


def world(name, kind, mass, pos, vel, temp, made, colour=(120, 160, 220), **more):
    """made: "rock=80 iron=20 n2=50 core=2000 ..." as in COMPOSE; parts of the body, kPa of air, the rest as in save files."""
    values = {k: float(v) for k, v in (word.split("=") for word in made.split())}
    total = sum(values.get(p, 0) for p in PARTS)
    fields = {"made_" + p: round(values.pop(p) / total, 6) for p in PARTS if p in values}
    air = {"air_" + a: values.pop(a) for a in AIR if a in values}
    return body(name, kind, mass, pos, vel, temp, sum(air.values()), colour, **fields, **air, **{"luck": 0.01, **values, **more})


def star(name, mass, temp, pos=(0, 0), vel=(0, 0)):
    return body(name, "STAR", mass, pos, vel, temp, fuel=mass * 100)


def around(inside, mass, r, turn, closest=None, incoming=True):
    """Position and velocity at the distance r from the common centre of these bodies, at an angle in turns (clockwise on
    screen). On a circle, or, with closest, on the ellipse that starts at r and has this least distance: r is then its
    farthest point."""
    c = centre(inside)
    angle = turn * 2 * math.pi
    speed = math.sqrt(G * (c["mass"] + mass) * (2 / r - 2 / (r + (closest or r))))
    (x, y), (yv, xv) = polar(r, angle), polar(speed, angle)
    return (c["x"] + x, c["y"] + y), (c["xv"] - xv, c["yv"] + yv)


def add_moon(planet, bodies, name, kind, mass, r, turn, temp, made, backwards=False, **more):
    """Planet and moon circle their common centre, which moves as the planet did."""
    pos, vel = around([planet], mass, r, turn)
    if backwards:
        vel = 2 * planet["xv"] - vel[0], 2 * planet["yv"] - vel[1]
    moon = world(name, kind, mass, pos, vel, temp, made, **more)
    part = mass / (mass + planet["mass"])
    for k in ("x", "y", "xv", "yv"):
        shift = (moon[k] - planet[k]) * part
        moon[k] -= shift
        planet[k] -= shift
    bodies.append(moon)


def rest(bodies):
    """Put the common centre in the middle and at rest."""
    c = centre(bodies)
    for b in bodies:
        for k in ("x", "y", "xv", "yv"):
            b[k] -= c[k]


def move(bodies, dt, steps):
    """The game's own steps, with only gravity. A negative dt goes back in time."""
    def pull():
        for b in bodies:
            b["ax"] = b["ay"] = 0.0
            for o in bodies:
                if o is not b:
                    dx, dy = o["x"] - b["x"], o["y"] - b["y"]
                    f = G * o["mass"] / math.hypot(dx, dy) ** 3
                    b["ax"] += f * dx
                    b["ay"] += f * dy
    pull()
    for _ in range(steps):
        for b in bodies:
            b["xv"] += b["ax"] * dt / 2
            b["yv"] += b["ay"] * dt / 2
            b["x"] += b["xv"] * dt
            b["y"] += b["yv"] * dt
        pull()
        for b in bodies:
            b["xv"] += b["ax"] * dt / 2
            b["yv"] += b["ay"] * dt / 2


def write(file, title, description, order, timestep, layers, select, view, bodies, grains=(), **config):
    for i, b in enumerate(bodies):
        b.setdefault("id", i)
    save = {
        "scenario": dict(title=title, order=order, timestep=timestep, layers=layers, select=select, description=description),
        "format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
        "config": dict(gravity_enabled=1, heat_enabled=1, fuel_burn_rate=0, autobound=0, rng_seed=1, **config),
        "camera": dict(cx=view[0], cy=view[1], w=view[2], h=view[2] * 9 / 16),
        "bodies": bodies, "particles": list(grains),
    }
    path = FOLDER / f"{file}.json"
    path.write_text(json.dumps(save, separators=(",", ":")), encoding="utf8")
    print(f"wrote {path}: {len(bodies)} bodies, {len(save['particles'])} grains, {path.stat().st_size // 1024} kB")


def life_arrives(side=60, speed=0.35):
    """A dark asteroid with life in its ground falls on a mild desert world whose luck is too low for life of its own.

      Star      1150: its light makes life on land green, and it is mild near enough to see the world from here.
      Dune      Small seas; air that stays mild when life turns CO2 into oxygen; a molten core that keeps air and water.
      Asteroid  Its way is found by going back in time from the hit, with the steps of the game. Light: the seas boil only for some seconds.
    """
    timestep, hit_after = 10, 7500
    bodies = [star("Sun", 1150, 3465)]
    sun = bodies[0]
    dune = world("Dune", "TERRESTRIAL", 55, *around([sun], 55, 764, 0.93), 284,
                 "rock=77 iron=21 water=1.1 isotopes=0.2 n2=78 co2=50 core=4200", id=34)
    ember = world("Ember", "ROCKY", 10, *around([sun], 10, 330, 0.55), 560, "rock=70 iron=30 core=900")
    bodies += [ember, dune]
    add_moon(dune, bodies, "Cairn", "ROCKY", 6, 75, 0.30, 265, "rock=80 iron=20 core=900")
    mist = world("Mist", "GASGIANT", 25, *around(bodies, 25, 2050, 0.40), 110,
                 "gas=60 water=25 rock=10 iron=5 isotopes=0.3 h2=196 ch4=4 core=5000", colour=(130, 195, 205))
    bodies.append(mist)
    rest(bodies)
    belt = dust(sun, 1230, 1420, 700, size=3.0, temp=250.0, ice=1)
    # Where the asteroid has to be at the start
    later = [dict(b) for b in bodies]
    move(later, timestep, hit_after // timestep)
    target = later[bodies.index(dune)]
    side = math.radians(side)      # where it comes from, seen from Dune
    asteroid = world("Seed", "ROCKY", 0.15, (target["x"] + 7 * math.cos(side), target["y"] + 7 * math.sin(side)),
                     (target["xv"] - speed * math.cos(side), target["yv"] - speed * math.sin(side)), 240,
                     "rock=57 iron=8 carbon=35 core=200", life_ground=0.8, life_light=3465)
    later.append(asteroid)
    move(later, -timestep, hit_after // timestep)
    asteroid.update(ax=0, ay=0)
    bodies.append({k: v for k, v in asteroid.items() if k not in ("ax", "ay")})
    write("life_arrives", "Life arrives", "A lifeless desert world, and an asteroid with life on its way there.",
          2, timestep, "trails", "Dune", (-130, 0, 2900), bodies, belt, life_rate=2)


def neighbours():
    """People who can travel to other worlds, and three empty ones near them. A ship leaves for the nearest empty world
    every 12,500 time units (30 seconds here); the colonies send ships too.

      Star   800 is so cool that the mild distance is small, and all worlds are seen well. Life on land is purple under it.
      Orbit  Haven and Tide share one, a sixth of it apart. They stay there when both together (with the moon) weigh less
             than 4% of the star, and have the speed that belongs to the mass of all. A third world on the same orbit does
             not last: tried with many masses and distances.
      Moon   It goes round backwards: only then it stays far enough from Haven not to be torn, and near enough not to leave.
    """
    timestep, r = 7, 440
    sun = star("Sun", 800, 2885)
    cinder = world("Cinder", "ROCKY", 5, *around([sun], 5, 187, 0.45), 640, "rock=70 iron=30 isotopes=0.15 co2=15 core=2600", id=46)
    others = 21 + 5 + 5       # Haven, its moon and Tide
    haven = world("Haven", "TERRESTRIAL", 21, *around([sun, cinder], others, r, 0.93), 288,
                  "rock=64.4 iron=30 water=4 isotopes=0.25 n2=78 co2=12 o2=20 core=4500", id=27,
                  life_ground=0.9, life_ocean=2.9, life_land=2.8, life_light=2885, life_level=6, life_natural=3,
                  life_biomass=2700, life_timer=11000, civ_id=1, civ_name="Moraites", civ_desc="Tall birds",
                  civ_r=70, civ_g=170, civ_b=255)
    tide = world("Tide", "ROCKY", 5, *around([sun, cinder], others, r, 0.93 + 1 / 6), 280, "rock=48 iron=17 water=35 isotopes=0.15 n2=70 co2=10 core=2800", id=44)
    bodies = [sun, cinder, haven, tide]
    add_moon(haven, bodies, "Flint", "ROCKY", 5, 52, 0.125, 275, "rock=80 iron=20 core=900", backwards=True, id=5)
    rest(bodies)
    write("neighbours", "Neighbours", "A world whose people travel through space, and three empty worlds near it.",
          3, timestep, "life trails", "Haven", (-100, 0, 1750), bodies)


def falling(hole, mass, closest, farthest, turn, arrives):
    """Position and velocity on an ellipse around the hole, this long before it is closest, which is at this angle (in turns)."""
    pos, vel = around([hole], mass, closest, turn, farthest)
    pair = [dict(hole), dict(mass=mass, x=pos[0], y=pos[1], xv=vel[0], yv=vel[1])]
    move(pair, -1, arrives)
    o, b = pair
    return (hole["x"] + b["x"] - o["x"], hole["y"] + b["y"] - o["y"]), (hole["xv"] + b["xv"] - o["xv"], hole["yv"] + b["yv"] - o["yv"])


def torn_apart():
    """A black hole, and a star, a giant and worlds that come close to it one after another.

    Distances from a hole of 12000: rock worlds stretch below 275, lose mass below 206 and break below 160; the giant
    458, 343, 267; the star 730, 550, 425.
    """
    timestep = 5
    second = timestep * 60
    hole = body("Hole", "BLACKHOLE", 12000, (0, 0), (0, 0), 0)
    bodies = [hole]
    bodies.append(body("Star", "STAR", 1000, *falling(hole, 1000, 560, 1700, 0.10, 27 * second), 3149, fuel=100000))
    giant = "gas=90 water=4 rock=4 iron=2 isotopes=0.3 h2=199 ch4=1 core=6000"
    rock = "rock=70 iron=30 core=2500 n2=20"
    sea = "rock=62 iron=28 water=10 isotopes=0.25 n2=80 co2=20 core=4500"
    for name, kind, mass, closest, farthest, turn, arrives, made in (
            ("Ember", "TERRESTRIAL", 30, 125, 1100, 0.80, 9, rock),
            ("Tide", "TERRESTRIAL", 40, 236, 1000, 0.35, 17, sea),
            ("Dune", "TERRESTRIAL", 25, 100, 1700, 0.62, 45, rock),
            ("Goliath", "GASGIANT", 125, 328, 1500, 0.55, 52, giant),
            ("Frost", "TERRESTRIAL", 30, 120, 2600, 0.70, 75, sea),
            ("Rust", "ROCKY", 15, 120, 3400, 0.45, 110, rock),
            ("Ash", "TERRESTRIAL", 25, 110, 5200, 0.05, 150, rock)):
        bodies.append(world(name, kind, mass, *falling(hole, mass, closest, farthest, turn, arrives * second), 250, made))
    rest(bodies)
    write("torn_apart", "Torn apart", "A black hole, and a star and worlds that come too close to it.",
          4, timestep, "trails roche", "Tide", (-150, 40, 3200), bodies, max_particles=10000)


if __name__ == "__main__":
    life_arrives()
    neighbours()
    torn_apart()
