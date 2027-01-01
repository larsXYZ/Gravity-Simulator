"""Scenes of the v1.5 trailer, placed by hand. Everything after the first frame is the normal simulation.

    python scenes15.py      write scenes/*.json
"""
from common import *

DUNE = 34          # the id decides where the seas of a world lie


def opening(name="opening", id=DUNE, moon=None, speed=.9, side=147, course=141, radius=None, star=(), made=None, r=1960, temp=284, people=(0, 50, 0), near=((14, 380, .62, 740), (24, 620, .35, 690)),
            belt=(1060, 1260, 7000, 4.5), giant=(2800, .05), blue=(3150, .94), cairn=(170, 270), flight=None, age=None):
    """Shots 1 and 8: a yellow star, five worlds, a belt; the third world is a desert with two small lakes, and without luck: life
    does not start there by itself. A dark asteroid with life in its ground is on its way to it, through the belt.
    For other worlds (1F to 1H): star: (mass, temperature); made, r, temp: of the world, people: the colour that they give to the land; near: the two inner worlds (mass, distance,
    angle, temperature); belt: (from, to, amount, size); giant, blue: (distance, angle); cairn: distance and temperature of the moon; flight: time until the hit; age: moves the clouds."""
    s = Scene()
    c = sun(s, *star)
    s.orbit(c, "Ember", "ROCKY", *near[0], "rock=60 iron=40 core=1500", ccw=-1, id=1)
    s.orbit(c, "Haze", "TERRESTRIAL", *near[1], "rock=68 iron=32 co2=300 n2=10 core=2700 isotopes=0.1", ccw=-1, id=2)
    d = s.orbit(c, "Dune", "TERRESTRIAL", 55, r, .97, temp, (made or DESERT.replace("n2=45", "n2=78")) + " luck=0.01", ccw=-1, id=id, life_level=0, civ_r=people[0], civ_g=people[1], civ_b=people[2], **(dict(age=age) if age else {}))    # the colour of its people tints the land: hardly any change
    s.moon(d, "Cairn", "ROCKY", 6, cairn[0], CAIRN if moon is None else moon, cairn[1], MOON, id=5)    # so far that no ship gets there before the title
    g = s.orbit(c, "Goliath", "GASGIANT", 125, *giant, 170, "gas=90 water=4 rock=4 iron=2 h2=199 ch4=1 core=6000 isotopes=0.3", ccw=-1, id=7)
    s.ring(g, 27, 50, 2500, 1.4, 250)
    s.orbit(c, "Mist", "GASGIANT", 60, *blue, 160, "water=60 rock=18 gas=17 iron=5 h2=195 ch4=5 core=4000 isotopes=0.3", ccw=-1, id=8)
    s.ring(c, *belt, 250, ccw=-1)
    s.rest(); miss = incoming(s, d, flight or FLIGHT, speed, side, course, radius or RADIUS)
    s.save(name, timestep=5, life_rate=1, max_particles=20000); return miss


CAIRN = .306       # where the moon starts, so that the asteroid just misses it
FLIGHT = 1900      # simulated time until the asteroid of shot 1 hits
SPORE = "rock=57 iron=8 carbon=35 core=200 life_ground=0.8 life_light=5680 luck=0.01"      # a dark asteroid, no ice


def incoming(s, target, T, speed, side, course, radius):
    """An asteroid that hits the target after the time T with this speed: found by going back from the impact. side: where on the
    target, course: where it comes from (degrees, 0 right, 90 down, both seen from the target)."""
    b = [[q["x"], q["y"], q["xv"], q["yv"], q["mass"]] for q in s.bodies]; dt = .5; k = s.bodies.index(target)
    def pull(x, y, skip=None):
        ax = ay = 0.0
        for i, q in enumerate(b):
            if i != skip: dx, dy = q[0] - x, q[1] - y; f = G * q[4] / math.hypot(dx, dy) ** 3; ax += f * dx; ay += f * dy
        return ax, ay
    def move(h):      # leapfrog
        for _ in range(2):
            a = [pull(q[0], q[1], i) for i, q in enumerate(b)]
            for q, (ax, ay) in zip(b, a): q[2] += ax * h / 2; q[3] += ay * h / 2
            if _ == 0:
                for q in b: q[0] += q[2] * h; q[1] += q[3] * h
    for _ in range(round(T / dt)): move(dt)
    q = b[k]; r = radius + .02; a, c = math.radians(side), math.radians(course)
    x, y, u, v = q[0] + r * math.cos(a), q[1] + r * math.sin(a), q[2] - speed * math.cos(c), q[3] - speed * math.sin(c)
    m = next(i for i, q in enumerate(s.bodies) if q["name"] == "Cairn"); miss = []
    for n in range(round(T / dt)):
        miss.append((math.hypot(x - b[m][0], y - b[m][1]), n * dt, (x - b[m][0]) * v - (y - b[m][1]) * u))
        ax, ay = pull(x, y); u -= ax * dt / 2; v -= ay * dt / 2; x -= u * dt; y -= v * dt; move(-dt); ax, ay = pull(x, y); u -= ax * dt / 2; v -= ay * dt / 2
    s.add("Seed", "ROCKY", .0099, (x, y), (u, v), 240, SPORE, id=9); print("asteroid from", round(x), round(y), "at", round(math.hypot(u, v), 2), "misses the moon by", round(min(miss)[0], 1), "at", min(miss)[1], "before the hit, side", round(min(miss)[2], 1)); return min(miss)


RADIUS = 7.699     # of Dune: an asteroid this small hits when its middle is at the edge


def sun(s, mass=1750, temp=5680): return s.add("Sun", "STAR", mass, (0, 0), (0, 0), temp, id=0)


# Shot 2: name, body type, mass, distance from the star, temperature, what it is made of, id (its pattern)
KINDS = [
    ("sea", "TERRESTRIAL", 55, 2000, 290, "rock=60 iron=30 water=9 isotopes=0.25 n2=78 co2=12 core=4000", 21),
    ("ice", "TERRESTRIAL", 55, 2750, 270, "rock=62 iron=24 water=8 carbon=0.6 isotopes=0.2 n2=20 core=3000", 27),
    ("lava", "TERRESTRIAL", 55, 385, 1425, "rock=75 iron=25 core=6000 isotopes=0.4", 46),
    ("diamond", "TERRESTRIAL", 55, 1500, 330, "rock=10 iron=5 carbon=85 n2=15 co2=10 core=3000", 9),
    ("gold", "TERRESTRIAL", 55, 1500, 330, "rock=20 iron=10 gold=70 n2=15 co2=10 core=3000", 9),
    ("ruby", "TERRESTRIAL", 55, 1500, 330, "rock=20 iron=10 gems=70 n2=15 co2=10 core=3000", 9),
    ("giant", "GASGIANT", 130, 2700, 200, "gas=90 water=4 rock=4 iron=2 h2=199 ch4=1 core=6000 isotopes=0.3", 12),
]


def kinds():
    for k, (name, kind, m, r, temp, made, id) in enumerate(KINDS):
        s = Scene(); c = sun(s); p = s.orbit(c, name, kind, m, r, -.02, temp, made, id=id)
        if name == "giant": s.ring(p, 25, 40, 9000, .22, 200)
        s.save("kind_" + name)


# Shot 15: the forms of life that are not carbon-based: name, form, distance from the star, temperature, what it is made of, id
FORMS = [
    ("methane", "methane", 7500, 103, "rock=64 iron=20 water=8 methane=4 isotopes=0.2 n2=120 ch4=4 core=3500 life_ground=0.9 life_ocean=2.8 life_land=2.8", 44),
    ("sulphur", "sulphur", 830, 450, "rock=69 iron=20 sulphur=10 isotopes=0.2 co2=8 n2=3 core=5000 life_ground=0.9 life_ocean=2.8 life_land=2.8", 9),
    ("gold", "exotic", 1900, 290, "rock=20 iron=10 gold=70 water=1.2 n2=25 co2=5 core=4000 life_ground=0.9 life_land=2.7", 21),
    ("ruby", "exotic", 1900, 290, "rock=20 iron=10 gems=70 water=1.2 n2=25 co2=5 core=4000 life_ground=0.9 life_land=0.02", 35),
]


def forms():
    """With cities; on the ruby world the life is only beginning to spread."""
    for name, form, r, temp, made, id in FORMS:
        s = Scene(); c = sun(s); s.orbit(c, name.title(), "TERRESTRIAL", 55, r, -.02, temp, made, id=id, life_form=form,
            **({} if name == "ruby" else dict(life_level=5, life_natural=3, life_biomass=60000, civ_id=1, civ_name="They", civ_desc="Small", civ_r=60, civ_g=60, civ_b=60)))
        s.save("form_" + name)


def freezing():
    """Shot 3: a living sea world leaves its star."""
    s = Scene(); c = sun(s)
    p = s.orbit(c, "Tide", "TERRESTRIAL", 55, 2050, -.04, 292, LIVING, id=27)
    x, y = polar(1, -.04 * 2 * math.pi); p["xv"] += x * .115; p["yv"] += y * .115
    s.save("freezing", timestep=50)


def melting():
    """Shot 4: the living sea world of shot 3, far too close to a hot star."""
    s = Scene(); c = sun(s, 3000, 15356)
    s.orbit(c, "Tide", "TERRESTRIAL", 55, 1500, -.03, 292, LIVING + " life_light=5680", id=27)
    s.save("melting", timestep=20)


def drying():
    """Shot 4b: a living world with a cold core. Without a magnetic field its sea is slowly lost, while the land stays mild."""
    s = Scene(); c = sun(s)
    s.orbit(c, "Tide", "TERRESTRIAL", 55, 1930, -.03, 295, LIVING.replace("core=5500", "core=300").replace("isotopes=0.25 ", ""), id=27)
    s.save("drying", timestep=20)


def strike():
    """Shot 5: an icy moon falls onto a dry world and brings it a sea. Above 30% of its mass, else tides would tear it before it hits."""
    s = Scene(); c = sun(s)
    p = s.orbit(c, "Rust", "TERRESTRIAL", 24, 2200, -.02, 262, "rock=76 iron=23.6 water=0.05 isotopes=0.25 n2=30 co2=15 core=4200", id=44)
    m = s.add("Shard", "ROCKY", 7.5, (p["x"] - 24, p["y"] - 24), (p["xv"] + .05, p["yv"] + .055), 200, "rock=62 iron=14 water=24 core=600 n2=3", id=3)      # with a little air its water freezes; without any it is vapour
    for v in ("xv", "yv"):      # together they stay on the orbit of the dry world, so that the new sea does not freeze
        d = m["mass"] / (m["mass"] + p["mass"]) * (m[v] - p[v]); m[v] -= d; p[v] -= d
    s.save("strike", timestep=2)


def places():
    """Shot 6: life under the ice, in the sea and in the clouds."""
    s = Scene(); c = sun(s)
    s.orbit(c, "Hollow", "TERRESTRIAL", 40, 4000, -.02, 150, "rock=62.4 iron=24 water=13 isotopes=0.55 n2=6 core=5400 life_under_ice=1.75 life_ground=0.8", id=27)
    s.orbit(c, "Brine", "TERRESTRIAL", 55, 2050, .10, 292, "rock=46 iron=16 water=38 isotopes=0.25 n2=78 co2=20 core=5000 life_ocean=2.9 life_ground=0.8", id=21)
    s.orbit(c, "Billow", "GASGIANT", 130, 2500, -.10, 260, "gas=80 water=13 rock=4 iron=2 h2=199 ch4=1 core=7000 isotopes=0.3 luck=0.9 life_atmosphere=1.5", id=12)
    s.save("places")


# Shot 7: colour, mass and temperature of the star, distance where it is mild
# (life is purple up to 2900 K, olive to 3400, green to 6500, red above)
LIGHTS = [("purple", 800, 2700, 430), ("olive", 950, 3150, 570), ("green", 1750, 5700, 2000), ("red", 2400, 9000, 4670)]


def lights():
    for name, m, t, r in LIGHTS:
        s = Scene(); c = sun(s, m, t); s.orbit(c, name, "TERRESTRIAL", 55, r, -.03, 290, LIVING.replace("water=5", "water=3") + f" life_light={t}", id=35); s.save("light_" + name)


def suns():
    """Shot 7 with the star in the picture: gravity and heat are off, so a world can stay this close to its star."""
    for (name, m, t, _), far in zip(LIGHTS, (98, 104, 240, 325)):     # the edge of the cool stars is seen, of the hot ones only the glow
        s = Scene(); sun(s, m, t); s.add(name, "TERRESTRIAL", 55, (.80 * far, .60 * far), (-.02, .03), 290, LIVING.replace("water=5", "water=3") + f" life_light={t}", id=35); s.save("sun_" + name, gravity_enabled=0, heat_enabled=0)


def fall(s, heavy, light, closest, start, farthest, turn=0.0):
    """Two bodies at rest together: the light one falls in on an orbit between closest and farthest, from angle turn."""
    total = heavy["mass"] + light["mass"]; mu = G * total; axis = (closest + farthest) / 2
    speed = math.sqrt(mu * (2 / start - 1 / axis)); across = math.sqrt(mu * closest * farthest / axis) / start; inwards = math.sqrt(speed ** 2 - across ** 2)
    c, n = math.cos(turn * 2 * math.pi), math.sin(turn * 2 * math.pi); part = light["mass"] / total
    for b, k in ((light, 1 - part), (heavy, -part)):
        b.update(x=start * c * k, y=start * n * k, xv=(-inwards * c - across * n) * k, yv=(-inwards * n + across * c) * k)


def tides():
    """Shot 9: a living world comes too close to a giant."""
    s = Scene()
    g = s.add("Goliath", "GASGIANT", 395, (0, 0), (0, 0), 260, "gas=90 water=4 rock=4 iron=2 h2=199 ch4=1 core=6000 isotopes=0.3", id=7)
    p = s.add("Tide", "TERRESTRIAL", 70, (0, 0), (0, 0), 290, LIVING, id=27)
    fall(s, g, p, 48, 150, 420, -.10); s.add("Sun", "STAR", 1750, (-1750, -900), (0, 0), 5680, id=0); s.save("tides", timestep=2, max_particles=20000)


def hole():
    """Shot 10, first half: a star falls towards a black hole."""
    s = Scene()
    b = s.add("Hole", "BLACKHOLE", 9000, (0, 0), (0, 0), 0, id=1); p = s.add("Star", "STAR", 900, (0, 0), (0, 0), 3000, id=2)
    fall(s, b, p, 80, 620, 2600, -.1); s.save("hole", timestep=1, max_particles=20000)


def ringed():
    """Shot 13, before Sol is chosen: a ringed giant and its moon."""
    s = Scene()
    g = s.add("Goliath", "GASGIANT", 395, (0, 0), (0, 0), 200, "gas=90 water=4 rock=4 iron=2 h2=199 ch4=1 core=6000 isotopes=0.3", id=7)
    s.moon(g, "Tide", "TERRESTRIAL", 14, 150, .55, 290, LIVING, id=27); s.ring(g, 48, 82, 9000, .5, 220); s.add("Sun", "STAR", 1750, (-1750, -900), (0, 0), 5680, id=0)
    s.save("ringed", timestep=4)


def supernova():
    """Shot 10, second half: a heavy star at the end of its fuel, two worlds near it."""
    s = Scene(); c = s.add("Sun", "STAR", 3500, (0, 0), (0, 0), 21000, id=0, fuel=400000.0)
    for i, (r, a) in enumerate(((620, .08), (900, .52), (1150, .83))): s.orbit(c, f"World {i + 1}", "TERRESTRIAL", 60, r, a, 700, "rock=70 iron=30 n2=30 core=4000", id=30 + i)
    s.save("supernova", timestep=10, fuel_burn_rate=1.0, max_particles=20000)


def layers():
    """Shot 11: a living moon on a round orbit about a giant; both lit by a star far away."""
    s = Scene()
    g = s.add("Goliath", "GASGIANT", 395, (0, 0), (0, 0), 200, "gas=90 water=4 rock=4 iron=2 h2=199 ch4=1 core=6000 isotopes=0.3", id=7)
    s.moon(g, "Tide", "TERRESTRIAL", 14, 112, -.13, 290, LIVING, id=27)
    s.add("Sun", "STAR", 1750, (-1750, -900), (0, 0), 5680, id=0)
    s.save("layers", timestep=4)


def build():
    for f in (opening, kinds, forms, freezing, melting, drying, strike, places, lights, suns, tides, hole, supernova, layers, ringed): f()


if __name__ == "__main__": build()
