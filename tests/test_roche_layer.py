"""The Roche limit layer: its rings are where shedding and breakup really start, and when it is drawn."""
import math

import pytest

from sim import Sim

Image = pytest.importorskip("PIL.Image")


@pytest.fixture
def scene(sim):
    yield sim
    sim.cmd("SET gui 1")
    for panel in ("options", "object_info"):
        if panel in sim.ui():
            sim.ui_close(panel)


def show(sim, heavy, selected, width=640):
    sim.batch(["SET layer_roche 1", f"CAM TO 0 0 {width} 0"])
    sim.flush()
    sim.select(selected)


def rings(sim, tmp_path, heavy):
    """Radii of the orange or purple rings around a body, from the picture."""
    sim.cmd("SET gui 0")
    sim.cmd("SET bloom 0")
    sim.flush()
    image = Image.open(sim.shot(tmp_path / "shot.png")).convert("RGB")
    sim.batch(["SET gui 1", "SET bloom 1"])
    o = sim.object(heavy)
    x, y = sim.world_to_window(o["x"], o["y"])
    unit = float(sim.cmd("CAM").split()[2]) / image.width

    def strength(pixel):
        r, g, b = image.getpixel((x, y - pixel))
        return max(r - b, min(r, b) - g)
    first = math.ceil(o["radius"] / unit) + 2
    levels = [strength(p) for p in range(y)]
    found = []
    for p in range(first + 2, y - 2):
        if levels[p] == max(levels[p - 2:p + 3]) and levels[p] > max(levels[p - 2], levels[p + 2]) + 12:
            if not found or p * unit - found[-1] > 3 * unit:
                found.append(p * unit)
    return found


def test_shedding_and_breakup_start_at_the_rings(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    planet = scene.add(150, 0, -0.5, 0.02, 40)
    show(scene, star, planet)
    breakup, shedding = rings(scene, tmp_path, star)

    def distance():
        a, b = scene.object(star), scene.object(planet)
        return math.hypot(a["x"] - b["x"], a["y"] - b["y"])
    for kind, ring in (("SHEDDING", shedding), ("BREAKUP", breakup)):
        while not scene.history(kind):
            before = distance()
            scene.step(1)
        assert before == pytest.approx(ring, abs=1.5), kind


def test_magnetar(scene, tmp_path):
    magnetar = scene.add(0, 0, 0, 0, 1500, "NEUTRONSTAR", "MAGNETAR")
    planet = scene.add(0, 300, 0, 0, 40)
    show(scene, magnetar, planet, 1280)
    (ring,) = rings(scene, tmp_path, magnetar)
    radii = scene.object(magnetar)["radius"] + scene.object(planet)["radius"]
    assert ring == pytest.approx(10 * radii, abs=1.5)


@pytest.mark.parametrize("heavy, victim, seen", [
    ((4000, "BLACKHOLE"), (900, "STAR"), 2),
    ((1000, "BLACKHOLE"), (900, "STAR"), 2),  # compact remnants tear bodies of any mass
    ((1000, "STAR"), (3, "ROCKY"), 0),  # too small to break up
    ((1000, "STAR"), (900, "STAR"), 0),  # these merge
    ((1000, "STAR"), (100, "WHITEDWARF"), 0),
])
def test_which_bodies_have_rings(scene, tmp_path, heavy, victim, seen):
    a = scene.add(0, 0, 0, 0, *heavy)
    b = scene.add(900, 0, 0, 0, *victim)
    show(scene, a, b, 2600)
    assert len(rings(scene, tmp_path, a)) == seen


def test_the_pair_and_the_selection(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    planet = scene.add(0, 170, 0, 0, 40)
    show(scene, star, planet)
    both = rings(scene, tmp_path, star)
    assert len(both) == 2
    scene.cmd("SET layer_roche 0")
    assert not rings(scene, tmp_path, star), "Object Info alone does not draw them"
    scene.cmd("SET layer_roche 1")
    scene.select(star)
    assert rings(scene, tmp_path, star) == both, "the same pair, whichever is selected"
    scene.ui_close("object_info")
    assert not rings(scene, tmp_path, star), "gone with the panel"
    assert scene.cmd("GET layer_roche") == "1", "the layer stays on"


def test_the_ring_is_one_pixel_wide_at_every_zoom(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    planet = scene.add(0, 170, 0, 0, 40)
    for width in (640, 1280, 2000):
        show(scene, star, planet, width)
        breakup, shedding = rings(scene, tmp_path, star)
        assert (breakup, shedding) == pytest.approx((70, 90), abs=2 * width / 1280)
        scene.ui_close("object_info")


def test_placing_an_object_shows_rings_without_the_layer(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    scene.cmd("CAM TO 0 0 640 0")
    scene.flush()
    scene.ui_set("tools", "New Object in orbit (O)")
    scene.ui_set("object_type", "Rocky")
    scene.ui_set("mass", 10)
    scene.move(*scene.world_to_window(0, 0))
    scene.press()
    scene.move(*scene.world_to_window(150, 0))
    assert len(rings(scene, tmp_path, star)) >= 2
    scene.release()
    scene.ui_set("tools", "New Object (N)")


def test_on_for_new_users():
    with Sim() as fresh:
        assert (fresh.cmd("GET layer_roche"), fresh.cmd("GET layer_orbit")) == ("1", "0")


def test_layers_are_saved(scene, tmp_path):
    path = tmp_path / "scene.json"
    scene.batch(["SET layer_roche 0", "SET layer_orbit 1"])
    scene.cmd(f"DUMP {path.as_posix()}")
    scene.batch(["SET layer_roche 1", "SET layer_orbit 0"])
    scene.load(path)
    assert (scene.cmd("GET layer_roche"), scene.cmd("GET layer_orbit")) == ("0", "1")
    text = path.read_text(encoding="utf8")
    for field in ('"layer_roche":0,', '"layer_orbit":1,'):
        assert field in text
        text = text.replace(field, "")
    path.write_text(text, encoding="utf8")
    scene.load(path)
    assert (scene.cmd("GET layer_roche"), scene.cmd("GET layer_orbit")) == ("1", "0"), "older saves"


def test_the_layers_only_look(scene):
    """Showing all three changes nothing, also while a body is torn."""
    results = []
    for shown in (0, 1):
        scene.reset(layer_roche=shown, layer_orbit=shown, layer_lagrange=shown)
        star = scene.add(0, 0, 0, 0, 1000, "STAR")
        planet = scene.add(150, 0, -0.5, 0.05, 40)
        scene.add(0, 400, 0.13, 0, 60)
        scene.cmd("CAM TO 0 0 1280 0")
        scene.flush()
        if shown:
            scene.select(planet)
        scene.play(1000)
        keys = ("x", "y", "xv", "yv", "mass", "radius", "temp")
        results.append(([[o[k] for k in keys] for o in scene.objects()],
                        [(e["kind"], e["iteration"]) for e in scene.history()], scene.metrics()["particles"]))
    assert "BREAKUP" in [kind for kind, _ in results[0][1]]
    assert results[0] == results[1]


def test_options_menu_fits_a_small_window():
    with Sim(width=800, height=600) as small:
        hidden = set(small.ui())
        small.ui_click("options_button")
        shown = small.ui()
        menu = shown["options"]
        assert menu["x"] >= 0 and menu["y"] >= 0
        assert menu["x"] + menu["width"] <= 800 and menu["y"] + menu["height"] <= 600
        inside = [w for n, w in shown.items() if n not in hidden and n != "options"]
        assert len(inside) > 20
        for w in inside:
            assert menu["y"] <= w["y"] and w["y"] + w["height"] <= menu["y"] + menu["height"], w["name"]
        for i, a in enumerate(inside):
            for b in inside[i + 1:]:
                assert (a["x"] + a["width"] <= b["x"] + 1 or b["x"] + b["width"] <= a["x"] + 1
                        or a["y"] + a["height"] <= b["y"] + 2 or b["y"] + b["height"] <= a["y"] + 2), (a["name"], b["name"])
