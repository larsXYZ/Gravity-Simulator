"""Takes the pictures of the storyboard: python shots15.py [shot numbers]. Raw pictures go to captures/storyboard15/raw."""
import sys
from common import *
import scenes15
from scenes15 import DUNE, KINDS, LIGHTS

SC = HERE / "scenes"


def s1(f):
    """The opening. Also saves the state for shots 8 and 14."""
    f.scene(SC / "opening.json", 15, 7, seed=4); f.play(30, 1); lvl = lambda: f.object(DUNE)
    f.frame("01_a", at=(0, 0), w=4700, fx=.36); f.play(110, 1)
    d = lvl(); f.frame("01_b", DUNE, 330, fx=.66, fy=.42); f.play(70, 1); f.frame("01_c", DUNE, 62); print(lvl()["class"], lvl()["life"], f.cmd("STATE"))
    f.cmd("SET timestep 50"); f.until(DUNE, lambda o: o["life"]["land"] > .55); f.frame("01_d", DUNE, 54); print(lvl()["class"], f.cmd("STATE"))
    f.until(DUNE, lambda o: o["life"]["land"] > 1.7); f.frame("01_e", DUNE, 50); print(f.cmd("STATE"))
    f.until(DUNE, lambda o: o["life_level"] >= 4, chunk=1); f.cmd("SET timestep 6"); f.frame("01_f", DUNE, 50); print(f.cmd("STATE"), lvl()["life_level"])
    f.until(DUNE, lambda o: o["life_level"] >= 5, chunk=1); f.play(4, 1); f.frame("01_g", DUNE, 50, fy=.44); print(f.cmd("STATE"), lvl()["life_level"], lvl()["life"], lvl()["made_of"]["water"])
    f.cmd(f"DUMP {(SC / 'dune_people.json').as_posix()}")


def s8(f):
    f.scene(SC / "dune_people.json", 6, 7, seed=4); both = lambda k: tuple(f.object(5)[c] * k + f.object(DUNE)[c] * (1 - k) for c in "xy"); st = lambda: print([(o["name"], o["life_level"]) for o in f.objects() if o["life_level"]], f.cmd("STATE"))
    f.play(38, 1); f.frame("08_a", at=both(.47), w=138, fx=.63); st()
    f.play(162, 1); f.frame("08_b", DUNE, 62); st(); f.play(64, 1); f.frame("08_c", at=both(.45), w=106, fx=.56, fy=.53); st()


def s2(f):
    for name, *_, id in KINDS:
        f.scene(SC / f"kind_{name}.json", 10); f.play(20, 2)
        f.frame(f"02_{name}", id, 130 if name == "giant" else 54); o = f.object(id); print(name, o["class"], round(o["temp"]), round(o["warmth"]))


def s3(f):
    f.scene(SC / "freezing.json", 50); f.play(6, 1)
    for t in range(0, 9):
        o = f.object(27); print(t, round(o["temp"]), round(o["x"]), o["class"], o["sea"], round(o["life"]["land"], 2)); f.frame(f"03_{t}", 27, 54); f.play(60, 2)


def s4(f):
    f.scene(SC / "melting.json", 10); f.play(6, 1); f.frame("04_a", 27, 54); print(f.object(27)["temp"])
    f.until(27, lambda o: o["temp"] > 374); f.frame("04_b", 27, 54); print(f.object(27)["sea"], f.cmd("STATE"))
    f.cmd("SET timestep 25"); f.until(27, lambda o: o["temp"] > 1000); f.frame("04_c", 27, 54); print(f.cmd("STATE"))
    f.until(27, lambda o: o["temp"] > 1330); f.frame("04_d", 27, 54); print(f.cmd("STATE"))


CROP = (0, 432, 1152)      # x, y, width of the part of the window with the info window


def panel(f, id, w):
    """Opens Object Info on a body with the mouse, then moves the mouse out of the picture."""
    f.frame("tmp", id, 60); f.select(id); f.move(1700, 330); f.framing = dict(id=id, w=w * 1920 / CROP[2], fx=.65 * CROP[2] / 1920, fy=(CROP[1] + .5 * 648) / 1080, crop=CROP)


def s5(f):
    f.scene(SC / "strike.json", 2, gui=1); panel(f, 44, 62); at = lambda: (f.object(44)["class"], round(f.object(44)["temp"]), f.object(44)["ocean_text"], f.cmd("STATE"))
    f.play(108, 2); f.frame("05_a", **f.framing); print(at())
    f.until(44, lambda o: o["temp"] > 500, chunk=1); f.play(3, 1); f.frame("05_b", **f.framing); print(at())
    f.cmd("SET timestep 30")
    f.until(44, lambda o: o["temp"] < 600); f.frame("05_c", **f.framing); print(at())
    f.until(44, lambda o: o["temp"] < 330); f.play(200); f.frame("05_d", **f.framing); print(at())


def s6(f):
    f.scene(SC / "places.json", 10, gui=1)
    for name, id, w in (("a_ice", 27, 54), ("b_sea", 21, 54), ("c_giant", 12, 110)):
        panel(f, id, w); f.play(20, 2); f.frame(f"06_{name}", **f.framing); print(f.object(id)["class"], f.object(id)["life"])


def s7(f):
    for name, *_ in LIGHTS:
        f.scene(SC / f"light_{name}.json", 10); f.play(20, 2); f.frame(f"07_{name}", 35, 54); o = f.object(35); print(name, round(o["temp"]), round(o["warmth"]), round(o["starlight"]), round(o["life_light"]), o["life"])


def s9(f):
    f.scene(SC / "tides.json", 1); torn = lambda kind: [e for e in f.history() if e["kind"] == kind]
    f.until(27, lambda o: o["temp"] > 310, chunk=4); mid = lambda k: ((f.object(27)["x"] * k + f.object(7)["x"] * (1 - k)), (f.object(27)["y"] * k + f.object(7)["y"] * (1 - k)))
    f.frame("09_a", at=mid(.5), w=150, fx=.5); print(f.cmd("STATE"))
    while not torn("SHEDDING"): f.play(4, 2)
    f.play(60, 2); f.frame("09_b", 27, 105, fx=.58, fy=.55); print(f.cmd("STATE"), f.object(27)["mass"])
    while not torn("BREAKUP"): f.play(2, 1)
    f.play(24, 2); print(f.cmd("STATE")); o = [b for b in f.objects() if b["mass"] < 50]; f.frame("09_c", at=(sum(b["x"] for b in o) / len(o), sum(b["y"] for b in o) / len(o)), w=130, fx=.55, fy=.55)
    f.play(150, 2); f.frame("09_d", 7, 260, fx=.55, fy=.42); f.play(50, 2); f.frame("09_e", 7, 300, fx=.55, fy=.42); print(f.cmd("STATE"), torn("COLLISION"))


def s10(f):
    f.scene(SC / "hole.json", 2); f.play(275, 1)
    f.frame("10_a", 1, 900, fx=.38, fy=.6)
    f.play(220, 1); f.frame("10_b", 1, 640, fx=.42, fy=.42); f.play(120, 1); f.frame("10_c", 1, 900, fx=.55, fy=.48)
    f.scene(SC / "supernova.json", 10); f.cmd("SET fuel_burn 1"); f.play(1, 1); f.frame("10_d", at=(0, 0), w=2900); f.play(70, 1); f.frame("10_e", at=(0, 0), w=2900); f.play(25, 1); f.frame("10_f", at=(0, 0), w=2900)


MIDDLE = (384, 216, 1152)


def s11(f):
    f.scene(SC / "layers.json", 4, gui=1); f.frame("tmp", 27, 60); f.select(27); f.play(60, 2); f.frame("tmp", 7, 640, fx=.55)
    # The line of Object Info goes to its corner also when it is hidden: move the window onto the giant.
    u = f.ui()["object_info"]; x, y = f.world_to_window(f.object(7)["x"], f.object(7)["y"]); f.drag(u["x"] + 60, u["y"] + 8, x + 60 - u["width"], y + 8); f.move(1900, 700); f.cmd("SET gui 0")
    for k in ("orbit", "roche", "lagrange"):
        f.play(24, 2); f.cmd(f"SET layer_{k} 1"); f.frame(f"11_{'abc'[('orbit', 'roche', 'lagrange').index(k)]}_{k}", 7, 660, fx=.53, fy=.485, crop=MIDDLE); f.cmd(f"SET layer_{k} 0")


def s12(f, seed=5):
    f.reset(seed=seed, timestep=10, layer_trails=1); f.cmd("CAM TO 0 0 4600 0"); f.ui_set("tools", "Generate system (H)"); W = f.world_to_window
    f.drag(*W(500, -150), *W(1450, -150)); f.flush(); f.play(700, 5)
    x, y = W(-1350, 600); f.move(x, y); f.press(); f.move(x + 230, y)
    f.cmd("KEYDOWN LCTRL"); f.held["LCTRL"] = "KEYUP LCTRL"
    for i in range(1, 11): f.move(x + 230 - 30 * i, y + 10 * i)
    f.frame("12_a", crop=(180, 101, 1740)); f.release(); f.cmd(f.held.pop("LCTRL")); f.move(1900, 700); f.cmd("SET gui 0"); f.flush(); print(f.metrics()["bodies"])
    for t in range(1, 11): f.play(200, 5); f.frame(f"12_{t:02d}")


def s13(f):
    for n, title in (("layers", "Giant and moon"), ("tides", "Too close"), ("opening", "Desert star")): f.load(SC / f"{n}.json"); f.flush(); f.cmd(f"SCENARIO SAVE {title}")
    f.scene(SC / "opening.json", 10, gui=1); f.ui_set("tools", "Info (I)"); f.cmd("CAM TO -1736 -314 7000 0"); f.ui_click("scenario_button"); f.flush(); u = f.ui()["scenario_sol"]
    f.move(u["x"] + 60, u["y"] + 9); f.frame("13_a", crop=(768, 432, 1152)); f.ui_click("scenario_sol"); f.flush(); f.ui_click("scenario_replace"); f.flush(); f.batch(["PAUSE", "SET gui 0", "SET layer_roche 0", "SET timestep 20"]); f.play(1200, 5)
    ids = {o["name"]: o["id"] for o in f.objects()}; e = ids["Earth"]; f.frame("13_b", ids["Sun"], 6000, fx=.5); f.cmd("SET layer_trails 0"); f.frame("13_c", e, 60)
    f.batch(["SET life_rate 10", "SEED 3", "SET timestep 50"]); f.until(e, lambda o: o["life_level"] >= 5, limit=6000, chunk=2); f.cmd("SET timestep 4"); f.play(12, 1); print(f.cmd("STATE"), f.object(e)["life_level"], f.object(e)["temp"])
    f.frame("14_a", e, 36, fx=.66); f.play(300, 1); f.frame("14_b", e, 36, fx=.66)


if __name__ == "__main__":
    scenes15.build()
    with Film() as f:
        for a in sys.argv[1:]:
            globals()["s" + a](f); print("errors", f.errors())
            sheet(sorted(p.stem for p in RAW.glob(f"{int(a):02d}_*.png")), RAW / f"_s{a}.png", 4)
