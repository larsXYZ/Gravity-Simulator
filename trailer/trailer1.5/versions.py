"""Five versions of each shot of the v1.5 trailer. A is the shot of takes.py; B to E are slightly different, with the same moments at the same seconds.

    python trailer/trailer1.5/versions.py --scenes            writes scenes/v_*.json (after takes.py --prepare)
    python trailer/trailer1.5/versions.py [--quick] 5B 8 ...  films version B of shot 5, all versions of shot 8 ...; or one clip: 2_ruby_C
    python trailer/trailer1.5/versions.py -j 4 ...            four at a time, each in a game of its own
    python trailer/trailer1.5/versions.py --list

Films: captures/broll15/raw/<clip>_<version>_take<n>.mkv. When things happen in a scene is measured once per build and kept in scenes/v_times.json.
Which take belongs to which version: captures/broll15/choices.json (written by choices.py).
"""
import re, shutil, subprocess, sys, tempfile
import scenes15, takes
from takes import *
from scenes15 import CAIRN, KINDS, FORMS, SPORE, fall, sun

TIMES = SC / "v_times.json"
JOBS = {}          # (clip, version) -> (function, small window)
BUILD = []         # functions that write scenes


def job(clip, version, small=None, **k):
    def add(f): JOBS[clip, version] = (lambda g: f(g, **k)), small; return f
    return add


def scene(f): BUILD.append(f); return f


def times(f, name, what, measure):
    """Result of measure(), kept for this scene file and this build."""
    sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()[:12]; key = f"{name} {what} {sha(SC / name)} {sha(os.environ['GRAVITY_EXE'])}"
    old = json.loads(TIMES.read_text()) if TIMES.exists() else {}
    if key not in old:
        r = measure()
        with locked(TIMES): old = json.loads(TIMES.read_text()) if TIMES.exists() else {}; old[key] = r; TIMES.write_text(json.dumps(old, indent=1), newline="\n")
        print(key, r, flush=True)
    return old[key]


def edit(source, name, change):
    d = json.loads((SC / source).read_text(encoding="utf8")); change(d, {b["name"]: b for b in d["bodies"]}); (SC / name).write_text(json.dumps(d, separators=(",", ":")), encoding="utf8", newline="\n")


for clip, take in CLIPS.items(): JOBS[clip, "A"] = take, (1280, 720) if clip in takes.SMALL else None


# ---------------------------------------------------------------- 1: the opening

@scene
def openings():
    """E: another desert, hit from the upper left; the moon stands so that the asteroid just misses it."""
    scenes15.opening("v_1D", 28)
    best = min((abs(scenes15.opening("v_1E", 23, m / 200, .9, 204, 208)[0] - 7), m / 200) for m in range(100, 124))
    print("moon", best, scenes15.opening("v_1E", 23, best[1], .9, 204, 208))


def start(f, scene, **k):
    world = k.get("world", DUNE)
    def hit(): f.scene(SC / scene, 2, 0); return f.survey(2, 9, {"hit": lambda o: o is None})["hit"]
    H = times(f, scene, "hit", hit)
    def seed():
        best = None
        for n in range(1, 25):
            m = opening(f, n, dry=True, scene=scene, H=H, **k)
            if "level 5" not in m: continue
            score = abs(m["level 5"] - 12.0) + 2 * max(0, .4 - m["level 5"] + m["level 4"]) + 2 * max(0, 17 - m.get("level 6", 99))
            if best is None or score < best[0]: best = score, n
            if score < .25: break
        return best[1]
    opening(f, times(f, scene, f"seed {hashlib.sha256(repr(k).encode()).hexdigest()[:8]}", seed), scene=scene, H=H, **k)


JOBS["1", "B"] = lambda f: start(f, "opening.json", times=[(1.2, 1250), (2.4, 520), (3.4, 211), (4.2, 110), (5.2, 45), (6, 17)], turn=5.2, early=3.0, spot=(.73, .5),
    widths=[(0, 4300), (.8, 3900), (1.6, 2600), (2.4, 1150), (3.4, 430), (4.2, 190), (5.2, 86), (6, 54), (6.7, 41), (9.7, 34), (13.3, 27), (17.7, 23)]), None
JOBS["1", "C"] = lambda f: start(f, "opening.json", times=[(2.2, 950), (3.0, 400), (3.6, 250), (4.35, 192), (4.75, 95), (5.0, 44), (5.7, 17)], turn=2.0, spot=(.69, .5), lead=(.40, .46), follow=(.6, 2.8),
    widths=[(0, 4300), (.8, 4000), (1.4, 3000), (2.3, 300), (2.9, 10), (3.5, 6.2), (4.3, 17), (4.7, 21), (5.05, 38), (5.7, 38), (6.7, 33), (9.7, 32), (17.7, 28)]), None
JOBS["1", "D"] = lambda f: start(f, "v_1D.json", world=28, times=[(1.2, 1700), (2.6, 860), (3.4, 330), (4.2, 120), (5.2, 45), (6, 17)], turn=4.6, early=2.8, spot=(.655, .5), lead=(.42, .5), follow=(-2, -1),
    widths=[(0, 5), (.9, 7.5), (2.0, 2700), (2.5, 2900), (3.5, 420), (4.2, 180), (5.2, 84), (6, 54), (6.7, 42), (9.7, 39.5), (17.7, 34)]), None
JOBS["1", "E"] = lambda f: start(f, "v_1E.json", world=23, times=[(2.4, 950), (3.2, 400), (3.8, 211), (4.2, 150), (4.6, 80), (5.0, 42), (5.8, 17)], turn=3.0, early=1.7, spot=(.645, .52), lead=(.40, .42),
    widths=[(0, 4300), (.8, 4000), (1.4, 3300), (2.5, 420), (3.1, 12), (3.6, 8), (4.1, 28), (4.6, 88), (5.7, 56), (6.7, 45), (9.7, 41), (17.7, 35)]), None


# F, G, H: the story and the camera of 1C with other worlds (the user's wish for cut new5). Less than a fifth of gold or gems colours the ground and leaves the life as it is;
# its colour comes from the star: green, purple under a red dwarf, red under a blue-white star. radius: of the world in the game.
TURN_ = 126000      # as TURN below: the age puts the clouds where they leave the land free
NEW_WORLDS = {
    "F": dict(id=19, age=.375 * TURN_, made="rock=50 iron=10 gems=11 water=1.7 isotopes=0.2 n2=78 co2=25 core=4000", radius=7.860, r=1900, temp=296),
    "G": dict(id=44, age=.25 * TURN_, made="rock=70 iron=12 gold=13 water=1.5 isotopes=0.2 n2=40 co2=80 core=4000", radius=7.610, r=368, temp=292, star=(650, 2800), people=(60, 20, 90), near=((14, 130, .62, 700), (24, 215, .35, 480)),
              belt=(900, 1020, 7000, 4), giant=(1750, .05), blue=(2200, .94), cairn=(60, 270), side=205, course=200, flight=1650),
    "H": dict(id=39, age=.75 * TURN_, made="rock=58 iron=34 water=2.2 isotopes=0.2 n2=90 co2=20 core=4000", radius=7.441, r=3320, temp=281, star=(2050, 7380), people=(120, 20, 30), near=((14, 640, .62, 760), (24, 1050, .35, 700)),
              belt=(1960, 2200, 9000, 5.5), giant=(4500, .05), blue=(4950, .94), cairn=(170, 240))}


@scene
def new_openings():
    """The moon stands so that the asteroid just misses it, as in 1C."""
    for v, k in NEW_WORLDS.items():
        best = min((abs(scenes15.opening(f"v_1{v}", moon=m / 400, **k)[0] - 7.5), m / 400) for m in (range(80, 150) if v == "G" else range(100, 145)))
        print("1" + v, "moon", best, scenes15.opening(f"v_1{v}", moon=best[1], **k))


RIDE = dict(times=[(2.2, 950), (3.0, 400), (3.6, 250), (4.35, 192), (4.75, 95), (5.0, 44), (5.7, 17)], turn=2.0, spot=(.69, .5), lead=(.40, .46), follow=(.6, 2.8))      # as 1C
ride = lambda w0: [(0, w0), (.8, w0 * 40 / 43), (1.4, w0 * 30 / 43), (2.3, 300), (2.9, 10), (3.5, 6.2), (4.3, 17), (4.7, 21), (5.05, 38), (5.7, 38), (6.7, 33), (9.7, 32), (17.7, 28)]
JOBS["1", "F"] = lambda f: start(f, "v_1F.json", world=19, **RIDE, widths=ride(4300)[:-3] + [(6.7, 34), (9.7, 33.5), (17.7, 29.5)]), None      # a little wider: this world is larger than that of 1C
# F2: 1F with the game in which clouds, ice and seas follow an impact softly (captures/film_15d), within about 150 time units. At the pace of 1F nearly all of that time would pass within four pictures, when time speeds up.
# So time goes on after the hit such that the share of the change that is done grows evenly over about 1.7 seconds.
SOFT = [(6.7 + t, -150 * math.log(1 - share)) for t, share in ((.25, .07), (.5, .23), (.85, .48), (1.15, .71), (1.4, .87), (1.65, .95))]
JOBS["1", "F2"] = lambda f: start(f, "v_1F.json", world=19, **RIDE, widths=ride(4300)[:-3] + [(6.7, 34), (9.7, 33.5), (17.7, 29.5)], after=SOFT, go=(8.1, 8.55), fast=205), None
JOBS["1", "G"] = lambda f: start(f, "v_1G.json", world=44, **RIDE | dict(times=[(1.5, 1150), (2.2, 800), (3.0, 330), (3.6, 160), (4.35, 68), (4.75, 50), (5.0, 38), (5.7, 17)]), widths=ride(3100), w0=3100, fast=95), None
JOBS["1", "H"] = lambda f: start(f, "v_1H.json", world=39, **RIDE, widths=ride(6400), w0=6400), None


# ---------------------------------------------------------------- 2: kinds of worlds

SEA, ICE, LAVA = (next(k[5] for k in KINDS if k[0] == n) for n in ("sea", "ice", "lava"))
GOLD, RUBY, DIAMOND = ("rock=20 iron=10 %s=70 n2=15 co2=10 core=3000" % n for n in ("gold", "gems", "carbon")); DIAMOND = DIAMOND.replace("rock=20 iron=10 carbon=70", "rock=10 iron=5 carbon=85")
METHANE = "rock=64 iron=20 water=8 methane=4 isotopes=0.2 n2=120 ch4=4 core=3500"; SULPHUR = "rock=69 iron=20 sulphur=10 isotopes=0.2 co2=8 n2=3 core=5000"
JUPITER = "gas=90 water=4 rock=4 iron=2 h2=199 ch4=1 core=6000 isotopes=0.3"; NEPTUNE = "water=60 rock=18 gas=17 iron=5 h2=195 ch4=5 core=4000 isotopes=0.3"
WARM = "gas=80 water=13 rock=4 iron=2 h2=199 ch4=1 core=7000 isotopes=0.3"


def world(clip, version, made, id, stand, r=1500, temp=290, a=-.02, mass=55, kind="TERRESTRIAL", moon=None, ring=None, seconds=5, step=5, star=None, name="World", play=20, life=None, **more):
    """A clip of one world held in the picture. moon: (made, type, mass, distance, angle, temperature, id); ring: (from, to, amount, size); star: (mass, temperature); life: rate as a function of the time."""
    file = f"v_{clip}_{version}.json"
    def build():
        s = Scene(); c = sun(s, *(star or ())); p = s.orbit(c, name, kind, mass, r, a, temp, made, id=id, **more)
        if moon: m = s.moon(p, "Moon", moon[1], moon[2], moon[3], moon[4], moon[5], moon[0], id=moon[6])
        if ring: s.ring(p, *ring, 200)
        s.save(file[:-5])
    BUILD.append(build); head, _, tail = clip.partition("_")
    def take(f):
        f.scene(SC / file, step, 1 if life is None and head != "15" else 0); f.play(play, 1)
        fx, fy, w0, w1 = stand
        def frame(t, o):
            if life: f.cmd(f"SET life_rate {life(t):.4f}")
            return updates(step), lambda o: f.at(xy(o[id]), drift(t, seconds, w0, w1), fx, fy)
        f.film(f"shot{int(head):02d}_{tail}", seconds, frame, [id])
    JOBS[clip, version] = take, None


# B: other kinds: ruby, sea, diamond, a blue giant with a ring
world("2_ruby", "B", RUBY, 9, (.64, .32, 31, 26), temp=330)
world("2_sea", "B", SEA, 12, (.74, .42, 28, 24), r=2000)
world("2_diamond", "B", DIAMOND, 9, (.40, .24, 38, 33), temp=330)
world("2_giant", "B", NEPTUNE, 12, (.72, .38, 92, 78), r=2700, temp=170, mass=130, kind="GASGIANT", ring=(26, 38, 8000, .22))
# C: worlds on the left, lit from the right, header on the right
world("2_lava", "C", LAVA, 46, (.36, .44, 33, 28), r=385, temp=1425, a=.48)
world("2_sulphur", "C", SULPHUR, 24, (.30, .36, 29, 25), r=830, temp=450, a=.48)
world("2_methane", "C", METHANE, 17, (.38, .56, 33, 28), r=7500, temp=103, a=.48)
world("2_giant", "C", JUPITER, 12, (.22, .38, 92, 78), r=2700, temp=200, mass=130, kind="GASGIANT", a=.48, ring=(25, 40, 9000, .22))
# D: very close, the worlds run out of the picture
world("2_ice", "D", ICE, 22, (.80, .30, 21, 18), r=2750, temp=270)
world("2_lava", "D", LAVA, 20, (.84, .46, 22, 19), r=385, temp=1425)
world("2_gold", "D", GOLD + " water=1.2", 35, (.80, .34, 21, 18), r=1900, temp=290)
world("2_giant", "D", WARM, 12, (.84, .34, 46, 39), r=2500, temp=260, mass=130, kind="GASGIANT")
# E: pairs of worlds. The smaller one has more than 30% of the mass, else tides would tear it this close.
SMALL = lambda made, a, t, m=17.5, d=20, id=3: (made, "ROCKY" if m < 20 else "TERRESTRIAL", m, d, a, t, id)
world("2_ice", "E", ICE, 27, (.70, .43, 45, 39), r=2750, temp=270, moon=SMALL(RUBY, .45, 270), step=.4)
world("2_lava", "E", LAVA, 46, (.71, .45, 45, 39), r=385, temp=1425, moon=SMALL(MOON, .45, 420), step=.4)
world("2_gold", "E", GOLD, 9, (.69, .42, 44, 38), temp=330, moon=SMALL("rock=62 iron=14 water=24 core=600 n2=3", .45, 200), step=.4)
world("2_giant", "E", NEPTUNE, 12, (.74, .44, 88, 77), r=2100, temp=280, mass=130, kind="GASGIANT", moon=SMALL(LIVING, .46, 290, 41, 39, 22), step=.7)


# ---------------------------------------------------------------- 3, 4: change over time

TURN = 126000      # time in which clouds drift once around a world: they go by its age, so an age chooses where they are


def freeze(version, id, stand, a=-.04, moon=None, panel=None, age=0):
    file = f"v_3{version}.json"
    def build():
        s = Scene(); c = sun(s); p = s.orbit(c, "Tide", "TERRESTRIAL", 55, 2050, a, 292, LIVING, id=id, age=age * TURN); x, y = polar(1, a * 2 * math.pi)
        if moon: s.moon(p, "Pebble", "ROCKY", 6, *moon, 270, MOON, id=3)
        for b in s.bodies[1:]: b["xv"] += x * .115; b["yv"] += y * .115
        s.save(file[:-5], timestep=20)
    BUILD.append(build)
    def take(f):
        def m(): f.scene(SC / file, 20); return f.survey(20, id, {"half": lambda o: o["sea"]["frozen"] > .52, "shut": lambda o: o["sea"]["frozen"] > .96})
        T = times(f, file, "ice", m); a, b = T["half"], T["shut"]; f.scene(SC / file, 20)
        c = [(0, .55 * a), (2, .75 * a), (8.5, b), (11, b + .45 * (b - a))]; until(f, c[0][1]); step = clock(c); fx, fy, w0, w1 = stand
        def frame(t, o):
            if o[id] and o[id]["sea"]["frozen"] > .985: f.mark("all ice")
            return updates(step(t)), lambda o: f.at(xy(o[id]), drift(t, 11, w0, w1), fx, fy)
        if not panel: return f.film("shot03", 11, frame, [id])
        with Panel("object_info", *panel) as p:
            info(p, file, id, 20); until(p, c[0][1]); f.film("shot03", 11, frame, [id], over=p.lay(f))
    JOBS["3", version] = take, None


freeze("B", 17, (.74, .46, 27, 22))                     # close, much land
freeze("C", 22, (.355, .46, 37, 29), a=.46)             # on the left, lit from the right
freeze("D", 38, (.62, .44, 30, 45))                     # the camera draws back: a world left alone
freeze("E", 9, (.67, .83, 24, 20))                       # a wide arc from below, cut off by the lower edge


# F to J: with the info window in the empty space. In F, I, J there is room for the header below the window, where 5C has it; in G and H
# the window is larger and the header below the world. (Life in the window goes from 3 to 6 lines while it freezes.)
P = (1.93, (1250, 24))
freeze("F", 22, (.30, .42, 37, 31), a=.46, panel=P)
freeze("G", 17, (.285, .37, 46, 37.5), a=.46, panel=(2.4, (1125, 30)))
freeze("H", 38, (.745, .37, 46, 37.5), panel=(2.4, (84, 30)))
freeze("I", 9, (.30, .42, 30, 43), a=.46, panel=P)
freeze("J", 27, (.245, .74, 34, 28), a=.46, panel=P)


freeze("F2", 22, (.30, .42, 37, 31), a=.46, panel=(1.87, (1268, 24)), age=.9)      # F with clouds that leave the edge of the ice free; two rows more in the window


def melt(version, id, stand, a=-.03, r=1500, star=(3000, 15356), moon=None):
    file = f"v_4{version}.json"
    def build():
        s = Scene(); c = sun(s, *star); p = s.orbit(c, "Tide", "TERRESTRIAL", 55, r, a, 292, LIVING + " life_light=5680", id=id)
        if moon: s.moon(p, "Pebble", "ROCKY", 6, *moon, 270, MOON, id=3)
        s.save(file[:-5], timestep=10)
    BUILD.append(build)
    def take(f):
        wet = lambda o: o["sea"]["cover"] * (1 - o["sea"]["vapour"])
        def m(): f.scene(SC / file, 10, 0); return f.survey(10, id, {"boils": lambda o: o["temp"] > 355, "dry": lambda o: wet(o) < .02, "brown": lambda o: o["life"]["land"] < 1.5, "dead": lambda o: o["life"]["land"] < .25, "melts": lambda o: o["temp"] > 1330})
        T = times(f, file, "melt", m); f.scene(SC / file, 10, 0)
        c = [(0, .6 * T["boils"]), (2, T["boils"]), (3.9, T["dry"]), (5.7, T["brown"]), (7, T["dead"]), (9, T["melts"]), (11, 1.2 * T["melts"])]; until(f, c[0][1]); step = clock(c); fx, fy, w0, w1 = stand
        f.film("shot04", 11, lambda t, o: (updates(step(t)), lambda o: f.at(xy(o[id]), drift(t, 11, w0, w1), fx, fy)), [id])
    JOBS["4", version] = take, None


melt("B", 17, (.80, .52, 21, 17.5))                     # very close, much land
melt("C", 22, (.33, .42, 30, 24), a=.47)                # on the left, lit from the right
melt("D", 38, (.655, .46, 25, 40))                      # the camera draws back


@job("4", "E")
def dries(f):
    """The sea dries up and life spreads over its floor: the spare take 4b."""
    f.scene(SC / "drying.json", 20, 0); step = clock([(0, 300), (2, 3000), (6, 19000), (9.5, 28000), (11, 31000)]); until(f, 300)
    def frame(t, o): f.cmd(f"SET life_rate {ramp(t, 5.2, 6.6, 0, 6) if t < 9.3 else 0:.4f}"); return updates(step(t)), lambda o: f.at(xy(o[27]), drift(t, 11, 31, 25.5), .66, .44)
    f.film("shot04", 11, frame, [27])


# ---------------------------------------------------------------- 5, 6: the info window

RUST = "rock=76 iron=23.6 water=0.05 isotopes=0.25 n2=30 co2=15 core=4200"; SHARD = "rock=62 iron=14 water=24 core=600 n2=3"


def crash(version, id, panel, spot, widths, world=(24, RUST, 262, {}), stone=(7.5, SHARD, 200), start=(-24, -24, .05, .055), a=-.02, r=2200, name="Rust"):
    file = f"v_5{version}.json"
    def build():
        s = Scene(); c = sun(s); p = s.orbit(c, name, "TERRESTRIAL", world[0], r, a, world[2], world[1], id=id, **world[3]); x, y, u, v = start
        m = s.add("Shard", "ROCKY", stone[0], (p["x"] + x, p["y"] + y), (p["xv"] + u, p["yv"] + v), stone[2], stone[1], id=3)
        for v in ("xv", "yv"): d = m["mass"] / (m["mass"] + p["mass"]) * (m[v] - p[v]); m[v] -= d; p[v] -= d
        s.save(file[:-5], timestep=2)
    BUILD.append(build)
    def take(f):
        def m():
            f.scene(SC / file, 2); T = f.survey(2, id, {"hit": lambda o: o["temp"] > 500})["hit"]; f.step(20); return dict(hit=T, sea=T + 40 + f.survey(5, id, {"sea": lambda o: o["temp"] < 330}, 60000)["sea"])
        P = times(f, file, "hit", m); T, cool = P["hit"], P["sea"]; f.scene(SC / file, 2); step = clock([(0, .25 * T), (3.1, T), (3.8, T + 40), (4.8, T + .11 * cool), (7.2, cool), (10, 1.3 * cool)])
        with Panel("object_info", *panel) as p:
            info(p, file, id, 2)
            for g in (f, p): until(g, .25 * T)
            f.film("shot05", 10, lambda t, o: (updates(step(t)), lambda o: f.at(xy(o[id]), path(t, widths, log=True), *spot)), [id], over=p.lay(f))
    JOBS["5", version] = take, None


crash("B", 44, (2.75, (90, 90)), (.755, .37), [(0, 62), (3.1, 46), (4.5, 41), (10, 34)])                                       # window half as large again
crash("C", 40, (2.4, (1110, 60)), (.30, .42), [(0, 66), (3.1, 46), (4.5, 40), (10, 32)], start=(-23, 25, .048, -.056), a=.47)     # mirrored
crash("K", 40, (2.4, (1110, 60)), (.30, .42), [(0, 66), (3.1, 46), (4.5, 40), (10, 32)], start=(-23, 25, .048, -.056), a=.47,        # C without the last of its water (as rock), so no little frozen lake
      world=(24, RUST.replace("rock=76 ", "rock=76.05 ").replace("water=0.05 ", ""), 262, {}))
crash("K2", 40, (2.2, (1160, 36)), (.30, .42), [(0, 66), (3.1, 46), (4.5, 40), (10, 32)], start=(-23, 25, .048, -.056), a=.47,        # the window has two rows more
      world=(24, RUST.replace("rock=76 ", "rock=76.05 ").replace("water=0.05 ", ""), 262, {}))
crash("D", 23, (2.4, (80, 80)), (.77, .40), [(0, 56), (3.1, 42), (4.5, 35), (10, 29)], start=(20, 28, -.042, -.062))               # closer, from below
crash("E", 17, (2.4, (80, 60)), (.74, .40), [(0, 68), (3.1, 48), (4.5, 42), (10, 33)], world=(24, LIVING, 290, {}), stone=(7.5, MOON, 270), r=2050, name="Tide")      # a living world loses its life


HOLLOW, BRINE, BILLOW = ("rock=62.4 iron=24 water=13 isotopes=0.55 n2=6 core=5400 life_under_ice=1.75 life_ground=0.8", "rock=46 iron=16 water=38 isotopes=0.25 n2=78 co2=20 core=5000 life_ocean=2.9 life_ground=0.8",
                         "gas=80 water=13 rock=4 iron=2 h2=199 ch4=1 core=7000 isotopes=0.3 luck=0.9 life_atmosphere=1.5")


def where(version, clip, name, made, id, stand, panel, r, temp, a=-.02, mass=55, kind="TERRESTRIAL", moon=None, ring=None):
    file = f"v_6_{clip}_{version}.json"
    def build():
        s = Scene(); c = sun(s); p = s.orbit(c, name, kind, mass, r, a, temp, made, id=id)
        if moon: s.moon(p, "Moon", moon[1], moon[2], moon[3], moon[4], moon[5], moon[0], id=moon[6])
        if ring: s.ring(p, *ring, 200)
        s.save(file[:-5])
    BUILD.append(build)
    def take(f):
        ts = .4 if moon else 10; f.scene(SC / file, ts)
        with Panel("object_info", *panel) as p:
            info(p, file, id, ts)
            for g in (f, p): g.play(20, 2)
            still(f, f"shot06_{clip}", id, stand, 6.5, ts, over=p.lay(f))
    JOBS[f"6_{clip}", version] = take, None


# B: window half as large again, header beneath the worlds
P = (2.6, (80, 55))
where("B", "ice", "Hollow", HOLLOW, 27, (.755, .36, 40, 35), P, 4000, 150, mass=40)
where("B", "sea", "Brine", BRINE, 21, (.755, .36, 42, 37), P, 2050, 292)
where("B", "giant", "Billow", BILLOW, 12, (.755, .36, 92, 81), P, 2500, 260, mass=130, kind="GASGIANT")
# C: mirrored: worlds on the left, window on the right
P = (2.3, (1150, 60))
where("C", "ice", "Hollow", HOLLOW, 27, (.29, .36, 39, 34), P, 4000, 150, a=.48, mass=40)
where("C", "sea", "Brine", BRINE, 21, (.28, .36, 45, 39), P, 2050, 292, a=.48)
where("C", "giant", "Billow", BILLOW, 12, (.27, .36, 91, 79), P, 2500, 260, a=.48, mass=130, kind="GASGIANT")
# D: large window over worlds that fill the picture to the edge
P = (2.05, (110, 285))
where("D", "ice", "Hollow", HOLLOW, 27, (.80, .62, 22, 19), P, 4000, 150, mass=40)
where("D", "sea", "Brine", BRINE, 21, (.84, .50, 23, 20), P, 2050, 292)
where("D", "giant", "Billow", BILLOW, 12, (.88, .58, 52, 45), P, 2500, 260, mass=130, kind="GASGIANT")
# E: with a smaller world or a ring
P = (2.05, (110, 285))
where("E", "ice", "Hollow", HOLLOW, 27, (.67, .36, 50, 44), P, 4000, 150, mass=40, moon=SMALL(MOON, .13, 130, 14, 19))
where("E", "sea", "Brine", BRINE, 21, (.67, .36, 52, 46), P, 2050, 292, moon=SMALL(MOON, .13, 270))
where("E", "giant", "Billow", BILLOW, 12, (.80, .52, 92, 80), P, 2500, 260, mass=130, kind="GASGIANT", ring=(26, 36, 7000, .22))


# ---------------------------------------------------------------- 7: colours, with the star in the picture

STARS = dict(purple=(800, 2700), olive=(950, 3150), green=(1750, 5700), red=(2400, 9000), red_E=(2000, 6800))      # E: a smaller one that does not outshine its world


def colours(version, stands, ids, angle, gap, water=3, mass=55):
    """gap: from the edge of the star to the middle of the world."""
    for name in ("purple", "olive", "green", "red"):
        star = f"{name}_{version}" if f"{name}_{version}" in STARS else name; m, t = STARS[star]
        def make(name=name, star=star, m=m, t=t):
            file = f"v_7_{name}_{version}.json"; id = ids[name] if isinstance(ids, dict) else ids; stand = stands[name] if isinstance(stands, dict) else stands
            def build():
                R = json.loads((SC / "v_radii.json").read_text())[star]; s = Scene(); sun(s, m, t); d = R + (gap[name] if isinstance(gap, dict) else gap); x, y = polar(d, angle * 2 * math.pi)
                s.add(name, "TERRESTRIAL", mass, (x, y), (-.02, .03), 290, LIVING.replace("water=5", f"water={water}") + f" life_light={t}", id=id); s.save(file[:-5], gravity_enabled=0, heat_enabled=0)
            BUILD.append(build)
            def take(f): f.scene(SC / file, 1); f.play(40, 1); still(f, f"shot07_{name}", id, stand, 4.75, 1)
            JOBS[f"7_{name}", version] = take, None
        make()


GAP = dict(purple=72, olive=74, green=160, red=225)          # nearer the tides pull at the world and the glow of the hot stars fills the picture
colours("B", (.66, .42, 56, 48), 2, .125, GAP)                                                      # nearer: worlds nearly twice as large, much land
colours("C", (.34, .46, 56, 48), 23, .4, GAP)                                                       # worlds on the left, star at the upper right
colours("D", (.76, .46, 27, 23), dict(purple=17, olive=22, green=9, red=32), .02, GAP | dict(green=180, red=270))              # very large, each with its own land
colours("E", dict(purple=(.69, .56, 112, 101), olive=(.69, .56, 116, 105), green=(.71, .54, 172, 155), red=(.73, .50, 206, 185)), 53, .06, dict(purple=72, olive=74, green=120, red=150), mass=118)      # the edge of all four stars in the picture


# ---------------------------------------------------------------- 8: from world to world

def settled(source, name, place, second=None, kind=None, wait=0):
    """The world of the opening with an empty neighbour. place: (distance, angle)."""
    def change(d, by):
        w, m = by["Dune"], by["Cairn"]
        if kind: m.update({k: v for k, v in parse(kind[1]).items()}, type=kind[0], mass=kind[2], temp=kind[3], id=kind[4]); m.pop("radius", None)
        def put(m, dist, a):
            v = math.sqrt(G * (w["mass"] + m["mass"]) / dist); x, y = polar(1, a * 2 * math.pi); m.update(x=w["x"] + dist * x, y=w["y"] + dist * y, xv=w["xv"] + v * y, yv=w["yv"] - v * x)
        put(m, *place); w["life_timer"] -= wait      # their next ship leaves later
        if second:
            new = json.loads(json.dumps(m)); new.update({k: v for k, v in w.items() if k.startswith("civ_")}, id=6, name="Second", mass=second[2], life_level=7, life_biomass=30000, life_timer=0)      # people live there already
            put(new, *second[:2]); d["bodies"].append(new)
    edit(source, name, change)


@scene
def pairs():
    settled("neighbours.json", "v_8B.json", (47, .37), wait=220); settled("neighbours.json", "v_8C.json", (62, .72))
    settled("neighbours.json", "v_8D.json", (66, .235), kind=("TERRESTRIAL", LIVING.replace("water=5", "water=3"), 20, 290, 38)); settled("neighbours.json", "v_8E.json", (52, .36), second=(40, .89, 6), wait=170)


def spread(version, spot, spot2, widths, target=5, step=2.4, share=.5, more=()):
    """From the inhabited world alone (at spot) to the middle of the two (at spot2)."""
    file = f"v_8{version}.json"
    def take(f):
        def film(seed, dry):
            def frame(t, o):
                if o[target] and o[target]["life_level"] >= 4: f.mark("colony")
                k = ramp(t, .5, 7, 0, 1); w = path(t, widths, log=True); return updates(step), lambda o: f.at(between(o[DUNE], o[target], share * k), w, *(p + (q - p) * k for p, q in zip(spot, spot2)))
            f.scene(SC / file, 2, 4, seed=seed); f.play(4, 1); return f.film("shot08", 12, frame, [DUNE, target], dry=dry)
        def seed():
            found = {n: film(n, True).get("colony", 99) for n in (1,)}; print(file, found); return min(found, key=lambda n: abs(found[n] - 7.0))
        film(times(f, file, f"seed {step}", seed), False)
    JOBS["8", version] = take, None


spread("B", (.62, .62), (.58, .54), [(0, 30), (1, 35), (3.2, 66), (5.5, 88), (9, 90), (12, 93)])
spread("C", (.70, .60), (.54, .50), [(0, 40), (1, 48), (3.2, 84), (5.5, 112), (9, 116), (12, 120)])
spread("D", (.40, .40), (.58, .44), [(0, 40), (1, 48), (3.2, 84), (5.5, 108), (9, 110), (12, 113)], target=38)
spread("E", (.58, .44), (.51, .44), [(0, 50), (1, 58), (3.2, 100), (5.5, 134), (9, 140), (12, 145)], share=.15)


# ---------------------------------------------------------------- 9, 10: destruction

def tidal(version, build_, id, k, w, fx, fy, air=False, slow=None, plan=None, seconds=12, least=40):
    """k: share of the way from the giant to the world at which the camera looks; the rest as in take9.
    air: slowest while the rim of air thins (from the first streams to about halfway to the breakup).
    slow: [(second of the take without it, second of this one)]: smaller timesteps in parts of the take; the camera goes with what happens.
    plan: from the measured times to (second, simulated time), in place of the one below; least: mass from which the world still counts as whole."""
    late = lambda points: [(round(float(np.interp(t, *zip(*slow))), 3), v) for t, v in points] if slow else points
    k, w, fx, fy = map(late, (k, w, fx, fy))
    file = f"v_9{version}.json"; BUILD.append(lambda: build_(file[:-5]))
    def take(f):
        def m(): return events(f, file, 1, ("SHEDDING", "BREAKUP")) | measured(f, file, 1, id, {"boils": lambda o: o["temp"] > 373, "glows": lambda o: o["temp"] > 800})
        T = times(f, file, "torn", m); a, b, sea = T["SHEDDING"], T["BREAKUP"], T["boils"]; f.scene(SC / file, 1); ghost = {}
        c = [(0, sea - 75), (2, sea - 20), (3.4, sea - 2), (4.2, sea + 12), (5.3, T["glows"]), (6, max(a + 20, T["glows"] + 15)), (7.8, b), (9.2, b + 50), (10.5, b + 130), (12, b + 250)]
        if air: c = [(0, sea - 75), (2, sea - 15), (3, sea), (3.7, sea + 14), (4.5, T["glows"]), (4.95, a + 2), (6.8, a + .45 * (b - a)), (7.8, b)] + c[-4:][1:]
        if plan: c = plan(T)
        step = clock(late(c)); until(f, c[0][1])
        def frame(t, o):
            dt = step(t); g = o[7]
            if o[id] and o[id]["mass"] > least: ghost.update(p=[o[id][c] - g[c] for c in "xy"], v=[o[id][c + "v"] - g[c + "v"] for c in "xy"])
            else:
                f.mark("torn")
                for _ in range(4):
                    r = math.hypot(*ghost["p"]); q = -G * (g["mass"] + 60) / r ** 3; ghost["v"] = [v + q * p * dt / 4 for v, p in zip(ghost["v"], ghost["p"])]; ghost["p"] = [p + v * dt / 4 for v, p in zip(ghost["v"], ghost["p"])]
            def camera(o):
                p = [o[id][c] - o[7][c] for c in "xy"] if o[id] and o[id]["mass"] > least else ghost["p"]; s = path(t, k)
                return f.at((o[7]["x"] + s * p[0], o[7]["y"] + s * p[1]), path(t, w, log=True), path(t, fx), path(t, fy))
            return updates(dt), camera
        f.film("shot09", slow[-1][1] if slow else seconds, frame, [7, id])
    JOBS["9", version] = take, None


def giant_and(world=LIVING, id=27, giant=JUPITER, turn=-.10, flip=False, closest=48, temp=290, gtemp=260, ring=None, age=0, mass=70, big=395, start=150, far=420):
    def build(name):
        s = Scene(); g = s.add("Goliath", "GASGIANT", big, (0, 0), (0, 0), gtemp, giant, id=7); p = s.add("Tide", "TERRESTRIAL", mass, (0, 0), (0, 0), temp, world, id=id, age=age * TURN); fall(s, g, p, closest, start, far, turn)
        if flip:
            for b in (g, p): b["x"] *= -1; b["xv"] *= -1
        if ring: s.ring(g, *ring, 220)
        s.add("Sun", "STAR", 1750, (-1750, -900), (0, 0), 5680, id=0); s.save(name, timestep=2, max_particles=20000)
    return build


# B: very close; C: mirrored; D: the giant always in the picture, up to the ring; E: a blue giant, another world, from another side
tidal("B", giant_and(id=17), 17, [(0, .80), (3, .97), (8.3, .98), (10.5, .72), (12, .5)], [(0, 90), (2.5, 52), (5.5, 47), (7.6, 47), (9.2, 74), (10.6, 160), (12, 250)], [(0, .62), (4, .64), (12, .58)], [(0, .46), (8.5, .46), (10.5, .42), (12, .38)])
tidal("C", giant_and(id=22, flip=True), 22, [(0, .70), (3, .92), (8.3, .95), (10.5, .60), (12, .42)], [(0, 135), (2.5, 78), (5.5, 71), (7.6, 70), (9.2, 104), (10.6, 205), (12, 290)], [(0, .45), (4, .40), (12, .44)], [(0, .5), (8.5, .5), (10.5, .40), (12, .36)])
tidal("D", giant_and(id=38), 38, [(0, .5), (6, .5), (8.5, .45), (12, .15)], [(0, 220), (3, 160), (7.6, 138), (9.2, 160), (10.6, 215), (12, 260)], [(0, .56), (8, .58), (12, .60)], [(0, .5), (8, .48), (12, .46)])
tidal("E", giant_and(id=9, giant=NEPTUNE, turn=.42, gtemp=170), 9, [(0, .75), (3, .90), (8.3, .93), (10.5, .60), (12, .42)], [(0, 120), (2.5, 70), (5.5, 62), (7.6, 62), (9.2, 96), (10.6, 195), (12, 280)], [(0, .60), (4, .64), (12, .56)], [(0, .42), (8.5, .42), (10.5, .46), (12, .5)])


# F to J: the framings of A to E with the game in which the air of a torn world goes first (captures/film_air), slower while its rim thins
NINE = {"F": (giant_and(id=27), 27, [(0, .70), (3, .92), (8.3, .95), (10.5, .60), (12, .42)], [(0, 135), (2.5, 78), (5.5, 71), (7.6, 70), (9.2, 104), (10.6, 205), (12, 290)], [(0, .55), (4, .60), (12, .56)], [(0, .5), (8.5, .5), (10.5, .40), (12, .36)]),
        "G": (giant_and(id=17), 17, [(0, .80), (3, .97), (8.3, .98), (10.5, .72), (12, .5)], [(0, 90), (2.5, 52), (5.5, 47), (7.6, 47), (9.2, 74), (10.6, 160), (12, 250)], [(0, .62), (4, .64), (12, .58)], [(0, .46), (8.5, .46), (10.5, .42), (12, .38)]),
        "H": (giant_and(id=22, flip=True), 22, [(0, .70), (3, .92), (8.3, .95), (10.5, .60), (12, .42)], [(0, 135), (2.5, 78), (5.5, 71), (7.6, 70), (9.2, 104), (10.6, 205), (12, 290)], [(0, .45), (4, .40), (12, .44)], [(0, .5), (8.5, .5), (10.5, .40), (12, .36)]),
        "I": (giant_and(id=38), 38, [(0, .5), (6, .5), (8.5, .45), (12, .15)], [(0, 220), (3, 160), (7.6, 138), (9.2, 160), (10.6, 215), (12, 260)], [(0, .56), (8, .58), (12, .60)], [(0, .5), (8, .48), (12, .46)]),
        "J": (giant_and(id=9, giant=NEPTUNE, turn=.42, gtemp=170), 9, [(0, .75), (3, .90), (8.3, .93), (10.5, .60), (12, .42)], [(0, 120), (2.5, 70), (5.5, 62), (7.6, 62), (9.2, 96), (10.6, 195), (12, 280)], [(0, .60), (4, .64), (12, .56)], [(0, .42), (8.5, .42), (10.5, .46), (12, .5)])}
NINE["G2"] = (giant_and(id=17, age=.2), *NINE["G"][1:])
for v, a in NINE.items(): tidal(v, *a, air=True)
# G3: G2 with half as much time again: from the first streams to the breakup 5.5 s instead of 2.85, then 4 s instead of 2.7 for the arc
tidal("G3", *NINE["G2"], air=True, slow=[(0, 0), (4.95, 4.95), (6.8, 8.2), (7.8, 10.47), (10.47, 14.47), (12, 16.5)])

# K: less before, more after (the user's wish for cut new5). The world of G3, half as heavy and on a rounder orbit, so that what is left of it goes round the giant within the shot instead of far out:
# about 5.3 s until it bursts (0.5 s into the take the shot begins), then 6.7 s: an arc, a ring round the giant, a piece that falls into it on beat 17; time runs faster and faster and the camera opens up.
# K2: the same pictures and 1.3 s more at the end, for the cut without the black hole (new6)
for v, length in (("K", 13.1), ("K2", 14.4)):
  tidal(v, giant_and(id=17, age=.2, mass=35, big=355, closest=46, start=89.99, far=90), 17, [(0, .88), (3, .97), (5.83, .97), (6.6, .85), (7.6, .42), (9, .06), (10.2, 0), (13.1, 0)],
        [(0, 54), (2, 42), (3.5, 43), (4.8, 49), (5.83, 55), (6.6, 84), (7.5, 160), (8.3, 266), (9.3, 368), (10.5, 425), (13.1, 475)], [(0, .62), (5.8, .64), (7.2, .68), (8.1, .725), (9.3, .68), (10.5, .63), (13.1, .60)], [(0, .42), (5.8, .46), (7.2, .49), (8.1, .49), (9, .52), (10.2, .55), (13.1, .50)], least=12, seconds=length,
        plan=lambda T: [(0, T["boils"] - 30), (.5, T["boils"] - 20), (1.3, T["boils"] + 4), (2.3, T["SHEDDING"] + 2), (4.2, T["SHEDDING"] + .55 * (T["BREAKUP"] - T["SHEDDING"])), (5.83, T["BREAKUP"]), (7, T["BREAKUP"] + 110), (8.3, T["BREAKUP"] + 430), (10, T["BREAKUP"] + 1120), (12.5, T["BREAKUP"] + 2640), (13.1, T["BREAKUP"] + 3010)])


def eaten(version, w, fx, fy, star=(900, 3000), closest=80, turn=-.1, flip=False, after=((3, 90), (6, 340), (8, 368)), far=620):
    file = f"v_10_hole_{version}.json"
    def build():
        s = Scene(); b = s.add("Hole", "BLACKHOLE", 9000, (0, 0), (0, 0), 0, id=1); p = s.add("Star", "STAR", star[0], (0, 0), (0, 0), star[1], id=2); fall(s, b, p, closest, far, 2600, turn)
        if flip:
            for q in (b, p): q["x"] *= -1; q["xv"] *= -1
        s.save(file[:-5], timestep=1, max_particles=20000)
    BUILD.append(build)
    def take(f):
        b = times(f, file, "torn", lambda: events(f, file, 1, ("BREAKUP",)))["BREAKUP"]; f.scene(SC / file, 1); step = clock([(0, b - 90), (2, b - 5)] + [(t, b + d) for t, d in after]); until(f, b - 90)
        f.film("shot10_hole", 8, lambda t, o: (updates(step(t)), lambda o: f.at(xy(o[1]), path(t, w, log=True), path(t, fx), path(t, fy))), [1])
    JOBS["10_hole", version] = take, None


eaten("B", [(0, 700), (3, 560), (6, 430), (8, 400)], [(0, .26), (8, .36)], [(0, .60), (5, .50), (8, .48)])                                  # close to the hole
eaten("C", [(0, 1500), (3, 1280), (6, 1050), (8, 980)], [(0, .30), (8, .38)], [(0, .72), (5, .60), (8, .56)], star=(2600, 17000))             # a blue star
eaten("D", [(0, 900), (3, 780), (6, 640), (8, 600)], [(0, .70), (8, .57)], [(0, .62), (5, .47), (8, .46)], flip=True)                      # mirrored
eaten("E", [(0, 1150), (3, 1000), (6, 860), (8, 820)], [(0, .42), (8, .50)], [(0, .55), (8, .5)], after=((3, 200), (6, 480), (8, 560)))    # wide and later: the arc closes round the hole


def burst(version, w, spot, mass=3500, temp=21000, fuel=400000.0, worlds=((620, .08), (900, .52), (1150, .83)), look=0, seed=None):
    file = f"v_10_supernova_{version}.json"
    def build():
        s = Scene(); c = s.add("Sun", "STAR", mass, (0, 0), (0, 0), temp, id=0, fuel=fuel)
        for i, (r, a) in enumerate(worlds): s.orbit(c, f"World {i + 1}", "TERRESTRIAL", 60, r, a, 700, "rock=70 iron=30 n2=30 core=4000", id=30 + i)
        s.save(file[:-5], timestep=10, fuel_burn_rate=1.0, max_particles=20000)
    BUILD.append(build)
    def take(f):
        def m(): f.scene(SC / file, 10); return f.survey(10, 0, {"death": lambda o: o is None or o["type"] != "STAR"})
        T = times(f, file, "death", m)["death"]; f.scene(SC / file, 10, seed=seed); n = round(T / 10) - 3 * FPS; f.step(n - 30); f.play(30, 1)
        def frame(t, o):
            if o[0] is None: f.mark("death")
            return 10, f.at((0, 0), path(t, w, log=True), *spot)
        f.film("shot10_supernova", 7, frame, [0])
    JOBS["10_supernova", version] = take, None


burst("B", [(0, 1900), (3, 1500), (5, 2700), (7, 3000)], (.655, .46))                                                          # star at the golden section, more space
burst("C", [(0, 3000), (3, 2700), (5, 3300), (7, 3500)], (.5, .5), worlds=((620, .08), (900, .52), (1150, .83), (1400, .3)))     # wide: the whole shell
burst("D", [(0, 2100), (3, 1750), (5, 1500), (7, 1400)], (.38, .5), mass=3000, temp=19000)                                     # a neutron star stays; closing in
burst("E", [(0, 1500), (3, 1250), (5, 2300), (7, 2600)], (.55, .45), mass=1600, temp=5000, fuel=20000.0)                                      # a yellow star


def swelling(version, fuel=26000.0, before=3.2):
    """10bE with four beats before the burst (cut new6): the star of E with more fuel left, so that it is still small. It swells to its full size in steps, one on each beat, turns from white to
    yellow and bursts. The steps are only the speed of the simulated time; the last .12 s and all after the burst run as in E, with its camera."""
    file = f"v_10_supernova_{version}.json"; BEAT = 2 / 3
    BUILD.append(lambda: edit("v_10_supernova_E.json", file, lambda d, by: by["Sun"].update(fuel=fuel)))
    def take(f):
        D = times(f, file, "death", lambda: (f.scene(SC / file, 10), f.survey(10, 0, {"death": lambda o: o is None or o["type"] != "STAR"}))[1])["death"]; f.scene(SC / file, 10)
        b = [before - n * BEAT for n in (4, 3, 2, 1)]; hold = .12; end = D - 600 * hold
        points = [(0, 120), (b[0], 250), (b[0] + .3, 950), (b[1], 1030), (b[1] + .3, 1560), (b[2], 1620), (b[2] + .3, 1850), (b[3], 1885), (b[3] + .36, 2400), (before - hold, end), (before, D)]; step = clock(points); f.step(9); f.play(3, 1)
        def frame(t, o):
            if o[0] is None: f.mark("death")
            return updates(step(t)) if t < before - hold else 10, f.at((0, 0), path(t, [(0, 1520), (before, 1250), (before + 2, 2300), (before + 4, 2600)], log=True), .55, .45)
        f.film("shot10_supernova", before + 4, frame, [0])
    JOBS["10_supernova", version] = take, None


swelling("E3")


def growing(version, fuel=31500.0, burn=10.0, before=3.2, faster=1.0):
    """E3 without its steps (cut new8): one swell that gets faster and faster up to the burst. The size on the screen, with the movement of the camera, is an exponential curve (times e in 1/faster
    seconds); the steps of simulated time follow from the radius the game gives the star at each time. The star has its full size when a tenth of its fuel is left: that last part runs within the picture of
    the burst. Fuel burns at 10x, the most the option allows: the star then has no time to heat up to 10,000 K while it is small (white) and to cool down when it is large (gold), as in E3."""
    file = f"v_10_supernova_{version}.json"
    def change(d, by): by["Sun"].update(fuel=fuel); d["config"]["fuel_burn_rate"] = burn
    BUILD.append(lambda: edit("v_10_supernova_E.json", file, change))
    def take(f):
        star = lambda: (lambda r: json.loads(r) if r.startswith("{") else None)(f.ask("OBJECT 0")); width = lambda t: path(t, [(0, 1520), (before, 1250), (before + 2, 2300), (before + 4, 2600)], log=True)
        f.scene(SC / file, .5); f.cmd("STEP 1"); curve = [(0, star()["radius"])]; alive = True      # the radius is right from the first update on
        while alive:      # many updates in one packet, or each waits for a picture
            for r in f.ask("\n".join(["STEP 1", "OBJECT 0"] * 50)).split("\n")[1::2]:
                o = json.loads(r) if r.startswith("{") else {}; alive = alive and o.get("type") == "STAR"
                if alive: curve.append((len(curve) * .5, o["radius"]))
        D = len(curve) * .5; full = max(r for _, r in curve); grown = [c for c in curve[1:] if c[1] < full - 1e-6]; T, R = zip(*grown); a, b = R[0] / width(0), full / width(before)
        size = lambda t: (a + (b - a) * (math.exp(faster * t) - 1) / (math.exp(faster * before) - 1)) * width(t); when = lambda t: float(np.interp(size(t), R, T)); last = round(before * FPS) - 1      # the picture of the burst
        f.scene(SC / file, .5); f.cmd("STEP 1"); gone = [when(0)]
        def frame(t, o):
            n = round(t * FPS); cam = f.at((0, 0), width(t), .55, .45)
            if n == last + 1 and o[0] and o[0]["fuel"] > 0: raise RuntimeError("the star did not burst in its picture")      # the body itself is gone one update after the flash
            if n > last: f.mark("death"); return 10, cam
            if n == last: f.batch([f"SET timestep {(D - gone[0] - 5) / 5:.5f}", "STEP 5"]); return 10, cam
            step = when((n + 1) / FPS) - gone[0]; gone[0] += step; return updates(step), cam
        f.film("shot10_supernova", before + 4, frame, [0])
    JOBS["10_supernova", version] = take, None


growing("E4")


# ---------------------------------------------------------------- 11: layers

def lined(version, build_, big, small, stands, sizes, step=1.7):
    file = f"v_11{version}.json"; BUILD.append(lambda: build_(file[:-5]))
    for name in ("orbit", "roche", "lagrange"):
        def make(name=name):
            def take(f):
                with Drawing(name, small, sizes[name]) as g:
                    g.scene(SC / file, 2, gui=1); g.frame("tmp", small, 60); g.select(small); g.cmd("SET gui 0"); f.scene(SC / file, 2)
                    for x in (f, g): x.play(60, 1)
                    still(f, f"shot11_{name}", big, stands[name], 8.7, step, over=g.over(f, big))
            JOBS[f"11_{name}", version] = take, None
        make()


def giant_moon(giant=JUPITER, mass=395, a=-.13, r=112, moon=LIVING, id=27, ring=None, gtemp=200, heavy=None):
    def build(name):
        s = Scene(); g = s.add("Goliath", *(heavy or ("GASGIANT", mass)), (0, 0), (0, 0), gtemp, None if heavy else giant, id=7); s.moon(g, "Tide", "TERRESTRIAL", 14, r, a, 290, moon, id=id)
        if ring: s.ring(g, *ring, 220)
        if not heavy: s.add("Sun", "STAR", 1750, (-1750, -900), (0, 0), 5680, id=0)
        s.save(name, timestep=4)
    return build


THICK = dict(orbit=(480, 270), roche=(640, 360), lagrange=(480, 270))
lined("B", giant_moon(), 7, 27, dict(orbit=(.34, .53, 262, 232), roche=(.42, .54, 215, 190), lagrange=(.46, .49, 490, 455)), THICK)                                                   # close, lines twice as thick
lined("C", giant_moon(a=.40, id=22), 7, 22, dict(orbit=(.62, .52, 330, 290), roche=(.62, .52, 250, 220), lagrange=(.56, .52, 500, 465)), THICK)                                       # giant on the right, moon on the left
lined("D", giant_moon(giant=NEPTUNE, a=-.05, id=17, ring=(44, 60, 7000, .4), gtemp=170), 7, 17, dict(orbit=(.44, .54, 310, 272), roche=(.44, .54, 250, 220), lagrange=(.46, .49, 490, 455)), THICK)      # a blue giant with a ring
lined("E", giant_moon(heavy=("STAR", 700), r=170, a=-.12, id=9, gtemp=2900), 7, 9, dict(orbit=(.60, .54, 520, 470), roche=(.56, .54, 360, 318), lagrange=(.46, .50, 690, 640)), THICK)     # a small star and its world


# ---------------------------------------------------------------- 12: a thrown system

def thrown(version, points, stand, seed=5, small=(1280, 720), pace=((0, 8), (2.6, 8), (3.8, 75), (8, 90)), spot=(0, 0), scene="throw.json", warm=700):
    """points: a (start), b (press), c (size), d (end of the pull), e, in pixels of 1920x1080. The speed goes by the pixels of the window."""
    def take(f):
        k = f.width / 1920; P = [(x * k, y * k) for x, y in points[:3]]; pull = points[3]; f.scene(SC / scene, 10, seed=seed); f.cmd("SET layer_trails 1"); f.cmd(f"CAM TO {spot[0]} {spot[1]} {stand[0]} 0"); f.cmd("SET gui 1"); f.ui_set("tools", "Generate system (H)"); f.cmd("SET gui 0"); f.play(warm, 5)
        c = P[2]; e = (c[0] + pull[0], c[1] + pull[1]); path_ = [(0, *P[0]), (.6, *P[1]), (.75, *P[1]), (1.45, *c), (1.55, *c), (2.6, *e), (8, e[0] - 30 * k, e[1] + 35 * k)]
        def frame(t, o):
            n = round(t * FPS); f.point(*hand(t, path_))
            if n == round(.65 * FPS): f.press(); f.down = True
            if n == round(1.5 * FPS): f.cmd("KEYDOWN LCTRL"); f.held["LCTRL"] = "KEYUP LCTRL"; f.mark("ctrl")
            if n == round(2.65 * FPS): f.release(); f.down = False; f.cmd(f.held.pop("LCTRL")); f.mark("thrown")
            return updates(path(t, pace)), (*spot, drift(t, 8, *stand))
        f.film("shot12", 8, frame)
    JOBS["12", version] = take, small


BIG = (960, 540)
thrown("A2", [(300, 880), (400, 790), (610, 790), (-260, 55)], (3700, 3400), pace=((0, 8), (2.65, 8), (3.0, 112), (8, 140)))      # A, faster after the throw: it has two beats less
thrown("B", [(1700, 430), (1600, 400), (1400, 400), (232, -40)], (3700, 3400), small=BIG)                       # from the right; larger words
thrown("C", [(1500, 900), (1420, 830), (1220, 830), (240, 90)], (3500, 3200), small=BIG, spot=(200, 60))        # from the lower right
thrown("D", [(300, 880), (400, 800), (570, 800), (-150, 40)], (2700, 2400), small=BIG, spot=(150, 100))        # closer
thrown("E", [(460, 880), (560, 790), (780, 790), (-350, 15)], (3700, 3900))                                     # fast, past the star


# ---------------------------------------------------------------- 13, 14

def chosen(version, target="Earth", load="earth_people.json", row="scenario_sol", back="ringed.json", back_id=7, first=(330, 300), spot0=(.36, .46), panel=(2.4, (1210, 480)), spot=(.66, .48), widths=((0, 290), (.4, 200), (1.4, 42), (5.7, 31)), rate=20, life=1, seed=None):
    def take(f):
        with Panel("scenarios", *panel, (760, 700)) as p:
            for n, title in (("layers", "Giant and moon"), ("tides", "Too close"), ("opening", "Desert star")): p.load(SC / f"{n}.json"); p.flush(); p.cmd(f"SCENARIO SAVE {title}")
            p.scene(SC / back, 4, gui=1); p.ui_click("scenario_button"); p.flush(); names = p.ui(); goal = p.place(row if row in names else next(n for n in names if row.lower() in n.lower())); other = next(n for n in names if n.startswith("scenario_") and ("Giant" in n if row == "scenario_sol" else n == "scenario_sol")); own = p.place(other)
            f.scene(SC / back, 4); f.play(60, 1); lay = p.lay(f); click = 3.3; state = {}
            points = [(0, own[0] + 60, own[1] + 130), (1.4, own[0] - 60, own[1]), (1.9, own[0] - 70, own[1]), (2.9, goal[0] - 90, goal[1] + 4), (9, goal[0] - 90, goal[1] + 4)]
            def over(a, t):
                if t >= click: return a
                u = p.ui()["scenarios"]; x, y = f.hand; p.move(u["x"] + (x - p.corner[0]) / p.scale, u["y"] + (y - p.corner[1]) / p.scale); return lay(a, t)
            def frame(t, o):
                f.hand = hand(t, points); f.mouse = f.hand if t < click + .1 else None; f.down = click - .08 < t < click + .05
                if t >= click and not state:
                    f.mark("click"); f.load(SC / load); f.used.append(SC / load); f.batch(["PAUSE", "SET gui 0", "SET layer_roche 0", "SET layer_trails 0", "CAM STOP", f"SET life_rate {life}"] + ([f"SEED {seed}"] if seed else [])); f.flush(); state.update({b["name"]: b["id"] for b in f.objects()})
                if t < click: return updates(4), lambda o: f.at(xy(f.object(back_id)), drift(t, click, *first), *spot0)
                return updates(rate), lambda _: f.at(xy(f.object(state[target])), path(t - click, widths, log=True), ramp(t, click - .4, click + 1.5, .56, spot[0]), spot[1])
            f.film("shot13", 9, frame, over=over)
    JOBS["13", version] = take, None


chosen("B", first=(400, 365), spot0=(.30, .46), panel=(2.9, (1100, 330)), life=0, rate=4)                                                                            # Earth with its cities; larger menu
chosen("C", life=0, rate=4, widths=((0, 5000), (.4, 3600), (1.3, 62), (2.3, 34), (5.7, 28)))                                  # from the whole of Sol down to Earth
chosen("D", target="Saturn", load="sol_alive.json", widths=((0, 900), (.4, 620), (1.4, 160), (2.6, 112), (5.7, 92)), spot=(.69, .50), life=0, rate=10)           # to the ring of Saturn
chosen("E", target="Dune", load="neighbours.json", row="scenario_Desert", life=0, rate=1.5, first=(400, 365), spot0=(.30, .46), panel=(2.9, (1100, 330)), widths=((0, 290), (.4, 200), (1.4, 46), (5.7, 33)))      # one's own scenario: the world of the opening


def ending(version, load, name, stand, step=1.5, seed=3, life=0, play=12):
    def take(f): f.scene(SC / load, step, life, seed=seed); e = {b["name"]: b["id"] for b in f.objects()}[name]; f.play(play, 1); still(f, "shot14", e, stand, 10, step)
    JOBS["14", version] = take, None


@scene
def ends():
    """The people of Dune without stations, which would cross the title; Earth lit from the other side."""
    edit("neighbours.json", "v_14B.json", lambda d, by: by["Dune"].update(life_timer=0, life_level=5))
    def night(d, by):      # the same Earth on the other side of the star, so that its night side with the lights looks at us
        s, e, m = by["Sun"], by["Earth"], by["Moon"]
        r = math.hypot(e["x"] - s["x"], e["y"] - s["y"]); a = .40 * 2 * math.pi; v = math.sqrt(G * s["mass"] / r); old = {c: e[c] for c in ("x", "y", "xv", "yv")}; e.update(x=s["x"] + r * math.cos(a), y=s["y"] + r * math.sin(a), xv=-v * math.sin(a), yv=v * math.cos(a))
        for c in old: m[c] += e[c] - old[c]
    edit("earth_people.json", "v_14D.json", night)
    edit("v_14D.json", "v_14D2.json", lambda d, by: by["Earth"].update(age=8 / 12 * TURN))      # no clouds over the city lights


ending("B", "v_14B.json", "Dune", (.71, .50, 35, 30))                # the world of the opening, full of lights
ending("C", "earth_people.json", "Earth", (.78, .56, 22, 18))        # close, runs out of the picture
ending("D", "v_14D.json", "Earth", (.69, .50, 28, 33))               # lit from the other side, the camera draws back
ending("D2", "v_14D2.json", "Earth", (.69, .50, 28, 33))
ending("E", "earth_people.json", "Earth", (.70, .50, 24, 40))        # drawing back until the end


# ---------------------------------------------------------------- 15: forms of life

LIFE = " life_ground=0.9 life_ocean=2.8 life_land=2.8"
PEOPLE = dict(life_level=5, life_natural=3, life_biomass=60000, civ_id=1, civ_name="They", civ_desc="Small", civ_r=60, civ_g=60, civ_b=60)
GOLDSEA = "rock=20 iron=10 gold=70 water=1.2 n2=25 co2=5 core=4000 life_ground=0.9 life_land=2.7"


def forms15(version, stands, ids, a=-.02, people=True, order=("methane", "sulphur", "gold"), moon=None, land=None, life=None, step=5):
    for n in order:
        made, form, r, temp = dict(methane=(METHANE + LIFE, "methane", 7500, 103), sulphur=(SULPHUR + LIFE, "sulphur", 830, 450), gold=(GOLDSEA, "exotic", 1900, 290))[n]
        if land is not None: made = re.sub(r"life_land=[\d.]+", f"life_land={land}", made)
        world(f"15_{n}", version, made, ids[n], stands[n], r=r, temp=temp, a=a, moon=moon and moon[n], step=.4 if moon else step, life=life, life_form=form, **(PEOPLE if people else {}))


forms15("B", dict(methane=(.80, .40, 21, 18), sulphur=(.82, .52, 21, 18), gold=(.80, .34, 21, 18)), dict(methane=2, sulphur=17, gold=22))                                   # very close
forms15("C", dict(methane=(.35, .44, 32, 27), sulphur=(.30, .40, 28, 24), gold=(.36, .40, 27, 23)), dict(methane=19, sulphur=24, gold=53), a=.45)                       # on the left, lit from the right
forms15("D", dict(methane=(.66, .42, 33, 28), sulphur=(.72, .40, 30, 26), gold=(.64, .36, 32, 27)), dict(methane=9, sulphur=38, gold=17), people=False, land=.15, life=lambda t: ramp(t, .6, 1.2, 0, 8), step=30)          # life spreads over them
forms15("E", dict(methane=(.70, .42, 44, 38), sulphur=(.71, .45, 44, 38), gold=(.69, .42, 44, 38)), dict(methane=5, sulphur=27, gold=9), moon=dict(methane=SMALL(MOON, .45, 100), sulphur=SMALL(MOON, .45, 420), gold=SMALL(MOON, .45, 280)))      # with a smaller world beside them


# ---------------------------------------------------------------- the second choice: 4F, 6F-H, 13F-H, 15F-H

@scene
def dry_mirrored():
    """The world of 4E lit from the right."""
    s = Scene(); c = sun(s); s.orbit(c, "Tide", "TERRESTRIAL", 55, 1930, .47, 295, LIVING.replace("core=5500", "core=300").replace("isotopes=0.25 ", ""), id=27); s.save("v_4F", timestep=20)
    s.bodies[1]["age"] = .4 * TURN; s.save("v_4F2", timestep=20)


@job("4", "F")
@job("4", "F2", file="v_4F2.json", panel=(2.0, (1228, 24)))
def dries_info(f, file="v_4F.json", panel=(2.15, (1184, 24))):
    """4E with the info window at the place it has in 3F and 5C."""
    step = clock([(0, 300), (2, 3000), (6, 19000), (9.5, 28000), (11, 31000)])
    with Panel("object_info", *panel) as p:
        f.scene(SC / file, 20, 0); info(p, file, 27, 20); p.cmd("SET life_rate 0")
        for g in (f, p): until(g, 300)
        def frame(t, o):
            for g in (f, p): g.cmd(f"SET life_rate {ramp(t, 5.2, 6.6, 0, 6) if t < 9.3 else 0:.4f}")
            return updates(step(t)), lambda o: f.at(xy(o[27]), drift(t, 11, 36, 30), .30, .42)
        f.film("shot04", 11, frame, [27], over=p.lay(f))


# What the edit does with rows of the info window: frame: a green frame round them; dim: the other rows fade; lift: they are lifted out
# and shown enlarged with their upper left corner at card (x, y, scale to the window), cut off after width (of the window's 298). beat: of the clip, on which it begins.
EMPHASIS = {}


def emphasis(shot, clips, rows, first, card, width=None):
    for n, c in enumerate(clips):
        for v, kind in (("F", "frame"), ("G", "dim"), ("H", "lift")): EMPHASIS[f"{shot}_{c}", v] = dict(kind=kind, rows=rows, beat=first if n == 0 else 0, **(dict(card=card, width=width) if kind == "lift" else {}))


SAME = {}          # (clip, version) -> version whose take it uses
P6, P15, P15H = (1.95, (110, 300)), (2.3, (1180, 30)), (1.9, (1275, 30))
for v, stands in (("F", ((.69, .50, 34, 29), (.76, .36, 27, 23), (.78, .60, 48, 41))), ("H", ((.735, .365, 39, 34), (.735, .365, 46, 41), (.735, .365, 97, 86)))):
    where(v, "ice", "Hollow", HOLLOW, 27, stands[0], P6, 4000, 150, mass=40)
    where(v, "sea", "Brine", BRINE, 21, stands[1], P6, 2050, 292, a=.10)
    where(v, "giant", "Billow", BILLOW, 12, stands[2], P6, 2500, 260, a=-.10, mass=130, kind="GASGIANT")
    if v == "H":      # the window of the newer game has two rows more
        P6 = (1.8, (110, 285))
        where("H2", "ice", "Hollow", HOLLOW, 27, stands[0], P6, 4000, 150, mass=40); where("H2", "sea", "Brine", BRINE, 21, stands[1], P6, 2050, 292, a=.10); where("H2", "giant", "Billow", BILLOW, 12, stands[2], P6, 2500, 260, a=-.10, mass=130, kind="GASGIANT")
emphasis(6, ("ice", "sea", "giant"), ("Life", "Kind of life", "Life is"), 1, (770, 812, 1.72))


def kinds15(version, stands, panel):
    """The worlds of 15C with names, people as the game makes them, and the info window."""
    who = dict(methane=("Rime", "Ituqoids", "Tall insects", 19), sulphur=("Cinder", "Keraxish", "Armored worms", 24), gold=("Lustre", "Limusoids", "Slimy snails", 53))
    for n, (name, people, looks, id) in who.items():
        made, form, r, temp = dict(methane=(METHANE + LIFE, "methane", 7500, 103), sulphur=(SULPHUR + LIFE, "sulphur", 830, 450), gold=(GOLDSEA, "exotic", 1900, 290))[n]
        def make(n=n, name=name, people=people, looks=looks, id=id, made=made, form=form, r=r, temp=temp):
            file = f"v_15_{n}_{version}.json"
            def build(): s = Scene(); c = sun(s); s.orbit(c, name, "TERRESTRIAL", 55, r, .45, temp, made, id=id, life_form=form, **PEOPLE | dict(civ_name=people, civ_desc=looks)); s.save(file[:-5])
            BUILD.append(build)
            def take(f):
                f.scene(SC / file, 5, 0)
                with Panel("object_info", *panel) as p:
                    info(p, file, id, 5); p.cmd("SET life_rate 0")
                    for g in (f, p): g.play(20, 1)
                    still(f, f"shot15_{n}", id, stands[n], 5, 5, over=p.lay(f))
            JOBS[f"15_{n}", version] = take, None
        make()


kinds15("F", dict(methane=(.29, .37, 43, 37), sulphur=(.28, .37, 43, 37), gold=(.29, .37, 34, 29)), P15)
kinds15("H", dict(methane=(.29, .37, 43, 37), sulphur=(.28, .37, 43, 37), gold=(.29, .37, 34, 29)), P15H)
emphasis(15, ("methane", "sulphur", "gold"), ("Kind of life",), 0, (880, 920, 2.5), 192)
for c in ("6_ice", "6_sea", "6_giant", "15_methane", "15_sulphur", "15_gold"): SAME[c, "G"] = "F"


def typist(p):
    """Types letters in this hidden game, one at a time (UI SET would type them all at once and press Enter)."""
    def letter(c):
        up = c.isupper(); k = "SPACE" if c == " " else c.upper()
        p.batch(["KEYDOWN LSHIFT"] * up + [f"KEYDOWN {k}", f"KEYUP {k}"] + ["KEYUP LSHIFT"] * up); p.flush()
    return letter


def saved(version, title, target="Earth", load="earth_people.json", row="scenario_sol", stand=(.25, .40), widths=((0, 290), (.4, 200), (1.3, 50), (5.7, 41)), rate=4, dialog=(2.3, (960, 60)), menu=2.4, top=480, below=False):
    """The first clip is that of 13A (menu, a scenario is chosen on the fourth beat); then the scene is saved: button (beat 4), title,
    Save (beat 6), and the mouse goes to the new row in the list."""
    def take(f):
        with Panel("scenarios", menu, (1210, top), (1000, 800)) as p:
            for n, t in (("layers", "Giant and moon"), ("tides", "Too close"), ("opening", "Desert star")): p.load(SC / f"{n}.json"); p.flush(); p.cmd(f"SCENARIO SAVE {t}")
            p.scene(SC / "ringed.json", 4, gui=1); p.ui_click("scenario_button"); p.flush(); names = p.ui(); goal = p.place(row); own = p.place("scenario_Desert_star" if row == "scenario_sol" else "scenario_sol")
            bottom = top + names["scenarios"]["height"] * menu; letter = typist(p); f.scene(SC / "ringed.json", 4); f.play(60, 1); click = 3.3; press, save = click + 2 / 3, click + 2; done = {}; s = {}
            f_k = f.width / 1920; spots = {"scenarios": lambda u: (1210, bottom - u["height"] * menu, menu), "save_scenario": lambda u: (*dialog[1], dialog[0])}
            def middle(name, inside, dx=0):
                u = p.ui(); x, y, k = spots[inside](u[inside]); w, v = u[name], u[inside]; return x + (w["x"] - v["x"] + w["width"] / 2 + dx) * k, y + (w["y"] - v["y"] + w["height"] * .55) * k
            start = [(0, own[0] + 60, own[1] + 130), (1.4, own[0] - 60, own[1]), (1.9, own[0] - 70, own[1]), (2.9, goal[0] - 90, goal[1] + 4), (click + .12, goal[0] - 90, goal[1] + 4)]
            if below: start[:-2] = [(0, goal[0] + 40, goal[1] + 250), (1.1, goal[0] + 20, goal[1] + 225)]      # from below, over one's own scenarios only
            way = list(start)
            def over(a, t):
                ui = p.ui(); m = f.hand
                for w in ("scenarios", "save_scenario"):      # the mouse of the second game stands over the same widget
                    if w in ui:
                        u = ui[w]; x, y, k = spots[w](u)
                        if x <= m[0] <= x + u["width"] * k and y <= m[1] <= y + u["height"] * k: p.move(u["x"] + (m[0] - x) / k, u["y"] + (m[1] - y) / k)
                from PIL import Image
                q = Path(p.folder.name) / "panel.bmp"; p.cmd(f"SHOT {q.as_posix()}"); ui = p.ui(); shot = read_bmp(q); a = a.copy()
                for w in ("scenarios", "save_scenario"):
                    if w not in ui: continue
                    u = ui[w]; x, y, k = spots[w](u); c = shot[int(u["y"]):math.ceil(u["y"] + u["height"]), int(u["x"]):math.ceil(u["x"] + u["width"])]
                    im = np.asarray(Image.fromarray(np.ascontiguousarray(c)).resize((round(c.shape[1] * k * f_k), round(c.shape[0] * k * f_k)), Image.Resampling.LANCZOS)); x, y = round(x * f_k), round(y * f_k); a[y:y + im.shape[0], x:x + im.shape[1]] = im[:a.shape[0] - y, :a.shape[1] - x]
                return a
            def frame(t, o):
                if t >= click and "load" not in done:
                    done["load"] = 1; f.mark("click"); f.load(SC / load); f.used.append(SC / load); f.batch(["PAUSE", "SET gui 0", "SET layer_roche 0", "SET layer_trails 0", "CAM STOP", "SET life_rate 0"]); f.flush(); s.update({b["name"]: b["id"] for b in f.objects()})
                    p.load(SC / load); p.batch(["PAUSE", "SET gui 1", "CAM STOP"]); p.flush()
                    if "scenarios" not in p.ui(): p.ui_click("scenario_button"); p.flush()
                    way.append((press - .06, *middle("save_scenario_button", "scenarios", -40)))
                if t >= press and "press" not in done: done["press"] = 1; p.ui_click("save_scenario_button"); p.flush(); f.mark("save button"); way.append((press + .12, *way[-1][1:])); way.append((press + .6, *middle("save_scenario_ok", "save_scenario")))
                if "press" in done and "save" not in done:
                    want = min(len(title), int((t - press - .15) / (save - press - .45) * len(title)))
                    while done.get("typed", 0) < want: letter(title[done.get("typed", 0)]); done["typed"] = done.get("typed", 0) + 1
                if t >= save and "save" not in done:
                    done["save"] = 1; p.ui_click("save_scenario_ok"); p.flush(); f.mark("saved"); new = "scenario_" + title.replace(" ", "_"); assert new in p.ui(), p.ui().keys(); way.append((save + .15, *way[-1][1:])); way.append((save + .6, *middle(new, "scenarios", -40)))
                f.hand = hand(t, way); f.mouse = f.hand; f.down = any(m - .08 < t < m + .05 for m in (click, press, save))
                if t < click: return updates(4), lambda o: f.at(xy(f.object(7)), drift(t, click, 330, 300), .36, .46)
                return updates(rate), lambda _: f.at(xy(f.object(s[target])), path(t - click, widths, log=True), ramp(t, click - .4, click + 1.4, .40, stand[0]), stand[1])
            f.film("shot13", 9, frame, over=over)
    JOBS["13", version] = take, None


saved("F", "Green Earth", widths=((0, 290), (.4, 200), (1.3, 44), (5.7, 35)))
saved("G", "City world", target="Dune", load="v_14B.json", row="scenario_Desert_star", rate=1.5, widths=((0, 290), (.4, 200), (1.3, 60), (5.7, 48)))
saved("H", "Wide ring", target="Saturn", load="sol_alive.json", rate=10, widths=((0, 900), (.4, 620), (1.3, 230), (5.7, 185)), stand=(.24, .42))


# ---------------------------------------------------------------- 16: gas clouds pull together into gas dwarfs, giants and a star (from here on: captures/film_15)

GAS_MIX = "gas=75 water=10 rock=10 iron=5 h2=30 ch4=1 core=300"


def gathering(version, seed, stand, n=190, mass=4.2, R=330, spin=.35, step=12, lumps=7, spot=(.62, .47), stretch=1.0, temp=90, mixes=(GAS_MIX,)):
    """A field of clouds at rest except for a slow turn (spin: share of the speed of a circle), a little denser in some places, which are the
    giants of later. The seed is one with which the star is born after about 4 s.
    stand: (second, width) of the picture."""
    file = f"v_16{version}.json"
    def build():
        s = Scene(); dice = random.Random(seed); total = n * mass; at = []
        spots = [(0, 0, .25)] + [(R * (.35 + .6 * dice.random()), dice.random() * 2 * math.pi, .16) for _ in range(lumps)]
        while len(at) < n:
            if len(at) % 3: r, a = R * math.sqrt(dice.random()), dice.random() * 2 * math.pi; x, y = polar(r, a)
            else: r, a, w = spots[dice.randrange(len(spots))]; x, y = polar(r, a); x += dice.gauss(0, w * R); y += dice.gauss(0, w * R)
            if math.hypot(x, y) < R * 1.1 and all(math.hypot(x - q[0], y - q[1]) > 21 for q in at): at.append((x, y * stretch))
        for i, (x, y) in enumerate(at):
            r = max(20, math.hypot(x, y)); inside = total * min(1, (r / R) ** 2); v = spin * math.sqrt(G * inside / r); m = mass * dice.uniform(.8, 1.16)
            s.add(f"Cloud {i + 1}", "ROCKY", m, (x, y), (-v * y / r + dice.gauss(0, .006), v * x / r + dice.gauss(0, .006)), temp, dice.choice(mixes), id=100 + i)
        s.rest(); s.save(file[:-5], timestep=step, max_particles=6000)
    BUILD.append(build)
    def take(f):
        pace = lambda k: 4 + (step - 4) * ease(k / 80)      # slow at first, while they are still cool and grey; the same steps in every take
        def m():
            f.scene(SC / file, 1, 0); f.step(5)
            for k in range(600):
                f.batch([f"SET timestep {pace(k):.5f}", "STEP 1"])
                if k % 3 == 0 and any(o["type"] == "STAR" for o in f.objects()): return k
            raise RuntimeError(f"no star, heaviest {max(o['mass'] for o in f.objects())}")
        born = times(f, file, f"star {step}", m); f.scene(SC / file, 1, 0); f.step(5)
        def frame(t, o):
            if round(t * FPS) >= born: f.mark("star")
            return (pace(round(t * FPS)), 1), f.at((0, 0), path(t, stand, log=True), *spot)
        f.film("shot16", 9, frame)
    JOBS["16", version] = take, None


BLUE_MIX = "gas=60 water=28 rock=8 iron=4 h2=20 ch4=12 core=300"
gathering("A", 19, [(0, 900), (4.3, 700), (6, 740), (9, 860)])
gathering("B", 3, [(0, 300), (2.5, 420), (4.4, 660), (9, 820)], spot=(.62, .46))      # from close among the clouds outwards
gathering("C", 16, [(0, 900), (4.3, 720), (6, 760), (9, 880)], spot=(.38, .46), mixes=(GAS_MIX, BLUE_MIX))      # on the left, the right half stays free for the header


def proto(version, seed, R, stand, spot=(.382, .45), before=7.0, after=12.0):
    """A real proto-system, as the tool of the game makes it, dragged to a circle of radius R (captures/film_15c). Up to the moment the centre becomes a star the
    steps are even (before), so that the moment can be measured; then they grow softly (after). stand: (seconds from that moment, width of the picture)."""
    file = f"v_16{version}.json"
    def build():
        with Studio(quick=True) as g:
            g.reset(seed=seed, timestep=5); g.cmd("SET gui 1"); g.cmd("CAM TO 0 0 2600 0"); g.ui_set("tools", next(i for i in g.ui()["tools"]["items"] if "roto" in i))
            g.drag(*g.world_to_window(0, 0), *g.world_to_window(R, 0)); g.flush(); g.cmd(f"DUMP {(SC / file).as_posix()}")
        def change(d, by): d["config"].update(max_particles=20000, show_gui=0, bloom_enabled=1, paused=1, fuel_burn_rate=1.0, **{k: 0 for k in d["config"] if k.startswith("layer_")})
        edit(file, file, change)
    BUILD.append(build)
    def take(f):
        if not (SC / file).exists(): build()
        c = max(json.loads((SC / file).read_text(encoding="utf8"))["bodies"], key=lambda b: b["mass"])["id"]
        def m():
            f.scene(SC / file, before, 0, seed=seed)
            for k in range(900):
                f.cmd("STEP 1")
                if f.object(c)["type"] == "STAR": return k + 1
            raise RuntimeError("no star")
        born = times(f, file, f"star {before}", m); f.scene(SC / file, before, 0, seed=seed); s = {}
        def frame(t, o):
            k = round(t * FPS); star = born / FPS
            if o[c] and o[c]["type"] == "STAR": f.mark("star")
            def camera(o):
                p = xy(o[c]); s["at"] = tuple(a + .05 * (b - a) for a, b in zip(s.get("at", p), p)); return f.at(s["at"], path(t - star, stand, log=True), *spot)      # follows softly, without the small knocks of each merger
            return (before if k <= born else ramp(k, born, born + 30, before, after), 1), camera
        f.film("shot16", born / FPS + 3.2, frame, [c])
    JOBS["16", version] = take, None


proto("P", 6, 400, [(-3.5, 1620), (0, 1240), (2, 1300), (3.2, 1360)], before=8.0)      # smaller than 600: there the centre is so heavy that it is a star before there are arms


# ---------------------------------------------------------------- 17: a world of one's own, made with the list and the sliders of the Object Editor

PARTS = ("rock", "iron", "water", "carbon", "gas", "gold", "gems", "isotopes", "methane", "sulphur")


def making(version, made, id, stand, acts, zoom, right=1850, middle=.44, a=.46, temp=292, mass=55, age=0, r=2000, name="World", seconds=11, by_mouse=True):
    """The editor is that of a second hidden game, where the mouse really drags its sliders; the world in the picture is given the same mix for every
    picture. acts: ("drag", second, second, ingredient, to 0..1) or ("pick", second of the click on the list, second of the choice, kind).
    zoom: (second, share of the way from the whole window to only its part "Made of", size compared with the game). No heat and no life rate: only the mix changes."""
    file = f"v_17{version}.json"
    def build(): s = Scene(); c = sun(s); s.orbit(c, name, "TERRESTRIAL", mass, r, a, temp, made, id=id, age=age * TURN); s.save(file[:-5], heat_enabled=0)
    BUILD.append(build)
    def take(f):
        from PIL import Image
        with Panel("object_editor", 1, (0, 0), (1000, 900)) as p:
            f.scene(SC / file, 1, 0); info(p, file, id, 1); p.cmd("SET life_rate 0"); p.ui_click("edit_button"); p.flush()
            for g in (f, p): g.play(10, 1)
            def region(t, ui):
                """Part of the small window that is shown, x, y, width, height, with its size and place in the picture."""
                u = ui["object_editor"]; k = path(t, [(q[0], q[1]) for q in zoom]) if len(zoom) > 1 else zoom[0][1]; size = path(t, [(q[0], q[2]) for q in zoom], log=True) if len(zoom) > 1 else zoom[0][2]; k = clamp(k)
                top = u["y"] + k * (ui["edit_made_of"]["y"] - 4 - u["y"]); h = u["y"] + u["height"] - 2 * k - top; w = u["width"]
                return u["x"], top, w, h, size, right - w * size, max(20, 1080 * middle - h * size / 2)
            def inside(part, at): u = p.ui()[f"edit_part_{part}"]; return u["x"] + at * u["width"], u["y"] + u["height"] / 2
            def combo(): u = p.ui()["edit_made_of"]; return u["x"] + u["width"] - 12, u["y"] + u["height"] / 2
            items = p.ui()["edit_made_of"]["items"]; s = {"done": set(), "held": None}
            def value(part): return float(p.ui()[f"edit_part_{part}"]["value"]) / 100
            way = [(0, inside("sulphur", .5)[0] + 10, inside("sulphur", 0)[1] + 60)]; n = 0
            def frame(t, o):
                nonlocal n
                if n < len(acts) and (n == 0 or t > acts[n - 1][2] + .1):      # where the mouse goes next: known only now, because the sliders have moved
                    kind, t0, t1, what = acts[n][:4]
                    if n: way.append((max(way[-1][0] + .02, acts[n - 1][2] + .12), *way[-1][1:]))
                    if kind == "drag": way.extend([(t0 - .1, *inside(what, value(what))), (t0 + .06, *inside(what, value(what))), (t1, *inside(what, acts[n][4]))])
                    else: x, y = combo(); way.extend([(t0 - .1, x, y), (t0 + .12, x, y), (t1 - .1, x - 60, p.ui()["edit_made_of"]["y"] + 21 + 18 * (items.index(what) + .5)), (t1 + .05, x - 60, p.ui()["edit_made_of"]["y"] + 21 + 18 * (items.index(what) + .5))])
                    n += 1
                s["at"] = hand(t, way); p.move(*s["at"])
                for i, q in enumerate(acts):
                    for when, press in ((q[1], True), (q[1] + .05 if q[0] == "pick" else q[2] + .03, False)) + (((q[2], True), (q[2] + .05, False)) if q[0] == "pick" else ()):
                        if t >= when and (i, when) not in s["done"]:
                            s["done"].add((i, when)); (p.press if press else p.release)(); s["held"] = press; p.flush()
                            if q[0] == "pick" and when > q[2] and not by_mouse: p.ui_set("edit_made_of", q[3]); p.flush()      # in game 519c1e8 a click with the mouse on this list changes nothing (updateMadeOf puts the old kind back before the button is let go)
                            if press: f.mark(f"press {sum(1 for d in s['done'])}")
                f.down = bool(s["held"]); m = p.object(id)["made_of"]; mix = " ".join(f"{k}={v * 100:.4f}" for k, v in m.items() if v > 0)
                if mix != s.get("mix"):      # a kind from the list brings its own air and core as well
                    q = p.object(id); f.cmd(f"COMPOSE {id} {mix} " + " ".join(f"{g}={v}" for g, v in q["air"].items() if v > 0) + f" core={q['core']}"); s["mix"] = mix
                return updates(1), lambda o: f.at(xy(o[id]), drift(t, seconds, *stand[2:]), *stand[:2])
            def over(a, t):
                if f.moved: p.batch(f.moved)
                q = Path(p.folder.name) / "panel.bmp"; p.cmd(f"SHOT {q.as_posix()}"); ui = p.ui(); shot = read_bmp(q); x, y, w, h, size, X, Y = region(t, ui); f_k = f.width / 1920; a = a.copy()
                low = max(y + h, s.get("low", 0) if ui_open(shot, ui) else 0); c = Image.fromarray(np.ascontiguousarray(shot)).resize((round(w * size * f_k), round((low - y) * size * f_k)), Image.Resampling.LANCZOS, box=(x, y, x + w, low)); c = np.asarray(c)
                u, v = round(X * f_k), round(Y * f_k); c = c[:a.shape[0] - v]; a[v:v + c.shape[0], u:u + c.shape[1]] = c
                f.mouse = (X + (s["at"][0] - x) * size) * f_k, (Y + (s["at"][1] - y) * size) * f_k; return a
            def ui_open(shot, ui):
                """The open list reaches below the window; the empty space of the small game is black there."""
                u = ui["object_editor"]; b = int(u["y"] + u["height"]); col = shot[b + 1:b + 120, int(ui["edit_made_of"]["x"]) + 30].max(1); n = int((col > 100).sum()); s["low"] = b + 1 + n; return n > 2
            f.film("shot17", seconds, frame, [id], over=over)
    JOBS["17", version] = take, None


DRY = "rock=78 iron=21 water=0.55 n2=78 co2=7 o2=15 core=5000"
beat_ = lambda b: 1.0 + b * 2 / 3      # the shot begins at second 1 of the clip
WATER_GOLD = [("drag", beat_(1), beat_(3.8), "water", .44), ("drag", beat_(4.8), beat_(7), "gold", .82), ("drag", beat_(7.8), beat_(9.2), "water", .33)]
making("A", DRY, 22, (.29, .44, 36, 31), WATER_GOLD, [(0, 0, 1.88)], middle=.38)                       # the whole editor
making("B", DRY, 22, (.29, .44, 36, 31), WATER_GOLD, [(0, 1, 3.6)])                                    # only its part "Made of", nearly twice as large
making("C", DRY, 17, (.29, .44, 36, 31), [("pick", beat_(1), beat_(2), "Ruby world"), ("drag", beat_(3.2), beat_(5.8), "water", .42), ("drag", beat_(6.8), beat_(9.2), "gold", .92)], [(0, 1, 3.6)], middle=.36, by_mouse=False)      # first a kind from the list
making("C2", DRY, 17, (.29, .44, 36, 31), [("pick", beat_(1), beat_(2), "Ruby world"), ("drag", beat_(3.2), beat_(5.8), "water", .42), ("drag", beat_(6.8), beat_(9.2), "gold", .92)], [(0, 1, 3.4)], middle=.34)      # the same, chosen with the mouse (captures/film_15b, where the list keeps a click)


# ---------------------------------------------------------------- filmed again with clouds and gas clouds (captures/film_15): the user's choice, called C2, D2 ...

def after_opening(v, seed8=None):
    """The world of 1F (or 1G, 1H) as it is at the end of the opening, for shots 8 and 13: v_8<v>.json and v_13<v>.json."""
    with Studio(quick=True) as f:
        tmp = Path(f.folder.name) / "dump.json"; f.dry = True; JOBS["1", v][0](f); f.dry = False; f.cmd(f"DUMP {tmp.as_posix()}"); d = json.loads(tmp.read_text(encoding="utf8"))
        takes.settle(d, NEW_WORLDS[v]["id"]); (SC / f"v_8{v}.json").write_text(json.dumps(d), encoding="utf8"); small(SC / f"v_8{v}.json")
        next(b for b in d["bodies"] if b["id"] == NEW_WORLDS[v]["id"]).update(life_timer=0, life_level=5); (SC / f"v_13{v}.json").write_text(json.dumps(d), encoding="utf8"); small(SC / f"v_13{v}.json")


def settlers(v):
    """8A with the world of 1F: the seed whose ship lands closest to 6.95 s, as in 8A2."""
    def take(f):
        w = dict(scene=f"v_8{v}.json", world=NEW_WORLDS[v]["id"])
        def seed(): found = {n: colonies(f, n, dry=True, **w).get("colony", 99) for n in range(1, 7)}; print(found); return min(found, key=lambda n: abs(found[n] - 6.95))
        colonies(f, times(f, w["scene"], "seed", seed), **w)
    JOBS["8", v] = take, None


settlers("F")
saved("K", "City world", target="Dune", load="v_13F.json", row="scenario_Desert_star", rate=1.5, widths=((0, 290), (.4, 200), (1.3, 60), (5.7, 48)), top=400, dialog=(2.3, (960, 24)), below=True)      # 13G4 with the world of 1F
saved("G2", "City world", target="Dune", load="v_14B.json", row="scenario_Desert_star", rate=1.5, widths=((0, 290), (.4, 200), (1.3, 60), (5.7, 48)), top=400, dialog=(2.3, (960, 24)))      # four scenarios in the menu
saved("G3", "City world", target="Dune", load="v_14B.json", row="scenario_Desert_star", rate=1.5, widths=((0, 290), (.4, 200), (1.3, 60), (5.7, 48)), top=400, dialog=(2.3, (960, 24)), below=True)      # the mouse does not cross the scenarios of the game, whose descriptions would show
AGAIN = {"1": "C", "2": "D", "3": "F", "4": "F", "5": "K", "6": "H", "7": "E", "8": "A", "9": "G", "10_hole": "E", "10_supernova": "E", "11": "A", "12": "A", "13": "G", "14": "D", "15": "H"}
for (clip, v), job_ in list(JOBS.items()):
    if AGAIN.get(clip, AGAIN.get(clip.split("_")[0])) == v and (v != "A" or clip in ("8", "11_orbit", "11_roche", "11_lagrange", "12")): JOBS[clip, v + "2"] = JOBS.get((clip, v + "2"), job_)
# ... and with the finished game (captures/film_15c), what shows a window of the interface: F3, K3, H3 ..., and the gas clouds (cut new4)
FINISHED = {"3": "F2", "4": "F2", "5": "K2", "6": "H2", "13": "G3", "15": "H2", "17": "C2", "16": "C"}
for (clip, v), job_ in list(JOBS.items()):
    if FINISHED.get(clip.split("_")[0]) == v: JOBS[clip, v[0] + str(int(v[1:] or 1) + 1)] = job_
JOBS["17", "C4"] = JOBS["17", "C3"]      # C3 with "Gems" instead of "Rubies" on the slider (captures/film_15d, cut new7)
for (clip, v), e in list(EMPHASIS.items()):
    if v == "H": EMPHASIS[clip, "H2"] = e | dict(card=(770, 806, 1.86) if clip[0] == "6" else (880, 950, 2.5)); EMPHASIS[clip, "H3"] = EMPHASIS[clip, "H2"]


# ----------------------------------------------------------------

# Gas giants seen from the side (captures/film_15e, cut new9): only what shows a giant large is filmed again; SAME keeps the takes of the other clips
for clips, old, new in ((("2_ice", "2_lava", "2_gold", "2_giant"), "D2", "D3"), (("6_ice", "6_sea", "6_giant"), "H3", "H4"), (("9",), "K2", "K3"), (("11_orbit", "11_roche", "11_lagrange"), "A2", "A3")):
    for c in clips:
        JOBS[c, new] = JOBS[c, old]
        if c in ("2_ice", "2_lava", "2_gold", "6_ice", "6_sea"): SAME[c, new] = old      # no giant in these
        if (c, old) in EMPHASIS: EMPHASIS[c, new] = EMPHASIS[c, old]


def build():
    """Radii come from the game, so that a new build needs nothing by hand."""
    with Studio(quick=True) as f:
        f.reset(); R = {}
        for n, (m, t) in STARS.items(): f.reset(); i = f.add(0, 0, 0, 0, m, "STAR"); f.step(1); R[n] = f.object(i)["radius"]
        (SC / "v_radii.json").write_text(json.dumps(R)); f.scene(SC / "opening.json"); r = f.object(DUNE)["radius"]; print("Dune", r, "in scenes15", scenes15.RADIUS)
    for b in BUILD: b()


def names(args):
    out = []
    for a in args:
        m = re.fullmatch(r"(\d+)([ab]?)((?:[A-Z]\d?)?)", a); found = [k for k in JOBS if f"{k[0]}_{k[1]}" == a or m and k[0].split("_")[0] == m[1] and m[3] in ("", k[1]) and (not m[2] or k[0].endswith("hole" if m[2] == "a" else "supernova"))]
        if not found: raise SystemExit(f"nothing called {a}")
        out += [k for k in found if k not in out]
    return out


def run(key, quick):
    f0, small = JOBS[key]
    with Studio(quick=quick, size=small if small and not quick else None) as f: f.version = key[1]; f0(f)


if __name__ == "__main__":
    args = sys.argv[1:]; quick = "--quick" in args; n = int(args.pop(args.index("-j") + 1)) if "-j" in args else 1; args = [a for a in args if not a.startswith("-")]
    if "--after" in sys.argv: after_opening(args[0][-1])      # --after 1F
    elif "--scenes" in sys.argv: build()
    elif "--list" in sys.argv: print(*sorted(f"{a}_{b}" for a, b in JOBS))
    elif n == 1:
        for k in names(args): run(k, quick)
    else:
        from concurrent.futures import ThreadPoolExecutor
        import threading; free, ready = [n], threading.Condition()      # n games at most: a clip with an info window, menu or layer needs two
        def one(k):
            need = min(n, 2 if k[0].split("_")[0] in ("3", "4", "5", "6", "11", "13", "15", "17") else 1)
            with ready:
                ready.wait_for(lambda: free[0] >= need); free[0] -= need
            try: film_one(k)
            finally:
                with ready: free[0] += need; ready.notify_all()
        def film_one(k):
            r = subprocess.run([sys.executable, __file__, "_".join(k)] + ["--quick"] * quick, capture_output=True, text=True, creationflags=NO_WINDOW); print("_".join(k), "ok" if r.returncode == 0 else "FAILED", *(r.stdout + r.stderr[-900:]).strip().split("\n")[-(4 if r.returncode == 0 else 14):], sep="\n   ", flush=True)
        with ThreadPoolExecutor(n) as pool: list(pool.map(one, names(args)))
