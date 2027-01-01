"""The orbit layer: bodies stay on the line drawn for them, and when it is drawn."""
import math

import pytest

from sim import G

Image = pytest.importorskip("PIL.Image")


@pytest.fixture
def scene(sim):
    yield sim
    sim.cmd("SET gui 1")
    for panel in ("options", "object_info"):
        if panel in sim.ui():
            sim.ui_close(panel)


def pair(sim, mass, distance, speed, heavy=1000, heavy_type="STAR"):
    """Two bodies with their common centre at rest at (0, 0). speed: times that of a circular orbit."""
    total = heavy + mass
    speed *= math.sqrt(G * total / distance)
    a = sim.add(-distance * mass / total, 0, 0, -speed * mass / total, heavy, heavy_type)
    b = sim.add(distance * heavy / total, 0, 0, speed * heavy / total, mass, "STAR" if mass > 600 else "")
    sim.flush()
    return a, b


def picture(sim, tmp_path, gui=0):
    sim.cmd(f"SET gui {gui}")
    sim.flush()
    return Image.open(sim.shot(tmp_path / "shot.png")).convert("RGB")


def line(image, x, y, reach=1):
    """How bright the pale blue line is within `reach` pixels of a place in the window."""
    pixels = [image.getpixel((x + dx, y + dy)) for dx in range(-reach, reach + 1) for dy in range(-reach, reach + 1)
              if 0 <= x + dx < image.width and 0 <= y + dy < image.height]
    return max(b if b >= g >= r > 0.7 * b else 0 for r, g, b in pixels)


@pytest.mark.parametrize("mass, speed, width", [
    (20, 1, 1280), (20, 1, 5000),  # the same line from near and far
    (20, 0.8, 1280), (20, 1.25, 3000),  # nearer and further than it starts
    (900, 1.1, 1000),
    (20, 1.5, 1600),  # escapes
])
def test_bodies_stay_on_the_line_drawn_at_the_start(scene, tmp_path, mass, speed, width):
    star, body = pair(scene, mass, 300, speed)
    scene.batch(["SET layer_orbit 1", f"CAM TO 0 0 {width} 0", "SET timestep 0.5"])
    scene.flush()
    scene.select(body)
    start = picture(scene, tmp_path)
    discs = [(o["x"], o["y"], 1.5 * o["radius"] + 5 * width / 1280) for o in scene.objects()]  # they hide the line
    seen = 0
    for _ in range(12):
        scene.step(1500)
        o = scene.object(body)
        x, y = scene.world_to_window(o["x"], o["y"])
        if not (0 < x < 1280 and 0 < y < 720) or any(math.hypot(o["x"] - dx, o["y"] - dy) < reach for dx, dy, reach in discs):
            continue
        seen += 1
        assert line(start, x, y) > 80, f"at {x}, {y}"
        speed = math.hypot(o["xv"], o["yv"])
        beside = [(round(x + side * o["yv"] / speed * 6), round(y - side * o["xv"] / speed * 6)) for side in (-1, 1)]
        assert min(line(start, *place) for place in beside) < 20, "a thin line"
    assert seen >= 3


def test_a_body_far_out_is_on_its_line(scene, tmp_path):
    """The line is as smooth as it needs to be, also when only a tiny part of it is in view."""
    star, body = pair(scene, 20, 6000, 1.2)
    scene.cmd("SET timestep 10")
    scene.step(10000)
    o = scene.object(body)
    scene.batch(["SET layer_orbit 1", f"CAM TO {o['x']} {o['y']} 100 0"])
    scene.flush()
    scene.select(body)
    image = picture(scene, tmp_path)
    away = math.hypot(o["xv"], o["yv"])
    for back in (100, 200, 330):  # ahead lies the red line of its speed
        x, y = (round(c - v / away * back) for c, v in ((640, o["xv"]), (360, o["yv"])))
        assert line(image, x, y) > 80


def test_nothing_without_a_selection(scene, tmp_path):
    star, body = pair(scene, 20, 300, 1)
    scene.batch(["SET layer_orbit 1", "CAM TO 0 0 1280 0"])
    scene.flush()
    beside = scene.world_to_window(0, 294)
    assert line(picture(scene, tmp_path), *beside) < 20
    scene.cmd("SET gui 1")
    scene.select(body)
    assert line(picture(scene, tmp_path, gui=1), *beside) > 80
    scene.ui_close("object_info")
    assert line(picture(scene, tmp_path), *beside) < 20, "gone with the panel"
    assert scene.cmd("GET layer_orbit") == "1", "the layer stays on"
    scene.cmd("SET gui 1")
    scene.select(body)
    scene.cmd("SET layer_orbit 0")
    assert line(picture(scene, tmp_path), *beside) < 20


@pytest.mark.parametrize("mass", [900, 60])
def test_only_the_selected_body_has_an_orbit(scene, tmp_path, mass):
    star, body = pair(scene, mass, 500, 1)
    scene.batch(["SET layer_orbit 1", "CAM TO 0 0 1900 0"])
    scene.flush()
    own = {star: 500 * mass / (1000 + mass), body: 500 * 1000 / (1000 + mass)}  # radius around (0, 0)
    for selected, other in ((body, star), (star, body)):
        scene.cmd("SET gui 1")
        scene.select(selected)
        image = picture(scene, tmp_path)
        if mass == 900 or selected == body:  # the path of the heavy star is hidden behind it
            assert line(image, *scene.world_to_window(0, -own[selected])) > 80
        if mass == 900 or other == body:
            assert line(image, *scene.world_to_window(0, -own[other])) < 20


def test_a_moon_is_shown_around_its_planet(scene, tmp_path):
    star, planet = pair(scene, 100, 900, 1)
    moon = scene.add_orbiting(planet, 90, 5)
    scene.batch(["SET layer_orbit 1", "CAM TO 818 0 400 0"])
    scene.flush()
    scene.select(moon)
    image = picture(scene, tmp_path)
    p, m = scene.object(planet), scene.object(moon)
    x = (100 * p["x"] + 5 * m["x"]) / 105
    assert line(image, *scene.world_to_window(x, p["y"] + 90 * 100 / 105)) > 80


@pytest.mark.parametrize("mass, speed", [(20, 1), (20, 0), (20, 1.4142135), (1000, 1), (0.001, 3)])
def test_any_pair_can_be_drawn(scene, tmp_path, mass, speed):
    """Straight falls, escape speed and equal bodies, from very near to very far."""
    star, body = pair(scene, mass, 300, speed)
    scene.batch(["SET layer_orbit 1", "CAM TO 0 0 1280 0"])
    scene.flush()
    scene.select(star if mass < 1 else body)
    for width in (1, 100, 10000, 10000000):
        o = scene.object(body)
        scene.cmd(f"CAM TO {o['x']} {o['y']} {width} 0")
        picture(scene, tmp_path)
    assert scene.metrics()["draw_ms"] < 200


def test_switching_the_layer(scene):
    scene.press_key("F12")
    assert scene.cmd("GET layer_orbit") == "1"
    scene.ui_click("options_button")
    box = scene.ui()["layer_orbit"]
    assert (box["text"], box["value"]) == ("Orbit", "1")
    scene.ui_set("layer_orbit", 0)
    assert scene.cmd("GET layer_orbit") == "0"
