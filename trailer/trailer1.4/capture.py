"""Fullscreen 1920x1080@60 capture of the golden scenes (takes over mouse and keyboard).

    python trailer/trailer1.4/capture.py                 all takes
    python trailer/trailer1.4/capture.py flower menu     selected takes
Raw lossless takes go to trailer/captures/raw; run encode.py afterwards.
"""
import ctypes, json, sys, time, traceback
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d

PORT, HWND = 5740, 0
c = lambda s: d.cmd(s, port=PORT)
LOG = {}


def fg():
    if not d.ensure_focus(HWND):
        raise RuntimeError("game lost focus; take aborted")


def notches(n):
    """Wheel notches before LOAD: LOAD sets the view, the wheel zoom sets line and ship thickness."""
    fg(); d.move_to(960, 540, steps=1)
    for _ in range(abs(n)):
        d._send(d._mouse_input(0, 0, ctypes.c_uint32((120 if n > 0 else -120) & 0xFFFFFFFF).value, d.MOUSEEVENTF_WHEEL)); time.sleep(.03)
    time.sleep(.15)


def prepare(scene, ts, wheel=0, seed=1618):
    fg(); c("SET system_insight 0"); c("RESET"); c("SET paused 1"); c(f"SEED {seed}"); time.sleep(.25)
    if wheel: notches(wheel)
    if scene:
        r = d.load_scenario(f"trailer/trailer1.4/scenes/{scene}.json", PORT)
        if not r.startswith("OK"): raise RuntimeError(f"{scene}: {r}")
    c(f"SET timestep {ts}"); c("SET paused 1"); d.move_to(1919, 700, steps=1); time.sleep(.5)


def record(name, action, mouse=False):
    rec = d.Recorder(d.RAW_DIR / f"{name}.mkv")
    if mouse: rec.cmd = [x.replace("draw_mouse=0", "draw_mouse=1") for x in rec.cmd]
    i0 = d.get_state(PORT)["iteration"]; rec.start(); t0 = time.time()
    try: action()
    finally: wall = rec.stop()
    s = d.get_state(PORT)
    ids = [int(i) for i in c("LIST").split()]
    stray = [i for i in ids if (o := d.get_object(i, PORT)) and o["mass"] < 1.5]     # clicks during a take add mass-1 planets
    if stray and not name.startswith("generate"): print("WARNING stray planets, redo:", name, stray, flush=True)
    LOG[name] = dict(seconds=round(wall, 1), sim_fps=round((s["iteration"] - i0) / (time.time() - t0), 1), bodies=s["count"], events=c("EVENTS")[:500])
    print(name, LOG[name], flush=True)


def simple(scene, ts, secs, hold=.8, wheel=0, at=(), name=None, before=(), lead=0):
    prepare(scene, ts, wheel)
    for k in before: c(k)
    if before: time.sleep(.3)
    if lead:                                        # recording starts with everything already moving
        c("SET paused 0"); t0 = time.time()
        while at and at[0][0] <= lead: time.sleep(max(0, t0 + at[0][0] - time.time())); c(at[0][1]); at = at[1:]
        time.sleep(max(0, t0 + lead - time.time()))
    def act():
        nonlocal t0
        if not lead: time.sleep(hold); c("SET paused 0"); t0 = time.time()
        for t, k in at:
            time.sleep(max(0, t0 + t - time.time())); c(k)
        time.sleep(max(0, t0 + secs - time.time()))
    record(name or scene, act)


def screen(cam, x, y):
    return (x - cam["cx"]) / cam["w"] * 1920 + 960, (y - cam["cy"]) / cam["h"] * 1080 + 540


def cam(scene):
    return json.loads((Path(__file__).parent / "scenes" / f"{scene}.json").read_text())["camera"]


def ship_tool():
    c("SET gui 1"); time.sleep(.2); fg(); d.key_tap("S"); time.sleep(.2); c("SET gui 0"); time.sleep(.2)


def landing():
    prepare("landing", 4); ship_tool()
    def act():
        time.sleep(.6); c("SET paused 0"); time.sleep(1.2)
        m, g = d.get_object(1, PORT), d.get_object(0, PORT)
        # Spawn the ship ahead of the moon on its orbit, so the moon sweeps in and picks it up.
        import math
        a = math.atan2(m["y"] - g["y"], m["x"] - g["x"]) + 0.42; r = math.hypot(m["x"] - g["x"], m["y"] - g["y"])
        fg(); d.click(*screen(cam("landing"), g["x"] + r * math.cos(a), g["y"] + r * math.sin(a)))
        d.move_to(1919, 1079, steps=1); time.sleep(13)
    record("landing", act)


def shield():
    prepare("shield", 2); ship_tool()
    def act():
        time.sleep(.5); fg(); d.click(*screen(cam("shield"), 0, 0)); d.move_to(1919, 1079, steps=1)
        time.sleep(.7); c("SET paused 0"); time.sleep(6.5)
    record("shield", act)


def menu():
    prepare("menu", 5); c("SET gui 1")
    fg(); d.click(1901, 1063); time.sleep(.5)
    dx = 453 - 960                                  # menu centre at 0.236 of the width, system at 0.638
    fg(); d.drag(960, 369, 960 + dx, 369, duration=.6); time.sleep(.4)  # Options is closed again after the take
    def act():
        c("SET paused 0"); time.sleep(1.2)
        for y in (398, 423, 448, 474, 500, 526):    # one layer at a time: on, let it breathe, off
            fg(); d.click(977 + dx, y); time.sleep(3.0 if y in (474, 500) else 2.4)
            if y != 526: d.click(977 + dx, y); time.sleep(.25)
        time.sleep(1.5)
    record("menu", act, mouse=True); d.click(1901, 1063)


def insight():
    prepare("insight", 5); c("SET gui 1"); time.sleep(.3)
    def act():
        c("SET paused 0"); time.sleep(1.0); c("SET system_insight 1"); time.sleep(1.8)
        fg(); d.click(1340, 208); time.sleep(2.2); fg(); d.double_click(1340, 208); time.sleep(5)
    record("insight", act, mouse=True)


def info():
    """Info tool: one click per bar (2.353 s) on the living moon, the giant and the rocky moon."""
    prepare("info", 2); fg(); d.key_tap("I"); time.sleep(.2); c("SET paused 0"); d.move_to(900, 960, steps=1); time.sleep(1.5)
    view = cam("info")
    def act():
        t0 = time.time() + 1.6
        for n, oid in enumerate((1, 0, 2)):
            x0, y0 = d.cursor_pos(); due = t0 + n * 2.35304; start = due - (1.6 if n == 0 else 1.15)
            time.sleep(max(0, start - time.time())); o = d.get_object(oid, PORT); g = time.time()
            while (q := (time.time() - start) / (due - start - .03)) < 1:            # glide onto the moving body
                o = d.get_object(oid, PORT) or o; x, y = screen(view, o["x"], o["y"]); e = q * q * (3 - 2 * q)
                d.move_to(x0 + (x - x0) * e, y0 + (y - y0) * e, steps=1, dt=0)
            fg(); d.mouse_down(); time.sleep(.07); d.mouse_up()
        time.sleep(3.2)
    record("info", act, mouse=True)


def glide(points, t0, view=None):
    """Cursor through (seconds after t0, x, y) with soft stops."""
    for (ta, xa, ya), (tb, xb, yb) in zip(points, points[1:]):
        while (q := (time.time() - t0 - ta) / (tb - ta)) < 1:
            if q > 0: e = q * q * (3 - 2 * q); d.move_to(xa + (xb - xa) * e, ya + (yb - ya) * e, steps=1)
            time.sleep(.004)
        d.move_to(xb, yb, steps=1)


def predict():
    """Aim a planet: the predicted path sweeps, meets a world (red cross) and settles into loops; release on a downbeat."""
    prepare("predict", 7); c("SET gui 1"); time.sleep(.2); fg(); d.key_tap("N"); time.sleep(.2); c("SET gui 0")
    view = cam("predict"); s = lambda x, y: screen(view, x, y); start = (-205.0, 40.0)
    c("SET paused 0"); d.move_to(*s(*start), steps=1); time.sleep(.6); fg(); d.mouse_down(); t0 = time.time()
    aim = [(0.0, -180, 60), (1.2, -235, 85), (3.0, -262, 118), (4.8, -215, 150), (6.4, -182, 170), (7.0, -182, 170)]
    glide([(t, *s(x, y)) for t, x, y in aim[:2]], t0)
    def act():
        glide([(t, *s(x, y)) for t, x, y in aim[1:]], t0); time.sleep(.05); d.mouse_up(); time.sleep(.15); d.move_to(1919, 1079, steps=1); time.sleep(8)
    record("predict", act, mouse=True)


def ticker():
    """Hover the event rows (a line runs to the world) and click one (Object Info opens)."""
    prepare("ticker", 13, wheel=-2); c("SET paused 0"); fg(); d.key_tap("I"); t0 = time.time(); d.move_to(520, 900, steps=1)
    while c("EVENTS").count("|") < 3 and time.time() - t0 < 30: time.sleep(.1)
    print("events after", round(time.time() - t0, 1), c("EVENTS")[:200])
    def act():
        t1 = time.time(); glide([(0, 520, 900), (1.7, 120, 1059), (3.6, 125, 1058), (4.3, 130, 1041), (6.0, 128, 1041), (6.6, 122, 1023), (8.0, 122, 1023)], t1)
        fg(); d.mouse_down(); time.sleep(.08); d.mouse_up(); time.sleep(.5); glide([(0, 122, 1023), (1.4, 420, 960)], time.time()); time.sleep(4)
    record("ticker", act, mouse=True)


def saves():
    """F5, a black hole tears through the system, F7: everything is back."""
    prepare("saves", 7, wheel=-2); c("SET paused 0"); time.sleep(2.5)
    def act():
        t0 = time.time(); at = lambda t: time.sleep(max(0, t0 + t - time.time()))
        at(1.6); fg(); d.key_tap("F5"); print("saved at", round(time.time() - t0, 2))
        at(2.0); print(c("ADD -960 -272 1.15 0.30 3000 BLACKHOLE"))
        at(7.48); fg(); d.key_tap("F7"); print("loaded at", round(time.time() - t0, 2)); time.sleep(4.5)
    record("saves", act)


def generate(seed=7):
    fg(); c("RESET"); c(f"SEED {seed}"); c("SET paused 0"); c("SET timestep 5"); time.sleep(.3)
    for k in d_layers: c(f"SET {k} 0")
    c("CAM TO -227 0 1920 0"); c("SET gui 1"); time.sleep(.2); fg(); d.key_tap("H"); time.sleep(.2)
    c("SET gui 0"); d.move_to(1187, 540, steps=1); time.sleep(.3)
    def act():
        fg(); d.drag(1187, 540, 1187 + 480, 540, duration=3.0, hold_end=.7, steps=170); d.move_to(1919, 1079, steps=1)
        worlds = [o for i in d.list_objects(PORT) if (o := d.get_object(i, PORT)) and o["type"] == "TERRESTRIAL"]
        home = max(worlds, key=lambda o: o["mass"]); print("habitable world", home)
        c("CAM ANCHOR 0.618 0.5"); c(f"CAM FOLLOW {home['id']} 230 4.2"); time.sleep(8)
    record(f"generate_s{seed}", act)


d_layers = ("layer_gravity", "layer_temperature", "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability")
# Camera moves (seconds after unpausing). The star stays on the golden section in the wide views.
COLONY_START = ["CAM ANCHOR 0.618 0.5", "CAM FOLLOW 1 460 0"]                # open riding along with one world
COLONY = [(5.0, "CAM TO 0 0 1480 13"), (22.0, "CAM ZOOM 1290 15")]          # reveal the system, then a slow push-in
COLLAPSE_START = ["CAM ANCHOR 0.618 0.5", "CAM TO 0 0 1480 0"]
COLLAPSE = [(0.0, "CAM ZOOM 900 9.5"), (9.5, "REMOVE 0"), (9.5, "ADD 0 0 0 0 5000 BLACKHOLE"), (10.5, "CAM ZOOM 1480 11")]
TAKES = {
    "flower": lambda: simple("flower", 20, 17),
    "eight_trails": lambda: simple("eight_trails", 16, 17),
    "eight_gravity": lambda: simple("eight_gravity", 12, 12),
    "triad_vectors": lambda: simple("triad_vectors", 8, 15, lead=1.5),
    "triad_temperature": lambda: simple("triad_temperature", 8, 9),
    "sunflower": lambda: simple("sunflower", 5, 16),
    "triple": lambda: simple("triple", 4, 12),
    "life": lambda: simple("life", 16, 45, wheel=-2),
    "colony": lambda: simple("colony", 12, 38, wheel=-4, before=COLONY_START, at=COLONY),
    "collapse": lambda: simple("collapse", 6, 28.5, lead=1.5, before=COLLAPSE_START, at=COLLAPSE),
    "landing": landing, "info": info, "predict": predict, "ticker": ticker, "saves": saves,
    # recorded at a third of the speed and played at 3x in the edit: 500 fragments stay smooth
    "supernova": lambda: simple("supernova", 1, 41, lead=3.6, before=["CAM ANCHOR 0.618 0.5"], at=[(0.0, "SET fuel_burn 0.645"), (0.0, "CAM ZOOM 2350 33")]),
    "shield": shield, "menu": menu, "insight": insight,
    "generate7": lambda: generate(7), "generate21": lambda: generate(21), "generate34": lambda: generate(34),
}

if __name__ == "__main__":
    pos = d.cursor_pos()
    p = d.launch(PORT)
    try:
        time.sleep(1.2); HWND = d.get_game_hwnd(p.pid)
        for n in sys.argv[1:] or TAKES:
            try: TAKES[n]()
            except Exception: traceback.print_exc()
    finally:
        d.stop(p); d.move_to(*pos, steps=1)
        L = d.RAW_DIR.parent / "takes.json"; old = json.loads(L.read_text()) if L.exists() else {}
        L.write_text(json.dumps({**old, **LOG}, indent=1))
