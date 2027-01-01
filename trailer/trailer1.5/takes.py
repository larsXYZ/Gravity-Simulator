"""The b-roll of the v1.5 trailer: the takes of each shot of todo/trailer-1.5.md, recorded in a hidden game.

    python trailer/trailer1.5/takes.py 1              films shot 1; several numbers, or clips such as 7_red; without any: all shots
    python trailer/trailer1.5/takes.py --quick 1      half the size, to try things out
    python trailer/trailer1.5/takes.py --measure [1]  for another build: measures PLAN again and prints it, to be put in below
    python trailer/trailer1.5/takes.py --prepare      writes the scene files that come out of the game itself (neighbours, earth_people, sol_alive, throw)
    set TRAILER_GAME=<folder>                  the build: <folder>/game (exe, dlls, resources, commit.txt) and <folder>/tests/sim.py

Every clip starts a game of its own and loads its own file from scenes/; everything else is in here, so filming it again with the
same build gives the same pictures (see trailer/trailer1.5/README.md). Films: trailer/trailer1.5/captures/broll15/raw/<clip>_take<n>.mkv, never overwritten, with a .json of what
it was made with (also in takes_log.json, in git) and a .frames.json with camera, bodies and mouse for the edit. Every take has 2 s
more than the shot at both ends, no header, and moves from its first picture. Times in the comments are seconds of the film.
"""
import sys
from recorder import *
import scenes15
from scenes15 import DUNE, FORMS, KINDS, LIGHTS

SC = HERE / "scenes"
xy = lambda o: (o["x"], o["y"])


# When things happen in the scenes (simulated time) and the seeds with which they happen at the right moment: python takes.py --measure
PLAN = {      # game 824d376
    "1": {"seed": 1, "hit": 1902, "fast": 190},
    "3": {"half": 4820, "shut": 9620},
    "4": {"boils": 420, "dry": 630, "brown": 1850, "dead": 3780, "melts": 9270},
    "5": {"hit": 226, "sea": 48326},
    "8": {"seed": 1},
    "9": {"SHEDDING": 591, "BREAKUP": 727, "boils": 527, "glows": 570},
    "10": {"SHEDDING": 331, "BREAKUP": 585, "death": 47790},
}


def between(a, b, k): return a["x"] * (1 - k) + b["x"] * k, a["y"] * (1 - k) + b["y"] * k


# ---------------------------------------------------------------- 1: the opening

def opening(f, seed, dry=False, scene="opening.json", world=DUNE, H=None, times=None, widths=None, spot=(.655, .5), lead=(.43, .44), follow=(.7, 3.3), turn=2.2, early=0.0, w0=4300, fast=None, after=((7.4, 14), (7.9, 45)), go=(7.85, 8.6)):
    """The camera follows an asteroid with life through the system until it hits the desert; then it stays with the world.
    times: (second, time before the hit); widths: of the picture; spot: place of the world; lead: of the asteroid, reached during follow; turn: s before the hit at which the camera starts to go from one to the other, early: s before the hit at which it is there. w0: width of the first picture; fast: simulated time per picture while life spreads; after: (second, time after the hit), go: seconds between which time speeds up to fast."""
    f.scene(SC / scene, 5, 1, seed=seed); f.play(6, 1); H = H or PLAN["1"]["hit"]; at = 6.7; seen = {}; state = dict(rate=1.0, land=0.0, tribe=None, city=None)
    a0, sun0 = f.object(9), f.object(0); fx0, fy0 = .33 + (a0["x"] - sun0["x"]) / w0, .46 + (a0["y"] - sun0["y"]) / w0 * 16 / 9
    # Fast through the system, slower as the asteroid just misses the moon (189 before the hit), slow motion at the impact, then years in seconds.
    step = clock([(0, 30)] + [(t, H - b) for t, b in times or [(2.6, 950), (3.5, 400), (4.0, 211), (4.7, 165), (5.1, 82), (5.8, 23)]] + [(at, H)] + [(t, H + d) for t, d in after])
    widths = widths or [(0, w0), (.8, 4000), (1.4, 3300), (2.6, 420), (3.3, 11), (3.8, 7), (4.4, 21), (5.1, 42), (5.8, 45), (at, 41), (9.7, 39.5), (17.7, 34)]
    want = [(8.6, .02), (9.4, .5), (10.4, 1.5), (11.1, 2.15), (11.5, 2.4)]

    def frame(t, o):
        d = o[world]; land = d["life"]["land"]; level = d["life_level"]
        if o[9]: seen.update(x=o[9]["x"], y=o[9]["y"], xv=o[9]["xv"], yv=o[9]["yv"])
        else: f.mark("impact")
        for n in (4, 5, 6):
            if level >= n: f.mark(f"level {n}")
        if land > .25: f.mark("green")
        if state["tribe"] is None and level >= 4: state["tribe"] = t
        if state["city"] is None and level >= 5: state["city"] = t
        # Life follows the wanted curve: the rate of the last picture times what it was short of.
        if t < 7.8: rate = 0.0
        elif state["tribe"] is not None: rate = 3.0 if level < 5 and t > state["tribe"] + .4 else 0.0    # camps, a moment later cities, and no stations yet
        elif land < .005: rate = 10.0
        else:
            goal = path(min(t + .25, 12.6), want); need = (goal - land) / .25; got = (land - state["land"]) * FPS
            rate = 10.0 if got <= 1e-7 else state["rate"] * min(1.25, max(.8, need / got)) if need > 0 else state["rate"] * .8
        state["rate"] = rate = min(10.0, max(0.0, rate)); state["land"] = land; f.cmd(f"SET life_rate {rate:.4f}")
        ts = step(t) if t < go[0] else ramp(t, *go, step(go[0] - .05), fast or PLAN["1"]["fast"])
        if state["city"] is not None: ts = ramp(t, state["city"], state["city"] + .35, ts, 2)
        w = path(t, widths, log=True)
        k, near = ease((t - follow[0]) / (follow[1] - follow[0])), ease((t - at + turn) / (turn - early))
        fx, fy = fx0 * (1 - k) + lead[0] * k, fy0 * (1 - k) + lead[1] * k

        def camera(o):
            planet = f.at(xy(o[world]), w, *spot)
            if near >= 1 or not o[9]: return planet
            seed = f.at(xy(o[9]), w, fx, fy); return seed[0] * (1 - near) + planet[0] * near, seed[1] * (1 - near) + planet[1] * near, w
        return updates(ts), camera
    return f.film("shot01", 18, frame, [world, 9], dry=dry)


def take1(f): opening(f, PLAN["1"]["seed"])


def measure1(f):
    """The first people come at a random moment: the seed whose cities come on closest to 12.1 s, a moment after the camps."""
    f.scene(SC / "opening.json", 2, 0); PLAN["1"] = dict(hit=f.survey(2, 9, {"hit": lambda o: o is None})["hit"], fast=190); best = None; good = 12.1
    for seed in range(1, 21):
        m = opening(f, seed, dry=True)
        if "level 5" not in m: continue
        score = abs(m["level 5"] - good) + 2 * max(0, .4 - m["level 5"] + m["level 4"]) + 2 * max(0, 17 - m.get("level 6", 99)); print("1: seed", seed, m, flush=True)
        if best is None or score < best[0]: best = score, seed
        if score < .2: break
    return PLAN["1"] | dict(seed=best[1])


# ---------------------------------------------------------------- 2-5: planets

# Where each world stands (fx, fy) and the visible width at the start and end; the lower left stays dark for the header.
STAND = {"sea": (.76, .40, 28, 24), "ice": (.62, .30, 31, 26), "lava": (.62, .47, 34, 29), "gold": (.37, .23, 40, 34), "ruby": (.37, .23, 40, 34), "giant": (.72, .36, 100, 84)}


def still(f, name, id, stand, seconds, step=10, **k):
    """A world held at one place of the picture while the camera slowly closes in; step may be a function of the time."""
    fx, fy, a, b = stand
    f.film(name, seconds, lambda t, o: (updates(step(t) if callable(step) else step), lambda o: f.at(xy(o[id]), drift(t, seconds, a, b), fx, fy)), [id], **k)


def kind(name, id):
    def take(f): f.scene(SC / f"kind_{name}.json", 10); f.play(20, 2); still(f, f"shot02_{name}", id, STAND[name], 5, 5)
    return take


def measured(f, scene, step, id, tests):
    """When things happen in a scene."""
    f.scene(SC / scene, step); return f.survey(step, id, tests)


def until(f, T):
    """Plays on to the simulated time T, drawn, in steps of at most 20."""
    n = max(1, math.ceil(T / 20)); f.cmd(f"SET timestep {T / n}"); f.play(n, 1)


def measure3(f): return measured(f, "freezing.json", 20, 27, {"half": lambda o: o["sea"]["frozen"] > .52, "shut": lambda o: o["sea"]["frozen"] > .96})


def take3(f):
    a, b = PLAN["3"]["half"], PLAN["3"]["shut"]; f.scene(SC / "freezing.json", 20)
    c = [(0, .55 * a), (2, .75 * a), (8.5, b), (11, b + .45 * (b - a))]; until(f, c[0][1]); still(f, "shot03", 27, (.655, .47, 38, 30), 11, clock(c))


def measure4(f):
    wet = lambda o: o["sea"]["cover"] * (1 - o["sea"]["vapour"]); f.scene(SC / "melting.json", 10, 0)
    return f.survey(10, 27, {"boils": lambda o: o["temp"] > 355, "dry": lambda o: wet(o) < .02, "brown": lambda o: o["life"]["land"] < 1.5, "dead": lambda o: o["life"]["land"] < .25, "melts": lambda o: o["temp"] > 1330})


def take4(f):
    """The sea goes and leaves sand, the green dies, the ground melts. Life rate 0: its colour stays that of its old star."""
    T = PLAN["4"]; f.scene(SC / "melting.json", 10, 0)
    c = [(0, .6 * T["boils"]), (2, T["boils"]), (3.9, T["dry"]), (5.7, T["brown"]), (7, T["dead"]), (9, T["melts"]), (11, 1.2 * T["melts"])]; until(f, c[0][1]); still(f, "shot04", 27, (.73, .40, 29, 23), 11, clock(c))


def take4b(f):
    """A mild loss: the sea dries up, life waits (life rate 0) and then grows over the sand (life rate up to 5.5)."""
    f.scene(SC / "drying.json", 20, 0); step = clock([(0, 300), (2, 3000), (6, 19000), (9.5, 28000), (11, 31000)]); until(f, 300)
    def frame(t, o):
        f.cmd(f"SET life_rate {ramp(t, 5.8, 7.6, 0, 5.5) if t < 9.3 else 0:.4f}"); return updates(step(t)), lambda o: f.at(xy(o[27]), drift(t, 11, 31, 25.5), .64, .46)
    f.film("shot04b", 11, frame, [27])


INFO = dict(widget="object_info", scale=1.95, corner=(110, 300))


def info(p, scene, id, step):
    """Opens the info window on a body in the small game."""
    p.scene(SC / scene, step, gui=1); p.frame("tmp", id, 60, fx=.7); p.select(id); p.move(700, 60)


def measure5(f):
    T = measured(f, "strike.json", 2, 44, {"hit": lambda o: o["temp"] > 500})["hit"]; f.step(20); return dict(hit=T, sea=T + 40 + f.survey(5, 44, {"sea": lambda o: o["temp"] < 330})["sea"])


def take5(f):
    T, cool = PLAN["5"]["hit"], PLAN["5"]["sea"]; f.scene(SC / "strike.json", 2)
    c = [(0, .25 * T), (3.1, T), (3.8, T + 40), (4.8, T + .11 * cool), (7.2, cool), (10, 1.3 * cool)]; step = clock(c)
    with Panel(**INFO) as p:
        info(p, "strike.json", 44, 2)
        for g in (f, p): until(g, c[0][1])
        f.film("shot05", 10, lambda t, o: (updates(step(t)), lambda o: f.at(xy(o[44]), path(t, [(0, 70), (3.1, 50), (4.5, 44), (10, 34)], log=True), .70, .50)), [44], over=p.lay(f))


# ---------------------------------------------------------------- 6-8: life

def place(name, id, stand):
    def take(f):
        with Panel(**INFO) as p:
            f.scene(SC / "places.json", 10); info(p, "places.json", id, 10)
            for g in (f, p): g.play(20, 2)
            still(f, f"shot06_{name}", id, stand, 6.5, 10, over=p.lay(f))
    return take


def light(name, stand):
    """One second each at most, so 4.75 s with the 2 s at both ends."""
    def take(f): f.scene(SC / f"sun_{name}.json", 1); f.play(40, 1); still(f, f"shot07_{name}", 35, stand, 4.75, 1)
    return take


def colonies(f, seed, dry=False, scene="neighbours.json", world=DUNE):
    """The people of the opening, with a moon close by that nobody lives on yet."""
    def frame(t, o):
        if o[5]["life_level"] > 0: f.mark("colony")
        k = ramp(t, .5, 7, 0, 1); w = path(t, [(0, 46), (1, 54), (3.2, 88), (5.5, 114), (9, 118), (12, 122)], log=True)
        # From the planet alone to the middle of the two
        return updates(2.4), lambda o: f.at(between(o[world], o[5], .5 * k), w, .66 - .10 * k, .52)
    f.scene(SC / scene, 2, 4, seed=seed); f.play(4, 1); return f.film("shot08", 12, frame, [world, 5], dry=dry)


def take8(f): colonies(f, PLAN["8"]["seed"])


def measure8(f):
    """The seed whose ship lands closest to 7.5 s."""
    found = {seed: colonies(f, seed, dry=True).get("colony", 99) for seed in range(1, 11)}; print("8:", found); return dict(seed=min(found, key=lambda k: abs(found[k] - 7.5)))


# ---------------------------------------------------------------- 9, 10: destruction, in slow motion

def happened(f, kind):
    return next((e["iteration"] for e in f.history() if e["kind"] == kind), None)


def events(f, scene, step, kinds, limit=6000):
    """Simulated times of the first event of each kind."""
    f.scene(SC / scene, step); i0 = f.metrics()["iteration"]
    for _ in range(limit // 20):
        f.cmd("STEP 20"); found = {k: happened(f, k) for k in kinds}
        if all(found.values()): break
    return {k: (v - i0) * step for k, v in found.items()}


def measure9(f): return events(f, "tides.json", 1, ("SHEDDING", "BREAKUP")) | measured(f, "tides.json", 1, 27, {"boils": lambda o: o["temp"] > 373, "glows": lambda o: o["temp"] > 800})


def take9(f):
    T = PLAN["9"]; f.scene(SC / "tides.json", 1); a, b = T["SHEDDING"], T["BREAKUP"]
    sea = T["boils"]      # slowest while the sea goes and its floor lies bare, then again when the world is torn
    c = [(0, sea - 75), (2, sea - 20), (3.4, sea - 2), (4.2, sea + 12), (5.3, T["glows"]), (6, a + 20), (7.8, b), (9.2, b + 50), (10.5, b + 130), (12, b + 250)]; step = clock(c); until(f, c[0][1]); ghost = {}

    def frame(t, o):
        dt = step(t); g = o[7]
        if o[27] and o[27]["mass"] > 40: ghost.update(p=[o[27][c] - g[c] for c in "xy"], v=[o[27][c + "v"] - g[c + "v"] for c in "xy"])
        else:      # torn: the camera goes on along the path the world would have taken
            f.mark("torn")
            for _ in range(4):
                r = math.hypot(*ghost["p"]); q = -G * (g["mass"] + 60) / r ** 3
                ghost["v"] = [v + q * p * dt / 4 for v, p in zip(ghost["v"], ghost["p"])]; ghost["p"] = [p + v * dt / 4 for v, p in zip(ghost["v"], ghost["p"])]
        k = path(t, [(0, .70), (3, .92), (8.3, .95), (10.5, .60), (12, .42)]); w = path(t, [(0, 135), (2.5, 78), (5.5, 71), (7.6, 70), (9.2, 104), (10.6, 205), (12, 290)], log=True); fx = path(t, [(0, .55), (4, .60), (12, .56)]); fy = path(t, [(0, .5), (8.5, .5), (10.5, .40), (12, .36)])
        def camera(o):
            p = [o[27][c] - o[7][c] for c in "xy"] if o[27] and o[27]["mass"] > 40 else ghost["p"]
            return f.at((o[7]["x"] + k * p[0], o[7]["y"] + k * p[1]), w, fx, fy)
        return updates(dt), camera
    f.film("shot09", 12, frame, [7, 27])


def measure10(f):
    T = events(f, "hole.json", 1, ("SHEDDING", "BREAKUP")); f.scene(SC / "supernova.json", 10)
    return T | f.survey(10, 0, {"death": lambda o: o is None or o["type"] != "STAR"})


def hole(f):
    b = PLAN["10"]["BREAKUP"]; f.scene(SC / "hole.json", 1)
    step = clock([(0, b - 90), (2, b - 5), (3, b + 90), (6, b + 340), (8, b + 368)]); until(f, b - 90)      # after b + 370 the pieces collide: a tangle of thin rings
    f.film("shot10_hole", 8, lambda t, o: (updates(step(t)), lambda o: f.at(xy(o[1]), path(t, [(0, 900), (3, 780), (6, 640), (8, 600)], log=True), path(t, [(0, .30), (8, .43)]), path(t, [(0, .62), (5, .47), (8, .46)]))), [1])


def supernova(f):
    """3 s of the living star, then the flash."""
    f.scene(SC / "supernova.json", 10); n = round(PLAN["10"]["death"] / 10) - 3 * FPS; f.step(n - 30); f.play(30, 1)
    f.film("shot10_supernova", 7, lambda t, o: (10, f.at((0, 0), path(t, [(0, 1500), (3, 1250), (5, 2300), (7, 2600)], log=True), .5, .5)), [0])


# ---------------------------------------------------------------- 11-13: your own systems

def layer(name, stand, size=(640, 360)):
    """The same 10 s once for each layer, update for update the same motion, so the edit can change the layer on any beat."""
    def take(f):
        with Drawing(name, 27, size) as g:
            g.scene(SC / "layers.json", 2, gui=1); g.frame("tmp", 27, 60); g.select(27); g.cmd("SET gui 0"); f.scene(SC / "layers.json", 2)
            for x in (f, g): x.play(60, 1)
            still(f, f"shot11_{name}", 7, stand, 10, 1.7, over=g.over(f, 7))
    return take


def hand(t, points):
    """The mouse between (second, x, y) points, softly from one to the next."""
    if t <= points[0][0]: return points[0][1:]
    for (t0, *a), (t1, *b) in zip(points, points[1:]):
        if t < t1: k = ease((t - t0) / (t1 - t0)); return tuple(p + (q - p) * k for p, q in zip(a, b))
    return points[-1][1:]


def take12(f):
    k = f.width / 1920; f.scene(SC / "throw.json", 10, seed=5); f.cmd("SET layer_trails 1"); f.cmd("CAM TO 0 0 3700 0"); f.cmd("SET gui 1"); f.ui_set("tools", "Generate system (H)"); f.cmd("SET gui 0"); f.play(700, 5)
    a, b, c = (300 * k, 880 * k), (400 * k, 790 * k), (610 * k, 790 * k); points = [(0, *a), (.6, *b), (.75, *b), (1.45, *c), (1.55, *c), (2.6, c[0] - 260, c[1] + 55), (8, c[0] - 290, c[1] + 90)]      # the speed goes by the pixels of the pull, at any window size
    def frame(t, o):
        n = round(t * FPS); f.point(*hand(t, points))
        if n == round(.65 * FPS): f.press(); f.down = True
        if n == round(1.5 * FPS): f.cmd("KEYDOWN LCTRL"); f.held["LCTRL"] = "KEYUP LCTRL"; f.mark("ctrl")
        if n == round(2.65 * FPS): f.release(); f.down = False; f.cmd(f.held.pop("LCTRL")); f.mark("thrown")
        return updates(path(t, [(0, 8), (2.6, 8), (3.8, 75), (8, 90)])), (0, 0, drift(t, 8, 3700, 3400))
    f.film("shot12", 8, frame)


def take13(f):
    """The menu of a second game is laid over the picture enlarged; when Sol is clicked there, it is loaded here,
    as it is once life has grown on Earth (sol_alive.json)."""
    with Panel("scenarios", 2.4, (1210, 480), (760, 700)) as p:
        for n, title in (("layers", "Giant and moon"), ("tides", "Too close"), ("opening", "Desert star")): p.load(SC / f"{n}.json"); p.flush(); p.cmd(f"SCENARIO SAVE {title}")
        p.scene(SC / "ringed.json", 4, gui=1); p.ui_click("scenario_button"); p.flush(); sol = p.place("scenario_sol"); own = p.place("scenario_Desert_star") if "scenario_Desert_star" in p.ui() else (sol[0], sol[1] + 100)
        f.scene(SC / "ringed.json", 4); f.play(60, 1); lay = p.lay(f); click = 3.3; state = {}
        points = [(0, own[0] + 60, own[1] + 130), (1.4, own[0] - 60, own[1]), (1.9, own[0] - 70, own[1]), (2.9, sol[0] - 90, sol[1] + 4), (9, sol[0] - 90, sol[1] + 4)]
        def over(a, t):
            if t >= click: return a
            u = p.ui()["scenarios"]; x, y = f.hand; p.move(u["x"] + (x - p.corner[0]) / p.scale, u["y"] + (y - p.corner[1]) / p.scale); return lay(a, t)
        def frame(t, o):
            f.hand = hand(t, points); f.mouse = f.hand if t < click + .1 else None; f.down = click - .08 < t < click + .05
            if t >= click and not state:
                f.mark("click"); f.load(SC / "sol_alive.json"); f.used.append(SC / "sol_alive.json"); f.batch(["PAUSE", "SET gui 0", "SET layer_roche 0", "SET layer_trails 0", "CAM STOP"]); f.flush(); state.update({b["name"]: b["id"] for b in f.objects()})
            if t < click: return updates(4), lambda o: f.at(xy(f.object(7)), drift(t, click, 330, 300), .36, .46)
            def camera(_):
                e = f.object(state["Earth"]); return f.at(xy(e), path(t, [(click, 290), (click + .4, 200), (click + 1.4, 42), (9, 31)], log=True), ramp(t, click - .4, click + 1.5, .56, .66), .48)
            return updates(20), camera
        f.film("shot13", 9, frame, over=over)


def take14(f):
    """Earth of Sol with the lights of its people."""
    f.scene(SC / "earth_people.json", 1.5, 0, seed=3); e = {b["name"]: b["id"] for b in f.objects()}["Earth"]; f.play(12, 1); still(f, "shot14", e, (.68, .50, 33, 28), 10, 1.5)


# ---------------------------------------------------------------- 15: forms of life

FORM_STAND = {"methane": (.66, .42, 33, 28), "sulphur": (.76, .38, 28, 24), "gold": (.62, .32, 31, 26), "ruby": (.70, .46, 35, 29)}


def form(name, id):
    """One second each, 5 s with the 2 s at both ends. On the ruby world life spreads during the clip."""
    def take(f):
        spreads = name == "ruby"; f.scene(SC / f"form_{name}.json", 5, 0); f.play(20, 1)
        def step(t):
            if spreads: f.cmd(f"SET life_rate {ramp(t, 1.3, 2.0, 0, 6):.4f}")
            return 45 if spreads else 5
        still(f, f"shot15_{name}", id, FORM_STAND[name], 5, step)
    return take


# ---------------------------------------------------------------- scene files that come out of the game itself

def settle(scene, world):
    """The end of shot 1 as the start of shot 8: an empty moon close to the world, whose people have stations."""
    by = {b["id"]: b for b in scene["bodies"]}; d, m = by[world], by[5]; scene["particles"] = []
    a = .30 * 2 * math.pi; v = math.sqrt(G * (d["mass"] + m["mass"]) / 62)
    m.update(x=d["x"] + 62 * math.cos(a), y=d["y"] + 62 * math.sin(a), xv=d["xv"] + v * math.sin(a), yv=d["yv"] - v * math.cos(a), life_level=0)
    for k in [k for k in m if k.startswith("civ_") or k in ("life_biomass", "life_timer", "life_settled")]: del m[k]
    d.update(life_level=6, life_timer=12500 - 400)      # their next ship leaves after about 2 s


def prepare(f):
    """neighbours.json: the end of shot 1, with an empty moon close by. earth_people.json: Sol grown until Earth has cities.
    throw.json: the system that is hit in shot 12, made with the tool Generate system. sol.json: the scenario of the game."""
    dump = lambda p: f.cmd(f"DUMP {p.as_posix()}"); read = lambda p: json.loads(p.read_text(encoding="utf8")); tmp = Path(f.folder.name) / "dump.json"
    def write(name, scene):
        for b in scene["bodies"]:
            if b["name"] == "Earth": b.update(civ_r=92, civ_g=92, civ_b=114)      # its people tint the land: keep it green
        (SC / name).write_text(json.dumps(scene), encoding="utf8"); small(SC / name)
    opening(f, PLAN["1"]["seed"], dry=True); dump(tmp); scene = read(tmp); settle(scene, DUNE); write("neighbours.json", scene)

    (SC / "sol.json").write_bytes((Path(os.environ["GRAVITY_EXE"]).parent / "resources" / "scenarios" / "sol.json").read_bytes())
    f.scene(SC / "sol.json", 50, 10, seed=3); f.batch(["SET layer_roche 0", "SET layer_trails 0"]); e = {b["name"]: b["id"] for b in f.objects()}["Earth"]
    f.until(e, lambda o: o["life"]["land"] > 2.1, limit=20000, chunk=2); print("alive", f.object(e)["life_level"], f.metrics()["time"]); dump(tmp); write("sol_alive.json", read(tmp))
    f.until(e, lambda o: o["life_level"] >= 5, limit=20000, chunk=2); f.cmd("SET life_rate 0"); dump(tmp); scene = read(tmp); scene["particles"] = []; write("earth_people.json", scene)

    f.reset(seed=5, timestep=10); f.cmd("CAM TO 0 0 4600 0"); f.ui_set("tools", "Generate system (H)"); W = f.world_to_window
    f.drag(*W(620, -150), *W(1500, -150)); f.flush(); f.cmd("SET gui 0"); dump(tmp); write("throw.json", read(tmp))


def measure(only=()):
    for shot, m in (("1", measure1), ("3", measure3), ("4", measure4), ("5", measure5), ("8", measure8), ("9", measure9), ("10", measure10)):
        if only and shot not in only: continue
        with Studio(quick=True) as f: PLAN[shot] = m(f)
        print(f'    "{shot}": {PLAN[shot]},', flush=True)


CLIPS = {"1": take1, **{f"2_{name}": kind(name, id) for name, *_, id in KINDS if name in STAND}, "3": take3, "4": take4, "4b": take4b, "5": take5,
         "6_ice": place("ice", 27, (.69, .50, 34, 29)), "6_sea": place("sea", 21, (.76, .36, 27, 23)), "6_giant": place("giant", 12, (.78, .60, 48, 41)),
         "7_purple": light("purple", (.66, .56, 98, 84)), "7_olive": light("olive", (.66, .56, 98, 84)), "7_green": light("green", (.66, .56, 92, 80)), "7_red": light("red", (.66, .56, 92, 80)),
         "8": take8, "9": take9, "10_hole": hole, "10_supernova": supernova,
         "11_orbit": layer("orbit", (.47, .52, 390, 340)), "11_roche": layer("roche", (.44, .50, 285, 250), (960, 540)), "11_lagrange": layer("lagrange", (.52, .50, 500, 462)),
         "12": take12, "13": take13, "14": take14,
         **{f"15_{name}": form(name, id) for name, *_, id in FORMS}}

# Lines, crosses and small words have a fixed size in pixels: this is filmed in a smaller window and enlarged 1.5 times.
SMALL = ("12",)

if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]; quick = "--quick" in sys.argv
    if "--measure" in sys.argv: measure(args)
    elif "--prepare" in sys.argv:
        with Studio(quick=True) as f: prepare(f)
    else:
        for name in [c for a in args for c in CLIPS if c == a or c.split("_")[0] == a] if args else CLIPS:
            with Studio(quick=quick, size=(1280, 720) if name in SMALL and not quick else None) as f: CLIPS[name](f)
