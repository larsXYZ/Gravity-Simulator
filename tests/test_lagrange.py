"""Lagrange points: where light bodies stay, which pair is shown, and what is drawn."""
import math
import time

import pytest

from sim import G


def distance(a, b):
    return math.hypot(a["x"] - b["x"], a["y"] - b["y"])


@pytest.fixture
def scene(sim):
    """A star with a planet 50 times lighter, the planet selected and the layer on."""
    sim.star = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.planet = sim.add_orbiting(sim.star, 300, 20)
    sim.batch(["SET layer_lagrange 1", "CAM TO 0 0 1280 0"])
    sim.flush()
    sim.select(sim.planet)
    yield sim
    sim.cmd("SET gui 1")
    if "options" in sim.ui():
        sim.ui_close("options")


def points(sim):
    return {p["name"]: p for p in sim.lagrange()["points"]}


def add_at(sim, name):
    """A light body at a point, turning with the pair."""
    star, planet, p = sim.object(sim.star), sim.object(sim.planet), points(sim)[name]
    turning = math.sqrt(G * 1020 / distance(star, planet) ** 3)
    cx, cy, cxv, cyv = ((star[k] * star["mass"] + planet[k] * planet["mass"]) / 1020 for k in ("x", "y", "xv", "yv"))
    return sim.add(p["x"], p["y"], cxv - turning * (p["y"] - cy), cyv + turning * (p["x"] - cx), 0.001)


ORBIT = int(2 * math.pi / math.sqrt(G * 1020 / 300 ** 3) / 10)  # updates at timestep 10


def test_light_body_stays_at_l4_and_l5(scene):
    scene.cmd("SET timestep 10")
    bodies = {name: add_at(scene, name) for name in ("L4", "L5")}
    for _ in range(24):
        scene.step(ORBIT // 2)
        for name, body in bodies.items():
            assert distance(scene.object(body), points(scene)[name]) < 15, name


def test_only_bodies_close_to_l4_and_l5_stay(sim):
    """1:100. The safe zones are long along the orbit and thin across it; a double precision run gives the same."""
    sim.reset(heat=0, timestep=10)
    turning = math.sqrt(G * 1010 / 300 ** 3)
    star_x = -300 * 10 / 1010
    planet = sim.add(star_x + 300, 0, 0, turning * (star_x + 300), 10)
    star = sim.add(star_x, 0, 0, turning * star_x, 1000, "STAR")

    def add(side, degrees, distance):
        """At rest in the turning frame, this far ahead of (or behind) the planet and from the star."""
        x = star_x + distance * math.cos(math.radians(degrees))
        y = side * distance * math.sin(math.radians(degrees))
        return sim.add(x, y, -turning * y, turning * x, 1e-9)

    places = {"stays": [(60, 300), (54, 300), (48, 300), (72, 300), (60, 301.5), (60, 298.5)],
              "leaves": [(30, 300), (60, 315), (60, 285), (60, 330), (60, 270), (60, 390), (60, 210)]}
    bodies = {kind: {(side, *place): add(side, *place) for side in (1, -1) for place in list_}
              for kind, list_ in places.items()}
    gone = set()
    for _ in range(50):  # 25 orbits
        sim.step(629)
        now = {o["id"]: o for o in sim.objects()}
        for kind, group in bodies.items():
            for (side, *place), body in group.items():
                if body not in now:
                    gone.add(body)
                    continue
                s, p, b = now[star], now[planet], now[body]
                ahead = side * (math.atan2(b["y"] - s["y"], b["x"] - s["x"]) - math.atan2(p["y"] - s["y"], p["x"] - s["x"]))
                ahead = math.degrees(ahead) % 360
                if not (20 < ahead < 180 and abs(distance(b, s) / 300 - 1) < 0.2):
                    gone.add(body)
    assert not [place for place, body in bodies["stays"].items() if body in gone]
    assert not [place for place, body in bodies["leaves"].items() if body not in gone]


def test_light_body_leaves_l1(scene):
    scene.cmd("SET timestep 10")
    body = add_at(scene, "L1")
    scene.flush()
    assert distance(scene.object(body), points(scene)["L1"]) < 0.1
    gone = lambda sim: (body not in map(int, sim.cmd("LIST").split())
                        or distance(sim.object(body), points(sim)["L1"]) > 60)
    assert 0 < scene.step_until(gone, 5 * ORBIT)


def test_pair_follows_the_selection(scene):
    pair = scene.lagrange()
    assert (pair["primary"], pair["secondary"]) == (scene.star, scene.planet)
    scene.select(scene.star)
    assert scene.lagrange() == pair, "the heavier body is the primary, whichever one is selected"

    scene.ui_close("object_info")
    assert scene.lagrange() is None
    assert scene.cmd("GET layer_lagrange") == "1", "the layer stays on"
    scene.select(scene.planet)
    assert scene.lagrange() == pair

    scene.cmd("SET gravity 0")
    scene.flush()
    assert scene.lagrange() is None
    scene.cmd("SET gravity 1")
    scene.cmd(f"REMOVE {scene.star}")
    scene.flush()
    assert scene.lagrange() is None, "no partner left"


def test_the_strongest_pull_decides(scene):
    """Also for a moon that the star pulls harder than its planet does, and before the first update."""
    planet = scene.add_orbiting(scene.star, 600, 1)
    moon = scene.add_orbiting(planet, 22, 0.01)
    scene.cmd("CAM TO 600 0 200 0")
    scene.flush()
    scene.select(moon)
    for _ in range(2):
        pair = scene.lagrange()
        assert (pair["primary"], pair["secondary"]) == (scene.star, moon)
        scene.step(1)
        assert scene.object(moon)["attractor"] == scene.star
    rows = {w["text"]: scene.ui_get(n.replace("label", "value")) for n, w in scene.ui().items() if n.startswith("object_info_label")}
    assert int(rows["Distance"]) in (621, 622), "Object Info shows the same pair"


def test_the_layer_only_looks(sim):
    """Selecting a moon and showing its points changes nothing in the simulation."""
    results = []
    for shown in (0, 1):
        sim.reset(layer_lagrange=shown)
        star = sim.add(0, 0, 0, 0, 1000, "STAR")
        planet = sim.add_orbiting(star, 600, 1)
        moon = sim.add_orbiting(planet, 22, 0.01)
        sim.cmd("CAM TO 600 0 200 0")
        if shown:
            sim.select(moon)
        sim.play(2000)
        assert (sim.lagrange() is not None) == bool(shown)
        keys = ("x", "y", "xv", "yv", "mass", "radius", "temp", "attractor")
        results.append([[o[k] - (star if k == "attractor" else 0) for k in keys] for o in sim.objects()])
        if shown:
            sim.ui_close("object_info")
    assert results[0] == results[1]


def test_a_new_partner_must_stay_stronger(scene):
    closer = scene.add(-200, 0, 0, 0, 400)
    scene.flush()
    scene.select(closer)
    assert closer in (scene.lagrange()["primary"], scene.lagrange()["secondary"])
    scene.select(scene.star)  # a new selection takes the strongest at once
    assert scene.lagrange()["secondary"] == closer
    rival = scene.add(0, 100, 0, 0, 390)
    scene.flush()
    assert scene.lagrange()["secondary"] == closer
    time.sleep(0.6)
    scene.flush()
    assert scene.lagrange()["secondary"] == rival


def test_switching_the_layer(scene):
    scene.cmd("SET layer_lagrange 0")
    scene.press_key("F11")
    assert scene.cmd("GET layer_lagrange") == "1"
    scene.ui_click("options_button")
    menu, box = scene.ui()["options"], scene.ui()["layer_lagrange"]
    assert (box["text"], box["value"]) == ("Lagrange points", "1")
    scene.ui_set("layer_lagrange", 0)
    assert scene.cmd("GET layer_lagrange") == "0"
    inside = [w for n, w in scene.ui().items() if n in ("layer_lagrange", "viz_density", "viz_density_label", "pred_corridor")]
    assert all(w["y"] + w["height"] <= menu["y"] + menu["height"] for w in inside)


def test_layer_is_saved(scene, tmp_path):
    path = (tmp_path / "scene.json").as_posix()
    scene.cmd(f"DUMP {path}")
    scene.cmd("SET layer_lagrange 0")
    scene.cmd(f"LOAD {path}")
    assert scene.cmd("GET layer_lagrange") == "1"
    old = (tmp_path / "old.json")
    text = open(path, encoding="utf8").read()
    assert '"layer_lagrange":1,' in text
    old.write_text(text.replace('"layer_lagrange":1,', ""), encoding="utf8")
    scene.cmd(f"LOAD {old.as_posix()}")
    assert scene.cmd("GET layer_lagrange") == "0", "older saves do not have it"


def test_markers_are_drawn(scene, tmp_path):
    Image = pytest.importorskip("PIL.Image")
    scene.cmd("SET gui 0")

    def red(name, along=0, across=0):
        """How red it is at a distance in pixels from a point, measured outwards from the centre of the pair and along the orbit."""
        image = Image.open(scene.shot(tmp_path / "shot.png")).convert("RGB")
        star, planet, p = scene.object(scene.star), scene.object(scene.planet), points(scene)[name]
        center = {k: (star[k] * star["mass"] + planet[k] * planet["mass"]) / 1020 for k in "xy"}
        ax, ay = ((p[k] - center[k]) / distance(p, center) for k in "xy")
        cx, cy, width = (float(v) for v in scene.cmd("CAM").split()[:3])
        x = (p["x"] - cx) * image.width / width + image.width / 2 + ax * along - ay * across
        y = (p["y"] - cy) * image.width / width + image.height / 2 + ay * along + ax * across
        near = [image.getpixel((int(x) + dx, int(y) + dy)) for dx in (0, -1) for dy in (0, -1)]
        return max(r - max(g, b) for r, g, b in near)

    scene.step(700)  # the pair is no longer level: the crosses turn with it
    for width in (1500, 2000):  # the same size at every zoom
        scene.cmd(f"CAM TO 0 0 {width} 0")
        for name in ("L2", "L3", "L4", "L5"):
            assert min(red(name), red(name, along=5), red(name, along=-5), red(name, across=5), red(name, across=-5)) > 90, name
            assert max(red(name, 4, 4), red(name, -4, 4), red(name, along=10)) < 40, f"{name} is a thin cross"

    l4 = points(scene)["L4"]
    scene.cmd("SET layer_lagrange 0")
    assert red("L4") < 10
    scene.cmd("SET layer_lagrange 1")
    scene.cmd("SET gui 1")
    scene.ui_close("object_info")
    image = Image.open(scene.shot(tmp_path / "shot.png")).convert("L")
    assert image.getpixel(scene.world_to_window(l4["x"], l4["y"])) < 10, "gone with the panel"
