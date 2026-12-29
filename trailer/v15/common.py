"""Helpers for the v1.5 trailer scenes: hidden games, bodies by hand, framing on the golden section."""
import json, math, os, random, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
RAW = HERE.parent / "captures" / "storyboard15" / "raw"
# A game that works on its own (exe, dlls, resources) and the tests/sim.py that belongs to it.
GAME = Path(os.environ.get("TRAILER_GAME", "C:/Users/thehu/AppData/Local/Temp/claude/s/688122020586/scratchpad/storyboard"))
os.environ.setdefault("GRAVITY_EXE", str(GAME / "game" / "Gravity-Simulator.exe"))
sys.path.insert(0, str(GAME / "tests"))
from sim import Sim, G  # noqa: E402

PHI = (1 + math.sqrt(5)) / 2
LO, HI = 1 / PHI ** 2, 1 / PHI

DESERT = "rock=78 iron=21 water=0.55 isotopes=0.12 n2=45 co2=30 core=3000"
MOON = "rock=80 iron=20 core=900"
EARTH = "rock=64.4 iron=30 water=5 isotopes=0.25 n2=78 co2=7 o2=21 core=5500"
LIVING = EARTH + " life_ground=0.9 life_ocean=2.9 life_land=2.8"


def polar(r, a): return r * math.cos(a), r * math.sin(a)


def parse(made):
    """The words of COMPOSE as the fields of a scene file."""
    kv = {k: float(v) for k, v in (w.split("=") for w in made.split())}
    parts = {k: kv.pop(k) for k in ("rock", "iron", "water", "carbon", "gas", "gold", "gems", "isotopes", "methane", "sulphur") if k in kv}
    out = {"made_" + k: v / sum(parts.values()) for k, v in parts.items()}
    airs = {k: kv.pop(k) for k in ("n2", "co2", "o2", "ch4", "h2") if k in kv}
    out.update({"air_" + k: v for k, v in airs.items()}); out["atmo_cur"] = out["atmo_pot"] = sum(airs.values())
    out.update(kv); out.setdefault("core", 2500.0); out.setdefault("luck", 0.5)
    return out


def small(p):
    """Writes a scene file as short as it can be without a visible difference: dust with few digits, no spaces."""
    d = json.loads(Path(p).read_text(encoding="utf8")); few = dict(x=2, y=2, xv=5, yv=5, size=2, temp=0)
    d["particles"] = [{k: round(v, few[k]) if k in few else v for k, v in q.items()} for q in d["particles"]]
    Path(p).write_text(json.dumps(d, separators=(",", ":")), encoding="utf8", newline="\n")


class Scene:
    def __init__(s): s.bodies, s.dust = [], []

    def add(s, name, kind, mass, pos, vel, temp, made=None, id=None, **kw):
        b = dict(id=len(s.bodies) if id is None else id, name=name, type=kind, subtype="NONE", x=pos[0], y=pos[1], xv=vel[0], yv=vel[1], mass=mass, temp=temp)
        if kind == "STAR": b["fuel"] = mass * 100
        if made: b.update(parse(made))
        b.update(kw); s.bodies.append(b); return b

    def orbit(s, c, name, kind, mass, r, a, temp, made=None, inside=None, ccw=1, **kw):
        """On a circle around body c (angle in turns, y down)."""
        a *= 2 * math.pi; v = math.sqrt(G * ((inside or c["mass"]) + mass) / r) * ccw; x, y = polar(r, a)
        return s.add(name, kind, mass, (c["x"] + x, c["y"] + y), (c["xv"] - v * math.sin(a), c["yv"] + v * math.cos(a)), temp, made, **kw)

    def moon(s, c, name, kind, mass, r, a, temp, made=None, ccw=1, **kw):
        """Like orbit, but the common centre keeps the motion the planet had."""
        m = s.orbit(c, name, kind, mass, r, a, temp, made, ccw=ccw, **kw); part = mass / (mass + c["mass"])
        dv = [(m[k] - c[k]) * part for k in ("x", "y", "xv", "yv")]
        for b in (c, m):
            for k, d in zip(("x", "y", "xv", "yv"), dv): b[k] -= d
        return m

    def rest(s):
        """Take out the drift of everything together."""
        total = sum(b["mass"] for b in s.bodies)
        for v in ("xv", "yv"):
            d = sum(b["mass"] * b[v] for b in s.bodies) / total
            for b in s.bodies + s.dust: b[v] -= d

    def ring(s, c, r0, r1, n, size=1.0, temp=300.0, even=False, ccw=1):
        dice = random.Random(7)
        for i in range(n):
            r = math.sqrt(r0 * r0 + (r1 * r1 - r0 * r0) * (i + .5) / n) if even else r0 + (r1 - r0) * (dice.random() + dice.random()) / 2; a = i * 2 * math.pi * LO if even else dice.random() * 2 * math.pi; v = math.sqrt(G * c["mass"] / r) * ccw; x, y = polar(r, a)
            s.dust.append(dict(x=c["x"] + x, y=c["y"] + y, xv=c["xv"] - v * math.sin(a), yv=c["yv"] + v * math.cos(a), size=size, temp=temp, remove_at=2e7, ice=1))

    def save(s, name, layers=(), **cfg):
        c = dict(paused=1, gravity_enabled=1, heat_enabled=1, show_gui=0, bloom_enabled=1, autobound=0, viz_density=85, timestep=10, fuel_burn_rate=0.0,
                 life_rate=1.0, rng_seed=1618, temperature_unit=1, max_particles=15000)
        c.update({"layer_" + k: int(k in layers) for k in ("gravity", "temperature", "gravity_vectors", "life", "trails", "habitability", "orbit", "roche", "lagrange")}); c.update(cfg)
        p = HERE / "scenes" / f"{name}.json"; p.parent.mkdir(exist_ok=True)
        p.write_text(json.dumps({"format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0, "config": c,
                                 "camera": dict(cx=0, cy=0, w=3200, h=1800), "bodies": s.bodies, "particles": s.dust}), encoding="utf8"); small(p)
        return p


class Film(Sim):
    def __init__(s, w=1920, h=1080, **k): super().__init__(w, h, **k)

    def scene(s, path, ts=10, rate=1, gui=0, seed=None):
        s.load(path); s.batch([f"SET timestep {ts}", f"SET life_rate {rate}", f"SET gui {gui}"] + ([f"SEED {seed}"] if seed else [])); s.flush()

    def frame(s, name, id=None, w=None, fx=HI, fy=0.5, at=None, wait=2, crop=None):
        """Body `id` (or the point `at`) at screen fraction fx, fy with visible width w, then a picture."""
        s.batch(["PAUSE", "CAM STOP"])
        if w:
            if at is None: o = s.object(id); at = (o["x"], o["y"])
            s.cmd(f"CAM TO {at[0] + (.5 - fx) * w} {at[1] + (.5 - fy) * w * s.height / s.width} {w} 0")
        for _ in range(wait): s.flush()
        path = s.shot(RAW / f"{name}.png")
        if crop:  # as in the edit of 1.4: a panel is read in a part of the window
            from PIL import Image
            x, y, cw = crop; Image.open(path).convert("RGB").crop((x, y, x + cw, y + cw * 9 // 16)).resize((1920, 1080), Image.LANCZOS).save(path)
        return path

    def until(s, id, test, limit=4000, chunk=2):
        """Plays on until test(object) is true; returns the updates it took."""
        for n in range(0, limit, chunk):
            if test(s.object(id)): return n
            s.cmd(f"STEP {chunk}")
        raise RuntimeError(f"not reached: {s.object(id)}")


def sheet(names, out, cols=3, width=640):
    """Pictures side by side, to look at."""
    from PIL import Image, ImageDraw
    ims = [Image.open(RAW / f"{n}.png").convert("RGB") for n in names]; h = width * 9 // 16
    im = Image.new("RGB", (cols * width, -(-len(ims) // cols) * h))
    for i, a in enumerate(ims):
        a = a.resize((width, h)); ImageDraw.Draw(a).text((6, 6), names[i], fill=(255, 220, 0)); im.paste(a, (i % cols * width, i // cols * h))
    im.save(out); return out
