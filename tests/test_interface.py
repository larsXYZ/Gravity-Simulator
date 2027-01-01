"""The game used like a person does: mouse, held keys, tools, panels and options."""
import ctypes
import json
import math
import threading
import time
from ctypes import wintypes
from pathlib import Path

import pytest

from sim import G, Sim, SimError, world_radius


@pytest.fixture
def ui(sim):
    """An empty scene with every panel closed, one world unit per pixel, and space (0, 0) in the middle."""
    yield sim
    sim.release_all()
    sim.cmd("SET gui 1")
    while windows := [name for name, w in sim.ui().items() if w["kind"] == "ChildWindow"]:
        sim.ui_close(windows[-1])  # the front one
    sim.ui_set("tools", "New Object (N)")
    sim.ui_set("object_type", "Rocky")
    sim.ui_set("object_made_of", "Random")


def use(ui, tool):
    ui.ui_set("tools", tool)
    assert ui.ui_get("tools") == tool


def click_world(ui, x, y, **kwargs):
    ui.click(*ui.world_to_window(x, y), **kwargs)


def drag_world(ui, x1, y1, x2, y2, **kwargs):
    ui.drag(*ui.world_to_window(x1, y1), *ui.world_to_window(x2, y2), **kwargs)


def view(ui):
    return [float(v) for v in ui.cmd("CAM").split()[:4]]


# --- tools --------------------------------------------------------------------

def test_place_an_object(ui):
    use(ui, "New Object (N)")
    ui.ui_set("object_type", "Terrestrial")
    ui.ui_set("mass", 60)
    drag_world(ui, 50, 20, 150, -30)
    [body] = ui.objects()
    assert (body["x"], body["y"]) == pytest.approx((50, 20))
    assert (body["mass"], body["type"]) == (60, "TERRESTRIAL")
    assert (body["xv"], body["yv"]) == pytest.approx((-0.2, 0.1))  # thrown back, like a slingshot


def test_asteroids_and_clouds_are_the_first_types_of_a_new_object(ui):
    use(ui, "New Object (N)")
    assert ui.ui()["object_type"]["items"] == ["Asteroid", "Gas cloud", "Rocky", "Terrestrial", "Gas Giant", "Brown Dwarf", "Star"]
    assert ui.ui_get("object_type") == "Rocky"
    ranges = {"Asteroid": (0.01, 4.99), "Gas cloud": (0.01, 4.99), "Rocky": (5, 19.9), "Terrestrial": (20, 119), "Gas Giant": (120, 399), "Star": (600, 3999)}
    for kind in "Asteroid", "Star", "Gas cloud", "Rocky", "Asteroid", "Terrestrial", "Asteroid", "Gas Giant", "Rocky":
        ui.ui_set("object_type", kind)
        slider = ui.ui()["mass"]
        assert slider["min"], kind
        assert (slider["min"], float(slider["value"])) == pytest.approx((ranges[kind][0],) * 2), kind
        assert slider["max"] == pytest.approx(ranges[kind][1]), kind
        step = (slider["max"] - slider["min"]) / 4
        ui.ui_set("mass", slider["min"] + step * 1.1)
        value = float(ui.ui_get("mass"))
        unit = {"Asteroid": 0.01, "Gas cloud": 0.01, "Rocky": 0.1}.get(kind, 1)
        assert value / unit == pytest.approx(round(value / unit), abs=1e-3) and value > slider["min"], kind


MADE_OF = ["Rock world", "Iron world", "Desert world", "Earth-like", "Ocean world", "Carbon world", "Methane world", "Sulphur world",
           "Radioactive world", "Diamond world", "Gold world", "Ruby world"]


def test_choose_what_a_new_world_is_made_of(ui):
    for tool in "New Object (N)", "New Object in orbit (O)", "Adv Object in orbit (A)":
        use(ui, tool)
        for kind in "Rocky", "Star", "Terrestrial", "Asteroid", "Rocky", "Gas cloud", "Rocky":
            ui.ui_set("object_type", kind)
            ui.flush()
            widgets = ui.ui()
            above = widgets["object_type"]
            assert ("object_made_of" in widgets) == (kind in ("Rocky", "Terrestrial")), kind
            if "object_made_of" in widgets:
                assert widgets["object_made_of"]["items"] == ["Random"] + MADE_OF
                assert widgets["object_made_of"]["y"] >= above["y"] + above["height"]
                above = widgets["object_made_of"]
            assert 0 < widgets["mass"]["y"] - above["y"] - above["height"] < 10, "the slider is right below"
    use(ui, "Info (I)")
    assert "object_made_of" not in ui.ui()

    # At a mild place, and far away for what has to be cold. 500 from the star is about 320 K.
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    ui.flush()
    use(ui, "New Object (N)")
    for type in "Rocky", "Terrestrial":
        ui.ui_set("object_type", type)
        for kind in MADE_OF:
            ui.ui_set("object_made_of", kind)
            x = 1800 if kind == "Methane world" else 500
            ui.cmd(f"CAM TO {x} 0 1280 0")
            ui.flush()
            click_world(ui, x, 0)
            ui.flush()
            [world] = [o for o in ui.objects() if o["id"] != star]
            assert (world["class"], world["type"]) == (kind, type.upper())
            assert world["radius"] == pytest.approx(world_radius(world), rel=1e-4)
            ui.cmd(f"REMOVE {world['id']}")
            ui.step(1)
    ui.ui_set("object_type", "Star")
    ui.ui_set("object_type", "Rocky")
    assert ui.ui_get("object_made_of") == "Ruby world", "the choice stays"


def test_chosen_world_with_the_orbit_tools(ui):
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    use(ui, "New Object in orbit (O)")
    ui.ui_set("object_made_of", "Gold world")
    drag_world(ui, 0, 0, 300, 0)
    use(ui, "Adv Object in orbit (A)")
    ui.ui_set("object_made_of", "Iron world")
    click_world(ui, 0, 0)
    with ui.hold_key("LCTRL"):
        click_world(ui, 0, 250)
    ui.flush()
    assert [o["class"] for o in ui.objects() if o["id"] != star] == ["Gold world", "Iron world"]


def test_random_world_is_as_if_nothing_was_chosen(ui):
    """The same random numbers as for a body from a script."""
    made = []
    for by_hand in False, True:
        ui.reset(seed=5)
        ui.ui_set("object_made_of", "Gold world")
        ui.ui_set("object_made_of", "Random")
        for x in range(0, 250, 50):
            if by_hand:
                click_world(ui, x, 0)
            else:
                ui.add(x, 0, 0, 0, 5)
        ui.flush()
        made.append([o["made_of"] for o in ui.objects()])
    assert made[0] == made[1] and made[0][0] != made[0][1]


def test_preview_is_as_large_as_the_world(ui, tmp_path):
    from PIL import Image
    use(ui, "New Object (N)")
    ui.ui_set("object_type", "Terrestrial")
    ui.ui_set("mass", 119)
    for kind in "Gold world", "Methane world":
        ui.cmd("CAM TO 0 0 80 0")
        ui.ui_set("object_made_of", kind)
        ui.move(640, 360)
        ui.press()
        ui.flush()
        image = Image.open(ui.shot(tmp_path / "preview.png")).convert("RGB")
        width = sum(image.getpixel((x, 365))[0] > 50 for x in range(300, 1000))
        ui.release()
        ui.flush()
        [world] = ui.objects()
        assert width / 16 == pytest.approx(2 * world["radius"], rel=0.02), kind
        ui.cmd("RESET")


def test_predicted_path_has_no_tides_without_gravity(ui, tmp_path):
    from PIL import Image
    ui.add(0, 0, 0, 0, 4000, "BLACKHOLE")
    use(ui, "New Object (N)")
    ui.ui_set("object_type", "Terrestrial")
    orange = {}
    for gravity in 1, 0:
        ui.cmd(f"SET gravity {gravity}")
        ui.move(*ui.world_to_window(135, 0))
        ui.press()
        ui.move(*ui.world_to_window(135, 200))
        ui.flush()
        image = Image.open(ui.shot(tmp_path / f"path_{gravity}.png")).convert("RGB")
        orange[gravity] = sum(r > 200 and 100 < g < 180 and b < 40 for r, g, b in image.crop((400, 60, 1240, 660)).getdata())
        ui.cmd("MOUSE MOVE 640 5")
        ui.release()
        for o in ui.objects():
            if o["mass"] < 4000:
                ui.cmd(f"REMOVE {o['id']}")
        ui.step(1)
    assert orange[1] > 20 and orange[0] == 0, orange


def test_predicted_path_is_straight_without_gravity(ui, tmp_path):
    """Also of the other bodies: the one that crosses the path straight ahead is hit."""
    from PIL import Image
    ui.add(150, 0, 0, 0, 1000, "STAR")
    ui.add(0, -200, 0, 0.1, 100)
    ui.cmd("SET gravity 0")
    ui.cmd("CAM TO 0 0 1280 0")
    use(ui, "New Object (N)")
    ui.ui_set("object_type", "Rocky")
    ui.ui_set("mass", 10)
    ui.move(*ui.world_to_window(-400, 200))
    ui.press()
    ui.move(*ui.world_to_window(-450, 200))  # thrown to the right at 0.1
    ui.flush()
    image = Image.open(ui.shot(tmp_path / "straight.png")).convert("RGB")
    ui.cmd("MOUSE MOVE 640 5")
    ui.press_key("I")
    ui.release()
    start_x, start_y = ui.world_to_window(-400, 200)
    meet_x, _ = ui.world_to_window(0, 200)
    path = [(x, y) for x in range(start_x + 20, 1240) for y in range(60, 660)
            if (lambda r, g, b: r > 200 and g < 40 and b < 40)(*image.getpixel((x, y)))]
    assert path
    assert max(x for x, _ in path) == pytest.approx(meet_x, abs=20), "ends where they collide"
    assert all(abs(y - start_y) <= 1 for x, y in path if x < meet_x - 20)


def test_predicted_path_of_the_ship_is_straight_without_gravity(ui, tmp_path):
    """A ship at rest stays: its path has no length."""
    from PIL import Image
    ui.add(0, 0, 0, 0, 1000, "STAR")
    ui.cmd("CAM TO 0 0 1280 0")
    use(ui, "Spawn ship (S)")
    click_world(ui, 0, 250)
    ui.press_key("RCTRL")  # grapple
    ui.press_key("RCTRL")  # trajectory prediction
    with ui.hold_key("SPACE"):
        ui.step(1)
    blue = {}
    for gravity in 1, 0:
        ui.cmd(f"SET gravity {gravity}")
        ui.step(1)
        x, y = ui.world_to_window(0, 200)
        image = Image.open(ui.shot(tmp_path / f"ship_{gravity}.png")).convert("RGB")
        blue[gravity] = sum(b > 60 and b > r + 30 for r, g, b in image.crop((x - 8, y - 25, x + 8, y + 25)).getdata())
    assert blue[1] > 20 and blue[0] == 0, blue


def test_throw_an_asteroid(ui):
    use(ui, "New Object (N)")
    ui.ui_set("object_type", "Asteroid")
    texts = []
    for mass in 0.01, 0.57, 4.99:
        ui.ui_set("mass", mass)
        ui.flush()
        texts.append(ui.ui_get("tool_info").split())
    assert texts == [["Mass:", "0.01"], ["Mass:", "0.57"], ["Mass:", "4.99"]]
    ui.ui_set("mass", 0.04)
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    ui.move(*ui.world_to_window(300, 0))
    ui.press()
    ui.move(*ui.world_to_window(300, -100))
    ui.flush()
    assert "Simulating: 1 bodies" in ui.ui_get("tool_info")
    ui.release()
    [rock] = [o for o in ui.objects() if o["id"] != star]
    assert (rock["mass"], rock["yv"]) == pytest.approx((0.04, 0.2))
    assert rock["type"] == "ROCKY" and rock["radius"] == pytest.approx(world_radius(rock), rel=1e-4) and "asteroid" in rock["class"].lower(), rock["class"]
    ui.step(500)
    assert ui.object(rock["id"])["mass"] == pytest.approx(0.04) and not ui.history()
    ui.cmd(f"CAM FOLLOW {rock['id']} 20 0")
    ui.flush()
    ui.select(rock["id"])
    ui.flush()
    rows = dict(info_rows(ui))
    assert (rows["Mass"], rows["Radius"], rows["Type"]) == ("<0.1", "0.7", rock["class"])


def test_add_gas_clouds(ui, tmp_path):
    from PIL import Image
    ui.ui_set("tools", "New Object (N)")
    ui.ui_set("object_type", "Gas cloud")
    ui.ui_set("mass", 3)
    ui.cmd("CAM TO 0 0 128 0")
    ui.move(640, 360)
    ui.press()
    ui.flush()
    image = Image.open(ui.shot(tmp_path / "preview.png")).convert("RGB")
    assert image.getpixel((640 + 100, 360))[0] > 60 > image.getpixel((640 + 130, 360))[0], "the preview has its size, 11.5"
    ui.release()
    ui.cmd("CAM TO 0 0 1280 0")
    ui.ui_set("tools", "New Object in orbit (O)")
    star = ui.add(-400, 0, 0, 0, 1000, "STAR")
    ui.flush()
    drag_world(ui, -400, 0, -400, 300)
    ui.ui_set("tools", "Adv Object in orbit (A)")
    click_world(ui, -400, 0)
    with ui.hold_key("LCTRL"):
        click_world(ui, -400, -300)
    ui.flush()
    clouds = [o for o in ui.objects() if o["id"] != star]
    assert len(clouds) == 3
    for o in clouds:
        assert "cloud" in o["class_text"] and o["made_of"]["gas"] == pytest.approx(0.75, abs=0.01)
        assert (o["mass"], o["radius"]) == pytest.approx((3, 8 * 3 ** (1 / 3)), rel=1e-3)
    ui.cmd("CAM TO 0 0 200 0")
    ui.flush()
    ui.select(clouds[0]["id"])
    ui.flush()
    rows = dict(info_rows(ui))
    assert rows["Type"] == "Gas cloud" and "Core" not in rows


@pytest.mark.parametrize("gas, name", [(18, "Dust cloud"), (49, "Dust cloud"), (51, "Gas cloud"), (75, "Gas cloud")])
def test_a_cloud_is_named_by_what_most_of_it_is(ui, gas, name):
    cloud = ui.add(0, 0, 0, 0, 3)
    ui.flush()
    ui.cmd(f"COMPOSE {cloud} rock={100 - gas} gas={gas}")
    ui.cmd("CAM TO 0 0 200 0")
    ui.flush()
    ui.select(cloud)
    ui.flush()
    rows = dict(info_rows(ui))
    assert rows["Type"] == name and "Core" not in rows
    assert ui.object(cloud)["class_text"] == "A thin cloud, too light to pull itself together."


def test_the_clouds_of_a_proto_system_are_dust_clouds(ui, tmp_path):
    use(ui, "Proto-system (G)")
    ui.cmd("CAM TO 0 0 2000 0")
    drag_world(ui, 0, 0, 500, 0)
    ui.ui_set("tools", "Info (I)")
    clouds = [o for o in ui.objects() if "cloud" in o["class_text"]]
    cloud = max(clouds, key=lambda o: min(math.dist((o["x"], o["y"]), (p["x"], p["y"])) for p in ui.objects() if p["id"] != o["id"]))
    ui.cmd(f"CAM TO {cloud['x']} {cloud['y']} 400 0")
    ui.flush()
    ui.select(cloud["id"])
    ui.flush()
    assert dict(info_rows(ui))["Type"] == "Dust cloud"
    ui.shot(tmp_path / "dust_cloud.png")


def test_asteroids_in_orbit(ui):
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    use(ui, "New Object in orbit (O)")
    ui.ui_set("object_type", "Asteroid")
    ui.ui_set("mass", 0.04)
    drag_world(ui, 0, 0, 300, 0)
    use(ui, "Adv Object in orbit (A)")
    click_world(ui, 0, 0)
    with ui.hold_key("LCTRL"):
        click_world(ui, 0, 250)
    rocks = [o for o in ui.objects() if o["id"] != star]
    assert [o["mass"] for o in rocks] == pytest.approx([0.04, 0.04])
    ui.step(3000)
    center = ui.object(star)
    for rock, distance in zip(rocks, (300, 250)):
        o = ui.object(rock["id"])
        assert math.hypot(o["x"] - center["x"], o["y"] - center["y"]) == pytest.approx(distance, rel=0.05)


def test_place_an_object_in_orbit(ui):
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    use(ui, "New Object in orbit (O)")
    ui.ui_set("mass", 5)
    drag_world(ui, 0, 0, 300, 0)
    [planet] = [o for o in ui.objects() if o["id"] != star]
    center = ui.object(star)
    assert (planet["x"], planet["y"]) == pytest.approx((300, 0), abs=0.01)
    speed = math.hypot(planet["xv"] - center["xv"], planet["yv"] - center["yv"])
    assert speed == pytest.approx(math.sqrt(G * 1005 / 300), rel=0.02)
    assert abs(ui.metrics()["momentum_y"]) < 0.01
    ui.step(3000)
    a, b = ui.object(star), ui.object(planet["id"])
    assert math.hypot(a["x"] - b["x"], a["y"] - b["y"]) == pytest.approx(300, rel=0.05)


def test_orbit_let_go_on_the_parent_places_nothing(ui):
    """On its centre the new body would get an endless speed, and everything NaN."""
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    use(ui, "New Object in orbit (O)")
    inside = ui.object(star)["radius"] - 1
    for x in 0, inside:
        click_world(ui, x, 0)
        drag_world(ui, 0, 0, x, 0)
    ui.step(2)
    [body] = ui.objects()
    assert (body["id"], body["x"], body["xv"], body["yv"]) == (star, 0, 0, 0)
    drag_world(ui, 0, 0, inside + 3, 0)
    assert len(ui.objects()) == 2


def test_advanced_orbit_on_the_centre_places_nothing(ui):
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    use(ui, "Adv Object in orbit (A)")
    click_world(ui, 0, 0)
    with ui.hold_key("LCTRL"):
        click_world(ui, 0, 0)
        ui.step(2)
        [body] = ui.objects()
        assert (body["id"], body["x"], body["xv"], body["yv"]) == (star, 0, 0, 0)
        click_world(ui, 0, 300)  # the star is still picked
    assert len(ui.objects()) == 2


def test_place_an_object_around_two_others(ui):
    pair = [ui.add(-60, 0, 0, 0.1, 500, "STAR"), ui.add(60, 0, 0, -0.1, 500, "STAR")]
    use(ui, "Adv Object in orbit (A)")
    ui.ui_set("mass", 5)
    click_world(ui, -60, 0)
    click_world(ui, 60, 0)
    with ui.hold_key("LCTRL"):
        click_world(ui, 0, 300)
    [planet] = [o for o in ui.objects() if o["id"] not in pair]
    assert (planet["x"], planet["y"]) == pytest.approx((0, 300), abs=0.01)
    assert math.hypot(planet["xv"], planet["yv"]) == pytest.approx(math.sqrt(G * 1005 / 300), rel=0.02)


def test_remove_an_object(ui):
    gone, kept = ui.add(0, 0, 0, 0, 100), ui.add(300, 0, 0, 0, 100)
    use(ui, "Remove object (D)")
    click_world(ui, 150, 200)  # empty space
    ui.step(1)
    assert ui.metrics()["bodies"] == 2
    click_world(ui, 0, 0)
    ui.step(1)
    assert [o["id"] for o in ui.objects()] == [kept] != [gone]


def test_explode_an_object(ui):
    body = ui.add(0, 0, 0, 0, 400)
    use(ui, "Explode object (C)")
    click_world(ui, 0, 0)
    ui.step(1)
    assert body not in [o["id"] for o in ui.objects()]
    assert ui.metrics()["particles"] > 1000


# From 8 on a body leaves pieces, one for every 4 of its mass.
@pytest.mark.parametrize("mass, pieces", [(1, 0), (4.1, 0), (7.9, 0), (8.1, 2)])
def test_exploding_destroys_light_bodies_too(ui, mass, pieces):
    body = ui.add(0, 0, 0, 0, mass)
    ui.select(body)  # Object Info has to let go of it
    use(ui, "Explode object (C)")
    click_world(ui, 0, 0)
    ui.step(1)
    ui.flush()
    left = ui.objects()
    assert body not in [o["id"] for o in left] and "object_info" not in ui.ui()
    assert ui.metrics()["particles"] > 0
    assert len(left) == pieces
    assert sum(o["mass"] for o in left) == pytest.approx(mass if pieces else 0)


def test_a_destroyed_body_does_not_explode_again_while_paused(ui):
    ui.add(0, 0, 0, 0, 1)
    use(ui, "Explode object (C)")
    click_world(ui, 0, 0)
    ui.flush()
    dust = ui.metrics()["particles"]
    click_world(ui, 0, 0)
    ui.flush()
    assert ui.metrics()["particles"] == dust > 0


@pytest.mark.parametrize("mass, destroyed", [(2, True), (5, True), (150, False)])
def test_a_shot_of_the_ship_leaves_nothing_of_a_small_body(ui, mass, destroyed):
    """A short press shoots with power 1, enough for a mass below 100."""
    ui.cmd("SET gravity 0")
    body = ui.add(0, 0, 0, 0, mass)
    use(ui, "Spawn ship (S)")
    click_world(ui, -100, 0)  # it looks to the right
    ui.step(50)  # a shot of an earlier ship has cooled down
    while "Energy cannon" not in ui.ui_get("ship_tool"):  # an earlier test may have switched
        ui.press_key("RCTRL")
    with ui.hold_key("SPACE"):
        ui.step(1)
    ui.step(150)
    ui.flush()
    assert ui.metrics()["particles"] > 0, "the shot arrived"
    assert [(o["id"], o["mass"]) for o in ui.objects()] == ([] if destroyed else [(body, mass)])


ORBIT_HINTS = {
    "New Object in orbit (O)": "Select type/mass, then drag from the parent to the orbit.",
    "Adv Object in orbit (A)": "Select type/mass, select objects, then Ctrl-Click to place in orbit.",
}


@pytest.mark.parametrize("tool", ORBIT_HINTS)
def test_the_orbit_tools_say_how_they_are_used(ui, tool):
    use(ui, tool)
    ui.flush()
    widgets = ui.ui()
    assert widgets["tool_info"]["text"].splitlines() == ["Mass:   5.0", ORBIT_HINTS[tool]]
    box, below = widgets["tool_info"], widgets["object_type"]
    assert box["height"] > 60 and below["y"] >= box["y"] + box["height"], "the lists move down"
    use(ui, "New Object (N)")
    ui.flush()
    assert ui.ui_get("tool_info").splitlines() == ["Mass:   5.0"]
    assert ui.ui()["tool_info"]["height"] < 30


def test_the_rings_hint_says_how_rings_are_added(ui):
    use(ui, "Rings (Q)")
    ui.flush()
    assert ui.ui_get("tool_info") == "Drag from an object to the inner edge, then click the outer edge."


def test_add_rings(ui):
    planet = ui.add(0, 0, 0, 0, 100)
    use(ui, "Rings (Q)")
    drag_world(ui, 0, 0, 60, 0)   # inner edge
    assert ui.metrics()["particles"] == 0
    click_world(ui, 100, 0)       # outer edge
    assert ui.metrics()["particles"] == 500  # 0.05 * outer²
    assert [o["id"] for o in ui.objects()] == [planet]


def test_proto_system(ui):
    use(ui, "Proto-system (G)")
    drag_world(ui, 0, 0, 200, 0)
    bodies = ui.objects()
    assert len(bodies) > 50
    assert all(math.hypot(o["x"], o["y"]) <= 201 for o in bodies)


def test_a_proto_system_is_a_field_of_clouds_that_becomes_a_star_and_worlds(ui):
    use(ui, "Proto-system (G)")
    ui.cmd("CAM TO 0 0 2000 0")
    drag_world(ui, 0, 0, 500, 0)
    _, *rest = sorted(ui.objects(), key=lambda o: -o["mass"])
    clouds = [o for o in rest if "cloud" in o["class_text"]]
    assert 0.72 < len(clouds) / len(rest) < 0.76
    ui.cmd("SET timestep 10")
    ui.step(4000)
    star, *rest = sorted(ui.objects(), key=lambda o: -o["mass"])
    assert star["type"] == "STAR"
    assert [o for o in rest if o["mass"] >= 5 and o["made_of"]["gas"] < 0.15], "solid worlds"


def test_proto_system_click_makes_nothing(ui):
    use(ui, "Proto-system (G)")
    click_world(ui, 0, 0)
    assert ui.objects() == []
    ui.move(500, 360)  # the view moves under a still mouse, as when it follows a body
    ui.press()
    ui.cmd("CAM PAN 3 0 0")
    ui.release()
    assert ui.objects() == []


@pytest.mark.parametrize("wheel", [0, 50, 100])  # zoom ticks: the wheel goes further in than CAM does
def test_proto_system_tiny_drags_make_real_bodies(ui, wheel):
    use(ui, "Proto-system (G)")
    for pixels in (1, 2, 3, 6):
        ui.reset(seed=5)
        ui.cmd("CAM TO 0 0 1280 0")
        ui.move(640, 360)
        for _ in range(wheel):
            ui.wheel(1)
        ui.drag(640, 360, 640 + pixels, 360)
        for body in ui.objects():
            assert body["mass"] > 0
            assert all(math.isfinite(body[k]) for k in ("x", "y", "xv", "yv", "mass", "radius"))
        assert ui.metrics()["invalid_bodies"] == 0


def test_generate_system(ui):
    use(ui, "Generate system (H)")
    drag_world(ui, 100, 0, 600, 0)
    bodies = ui.objects()
    star = max(bodies, key=lambda o: o["mass"])
    assert star["type"] == "STAR" and len(bodies) > 1
    assert (star["x"], star["y"]) == pytest.approx((100, 0), abs=5)


def generate(ui, seed, radius):
    """Drag out a system of this radius around 0, 0 (0: a click). Returns centre, other bodies, dust."""
    use(ui, "Generate system (H)")
    ui.reset(seed=seed)
    ui.cmd(f"CAM TO 0 0 {(radius or 300) * 1280 / 300} 0")
    ui.move(640, 360)
    ui.press()
    if radius:
        ui.move(940, 360)
    ui.release()
    ui.flush()
    bodies = ui.objects()
    centre = max(bodies, key=lambda o: o["mass"])
    return centre, [o for o in bodies if o is not centre], ui.dump()["particles"]


@pytest.mark.parametrize("radius", [1, 15, 50, 100, 150, 300, 400, 500, 1000, 2000, 4000])
def test_a_generated_system_starts_inside_its_circle(ui, radius):
    for seed in range(1, 6):
        centre, others, dust = generate(ui, seed, radius)
        for body in [centre, *others]:
            assert math.hypot(body["x"], body["y"]) <= radius * 1.001 + body["radius"], (seed, body)
        for p in dust:
            assert math.hypot(p["x"], p["y"]) <= radius * 1.001, (seed, p)


@pytest.mark.parametrize("radius", [1, 10, 30, 50])
def test_a_small_proto_system_starts_inside_its_circle(ui, radius):
    for seed in range(1, 6):
        use(ui, "Proto-system (G)")
        ui.reset(seed=seed)
        ui.cmd(f"CAM TO 0 0 {radius * 1280 / 300} 0")
        ui.drag(640, 360, 940, 360)
        ui.flush()
        for body in ui.objects():
            assert math.hypot(body["x"], body["y"]) <= radius * 1.001 + body["radius"], (seed, body)


def proto_system(ui, radius, seed):
    """Drag a proto-system of this radius around 0, 0. Returns the centre and the other bodies."""
    use(ui, "Proto-system (G)")
    ui.reset(seed=seed)
    ui.cmd(f"CAM TO 0 0 {radius * 1280 / 300} 0")
    ui.drag(640, 360, 940, 360)
    ui.flush()
    centre, *rest = sorted(ui.objects(), key=lambda o: -o["mass"])
    return centre, rest


def proto_plan(radius):
    """Space::protoPlan, which the text beside the mouse shows: bodies around the centre and about the mass."""
    total = 133.9 * radius ** (1 / 3)
    rest = total - min(total * 0.46, 595)
    objects = max(1, round(min(0.8 * radius, max(0.55 * radius, rest / 3))))
    return objects, total * min(1, objects * 3 / rest)


@pytest.mark.parametrize("radius", [100, 200, 600, 1500])
def test_a_proto_system_is_what_its_preview_says(ui, radius):
    for seed in range(1, 4):
        centre, rest = proto_system(ui, radius, seed)
        objects, mass = proto_plan(radius)
        assert len(rest) == objects
        assert centre["mass"] + sum(o["mass"] for o in rest) == pytest.approx(mass, rel=0.12)
        assert centre["mass"] <= 595.001 and (centre["x"], centre["y"]) == pytest.approx((0, 0), abs=0.01)
        assert max(o["mass"] for o in rest) < 5, "only the centre starts at 5 or more"
        assert all(math.hypot(o["x"], o["y"]) <= radius * 1.001 for o in rest)


@pytest.mark.parametrize("radius", [100, 600, 2000])
def test_a_proto_system_starts_near_the_speed_of_a_round_orbit_at_every_distance(ui, radius):
    quarters = [[], [], [], []]
    for seed in range(1, 6):
        centre, rest = proto_system(ui, radius, seed)
        rest.sort(key=lambda o: math.hypot(o["x"], o["y"]))
        inside = centre["mass"]
        for i, o in enumerate(rest):
            r = math.hypot(o["x"], o["y"])
            round_orbit = math.sqrt(G * (inside + o["mass"] / 2) / r)
            quarters[4 * i // len(rest)].append((o["x"] * o["yv"] - o["y"] * o["xv"]) / r / round_orbit)
            inside += o["mass"]
    assert [sum(q) / len(q) for q in quarters] == pytest.approx([0.97] * 4, abs=0.1)


def test_the_same_seed_makes_the_same_proto_system(ui):
    def made(seed):
        centre, rest = proto_system(ui, 300, seed)
        return [(o["x"], o["y"], o["xv"], o["yv"], o["mass"], o["made_of"]) for o in [centre, *rest]]

    first = made(4)
    assert made(4) == first and made(5) != first


def test_a_huge_proto_system_is_made(ui):
    centre, rest = proto_system(ui, 5000, 1)
    assert len(rest) == proto_plan(5000)[0] and ui.metrics()["invalid_bodies"] == 0


def test_a_shaky_click_is_a_click(ui):
    def system(tool, pixels):
        use(ui, tool)
        ui.reset(seed=5)
        ui.cmd("CAM TO 0 0 1280 0")
        ui.drag(640, 360, 640 + pixels, 360)
        ui.flush()
        return [(o["x"], o["y"], o["mass"]) for o in ui.objects()]

    click = system("Generate system (H)", 0)
    assert len(click) > 20 and system("Generate system (H)", 4) == click
    assert system("Generate system (H)", 5) != click
    assert system("Proto-system (G)", 4) == []
    assert system("Proto-system (G)", 6) != []


# How many planets a circle holds, spread over it, with the belt at its edge.
@pytest.mark.parametrize("radius, planets", [(1000, 3), (1500, 3), (2100, 4), (4000, 4), (6100, 5), (10100, 6)])
def test_a_big_circle_is_filled(ui, radius, planets):
    for seed in range(1, 4):
        star, others, dust = generate(ui, seed, radius)
        apart = lambda a, b: math.hypot(a["x"] - b["x"], a["y"] - b["y"])
        big = sorted((o for o in others if o["mass"] > 0.035), key=lambda o: -o["mass"])
        found = []  # a moon is inside the Hill sphere of a planet already counted
        for body in big:
            if not any(apart(body, p) < 0.4 * apart(p, star) * (p["mass"] / (3 * star["mass"])) ** (1 / 3) for p in found):
                found.append(body)
        assert len(found) == planets, seed
        assert max(apart(o, star) for o in others) > 0.9 * radius


# What a circle holds: centre, how many bodies of at least mass 10 (habitable worlds) and belt.
@pytest.mark.parametrize("radius, centre_type, bodies, habitable, belt", [
    (1, "ROCKY", 0, False, False),
    (15, "ROCKY", 0, False, False),
    (50, "TERRESTRIAL", 1, False, False),
    (150, "BROWNDWARF", 1, True, False),
    (300, "BROWNDWARF", 2, True, False),
    (360, "STAR", 2, True, False),
    (500, "STAR", 3, True, False),
    (1000, "STAR", 4, True, True),
    (0, "STAR", 2, True, True),  # a click: the smallest complete system
])
def test_a_generated_system_fits_what_it_can(ui, radius, centre_type, bodies, habitable, belt):
    centre, others, dust = generate(ui, 1, radius)
    big = [o for o in others if o["mass"] > 0.035]  # not asteroids
    assert (centre["type"], len(big)) == (centre_type, bodies)
    worlds = [o for o in big if o["mass"] >= 10]
    assert len(worlds) == habitable and all(w["temp"] == pytest.approx(288, abs=3) for w in worlds)
    assert (len(others) - len(big), len(dust) > 0) == ((24, True) if belt else (0, False))


SYSTEM_TOOLS = ["Proto-system (G)", "Generate system (H)"]


def make_system(ui, tool, throw=None, before_drag=False, after=(), width=None):
    """Drag out a system 300 pixels wide in a fresh space (width: of the view; the H tool gets room for a belt). throw: pixels the mouse moves on with Ctrl held.
    after: mouse moves in pixels once Ctrl is let go again (None keeps it held until the release).
    Returns its bodies and dust as (x, y, xv, yv, mass)."""
    use(ui, tool)  # before the seed is set: the New Object tool draws random numbers in every frame
    ui.reset(seed=5)
    width = width or (4000 if tool.startswith("Generate") else 1280)
    ui.cmd(f"CAM TO 0 0 {width} 0")
    x, y = 500, 360
    if before_drag:
        ui.cmd("KEYDOWN LCTRL")
        ui.held["LCTRL"] = "KEYUP LCTRL"
    ui.move(x, y)
    ui.press()
    x += 300
    ui.move(x, y)
    if throw is not None:
        ui.cmd("KEYDOWN LCTRL")
        ui.held["LCTRL"] = "KEYUP LCTRL"
        x, y = x + throw[0], y + throw[1]
        ui.move(x, y)
        if after is not None:
            ui.cmd(ui.held.pop("LCTRL"))
            for dx, dy in after:
                x, y = x + dx, y + dy
                ui.move(x, y)
    ui.release()
    ui.release_all()
    ui.flush()
    dump = ui.dump()
    keys = ("x", "y", "xv", "yv")
    return ([tuple(b[k] for k in keys) + (b["mass"],) for b in dump["bodies"]],
            [tuple(p[k] for k in keys) for p in dump["particles"]])


def assert_same_but_moving(moved, at_rest, velocity):
    """The same bodies and dust in the same places, all with this velocity on top."""
    for some, still in zip(moved, at_rest):
        assert len(some) == len(still)
        for a, b in zip(some, still):
            assert a[:2] == b[:2] and a[4:] == b[4:]
            assert (a[2] - b[2], a[3] - b[3]) == pytest.approx(velocity, abs=1e-6)


@pytest.mark.parametrize("tool", SYSTEM_TOOLS)
def test_ctrl_gives_a_new_system_a_speed(ui, tool):
    at_rest = make_system(ui, tool)
    assert len(at_rest[0]) > 1 and (tool.startswith("Proto") or len(at_rest[1]) > 0)
    # Thrown backwards, 0.0005 per pixel. The size stays, whether Ctrl or the button is let go first.
    for after in (None, ()):
        assert_same_but_moving(make_system(ui, tool, throw=(30, -40), after=after), at_rest, (-0.015, 0.02))
    # The smallest step
    assert_same_but_moving(make_system(ui, tool, throw=(2, 0)), at_rest, (-0.001, 0))
    # Ctrl without moving, or already down before the drag, changes nothing.
    assert make_system(ui, tool, throw=(0, 0)) == at_rest
    assert make_system(ui, tool, before_drag=True) == at_rest


@pytest.mark.parametrize("tool", SYSTEM_TOOLS)
def test_after_ctrl_the_size_goes_on_from_where_it_was(ui, tool):
    at_rest = make_system(ui, tool)
    # Out to the side and back by the same amount: the size it had when Ctrl was pressed.
    bigger = make_system(ui, tool, throw=(100, 0), after=[(50, 0)])
    assert bigger != at_rest
    assert_same_but_moving(make_system(ui, tool, throw=(100, 0), after=[(50, 0), (-50, 0)]), at_rest, (-0.05, 0))


def test_the_speed_is_the_same_at_every_zoom(ui):
    for width in (320, 1280, 20000):
        at_rest = make_system(ui, "Generate system (H)", width=width)
        assert_same_but_moving(make_system(ui, "Generate system (H)", throw=(0, 48), width=width), at_rest, (0, -0.024))


def test_two_thrown_systems_circle_each_other(ui):
    ui.reset(seed=3, timestep=10)
    ui.cmd("CAM TO 0 0 6000 0")
    use(ui, "Generate system (H)")
    stars, systems = [], []
    for side in (-1, 1):
        known = {o["id"] for o in ui.objects()}
        x, y = ui.world_to_window(side * 1863, 0)
        ui.move(x, y)
        ui.press()
        ui.move(x + 85, y)  # 400 units: a small system, without belt
        with ui.hold_key("LCTRL"):
            ui.move(x + 85, y - side * 48)  # 0.024, one up and one down
            ui.release()
        ui.flush()
        new = [o for o in ui.objects() if o["id"] not in known]
        stars.append(max(new, key=lambda o: o["mass"])["id"])
        systems.append([o["id"] for o in new if o["mass"] > 1.5 and o["id"] != stars[-1]])
    assert all(systems)

    def distances():
        now = {o["id"]: o for o in ui.objects()}
        apart = lambda a, b: math.hypot(now[a]["x"] - now[b]["x"], now[a]["y"] - now[b]["y"])
        return apart(*stars), [apart(star, p) for star, planets in zip(stars, systems) for p in planets]

    def angle():
        a, b = (ui.object(s) for s in stars)
        return math.atan2(b["y"] - a["y"], b["x"] - a["x"])

    start_apart, start_orbits = distances()
    for _ in range(4):  # about a fifth of an orbit around each other
        ui.step(2500)
        apart, orbits = distances()  # a planet that is gone would raise here
        assert apart == pytest.approx(start_apart, rel=0.15)
        assert orbits == pytest.approx(start_orbits, rel=0.2)
    assert abs(angle()) > 1.0


def test_spawn_and_steer_the_ship(ui):
    assert ui.ask("CAM FOLLOW SHIP") == "ERR not found"
    use(ui, "Spawn ship (S)")
    click_world(ui, 100, 50)
    ui.move(*ui.world_to_window(0, 0))
    ui.cmd("CAM FOLLOW SHIP 0 0")

    def ship():
        ui.flush()
        return view(ui)[:2]
    assert ship() == pytest.approx([100, 50], abs=0.5)
    ui.step(50)
    assert ship() == pytest.approx([100, 50], abs=0.5), "moves only when steered"
    with ui.hold_key("UP"):
        ui.step(50)
    x, y = ship()
    assert math.hypot(x - 100, y - 50) > 2
    ui.step(50)
    assert math.hypot(ship()[0] - x, ship()[1] - y) > 2, "keeps drifting without thrust"


def shown(ui):
    """The body in Object Info; None without the panel."""
    if "object_info" not in ui.ui():
        return None
    name = ui.ui_get("object_info_name")
    [body] = [o["id"] for o in ui.objects() if o["name"] == name]
    return body


def info_click(ui, x, y, right_of=0):
    """A real click with the Info tool, right_of pixels beside (x, y), starting without a panel."""
    if "object_info" in ui.ui():
        ui.ui_close("object_info")
    wx, wy = ui.world_to_window(x, y)
    ui.click(wx + right_of, wy)
    ui.flush()
    return shown(ui)


@pytest.mark.parametrize("width, mass", [(1280, 0.05), (5120, 4)])
def test_info_hits_a_tiny_body_beside_it(ui, width, mass):
    ui.cmd(f"CAM TO 0 0 {width} 0")
    body = ui.add(0, 0, 0, 0, mass)
    ui.flush()
    assert 1 <= 2 * ui.object(body)["radius"] * 1280 / width <= 2, "pixels on the screen"
    use(ui, "Info (I)")
    assert info_click(ui, 0, 0, right_of=20) is None
    assert info_click(ui, 0, 0, right_of=8) == body


def test_info_takes_a_moon_before_the_giant_behind_it(ui):
    giant = ui.add(0, 0, 0, 0, 1000, "STAR")
    moon = ui.add(30, 0, 0, 0, 1)
    ui.flush()
    use(ui, "Info (I)")
    assert info_click(ui, 30, 0) == moon
    assert info_click(ui, 30, 0, right_of=8) == giant, "under the mouse goes before near"


def test_info_takes_the_planet_at_its_edge_beside_a_small_body(ui):
    planet = ui.add(0, 0, 0, 0, 1000, "STAR")
    small = ui.add(60, 0, 0, 0, 1)
    ui.flush()
    assert ui.object(planet)["radius"] == pytest.approx(53, abs=1)
    use(ui, "Info (I)")
    assert info_click(ui, 50, 0) == planet, "10 pixels from the small body, but on the planet"
    assert info_click(ui, 57, 0) == small


def test_info_takes_the_nearest_of_two_small_bodies(ui):
    left, right = ui.add(0, 0, 0, 0, 1), ui.add(14, 0, 0, 0, 1)
    ui.flush()
    use(ui, "Info (I)")
    assert info_click(ui, 9, 0) == right
    assert info_click(ui, 5, 0) == left


def test_info_chooses_at_the_press(ui):
    first = ui.add(0, 0, 0, 0, 100)
    ui.add(200, 0, 0, 0, 100)
    ui.flush()
    use(ui, "Info (I)")
    ui.move(*ui.world_to_window(0, 0))
    ui.press()
    ui.move(*ui.world_to_window(200, 0))  # another body comes under the held button
    assert shown(ui) == first
    ui.release()

    ui.ui_close("object_info")
    ui.move(*ui.world_to_window(100, 0))
    ui.press()
    ui.move(*ui.world_to_window(0, 0))
    assert shown(ui) is None, "pressed on empty space"
    ui.release()


# --- easier clicks with the other tools ----------------------------------------

def tiny(ui, x=0, y=0, xv=0):
    """A body 1-2 pixels wide on the screen."""
    body = ui.add(x, y, xv, 0, 0.05)
    ui.flush()
    assert 1 <= 2 * ui.object(body)["radius"] <= 2
    return body


def ids(ui):
    ui.step(1)
    return {o["id"] for o in ui.objects()}


@pytest.mark.parametrize("tool", ["Remove object (D)", "Explode object (C)"])
def test_remove_and_explode_reach_a_few_pixels(ui, tool):
    ui.cmd("CAM TO 0 0 5120 0")  # 4 units a pixel
    body = ui.add(0, 0, 0, 0, 4)
    ui.flush()
    assert 1 <= 2 * ui.object(body)["radius"] / 4 <= 2, "pixels on the screen"
    use(ui, tool)
    click_world(ui, 40, 0)  # 10 pixels
    assert body in ids(ui)
    click_world(ui, 16, 0)
    assert body not in ids(ui)


def test_remove_takes_one_body_a_click(ui):
    first, second, drifting = tiny(ui), tiny(ui, 100), tiny(ui, -250, 0, xv=1)
    use(ui, "Remove object (D)")
    ui.move(*ui.world_to_window(0, 0))
    ui.press()
    ui.move(*ui.world_to_window(100, 0))  # onto another body
    ui.move(*ui.world_to_window(-200, 0))
    ui.step(50)  # and one comes under the held button
    ui.flush()
    assert ui.object(drifting)["x"] == pytest.approx(-200, abs=4)
    ui.release()
    assert ids(ui) == {second, drifting}


def test_orbit_picks_a_tiny_body_beside_it(ui):
    body = tiny(ui)
    use(ui, "New Object in orbit (O)")
    ui.ui_set("mass", 5)
    drag_world(ui, 20, 0, 200, 0)
    assert ids(ui) == {body}
    click_world(ui, 8, 0)  # not moved: nothing is placed beside it
    assert ids(ui) == {body}
    drag_world(ui, 8, 0, 200, 0)
    [new] = ids(ui) - {body}
    assert ui.object(new)["x"] == pytest.approx(200, abs=3)


def test_orbit_picks_at_the_press(ui):
    body = tiny(ui)
    use(ui, "New Object in orbit (O)")
    ui.move(*ui.world_to_window(150, 0))
    ui.press()
    ui.move(*ui.world_to_window(0, 0))  # over the body with the button held
    ui.move(*ui.world_to_window(100, 0))
    ui.release()
    assert ids(ui) == {body}


def test_orbit_places_close_to_a_small_body(ui):
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    small = tiny(ui, 300)
    use(ui, "New Object in orbit (O)")
    ui.ui_set("mass", 5)
    drag_world(ui, 0, 0, 307, 0)
    [new] = ids(ui) - {star, small}
    assert ui.object(new)["x"] == pytest.approx(307, abs=1)


def test_rings_pick_a_tiny_body_beside_it(ui):
    tiny(ui)
    use(ui, "Rings (Q)")
    drag_world(ui, 20, 0, 60, 0)
    click_world(ui, 100, 0)
    assert ui.metrics()["particles"] == 0
    click_world(ui, 8, 0)  # not moved: no inner edge there
    click_world(ui, 100, 0)
    assert ui.metrics()["particles"] == 0
    drag_world(ui, 8, 0, 60, 0)
    click_world(ui, 100, 0)
    assert ui.metrics()["particles"] == 500


def test_the_outer_edge_of_rings_picks_nothing(ui):
    ui.add(0, 0, 0, 0, 100)
    tiny(ui, 107)
    use(ui, "Rings (Q)")
    drag_world(ui, 0, 0, 60, 0)
    ui.move(*ui.world_to_window(100, 0))  # beside the small body
    ui.press()
    ui.move(*ui.world_to_window(140, 0))  # still held: not a new drag from the small one
    ui.release()
    rings = ui.metrics()["particles"]
    click_world(ui, 180, 0)
    click_world(ui, 200, 0)
    assert ui.metrics()["particles"] == rings > 0


def ctrl_click(ui, x, y):
    with ui.hold_key("LCTRL"):
        click_world(ui, x, y)


def test_advanced_orbit_picks_a_tiny_body_beside_it(ui):
    body = tiny(ui)
    use(ui, "Adv Object in orbit (A)")
    ui.ui_set("mass", 5)
    click_world(ui, 20, 0)
    ctrl_click(ui, 0, 300)
    assert ids(ui) == {body}, "nothing picked: nothing to orbit"
    click_world(ui, 8, 0)
    click_world(ui, 8, 0)  # and lets go of it again
    ctrl_click(ui, 0, 300)
    assert ids(ui) == {body}
    click_world(ui, 8, 0)
    ctrl_click(ui, 0, 300)
    assert len(ids(ui)) == 2


def test_advanced_orbit_picks_one_of_two_overlapping(ui):
    giant = ui.add(0, 0, 0, 0, 1000, "STAR")
    moon = ui.add(30, 0, 0, 0, 1)
    use(ui, "Adv Object in orbit (A)")
    ui.ui_set("mass", 5)
    click_world(ui, 30, 0)
    ctrl_click(ui, 30, 250)
    assert len(ui.objects()) == 3
    assert (ui.object(giant)["xv"], ui.object(giant)["yv"]) == (0, 0), "only the moon was picked"
    assert math.hypot(ui.object(moon)["xv"], ui.object(moon)["yv"]) > 0


def test_advanced_orbit_places_close_to_a_small_body(ui):
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    small = tiny(ui, 0, 300)
    use(ui, "Adv Object in orbit (A)")
    ui.ui_set("mass", 5)
    click_world(ui, 0, 0)
    ctrl_click(ui, 7, 300)
    [new] = ids(ui) - {star, small}
    assert ui.object(new)["x"] == pytest.approx(7, abs=1)
    assert ui.object(small)["xv"] == pytest.approx(0, abs=1e-3), "not picked by the placing click"


def follow_text(ui):
    ui.flush()
    return ui.ui_get("follow_button")


def is_followed(ui, body):
    """The view stays on the body while it flies."""
    ui.step(20)
    ui.flush()
    at = ui.object(body)
    return view(ui)[:2] == pytest.approx([at["x"], at["y"]], abs=0.01)


def is_free(ui):
    ui.flush()
    before = view(ui)
    ui.step(20)
    ui.flush()
    if view(ui) != before:
        return False
    ui.drag(900, 200, 800, 150, button="RIGHT")
    moved = view(ui) != before
    ui.drag(800, 150, 900, 200, button="RIGHT")
    return moved


def test_follow_an_object(ui):
    body = ui.add(100, 0, 1, 0, 100)
    use(ui, "Info (I)")
    click_world(ui, 100, 0)
    assert follow_text(ui) == "Follow" and is_free(ui)
    ui.ui_click("follow_button")
    ui.step(200)
    ui.flush()
    assert ui.object(body)["x"] > 290
    assert follow_text(ui) == "Stop following" and is_followed(ui, body)
    ui.ui_click("follow_button")
    assert follow_text(ui) == "Follow" and is_free(ui)
    assert "Follow object (F)" not in ui.ui()["tools"]["items"]


@pytest.mark.parametrize("quick", [False, True])
def test_f_follows_the_body_in_object_info(ui, quick):
    press = ui.tap_key if quick else ui.press_key
    press("F")  # nothing to follow
    assert is_free(ui)
    body = ui.add(100, 0, 1, 0, 100)
    ui.select(body)
    press("F")
    assert follow_text(ui) == "Stop following" and is_followed(ui, body)
    assert ui.ui_get("tools") == "Info (I)", "F is no tool"
    press("F")
    assert follow_text(ui) == "Follow" and is_free(ui)


def test_f_follows_the_ship_when_no_object_info_is_open(ui):
    use(ui, "Spawn ship (S)")
    click_world(ui, 100, 50)
    use(ui, "New Object (N)")

    def on_the_ship():
        ui.flush()
        before = view(ui)[:2]
        with ui.hold_key("UP"):
            ui.step(30)
        ui.step(30)
        ui.flush()
        return view(ui)[:2] != before
    assert not on_the_ship()
    ui.press_key("F")
    assert view(ui)[:2] != [0, 0] and on_the_ship()

    body = ui.add(-300, 0, 0, 0, 100)  # its Object Info does not take the camera from the ship
    ui.select(body)
    assert follow_text(ui) == "Follow" and on_the_ship()
    ui.ui_close("object_info")
    assert on_the_ship(), "closing Object Info keeps the ship"
    ui.select(body)
    ui.press_key("F")  # something is followed: F stops, also with a body in Object Info
    assert follow_text(ui) == "Follow" and not on_the_ship()
    ui.press_key("F")
    assert follow_text(ui) == "Stop following" and is_followed(ui, body), "the shown body goes before the ship"


@pytest.mark.parametrize("followed", ["body", "ship"])
def test_dragging_the_view_stops_following(ui, followed):
    if followed == "body":
        body = ui.add(100, 0, 1, 0, 100)
        ui.select(body)
    else:
        use(ui, "Spawn ship (S)")
        click_world(ui, 100, 50)
        use(ui, "New Object (N)")
        with ui.hold_key("UP"):
            ui.step(30)  # it drifts on
    ui.press_key("F")
    ui.step(20)
    ui.flush()
    x, y, width, height = view(ui)
    assert (x, y) != (0, 0)

    ui.move(900, 200)
    ui.press("RIGHT")
    ui.move(860, 180)
    assert view(ui) == pytest.approx([x + 40, y + 20, width, height], abs=0.01), "what was grabbed stays under the mouse"
    ui.move(800, 150)
    assert view(ui) == pytest.approx([x + 100, y + 50, width, height], abs=0.01)
    ui.release("RIGHT")
    ui.step(20)
    ui.flush()
    assert view(ui) == pytest.approx([x + 100, y + 50, width, height], abs=0.01), "no longer following"
    if followed == "body":
        assert follow_text(ui) == "Follow"
    ui.press_key("F")  # nothing was followed any more, so this starts again
    ui.flush()
    assert view(ui)[:2] != pytest.approx([x + 100, y + 50], abs=0.01)


def test_a_right_press_without_movement_keeps_following(ui):
    body = ui.add(100, 0, 1, 0, 100)
    ui.select(body)
    ui.ui_click("follow_button")
    ui.click(900, 200, button="RIGHT")
    assert follow_text(ui) == "Stop following" and is_followed(ui, body)

    ui.move(900, 200)
    ui.press("RIGHT")
    ui.move(902, 202)  # 2.8 pixels
    assert follow_text(ui) == "Stop following" and is_followed(ui, body), "held while the body flies"
    x, y = view(ui)[:2]
    ui.move(904, 200)  # 4 from where it was pressed
    assert follow_text(ui) == "Follow"
    assert view(ui)[:2] == pytest.approx([x - 4, y], abs=0.01)
    ui.release("RIGHT")

    ui.move(900, 200)
    ui.press("RIGHT")
    ui.press_key("F")  # following starts in the middle of a drag
    ui.flush()
    assert is_followed(ui, body)
    x, y = view(ui)[:2]
    ui.move(880, 200)
    assert follow_text(ui) == "Follow"
    assert view(ui)[:2] == pytest.approx([x + 20, y], abs=0.01)
    ui.release("RIGHT")


def test_the_wheel_keeps_following(ui):
    body = ui.add(100, 0, 1, 0, 100)
    ui.select(body)
    ui.ui_click("follow_button")
    width = view(ui)[2]
    ui.wheel(1, 900, 200)
    ui.wheel(1)
    ui.flush()
    assert view(ui)[2] < width
    assert follow_text(ui) == "Stop following" and is_followed(ui, body)


def test_a_drag_from_a_panel_keeps_following(ui):
    body = ui.add(100, 0, 1, 0, 100)
    ui.select(body)
    ui.ui_click("follow_button")
    ui.flush()
    panel = ui.ui()["object_info"]
    x, y = panel["x"] + panel["width"] / 2, panel["y"] + panel["height"] / 2
    before = view(ui)
    ui.drag(x, y, 600, 200, button="RIGHT")
    ui.flush()
    assert view(ui) == before
    assert follow_text(ui) == "Stop following" and is_followed(ui, body)


@pytest.mark.parametrize("window", ["object_info", "object_editor"])
def test_closing_object_info_stops_following(ui, window):
    body = ui.add(100, 0, 1, 0, 100)
    ui.select(body)
    ui.ui_click("follow_button")
    assert is_followed(ui, body)
    if window == "object_editor":
        ui.ui_click("edit_button")
    ui.ui_close(window)
    assert "object_info" not in ui.ui() and is_free(ui)
    ui.select(body)
    assert follow_text(ui) == "Follow"


@pytest.mark.parametrize("window", ["object_editor", "object_info"])
def test_closing_a_window_of_the_editor_closes_it_for_good(ui, window):
    first, second = ui.add(100, 0, 0, 0, 100), ui.add(100, 200, 0, 0, 100)
    ui.cmd("SET gravity 0")
    ui.select(first)
    ui.ui_click("edit_button")
    ui.ui_close(window)  # the X of either one
    assert not {"object_editor", "object_info", "edit_button"} & set(ui.ui())
    ui.select(second)
    assert "object_info" in ui.ui() and "object_editor" not in ui.ui()
    ui.ui_click("edit_button")  # one click opens it
    ui.flush()
    assert "object_editor" in ui.ui()
    ui.ui_click("edit_button")


def test_the_open_editor_stays_for_another_selection(ui):
    first, second = ui.add(100, 0, 0, 0, 100), ui.add(100, 200, 0, 0, 100)
    ui.cmd("SET gravity 0")
    ui.select(first)
    ui.ui_click("edit_button")
    ui.select(second)
    assert "object_editor" in ui.ui()
    ui.ui_click("edit_button")


def test_another_selection_keeps_following_the_first_body(ui):
    first, second = ui.add(100, 0, 1, 0, 100), ui.add(100, 200, 1, 0, 100)
    ui.cmd("SET gravity 0")
    ui.select(first)
    ui.ui_click("follow_button")
    ui.select(second)
    assert follow_text(ui) == "Follow" and is_followed(ui, first)
    ui.select(first)
    assert follow_text(ui) == "Stop following"
    ui.select(second)
    ui.ui_click("follow_button")  # moves on to this one
    assert follow_text(ui) == "Stop following" and is_followed(ui, second)
    ui.select(first)
    assert follow_text(ui) == "Follow"
    ui.ui_close("object_info")  # also lets go of the other one
    assert is_free(ui)


def test_following_ends_when_the_body_or_the_scene_goes(ui):
    ui.cmd("SET gravity 0")
    first, second = ui.add(100, 0, 1, 0, 100), ui.add(100, 200, 1, 0, 100)
    ui.select(first)
    ui.ui_click("follow_button")
    ui.select(second)
    ui.cmd(f"REMOVE {first}")
    ui.step(1)
    assert follow_text(ui) == "Follow" and is_free(ui)

    ui.ui_click("follow_button")
    ui.cmd(f"REMOVE {second}")  # the shown and followed one
    ui.step(1)
    ui.flush()
    assert "object_info" not in ui.ui() and is_free(ui)

    for gone in "RESET", "CAM":
        ui.reset()
        body = ui.add(100, 0, 1, 0, 100)
        ui.select(body)
        ui.ui_click("follow_button")
        assert follow_text(ui) == "Stop following", gone
        if gone == "RESET":
            ui.cmd("RESET")
        else:
            ui.cmd("CAM TO 0 0 1280 0")
            assert follow_text(ui) == "Follow"
        ui.flush()
        assert is_free(ui), gone


def test_following_a_loaded_scene(ui, tmp_path):
    """As with the view before the button: the body with the same number stays followed, another scene lets go."""
    ui.cmd("SET gravity 0")
    ui.cmd(f"DUMP {(tmp_path / 'empty.json').as_posix()}")
    body = ui.add(100, 0, 1, 0, 100)
    ui.flush()
    ui.cmd(f"DUMP {(tmp_path / 'with.json').as_posix()}")
    ui.select(body)
    ui.ui_click("follow_button")
    ui.load(tmp_path / "with.json")
    ui.step(1)
    assert follow_text(ui) == "Stop following" and is_followed(ui, body)
    ui.load(tmp_path / "empty.json")
    ui.step(1)
    ui.flush()
    assert "object_info" not in ui.ui() and is_free(ui)


def test_info_tool_opens_and_closes_object_info(ui):
    ui.add(0, 0, 0, 0, 1000, "STAR")
    use(ui, "Info (I)")
    click_world(ui, 0, 300)
    assert "object_info" not in ui.ui()
    click_world(ui, 0, 0)
    shown = ui.ui()
    rows = {shown[f"object_info_label_{i}"]["text"]: shown[f"object_info_value_{i}"]["text"] for i in range(1, 6)}
    assert rows["Mass"] == "1000"
    assert "edit_button" in shown
    ui.ui_close("object_info")
    assert not {"object_info", "edit_button"} & set(ui.ui())


def test_small_masses_are_shown_with_one_decimal(ui):
    heavy = ui.add(-200, 0, 0, 0, 36.84, "GASGIANT")
    small = ui.add(0, 0, 0, 0, 0.37, "ROCKY")
    crumb = ui.add(200, 0, 0, 0, 0.01, "ROCKY")
    use(ui, "Info (I)")
    for x, text in ((-200, "36"), (0, "0.4"), (200, "<0.1")):
        click_world(ui, x, 0)
        shown = ui.ui()
        rows = {shown[f"object_info_label_{i}"]["text"]: shown[f"object_info_value_{i}"]["text"] for i in range(1, 6)}
        assert rows["Mass"] == text
        ui.ui_close("object_info")
    ui.ui_click("insight_button")
    ui.flush()
    # Heaviest first: sorted by the real mass, not by the text.
    masses = [row.split("\t")[2] for row in ui.ui()["insight_table"]["items"]]
    assert masses == ["36", "0.4", "<0.1"]
    ui.ui_close("system_insight")
    use(ui, "New Object (N)")
    ui.ui_set("mass", 5)
    ui.flush()
    assert "5.0" in ui.ui()["tool_info"]["text"]


def draw_bound(ui, *then):
    """Draw a boundary of radius 300 around (0, 100); the commands follow in the same packet as the release."""
    use(ui, "Bound (B)")
    ui.move(*ui.world_to_window(0, 100))
    ui.press()
    ui.move(*ui.world_to_window(300, 100))
    ui.batch(["MOUSE UP LEFT", *then])
    ui.held.clear()


def test_bound_removes_what_leaves_it(ui):
    inside, outside = ui.add(0, 0, 0, 0, 5), ui.add(500, 0, 0, 0, 5)
    draw_bound(ui, "STEP 2")  # found outside, then removed
    assert [o["id"] for o in ui.objects()] == [inside] != [outside]


def test_bound_starts_only_on_the_world(ui):
    ui.cmd("SET gravity 0")
    outside = ui.add(500, 0, 0, 0, 5)
    ui.ui_click("options_button")
    use(ui, "Bound (B)")
    panel = ui.ui()["options"]
    on_panel = panel["x"] + 5, panel["y"] + panel["height"] - 5
    click_world(ui, -500, 0)  # too small for a boundary, and nothing goes on from there
    ui.drag(*on_panel, *ui.world_to_window(-250, 0))
    ui.step(2)
    assert [o["id"] for o in ui.objects()] == [outside]
    ui.drag(*ui.world_to_window(-400, 0), *on_panel)  # begun on the world, it may end on a panel
    ui.step(2)
    assert not ui.objects()


def test_bound_survives_changing_an_option(ui):
    inside, outside = ui.add(0, 0, 0, 0, 5), ui.add(500, 0, 0, 0, 5)
    draw_bound(ui)
    ui.press_key("F8")
    ui.step(2)
    assert [o["id"] for o in ui.objects()] == [inside] != [outside]


def test_keys_choose_a_tool(ui):
    for key, tool in dict(O="New Object in orbit (O)", D="Remove object (D)", I="Info (I)", N="New Object (N)").items():
        ui.press_key(key)
        assert ui.ui_get("tools") == tool


TOOL_KEYS = dict(N="New Object (N)", O="New Object in orbit (O)", A="Adv Object in orbit (A)", D="Remove object (D)",
                 C="Explode object (C)", G="Proto-system (G)", H="Generate system (H)", S="Spawn ship (S)",
                 Q="Rings (Q)", I="Info (I)", B="Bound (B)")
TOGGLE_KEYS = dict(P="paused", F1="gui", F2="layer_gravity", F3="layer_temp", F4="layer_life", F6="layer_gravity_vectors",
                   F8="layer_trails", F9="system_insight", F10="layer_habitability", F11="layer_lagrange", F12="layer_orbit")


def check_hotkeys(ui, press):
    for key, tool in TOOL_KEYS.items():
        press(key)
        assert ui.ui_get("tools") == tool, key
    for key, setting in TOGGLE_KEYS.items():
        before = ui.cmd(f"GET {setting}")
        press(key)
        assert ui.cmd(f"GET {setting}") != before, key
        press(key)
        assert ui.cmd(f"GET {setting}") == before, key
    ui.cmd("SET timestep 20")
    press("PERIOD")
    assert ui.cmd("GET timestep") == "75"
    press("COMMA")
    assert ui.cmd("GET timestep") == "20"


@pytest.mark.parametrize("quick", [False, True])
def test_every_hotkey_works_with_one_press(ui, quick):
    """Also when the key is let go again before the next frame, which happens when the game is slow."""
    press = ui.tap_key if quick else ui.press_key
    check_hotkeys(ui, press)
    body = ui.add(0, 0, 0, 0, 30)
    press("F5")
    press("R")
    assert ui.metrics()["bodies"] == 0
    press("F7")
    assert [o["mass"] for o in ui.objects()] == [30], body


def test_a_hotkey_works_while_another_is_still_held(ui):
    """Fast typing: the next key goes down before the last one is up."""
    for held, key in ("NO", "ON", "IN", "NI", "BA", "AB", "DC", "CD"):
        with ui.hold_key(held):
            ui.cmd(f"KEYDOWN {key}")
            assert ui.ui_get("tools") == TOOL_KEYS[key], (held, key)
            ui.cmd(f"KEYUP {key}")
        assert ui.ui_get("tools") == TOOL_KEYS[key], (held, key)


def test_one_press_is_one_step_of_the_timestep(ui):
    """Windows sends the pressed key and the letter it types, and a held key again and again."""
    ui.cmd("SET timestep 2")
    for press in ui.press_key, ui.tap_key:
        for key, expected in (("PERIOD", "5"), ("PERIOD", "20"), ("COMMA", "5"), ("COMMA", "2")):
            press(key)
            assert ui.cmd("GET timestep") == expected
    with ui.hold_key("PERIOD"):
        for _ in range(3):
            ui.cmd("KEYDOWN PERIOD")  # as Windows repeats it
        ui.press_key("F2")  # another key
        ui.press_key("F2")
    assert ui.cmd("GET timestep") == "5"
    ui.press_key("PERIOD")  # let go in between, so a new press
    assert ui.cmd("GET timestep") == "20"


def test_moving_the_mouse_while_a_timestep_key_is_held_adds_no_steps(ui):
    ui.cmd("SET timestep 5")
    for key, expected in (("PERIOD", "20"), ("COMMA", "5")):
        with ui.hold_key(key):
            for i in range(5):
                ui.move(400 + 10 * i, 300)
        assert ui.cmd("GET timestep") == expected, key


def post_to_window(sim, message, x=0, y=0):
    """A message as Windows sends it for the real mouse or focus, only to the hidden windows of this game."""
    user32 = ctypes.WinDLL("user32")

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def post(window, _):
        process = wintypes.DWORD()
        user32.GetWindowThreadProcessId(wintypes.HWND(window), ctypes.byref(process))
        name = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(wintypes.HWND(window), name, 64)
        if process.value == sim.process.pid and name.value == "GravitySimulatorTest":
            user32.PostMessageW(wintypes.HWND(window), message, wintypes.WPARAM(0), wintypes.LPARAM(y << 16 | x))
        return True

    user32.EnumWindows(post, 0)


def test_real_window_events_do_not_disturb_a_script(ui):
    """Windows gives a hidden window the focus at times, which took away the click of a tool."""
    WM_SETFOCUS, WM_KILLFOCUS, WM_MOUSEMOVE = 7, 8, 0x200
    ui.cmd("SET timestep 10")
    with ui.hold_key("PERIOD"):
        for i in range(5):
            post_to_window(ui, WM_MOUSEMOVE, 10 + i, 10)
        ui.flush()
    assert ui.cmd("GET timestep") == "20"

    ui.add(0, 0, 0, 0, 40)
    use(ui, "Explode object (C)")
    ui.move(*ui.world_to_window(0, 0))
    ui.press()
    done = threading.Event()

    def change_focus():  # in every frame, so also in that of the release
        while not done.is_set():
            post_to_window(ui, WM_KILLFOCUS)
            post_to_window(ui, WM_SETFOCUS)

    focus = threading.Thread(target=change_focus)
    focus.start()
    try:
        ui.release()
    finally:
        done.set()
        focus.join()
    ui.step(1)
    assert ui.metrics()["bodies"] == 10


def test_hotkeys_with_ctrl_do_nothing(ui):
    with ui.hold_key("LCTRL"):
        for press in (ui.press_key, ui.tap_key):
            press("I")
            press("F2")
            press("PERIOD")
    assert (ui.ui_get("tools"), ui.cmd("GET layer_gravity"), ui.cmd("GET timestep")) == ("New Object (N)", "0", "1")


def test_hotkeys_work_after_using_the_panels(ui):
    body = ui.add(0, 0, 0, 0, 30, "TERRESTRIAL")
    ui.ui_click("options_button")
    for name in ("viz_density", "max_particles"):
        ui.ui_set(name, 60)
        check_hotkeys(ui, ui.press_key)
    ui.ui_close("options")
    use(ui, "New Object (N)")
    ui.ui_set("object_type", "Terrestrial")
    ui.ui_set("mass", 40)
    check_hotkeys(ui, ui.press_key)

    ui.select(body)
    ui.ui_click("edit_button")
    ui.ui_click("edit_life")  # opens the list
    ui.ui_click("edit_life")
    check_hotkeys(ui, ui.press_key)  # the list was used last, and the mouse is still on it
    ui.move(5, 5)
    check_hotkeys(ui, ui.press_key)
    ui.ui_click("edit_button")


def test_typing_does_not_use_hotkeys(ui):
    body = ui.add(0, 0, 0, 0, 30)
    ui.select(body)
    before = ui.cmd("STATE")
    for box, button in dict(edit_name="edit_button", edit_mass=None, insight_search="insight_button").items():
        if button:
            ui.ui_click(button)
        ui.ui_click(box)
        for press in (ui.press_key, ui.tap_key):
            for key in ("N", "P", "F2", "PERIOD", "R", "F"):
                press(key)
        assert ui.ui_get("tools") == "Info (I)", box
        assert follow_text(ui) == "Follow", box
        assert (ui.cmd("STATE"), ui.cmd("GET layer_gravity")) == (before, "0"), box
    assert ui.ui_get("insight_search") == "np.rfnp.rf"
    ui.ui_set("insight_search", "")
    ui.click(640, 650)  # clicking space ends the typing
    ui.tap_key("O")
    assert ui.ui_get("tools") == TOOL_KEYS["O"]
    ui.ui_close("system_insight")
    ui.ui_click("edit_button")


@pytest.mark.parametrize("end", ["click", "wait"])
def test_typing_goes_on_when_the_body_is_gone(ui, end):
    """The editor closes with its body: what is still being typed is not for the hotkeys."""
    body, other = ui.add(0, 0, 0, 0, 30), ui.add(300, 0, 0, 0, 30)
    ui.select(body)
    ui.ui_click("edit_button")
    ui.ui_click("edit_name")
    ui.press_key("N")
    before = ui.cmd("STATE").split()[:2]
    ui.batch([f"REMOVE {body}", "STEP 1"])
    ui.flush()
    assert "object_editor" not in ui.ui()
    for press in (ui.press_key, ui.tap_key):
        for key in ("O", "P", "F2", "PERIOD", "R"):
            press(key)
    assert ui.ui_get("tools") == TOOL_KEYS["I"]
    assert (ui.cmd("STATE").split()[:2], ui.cmd("GET layer_gravity")) == (before, "0")
    assert [o["id"] for o in ui.objects()] == [other]
    if end == "click":
        ui.click(640, 650)
    else:
        time.sleep(1.1)
    ui.tap_key("O")
    assert ui.ui_get("tools") == TOOL_KEYS["O"]
    ui.select(other)  # the editor stays switched on
    ui.ui_click("edit_button")


def test_enter_ends_typing_in_the_editor(ui):
    body = ui.add(0, 0, 0, 0, 30)
    ui.select(body)
    ui.ui_click("edit_button")
    boxes = [name for name, w in ui.ui().items() if name.startswith("edit_") and w["kind"] == "EditBox"]
    assert len(boxes) == 8
    for box in boxes:
        ui.press_key("I")
        ui.ui_click(box)
        ui.press_key("O")
        assert ui.ui_get("tools") == TOOL_KEYS["I"], box
        ui.press_key("ENTER")
        ui.press_key("O")
        assert ui.ui_get("tools") == TOOL_KEYS["O"], box
    ui.ui_set("edit_mass", 40)
    assert ui.object(body)["mass"] == 40, "Enter still applies the value"
    ui.ui_click("edit_button")


def test_a_clicked_button_or_list_does_not_use_the_keys_of_the_ship(ui):
    def press_all():
        for key in ("UP", "DOWN", "DOWN", "LEFT", "RIGHT", "SPACE", "ENTER"):
            ui.press_key(key)

    ui.ui_click("tools", TOOL_KEYS["S"])
    press_all()
    assert ui.ui_get("tools") == TOOL_KEYS["S"]

    ui.ui_click("clear_button")
    ui.add(0, 0, 0, 0, 30)
    press_all()
    assert ui.metrics()["bodies"] == 1

    for button, panel in dict(insight_button="system_insight", scenario_button="scenario_menu", options_button="options").items():
        ui.ui_click(button)
        shown = set(ui.ui())
        press_all()
        assert set(ui.ui()) == shown, button
        if button != "options_button":
            ui.ui_click(button)
    for name in ("layer_gravity", "fuel_burn", "temperature_unit"):  # a check box, a slider and tabs
        ui.ui_click(name)
        value = ui.ui_get(name)
        press_all()
        assert ui.ui_get(name) == value, name
    ui.ui_close("options")

    ui.press_key("N")
    ui.ui_click("speed_fast")
    press_all()
    assert (ui.cmd("GET timestep"), ui.cmd("GET paused")) == ("20", "0")
    ui.cmd("PAUSE")
    ui.ui_set("object_type", "Rocky")
    ui.ui_click("object_type")  # an open dropdown keeps its keys
    ui.press_key("DOWN")
    ui.ui_click("object_type")
    assert ui.ui_get("object_type") == "Terrestrial"
    press_all()
    assert ui.ui_get("object_type") == "Terrestrial"


# --- mouse --------------------------------------------------------------------

def test_right_drag_moves_the_view(ui):
    ui.drag(600, 400, 500, 350, button="RIGHT")
    assert view(ui)[:2] == [100, 50]
    assert ui.metrics()["bodies"] == 0


def test_wheel_zooms_to_the_mouse(ui):
    before = view(ui)
    point = 900, 500
    world = point[0] - 640, point[1] - 360
    ui.wheel(1, *point)
    assert view(ui)[2] == pytest.approx(before[2] / 1.15)
    assert ui.world_to_window(*world) == point
    ui.wheel(-1)
    assert view(ui) == pytest.approx(before, abs=0.01)


def test_panels_keep_the_mouse_from_the_world(ui):
    ui.ui_click("options_button")
    panel = ui.ui()["options"]
    x, y = panel["x"] + 40, panel["y"] + panel["height"] - 15
    before = view(ui)
    ui.click(x, y)
    ui.wheel(1, x, y)
    ui.drag(x, y, x + 400, y)  # started on the panel, let go outside
    assert ui.metrics()["bodies"] == 0
    assert view(ui) == before


def test_right_drag_from_a_panel_leaves_the_view(ui):
    ui.ui_click("options_button")
    panel = ui.ui()["options"]
    x, y = panel["x"] + 40, panel["y"] + panel["height"] - 15
    before = view(ui)
    ui.drag(x, y, x, y - 60, button="RIGHT")  # stays on the panel
    assert view(ui) == before
    ui.drag(x, y, 640, 100, button="RIGHT")  # leaves it
    assert view(ui) == before
    # Started on the picture, it goes on over the panel and ends there.
    ui.drag(640, 100, x, y, button="RIGHT")
    assert view(ui)[:2] == pytest.approx([before[0] + 640 - x, before[1] + 100 - y], abs=0.1)
    moved = view(ui)
    ui.move(640, 100)
    assert view(ui) == moved


def test_hidden_panels_do_not_keep_the_mouse_from_the_world(ui):
    ui.ui_click("options_button")
    panels = ui.ui()
    panel, bloom = panels["options"], panels["bloom"]
    x, y = bloom["x"] + 8, bloom["y"] + bloom["height"] // 2  # on a check box
    bloom_was = ui.cmd("GET bloom")
    slider = panels["max_particles"]
    on_slider = slider["x"] + 5, slider["y"] + slider["height"] // 2
    particles = ui.cmd("GET max_particles")

    ui.press_key("F1")
    assert ui.cmd("GET gui") == "0"
    ui.click(x, y)
    ui.flush()
    assert ui.metrics()["bodies"] == 1
    assert ui.cmd("GET bloom") == bloom_was
    ui.click(*on_slider)
    assert ui.cmd("GET max_particles") == particles
    before = view(ui)
    ui.drag(x, y, x - 50, y - 30, button="RIGHT")
    assert view(ui)[:2] == pytest.approx([before[0] + 50, before[1] + 30], abs=0.1)
    before = view(ui)
    ui.wheel(1, *on_slider)
    assert view(ui)[2] == pytest.approx(before[2] / 1.15)
    assert ui.cmd("GET max_particles") == particles

    ui.press_key("F1")
    assert ui.ui()["options"] == panel
    bodies, before = ui.metrics()["bodies"], view(ui)
    ui.click(x, y)
    ui.wheel(1, x, y)
    ui.drag(x, y, x - 50, y - 30, button="RIGHT")
    assert ui.cmd("GET bloom") != bloom_was
    assert ui.metrics()["bodies"] == bodies
    assert view(ui) == before


def test_a_slider_let_go_while_hidden_is_not_held_afterwards(ui):
    ui.ui_click("options_button")
    slider = ui.ui()["max_particles"]
    y = slider["y"] + slider["height"] // 2
    ui.move(slider["x"] + slider["width"] // 2, y)
    ui.press()
    ui.press_key("F1")
    ui.release()
    ui.press_key("F1")
    assert ui.metrics()["bodies"] == 0  # the press was not for the world
    particles = ui.cmd("GET max_particles")
    ui.move(slider["x"] + 5, y)
    assert ui.cmd("GET max_particles") == particles


def test_a_warning_shown_without_the_panels_still_takes_its_click():
    with Sim() as sim:
        sim.reset(gui=0)
        sim.press_key("F7")  # there is no saved game: an error at the top, for 8 seconds
        assert sim.errors()
        sim.click(640, 30)
        sim.flush()
        assert sim.metrics()["bodies"] == 0
        sim.click(640, 30)  # the first click took the message away
        sim.flush()
        assert sim.metrics()["bodies"] == 1


def test_mouse_works_while_the_game_runs(ui):
    ui.cmd("UNPAUSE")
    use(ui, "New Object (N)")
    click_world(ui, 0, 0)
    ui.cmd("PAUSE")
    assert ui.metrics()["bodies"] == 1


def test_a_held_button_is_drawn(ui, tmp_path):
    """The preview of a throw needs the button to be down while the frame is drawn."""
    from PIL import Image, ImageChops
    use(ui, "New Object (N)")
    ui.move(600, 300)
    before = Image.open(ui.shot(tmp_path / "before.png")).convert("RGB")
    ui.press()
    ui.move(800, 400)
    held = Image.open(ui.shot(tmp_path / "held.png")).convert("RGB")
    box = (300, 100, 1000, 600)
    assert ImageChops.difference(before.crop(box), held.crop(box)).getbbox()
    ui.release()
    assert ui.metrics()["bodies"] == 1


# --- options and panels -------------------------------------------------------

# Widget: values to set there, and how many slider steps make 1 in GET.
OPTIONS = {
    **{name: ((0, 1), 1) for name in (
        "gravity", "heat", "bloom", "autobound", "layer_gravity", "layer_temperature",
        "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability", "layer_orbit",
        "layer_roche", "layer_lagrange")},
    "fuel_burn": ((0, 100), 10), "life_rate": ((0, 100), 10), "autobound_size": ((1000, 50000), 1), "max_particles": ((500, 20000), 1), "viz_density": ((0, 80), 1),
    "pred_bodies": ((1, 60), 1), "pred_mass_ratio": ((0, 25), 100), "pred_corridor": ((0, 45), 10),
}


def test_every_option_can_be_read_and_changed(ui):
    names = [*OPTIONS, "temperature_unit"]
    before = {name: ui.cmd(f"GET {name}") for name in names}
    hidden = set(ui.ui())
    ui.ui_click("options_button")
    shown = ui.ui()
    controls = {n for n, w in shown.items() if n not in hidden and w["kind"] in ("CheckBox", "Slider", "Tabs", "ComboBox", "EditBox")}
    assert controls == set(names), "an option without a test"

    for name, (values, scale) in OPTIONS.items():
        for value in (*values, values[0]):
            ui.ui_set(name, value)
            assert float(ui.ui_get(name)) == value, name
            assert float(ui.cmd(f"GET {name}")) == pytest.approx(value / scale), name
    for index, unit in enumerate(shown["temperature_unit"]["items"]):
        ui.ui_set("temperature_unit", unit)
        assert (ui.ui_get("temperature_unit"), ui.cmd("GET temperature_unit")) == (unit, str(index))

    ui.batch([f"SET {name} {value}" for name, value in before.items()])
    assert float(ui.ui_get("fuel_burn")) == float(before["fuel_burn"]) * 10, "SET also moves the slider"
    ui.ui_close("options")
    assert set(ui.ui()) == hidden


# --- the speed buttons --------------------------------------------------------

SPEED_BUTTONS = dict(speed_slow="2", speed_play="5", speed_fast="20", speed_fastest="75")


def lit(ui):
    """The speed buttons that do not look plain: chosen, paused (the pause button) or back (where a pause goes back to)."""
    return {name: w["value"] for name, w in ui.ui().items() if name.startswith("speed_") and w["value"]}


def speed(ui):
    return ui.cmd("GET timestep"), ui.cmd("GET paused")


def test_each_speed_button(ui):
    shown = ui.ui()
    assert [(w["width"], w["height"]) for name, w in shown.items() if name.startswith("speed_") and name != "speed_buttons"] == [(25, 19)] * 5
    strip = shown["speed_buttons"]
    assert (strip["x"] + strip["width"], strip["y"], strip["width"], strip["height"]) == (1270, 5, 131, 21)
    for name, value in SPEED_BUTTONS.items():
        for paused in 1, 0:  # a speed also ends a pause
            ui.cmd(f"SET paused {paused}")
            ui.ui_click(name)
            assert speed(ui) == (value, "0"), name
            assert lit(ui) == {name: "chosen"}


def test_a_new_game_starts_at_play_and_a_reset_keeps_the_speed():
    with Sim() as new:
        assert speed(new) == ("5", "1") and lit(new) == dict(speed_pause="paused", speed_play="back")
        new.ui_click("speed_fast")
        new.cmd("RESET")
        assert new.cmd("GET timestep") == "20"


def test_pause_goes_on_at_the_same_speed(ui):
    ui.add(0, 0, 0, 0, 30)  # updates are only counted with bodies
    ui.ui_click("speed_fast")
    for press in (lambda: ui.ui_click("speed_pause")), (lambda: ui.press_key("P")):
        press()
        assert speed(ui) == ("20", "1")
        assert lit(ui) == dict(speed_pause="paused", speed_fast="back")
        iteration = ui.metrics()["iteration"]
        ui.flush()
        assert ui.metrics()["iteration"] == iteration
        press()
        assert speed(ui) == ("20", "0")
        assert lit(ui) == dict(speed_fast="chosen")
    ui.cmd("SET timestep 7")  # between two buttons
    ui.ui_click("speed_pause")
    ui.ui_click("speed_pause")
    assert speed(ui) == ("7", "0") and lit(ui) == dict(speed_play="chosen")


def test_comma_and_period_stop_at_the_ends_and_only_choose_while_paused(ui):
    ui.cmd("SET timestep 2")
    ui.cmd("SET paused 1")
    ui.press_key("COMMA")
    assert speed(ui) == ("2", "1")
    for name, value in list(SPEED_BUTTONS.items())[1:]:
        ui.press_key("PERIOD")
        assert speed(ui) == (value, "1"), name
        assert lit(ui) == {"speed_pause": "paused", name: "back"}
    ui.press_key("PERIOD")
    assert speed(ui) == ("75", "1")
    ui.press_key("COMMA")
    assert speed(ui) == ("20", "1")


@pytest.mark.parametrize("timestep, button, slower, faster", [
    (0, None, 0, 2), (0.5, "slow", 0.5, 2), (3, "slow", 2, 5), (4, "play", 2, 5), (7, "play", 5, 20),
    (10, "play", 5, 20), (11, "fast", 5, 20), (30, "fast", 20, 75), (38, "fast", 20, 75), (39, "fastest", 20, 75),
    (50, "fastest", 20, 75), (100, "fastest", 20, 100)])
def test_a_timestep_between_the_buttons(ui, timestep, button, slower, faster):
    """The nearest button by ratio is lit, and comma and period go to the next one in their direction."""
    for key, expected in (("COMMA", slower), ("PERIOD", faster)):
        ui.cmd(f"SET timestep {timestep}")
        ui.cmd("SET paused 0")
        assert lit(ui) == ({f"speed_{button}": "chosen"} if button else {})
        ui.press_key(key)
        assert float(ui.cmd("GET timestep")) == expected, key


@pytest.mark.parametrize("timestep, step", [(0, 0), (7, 7), (7.5, 7.5), (75, 75), (100, 75)])
def test_the_game_runs_at_the_timestep_within_its_limits(ui, timestep, step):
    ui.add(0, 0, 0, 0, 30)  # updates are only counted with bodies
    ui.cmd(f"SET timestep {timestep}")
    ui.cmd("UNPAUSE")
    ui.flush()
    first = ui.metrics()
    for _ in range(5):
        ui.flush()
    last = ui.metrics()
    ui.cmd("PAUSE")
    if step == 0:
        assert last["iteration"] == first["iteration"], "stands still"
    else:
        assert last["iteration"] > first["iteration"]
        assert (last["time"] - first["time"]) / (last["iteration"] - first["iteration"]) == pytest.approx(step)


def test_the_speed_buttons_are_drawn_and_hidden_with_the_panels(ui, tmp_path):
    from PIL import Image
    ui.cmd("SET timestep 10")
    ui.cmd("SET paused 1")
    ui.flush()
    shown = ui.ui()
    corner = lambda image, name: image.getpixel((shown[name]["x"] + 1, shown[name]["y"] + 1))
    image = Image.open(ui.shot(tmp_path / "paused.png")).convert("RGB")
    assert [corner(image, f"speed_{n}") for n in ("pause", "play", "fast")] == [(204, 30, 30), (204, 204, 204), (244, 244, 244)]
    ui.ui_click("speed_pause")
    image = Image.open(ui.shot(tmp_path / "playing.png")).convert("RGB")
    assert [corner(image, f"speed_{n}") for n in ("pause", "play")] == [(244, 244, 244), (75, 75, 75)]

    ui.cmd("PAUSE")
    x, y = shown["speed_fast"]["x"] + 12, shown["speed_fast"]["y"] + 9
    ui.press_key("F1")
    assert "speed_fast" not in ui.ui()
    assert corner(Image.open(ui.shot(tmp_path / "hidden.png")).convert("RGB"), "speed_play") == (0, 0, 0)
    ui.click(x, y)  # the world's now
    assert speed(ui) == ("10", "1")


@pytest.mark.parametrize("size", [(1280, 720), (800, 600)], ids=lambda s: f"{s[0]}x{s[1]}")
def test_a_warning_does_not_cover_the_speed_buttons(size):
    def boxes(sim):
        shown = sim.ui()
        return [(w["x"], w["y"], w["x"] + w["width"], w["y"] + w["height"]) for w in (shown["toast"], shown["speed_buttons"])]

    with Sim(*size) as sim:
        sim.reset()
        sim.press_key("F7")  # there is no saved game: an error at the top, for 8 seconds
        sim.flush()
        toast, buttons = boxes(sim)
        assert toast[2] <= buttons[0] or toast[1] >= buttons[3]
        assert toast[1] == (10 if size[0] == 1280 else 31)
        sim.ui_click("speed_play")
        assert speed(sim) == ("5", "0")


def test_the_timestep_survives_other_changes(ui):
    ui.cmd("SET timestep 0.5")
    ui.press_key("F2")
    assert (ui.cmd("GET timestep"), ui.cmd("GET layer_gravity")) == ("0.5", "1")


def test_system_insight(ui):
    ui.add(0, 0, 0, 0, 1000, "STAR")
    planet = ui.add(300, 0, 0, 0, 30)
    ui.ui_click("insight_button")
    assert ui.cmd("GET system_insight") == "1"
    table = ui.ui()["insight_table"]
    assert len(table["items"]) == 2 and ui.ui_get("insight_count") == "Showing 2 / 2"

    ui.ui_set("insight_type", "Star")
    ui.flush()
    assert ui.ui_get("insight_count") == "Showing 1 / 2"
    ui.ui_set("insight_type", "All types")
    name = ui.object(planet)["name"]
    ui.ui_set("insight_search", name)
    ui.flush()
    [row] = ui.ui()["insight_table"]["items"]
    assert row.split("\t")[0] == name
    ui.ui_set("insight_search", "")
    ui.flush()
    assert ui.ui_get("insight_search") == ""

    ui.ui_click("insight_table", name)
    ui.ui_click("insight_table", name)  # double click: go there and open Object Info
    ui.flush()
    assert ui.ui_get("object_info_name") == name

    ui.ui_close("system_insight")
    assert "system_insight" not in ui.ui() and ui.cmd("GET system_insight") == "0"


def test_object_editor(ui):
    body = ui.add(0, 0, 0, 0, 30)
    use(ui, "Info (I)")
    click_world(ui, 0, 0)
    ui.ui_click("edit_button")
    ui.ui_set("edit_name", "Drake")  # letters that are also hotkeys
    ui.ui_set("edit_mass", 300)
    ui.ui_set("edit_xv", -0.25)
    changed = ui.object(body)
    assert (changed["name"], changed["mass"], changed["type"], changed["xv"]) == ("Drake", 300, "TERRESTRIAL", -0.25)
    assert ui.ui_get("tools") == "Info (I)"
    ui.ui_click("edit_button")
    assert "object_editor" not in ui.ui() and "object_info" in ui.ui()


PARTS = ["rock", "iron", "water", "carbon", "gas", "gold", "gems", "isotopes", "methane", "sulphur"]


def part_sliders(ui):
    shown = ui.ui()
    return {part: float(shown[f"edit_part_{part}"]["value"]) for part in PARTS if f"edit_part_{part}" in shown}


def drag_slider(ui, part, to):
    """With the mouse, from where it is now to a place from 0 (none) to 1 (much)."""
    slider = ui.ui()[f"edit_part_{part}"]
    x, y = lambda at: slider["x"] + at * slider["width"], slider["y"] + slider["height"] / 2
    ui.drag(round(x(float(slider["value"]) / slider["max"])), round(y), round(x(to)), round(y))
    ui.flush()


def editor_of(ui, body):
    ui.cmd(f"CAM FOLLOW {body} 200 0")
    ui.flush()
    ui.select(body)
    if "object_editor" not in ui.ui():
        ui.ui_click("edit_button")
    ui.flush()


def test_editor_makes_a_world_of_a_kind(ui):
    _, world = living_world(ui)
    editor_of(ui, world)
    assert ui.ui()["edit_made_of"]["items"] == MADE_OF, "the kinds of the tools, without Random"
    before = ui.object(world)
    for kind in reversed(MADE_OF):
        ui.ui_set("edit_made_of", kind)
        ui.flush()
        now = ui.object(world)
        assert ui.ui_get("edit_made_of") == kind
        assert now["class"] == kind or kind == "Methane world", "too warm for that one"
        assert now["radius"] == pytest.approx(world_radius(now), rel=1e-4)
        assert {k: now[k] for k in ("mass", "temp", "x", "y", "xv", "yv")} == {k: before[k] for k in ("mass", "temp", "x", "y", "xv", "yv")}
        assert {p for p, v in part_sliders(ui).items() if v} == {p for p, v in now["made_of"].items() if v}
    ui.ui_click("edit_button")


def test_editor_sliders_say_what_a_world_is_made_of(ui):
    _, world = living_world(ui)
    editor_of(ui, world)
    before, sliders = ui.object(world), part_sliders(ui)
    drag_slider(ui, "water", 0.7)
    wet, moved = ui.object(world), part_sliders(ui)
    assert moved["water"] == pytest.approx(70, abs=2)
    assert {**moved, "water": 0} == {**sliders, "water": 0}, "only the dragged one moves"
    assert wet["class"] == "Ocean world" and ui.ui_get("edit_made_of") == "Ocean world" and wet["radius"] > before["radius"]
    assert wet["made_of"]["rock"] / wet["made_of"]["iron"] == pytest.approx(before["made_of"]["rock"] / before["made_of"]["iron"])
    for same in "mass", "temp", "x", "y", "xv", "yv", "core", "air", "life", "luck":
        assert wet[same] == before[same], same

    drag_slider(ui, "water", 0)
    dry = ui.object(world)
    assert dry["made_of"]["water"] == 0 and dry["class"] == "Desert world" and dry["sea"]["cover"] == 0
    assert dict(info_rows(ui))["Type"] == "Desert world"

    # All at none: the last mix stays, and the next ingredient is all there is.
    for part in reversed(PARTS):
        drag_slider(ui, part, 0)
    assert set(part_sliders(ui).values()) == {0} and ui.object(world)["made_of"]["rock"] == pytest.approx(1)
    drag_slider(ui, "iron", 0.5)
    assert ui.object(world)["made_of"]["iron"] == 1 and ui.object(world)["class"] == "Iron world"
    ui.ui_click("edit_button")


def test_world_looks_as_its_sliders_say(ui, tmp_path):
    from PIL import Image
    ui.cmd("SET clouds 0")  # they can hide the sea that is added: it depends on the world how much
    _, world = living_world(ui)
    editor_of(ui, world)
    ui.cmd(f"CAM FOLLOW {world} 40 0")
    blue = []
    for water in 0, 30, 60:
        ui.ui_set("edit_part_water", water)
        ui.flush()
        image = Image.open(ui.shot(tmp_path / "world.png")).convert("RGB")
        disc = [image.getpixel((x, y)) for x in range(540, 740, 4) for y in range(290, 430, 4)]
        blue.append(sum(b > 60 and b > 1.5 * r for r, g, b in disc) / len(disc))
    # Where its land lies differs from world to world: 0.11 to 0.69 of the middle is sea at 30.
    assert blue[0] < 0.05 and blue[1] > blue[0] + 0.05 and blue[2] > blue[1] + 0.05, blue
    ui.ui_click("edit_button")


def test_open_editor_changes_nothing(ui):
    ends = []
    for watched in False, True:
        ui.reset(seed=3)
        _, world = living_world(ui)
        if watched:
            editor_of(ui, world)
        for _ in range(20):
            ui.step(50)
            ui.flush()
        ends.append([{k: v for k, v in o.items() if k not in ("id", "name", "attractor")} for o in ui.objects()])
        if watched:
            ui.ui_click("edit_button")
    assert ends[0] == ends[1]


def test_editor_sliders_follow_the_world(ui):
    world = ui.add(0, 0, 0, 0, 30)
    ui.flush()
    ui.cmd(f"COMPOSE {world} rock=70 iron=30")
    editor_of(ui, world)
    before = part_sliders(ui)
    assert before["gold"] == 0
    slider = ui.ui()["edit_part_iron"]
    at = slider["x"] + slider["width"] * before["iron"] / slider["max"], slider["y"] + 4
    ui.move(*map(round, at))
    ui.press()
    ui.move(round(slider["x"] + slider["width"] * 0.8), round(at[1]))
    ui.flush()
    held = part_sliders(ui)["iron"]
    ui.cmd(f"COMPOSE {world} rock=50 iron=30 gold=20")  # as if something had hit it
    ui.flush()
    after = part_sliders(ui)
    assert after["iron"] == held > before["iron"] and after["gold"] > 30, "all but the one that is dragged"
    ui.release()
    ui.flush()
    assert part_sliders(ui)["iron"] != held and ui.object(world)["made_of"]["gold"] == pytest.approx(0.2), "following is no input"
    ui.ui_click("edit_button")


def test_editor_shows_sliders_only_for_ground(ui):
    bodies = {}
    for i, (name, mass, made) in enumerate([("asteroid", 0.5, "rock=80 iron=20"), ("world", 30, "rock=80 iron=20"), ("giant", 200, "Jupiter-like"),
                                            ("heavy", 150, "rock=70 iron=30"), ("dwarf", 450, ""), ("star", 1000, "")]):
        bodies[name] = ui.add(i * 3000, 0, 0, 0, mass)
        ui.flush()
        if made:
            assert ui.cmd(f"COMPOSE {bodies[name]} {made}").startswith("OK")
    heights = {}
    for name, body in bodies.items():
        editor_of(ui, body)
        shown = ui.ui()
        assert len(part_sliders(ui)) == (10 if name in ("asteroid", "world", "heavy") else 0), name
        assert ("edit_made_of" in shown) == (name == "world"), name
        heights[name] = shown["object_editor"]["height"]
    assert heights["star"] == heights["giant"] == heights["dwarf"] < heights["asteroid"] == heights["heavy"] < heights["world"]

    editor_of(ui, bodies["asteroid"])
    drag_slider(ui, "water", 1)
    assert ui.object(bodies["asteroid"])["class"] == "Icy asteroid"
    # A slider that turns a heavy world into a giant can also turn it back.
    editor_of(ui, bodies["heavy"])
    drag_slider(ui, "gas", 0.8)
    assert ui.object(bodies["heavy"])["class"] == "Jupiter-like"
    drag_slider(ui, "gas", 0)
    assert ui.object(bodies["heavy"])["class"] == "Mega-Earth"
    ui.ui_click("edit_button")


def test_editor_fits_a_small_window(tmp_path):
    with Sim(width=800, height=600) as small:
        _, world = living_world(small)
        editor_of(small, world)
        shown = small.ui()
        box = lambda name: (shown[name]["x"], shown[name]["y"], shown[name]["x"] + shown[name]["width"], shown[name]["y"] + shown[name]["height"])
        editor, info = box("object_editor"), box("object_info")
        assert editor[2] <= 800 and editor[3] <= box("options_button")[1] and info[2] <= editor[0]
        assert box("edit_part_sulphur")[3] < editor[3]


# --- the lists and sliders of worlds, with the mouse ----------------------------
# UI SET chooses without a click, so it misses what a click runs into.

POPUP = "#TGUI_INTERNAL$ComboBoxListBox#"  # the open list of a drop-down


def middle(widget):
    return round(widget["x"] + widget["width"] / 2), round(widget["y"] + widget["height"] / 2)


def open_list(ui, name):
    ui.click(*middle(ui.ui()[name]))
    ui.flush()
    return ui.ui()[POPUP]


def click_in_list(ui, name, item, held=0, wait=0):
    """Open a drop-down and click an item in it, after some seconds, with the button held for some more frames."""
    opened = open_list(ui, name)
    end = time.monotonic() + wait
    while time.monotonic() < end:
        ui.flush()
    if held:  # only for a list that shows all its items
        height = opened["height"] / len(opened["items"])
        ui.move(middle(opened)[0], round(opened["y"] + (opened["items"].index(item) + 0.5) * height))
        ui.press()
        for _ in range(held):
            ui.flush()
        ui.release()
    else:
        ui.ui_click(POPUP, item)
    ui.flush()
    assert POPUP not in ui.ui()


@pytest.mark.parametrize("size", [(1280, 720), (800, 600)], ids=lambda s: f"{s[0]}x{s[1]}")
def test_editor_list_of_kinds_is_used_with_the_mouse(size):
    with Sim(*size) as sim:
        _, world = living_world(sim)
        editor_of(sim, world)
        for running in False, True:
            sim.cmd("UNPAUSE" if running else "PAUSE")
            for kind, held in ("Iron world", 0), ("Gold world", 4), ("Ruby world", 0), ("Ocean world", 4):
                click_in_list(sim, "edit_made_of", kind, held)
                assert (sim.ui_get("edit_made_of"), sim.object(world)["class"]) == (kind, kind), running
        sim.cmd("PAUSE")

        # The kind that is shown already: nothing happens.
        before = sim.object(world)
        click_in_list(sim, "edit_made_of", "Ocean world", 4)
        assert sim.object(world) == before

        # Open and closed again without a choice, then it still follows the world.
        open_list(sim, "edit_made_of")
        sim.cmd(f"COMPOSE {world} rock=70 iron=30")
        sim.flush()
        sim.click(*middle(sim.ui()["edit_made_of"]))
        sim.flush()
        assert POPUP not in sim.ui() and sim.ui_get("edit_made_of") == "Desert world"
        sim.cmd(f"COMPOSE {world} iron=100")
        sim.flush()
        assert sim.ui_get("edit_made_of") == "Iron world"


def test_choice_of_life_is_kept_however_long_the_list_is_open(ui):
    _, world = living_world(ui)
    editor_of(ui, world)
    for item, held, wait in ("Global", 0, 1.3), ("Tribal", 4, 1.3), ("Lifeless", 0, 0):
        click_in_list(ui, "edit_life", item, held, wait)
        assert ui.ui_get("edit_life") == item


def test_every_editor_slider_is_used_with_the_mouse(ui):
    _, world = living_world(ui)
    editor_of(ui, world)
    for part in PARTS:
        drag_slider(ui, part, 0)
        without = ui.object(world)["made_of"][part]
        drag_slider(ui, part, 0.6)
        assert part_sliders(ui)[part] == pytest.approx(60, abs=2), part
        assert ui.object(world)["made_of"][part] > without, part
    ui.ui_click("edit_button")


def test_choose_type_and_kind_of_a_new_body_with_the_mouse(ui):
    star = ui.add(0, 0, 0, 0, 1000, "STAR")
    ui.flush()

    def place(tool):
        if tool == "New Object (N)":
            click_world(ui, 500, 0)
        elif tool == "New Object in orbit (O)":
            drag_world(ui, 0, 0, 500, 0)
        else:
            click_world(ui, 0, 0)
            with ui.hold_key("LCTRL"):
                click_world(ui, 500, 0)
        ui.flush()
        [body] = [o for o in ui.objects() if o["id"] != star]
        ui.cmd(f"REMOVE {body['id']}")
        ui.step(1)
        return body

    for tool in "New Object (N)", "New Object in orbit (O)", "Adv Object in orbit (A)":
        use(ui, tool)
        click_in_list(ui, "object_type", "Gas cloud")
        assert ui.ui_get("object_type") == "Gas cloud" and "cloud" in place(tool)["class_text"], tool
        click_in_list(ui, "object_type", "Terrestrial")
        for kind in "Gold world", "Iron world":
            click_in_list(ui, "object_made_of", kind)
            assert (ui.ui_get("object_made_of"), place(tool)["class"]) == (kind, kind), tool


def test_life_rate_slider_is_used_with_the_mouse(ui):
    ui.ui_click("options_button")
    slider = ui.ui()["life_rate"]
    y = middle(slider)[1]
    at = float(slider["value"]) / slider["max"]
    for to in 1, 0, 0.5:
        ui.drag(round(slider["x"] + at * slider["width"]), y, round(slider["x"] + to * slider["width"]), y)
        ui.flush()
        assert float(ui.cmd("GET life_rate")) == pytest.approx(10 * to, abs=0.3)
        at = to
    ui.ui_close("options")


def test_moving_a_body_in_the_editor_moves_its_pull(ui):
    ui.batch(["SET heat 0", "SET timestep 10"])
    moved, light = ui.add(0, 0, 0, 0, 100), ui.add(100, 0, 0, 0, 0.001)
    ui.step(1)
    speed = ui.object(light)["xv"]
    assert speed < 0
    use(ui, "Info (I)")
    click_world(ui, 0, 0)
    ui.ui_click("edit_button")
    ui.ui_set("edit_x", 200)
    ui.step(1)
    # Now pulled the other way, as strongly, from the first moment on.
    assert abs(ui.object(light)["xv"]) < 0.01 * abs(speed)
    ui.ui_click("edit_button")


def test_clear_button_and_quit_dialog(ui):
    ui.add(0, 0, 0, 0, 30)
    ui.ui_click("clear_button")
    assert ui.metrics()["bodies"] == 0
    ui.press_key("ESCAPE")
    assert {"quit", "cancel"} <= set(ui.ui())
    ui.ui_click("cancel")
    assert "quit_dialog" not in ui.ui()


def test_diagnostics_window(ui):
    ui.ui_click("options_button")
    ui.ui_click("diagnostics_button")
    assert "diagnostics_log" in ui.ui()
    ui.ui_close("diagnostics")
    assert "diagnostics" not in ui.ui()


def test_what_cannot_be_used_is_an_error(ui):
    for command in ("MOUSE", "MOUSE MOVE 1", "MOUSE DOWN", "MOUSE CLICK NOSE", "MOUSE WHEEL", "KEYDOWN", "KEYUP NOPE",
                    "UI", "UI NOPE", "UI GET nope", "UI CLICK gravity", "UI SET timestep 51", "UI SET timestep x",
                    "UI SET tools Hammer", "UI SET sim_info 5", "UI CLOSE tools"):
        assert ui.ask(command).startswith("ERR"), command
    ui.ui_click("options_button")
    ui.ui_click("diagnostics_button")
    with pytest.raises(SimError, match="covered"):
        ui.ui_click("viz_density")
    ui.cmd("SET gui 0")
    assert ui.ui() == {}


def test_replies_come_in_order_after_the_action(ui):
    x, y = ui.world_to_window(0, 0)
    replies = ui.batch([f"MOUSE MOVE {x} {y}", "COUNT", "MOUSE CLICK", "COUNT", "MOUSE CLICK", "COUNT"])
    assert replies == ["OK", "0", "OK", "1", "OK", "2"]


# --- Auto Bound ---------------------------------------------------------------

FAR = 9000  # outside the automatic boundary, which has a radius of 8000


def far_body_stays(ui):
    """A boundary that is on removes what is outside; also one left over from before."""
    ui.add(0, 0, 0, 0, 1000, "STAR")  # the automatic one is around the centre of mass
    body = ui.add(FAR, 0, 0, 0, 5)
    ui.step(30)
    return body in [o["id"] for o in ui.objects()]


def test_auto_bound_is_off_for_new_users():
    with Sim() as fresh:
        assert fresh.cmd("GET autobound") == "0"
        assert far_body_stays(fresh), "no boundary at the start"
        fresh.ui_click("options_button")
        assert fresh.ui_get("autobound") == "0"
        fresh.ui_set("autobound", 1)  # can still be turned on
        assert not far_body_stays(fresh)


def test_reset_never_turns_the_bound_on(ui):
    for press in (lambda: ui.press_key("R"), lambda: ui.ui_click("clear_button")):
        press()
        assert ui.cmd("GET autobound") == "0"
        assert far_body_stays(ui)

    draw_bound(ui)
    ui.press_key("R")
    assert far_body_stays(ui), "a drawn boundary is gone too"


def test_reset_after_a_scenario_leaves_auto_bound_off(ui):
    """The player's own option was on, the scenario turned it off."""
    ui.cmd("SET autobound 1")
    ui.cmd("SCENARIO Sol")
    assert ui.cmd("GET autobound") == "0"
    ui.press_key("R")
    assert ui.cmd("GET autobound") == "0"
    ui.ui_click("options_button")
    assert ui.ui_get("autobound") == "0"
    assert far_body_stays(ui)


def test_reset_leaves_auto_bound_on_when_it_is(ui):
    ui.cmd("SET autobound 1")
    ui.press_key("R")
    assert ui.cmd("GET autobound") == "1"
    assert not far_body_stays(ui)


# --- the size of the automatic boundary ----------------------------------------

def kept(ui, distance):
    """Whether a body this far from a heavy star survives."""
    ui.cmd("RESET")
    ui.add(0, 0, 0, 0, 3000, "STAR")
    body = ui.add(distance, 0, 0, 0, 5)
    ui.step(30)
    return body in [o["id"] for o in ui.objects()]


def test_auto_bound_has_the_chosen_size(ui):
    ui.cmd("SET autobound 1")
    ui.ui_click("options_button")
    assert ui.ui_get("autobound_size") == "8000"
    assert ui.ui_get("autobound_size_label") == "Auto bound size: 8000"
    ui.ui_set("autobound_size", 20000)
    assert (ui.cmd("GET autobound_size"), ui.ui_get("autobound_size_label")) == ("20000", "Auto bound size: 20000")
    assert kept(ui, 18000) and not kept(ui, 22000)
    ui.cmd("SET autobound_size 2000")
    assert kept(ui, 1500) and not kept(ui, 2500)
    for asked, size in ((1, 1000), (10**9, 50000), (12400, 12000)):
        ui.cmd(f"SET autobound_size {asked}")
        ui.flush()
        assert ui.cmd("GET autobound_size") == str(size) == ui.ui_get("autobound_size")


def test_the_bound_ring_follows_the_size_while_paused(ui, tmp_path):
    ui.cmd("SET autobound 1")
    ui.add(0, 0, 0, 0, 30)
    ui.step(10)
    ui.batch(["SET gui 0", "CAM TO 0 0 24000 0"])

    def red_at(radius):
        from PIL import Image
        ui.flush()
        image = Image.open(ui.shot(tmp_path / "ring.png")).convert("RGB")
        x = 640 + round(radius * 1280 / 24000)
        return any(r > g + 20 for r, g, b in (image.getpixel((x + dx, 360)) for dx in range(-3, 4)))

    assert red_at(8000) and not red_at(10000)
    ui.cmd("SET autobound_size 10000")
    assert red_at(10000) and not red_at(8000)


def test_a_drawn_bound_keeps_its_size(ui):
    ui.cmd("SET autobound_size 1000")
    draw_bound(ui)
    ui.cmd("SET autobound_size 50000")
    ui.add(0, 0, 0, 0, 30)
    body = ui.add(FAR, 0, 0, 0, 5)
    ui.step(30)
    assert body not in [o["id"] for o in ui.objects()]


def test_auto_bound_size_is_saved_and_part_of_a_scene(ui, tmp_path):
    path = tmp_path / "scene.json"
    ui.batch(["SET autobound_size 3000", "SET autobound 1"])
    options = Path(ui.cmd("SCENARIO FOLDER")).parent / "options.json"
    assert json.loads(options.read_text())["autobound_size"] == 3000
    ui.add(0, 0, 0, 0, 30)
    ui.cmd(f"DUMP {path.as_posix()}")
    scene = json.loads(path.read_text(encoding="utf8"))
    assert scene["config"]["autobound_size"] == 3000

    for stored, loaded in ((4000, "4000"), (10**7, "50000"), (None, "8000")):  # None: an older save
        if stored is None:
            del scene["config"]["autobound_size"]
        else:
            scene["config"]["autobound_size"] = stored
        path.write_text(json.dumps(scene, separators=(",", ":")), encoding="utf8")
        ui.cmd("SET autobound_size 20000")
        ui.load(path)
        ui.flush()
        assert ui.cmd("GET autobound_size") == loaded


def test_auto_bound_size_comes_back_after_a_scenario(ui, tmp_path):
    ui.cmd("SET autobound_size 3000")
    options = Path(ui.cmd("SCENARIO FOLDER")).parent / "options.json"
    folder = options.parent / "scenarios"
    ui.add(0, 0, 0, 0, 30)
    ui.cmd("SCENARIO SAVE wide")
    file = folder / "wide.json"
    file.write_text(file.read_text(encoding="utf8").replace('"autobound_size":3000', '"autobound_size":9000'), encoding="utf8")
    try:
        ui.cmd("SCENARIO wide")
        assert ui.cmd("GET autobound_size") == "9000"
        ui.cmd("SET bloom 0")
        assert json.loads(options.read_text())["autobound_size"] == 3000
        ui.cmd("RESET")
        assert ui.cmd("GET autobound_size") == "3000"
    finally:
        file.unlink()


# --- fuel burn -----------------------------------------------------------------

def test_fuel_burn_is_at_most_10(ui, tmp_path):
    ui.cmd("SET fuel_burn 25")
    ui.flush()
    assert ui.cmd("GET fuel_burn") == "10"
    ui.ui_click("options_button")
    assert (ui.ui()["fuel_burn"]["max"], ui.ui_get("fuel_burn_label")) == (100, "Fusion rate: 10.0x")
    assert ui.ui_get("life_rate_label").startswith("Life rate: ")
    path = tmp_path / "fast.json"
    path.write_text('{"format":"gravity-simulator-save","config":{"fuel_burn_rate":25},"bodies":[]}', encoding="utf8")
    ui.cmd("SET fuel_burn 1")
    ui.load(path)
    assert ui.cmd("GET fuel_burn") == "10"


# --- texts ----------------------------------------------------------------------

def test_blue_supergiant_text_fits(ui):
    star = ui.add(0, 0, 0, 0, 3900, "STAR")
    ui.select(star)
    text = ui.ui_get("object_info_description")
    assert " ".join(text.split()) == "An enormous star, so bright that its fuel does not last long."
    shown = ui.ui()
    panel, label = shown["object_info"], shown["object_info_description"]
    below = [w["y"] for n, w in shown.items() if n.startswith("object_info_label_")]
    assert label["x"] + label["width"] <= panel["x"] + panel["width"]
    assert label["y"] + label["height"] <= min(below)


# --- Object Info of worlds ----------------------------------------------------

EARTH = ("rock=64.45 iron=30 water=5 carbon=0.1 sulphur=0.2 isotopes=0.25 n2=78 co2=7 o2=21 core=5500 "
         "life_ground=0.9 life_ocean=2.9 life_land=2.8")


def info_rows(ui):
    """The rows of Object Info from the top, as (label, value)."""
    shown = ui.ui()
    names = sorted((n for n in shown if n.startswith("object_info_label_")), key=lambda n: shown[n]["y"])
    return [(shown[n]["text"], shown[n.replace("label", "value")]["text"]) for n in names]


def edit(ui, name, value):
    """Change the selected body in the Object Editor, and close it again."""
    if name not in ui.ui():
        ui.ui_click("edit_button")
    ui.ui_set(name, value)
    ui.ui_click("edit_button")


def living_world(ui):
    sun = ui.add(0, 0, 0, 0, 1750, "STAR")
    world = ui.add_orbiting(sun, 1908, 7.21)
    ui.flush()
    ui.cmd(f"COMPOSE {world} {EARTH}")
    look_and_select(ui, world)
    edit(ui, "edit_temperature", 290)  # a new body starts cold
    ui.cmd("SET timestep 10")
    ui.step(200)
    return sun, world


def look_and_select(ui, body):
    ui.cmd(f"CAM FOLLOW {body} 400 0")
    ui.flush()
    ui.select(body)
    ui.flush()


def test_object_info_tells_a_world_in_words(ui):
    sun, world = living_world(ui)
    look_and_select(ui, world)
    rows = info_rows(ui)
    assert [label for label, _ in rows] == [
        "Type", "Radius", "Mass", "Gravity", "Speed", "Temperature", "Distance", "Made of",
        "Surface", "Ocean", "Core", "Magnetic field", "Air", "Clouds", "Life", "Kind of life", "Life is"]
    rows = dict(rows)
    assert (rows["Type"], rows["Radius"], rows["Mass"], rows["Gravity"], rows["Clouds"]) == ("Earth-like", "3.9", "7.2", "0.7 g", "A few")
    assert rows["Made of"] == "Rock and iron, a little water"
    assert rows["Ocean"].startswith("Water, covers ") and "%" not in rows["Made of"] + rows["Air"]
    assert rows["Air"].startswith("Mostly nitrogen, some oxygen") and rows["Air"].endswith(" kPa)")
    assert rows["Life"].splitlines() == ["Large multicellular, on land", "Large multicellular, in the ocean",
                                        "Single celled, in the ground"]
    assert ui.ui_get("object_info_description") == "A world with water, air and the light of a star."
    assert "object_info_flavor" not in ui.ui(), "only people have a text of their own"

    edit(ui, "edit_life", "Global")
    ui.step(1)
    ui.flush()
    rows = dict(info_rows(ui))
    assert rows["Life"].splitlines() == ["Global civilization, on land", "Large multicellular, in the ocean",
                                        "Single celled, in the ground"]
    assert rows["Life is"] == "flourishing"
    people = ui.ui_get("object_info_flavor").splitlines()[1]
    assert "advanced technology" in people and " by the shore. " in people, people

    # Their home gets too hot: they live elsewhere, but stay who they are
    edit(ui, "edit_life", "Colony")
    edit(ui, "edit_temperature", 600)
    ui.step(1)
    ui.flush()
    moved = ui.ui_get("object_info_flavor").splitlines()[1]
    assert " deep underground, away from the heat. " in moved and moved.split(" deep ")[0] == people.split(" by ")[0], moved

    # A star has its numbers, as before
    look_and_select(ui, sun)
    assert [label for label, _ in info_rows(ui)] == ["Type", "Radius", "Mass", "Gravity", "Speed", "Temperature", "Distance", "Fuel"]


def test_gravity_is_shown_where_there_is_a_surface(ui):
    earth = ui.add(0, 0, 0, 0, 20)
    hole = ui.add(5000, 0, 0, 0, 5000, "BLACKHOLE")
    dwarf = ui.add(0, 5000, 0, 0, 600, "WHITEDWARF")
    ui.flush()
    ui.cmd(f"COMPOSE {earth} Earth-like")
    found = []
    for body in earth, dwarf, hole:
        look_and_select(ui, body)
        found.append(dict(info_rows(ui)).get("Gravity"))
    assert found[0] == "1.0 g" and int(found[1].split()[0]) >= 10 and found[2] is None, found


def test_a_giant_as_hot_as_a_star_is_not_called_cold(ui):
    giant = ui.add(0, 0, 0, 0, 150, "GASGIANT")
    ui.flush()
    ui.cmd(f"COMPOSE {giant} Neptune-like")
    look_and_select(ui, giant)
    edit(ui, "edit_temperature", 2273)
    ui.flush()
    assert dict(info_rows(ui))["Type"] == "Neptune-like"
    assert ui.ui_get("object_info_description") == "A giant with a deep layer of water under its gas."


def test_the_tallest_object_info_fits_a_small_window():
    with Sim(width=800, height=600) as small:
        sun, world = living_world(small)
        # The most lines: an ocean that half froze, life in every place, people and their text
        small.cmd(f"COMPOSE {world} carbon=1 water=12 n2=300 co2=50 o2=100 luck=0.95 life_ground=0.9 "
                  "life_ocean=2.9 life_under_ice=2.5 life_land=2.8 life_atmosphere=1.4")
        small.cmd("SET life_rate 0")
        look_and_select(small, world)
        edit(small, "edit_life", "Interplanetary")
        look_and_select(small, world)
        shown = small.ui()
        window = shown["object_info"]
        assert window["x"] >= 0 and window["y"] >= 0 and window["y"] + window["height"] <= 600, window
        for tools in (shown["tools"], shown["tool_info"]):
            assert window["x"] >= tools["x"] + tools["width"] or window["y"] >= tools["y"] + tools["height"], window
        # With their hint the orbit tools are the tallest
        for tool in ORBIT_HINTS:
            small.ui_set("tools", tool)
            small.flush()
            widgets = small.ui()
            for name in "tool_info", "object_type", "object_made_of", "mass":
                w = widgets[name]
                assert w["x"] + w["width"] <= window["x"] and w["y"] + w["height"] <= 600, (tool, name, w)
        for name, w in shown.items():
            if name.startswith("object_info_") or name == "follow_button":
                assert w["y"] + w["height"] <= window["y"] + window["height"], name
        button, name, about = (shown[n] for n in ("follow_button", "object_info_name", "object_info_description"))
        assert name["x"] + name["width"] <= button["x"] and button["x"] + button["width"] <= window["x"] + window["width"]
        assert button["y"] + button["height"] <= about["y"]


def test_asteroids_and_old_stars_have_their_own_names(ui):
    """A body below 5 is never called a world, and an old star not red: many are blue."""
    gold = ui.add(0, 0, 0, 0, 4)
    star = ui.add(5000, 0, 0, 0, 2000, "STAR")
    ui.flush()
    ui.cmd(f"COMPOSE {gold} Gold world")
    look_and_select(ui, gold)
    assert dict(info_rows(ui))["Type"] == "Gold asteroid"
    assert ui.ui_get("object_info_description") == "A small body rich in gold."
    ui.ui_click("insight_button")
    types = {row.split("\t")[1] for row in ui.ui()["insight_table"]["items"]}
    assert types == {"Gold asteroid", "Yellow dwarf"}, types
    ui.ui_close("system_insight")

    ui.cmd("SET fuel_burn 10")
    ui.cmd("SET timestep 50")
    ui.step_until(lambda s: s.object(star)["fuel"] < 0.3 * 200000, limit=200000, chunk=10)
    look_and_select(ui, star)
    assert dict(info_rows(ui))["Type"] == "Giant star"


def test_the_ticker_speaks_of_a_people(ui):
    sun, world = living_world(ui)
    look_and_select(ui, world)
    told = []
    for level in "Tribal", "Global", "Interplanetary", "Lifeless":
        edit(ui, "edit_life", level)
        people = ui.object(world)["civ_name"] or people
        ui.cmd("SET timestep 50")
        ui.step(30)  # past the pause between two messages about one world
        told.append(ui.cmd("EVENTS").splitlines()[0])
    name = ui.object(world)["name"]
    for text, end in zip(told, (f"emerge on {name}", f"unify {name}", f"reach the stars from {name}")):
        assert f"The {people} {end}" in text, told
    assert f"the {people} fall silent on {name}" in told[3] or f"The {people} collapse on {name}" in told[3], told

def two_peoples(ui):
    """Two worlds with a line each in the ticker. Returns (id, window point of its line) for both, newest first."""
    ui.cmd("SET gravity 0")
    worlds = [ui.add(x, 100, 0, 0, 7.21) for x in (-150, 150)]
    ui.flush()
    for world in worlds:
        ui.cmd(f"COMPOSE {world} {EARTH} life_ocean=2 life_land=1.5")
        ui.cmd("STEP 1")
    ui.flush()
    lines = ui.cmd("EVENTS").split(" | ")
    rows = []
    for world in reversed(worlds):
        name = ui.object(world)["name"]
        row = next(i for i, line in enumerate(lines[:3]) if name in line)
        rows.append((world, (40, ui.height - 19 - 18 * row)))
    return rows


def test_double_click_on_an_event_goes_to_its_world(ui):
    (world, line), (other, other_line) = two_peoples(ui)
    use(ui, "New Object (N)")
    ui.cmd("CAM TO 0 0 1280 0")
    ui.flush()
    home, count = view(ui), len(ui.objects())
    at = lambda body: pytest.approx((ui.object(body)["x"], ui.object(body)["y"]), abs=0.5)

    ui.click(*line)  # one click: Object Info, the camera stays
    ui.flush()
    assert ui.ui_get("object_info_name") == ui.object(world)["name"]
    assert view(ui) == home
    time.sleep(0.7)

    ui.click(*line)  # two different lines are two single clicks
    ui.click(*other_line)
    ui.flush()
    assert ui.ui_get("object_info_name") == ui.object(other)["name"]
    assert view(ui) == home
    time.sleep(0.7)

    ui.click(*line)
    ui.click(*line)
    ui.flush()
    assert tuple(view(ui)[:2]) == at(world) and view(ui)[2:] == home[2:]
    assert ui.ui_get("object_info_name") == ui.object(world)["name"]
    assert len(ui.objects()) == count
    time.sleep(0.7)

    ui.cmd(f"CAM FOLLOW {world} 0 0")  # like the table, it lets go of a followed body
    ui.flush()
    ui.click(*other_line)
    ui.click(*other_line)
    ui.flush()
    ui.flush()
    assert tuple(view(ui)[:2]) == at(other)
    assert len(ui.objects()) == count


def test_an_event_behind_a_window_gets_no_click(ui, tmp_path):
    from PIL import Image
    (world, line), _ = two_peoples(ui)
    ui.ui_click("insight_button")
    ui.flush()
    panel = ui.ui()["system_insight"]
    ui.drag(panel["x"] + 60, panel["y"] + 8, 60, ui.height - 150)
    panel = ui.ui()["system_insight"]
    assert panel["x"] < line[0] < panel["x"] + panel["width"] and panel["y"] < line[1] < panel["y"] + panel["height"]
    ui.move(640, 650)
    away = Image.open(ui.shot(tmp_path / "away.png")).convert("RGB")
    ui.click(*line)
    ui.flush()
    assert "object_info" not in ui.ui()
    over = Image.open(ui.shot(tmp_path / "over.png")).convert("RGB")
    x, y = map(round, ui.world_to_window(ui.object(world)["x"], ui.object(world)["y"]))
    middle = (panel["x"] + panel["width"] + 5, 400, x - 20, ui.height)  # where the line to the world would be
    if middle[0] < middle[2]:
        assert away.crop(middle).tobytes() == over.crop(middle).tobytes()
    ui.ui_close("system_insight")
    time.sleep(0.7)
    ui.click(*line)
    ui.flush()
    assert ui.ui_get("object_info_name") == ui.object(world)["name"]


@pytest.mark.parametrize("shaders", [True, False])
@pytest.mark.parametrize("size", [(1600, 900), (700, 800)], ids=lambda s: f"{s[0]}x{s[1]}")
def test_after_a_new_window_size_the_game_is_as_if_started_with_it(tmp_path, size, shaders):
    from PIL import Image, ImageChops
    shots, views, placed = [], [], []
    for start in size, (1280, 720):
        with Sim(*start, shaders=shaders) as sim:
            sim.reset(layer_gravity_vectors=1, layer_roche=1, max_particles=0)
            sim.add(20, 130, 0, 0, 4000, "BLACKHOLE")
            sim.add(-90, 60, 0, 0, 1000, "STAR")
            sim.cmd("SET gravity 0")
            [first, _], number = two_peoples(sim), len(shots)
            sim.cmd(f"CAM TO 40 10 {0.8 * start[0]} 0")
            sim.flush()
            if start != size:
                sim.resize(*size)
            views.append(view(sim))
            line = first[1][0], size[1] - (start[1] - first[1][1])
            sim.move(*line)  # draws a line to the world
            pictures = [sim.shot(tmp_path / f"line{number}.png")]
            use(sim, "Generate system (H)")
            sim.move(300, 400)
            sim.press()
            sim.move(400, 440)
            with sim.hold_key("LCTRL"):
                sim.move(450, 380)  # a circle, an arrow and a text
                pictures.append(sim.shot(tmp_path / f"drag{number}.png"))
            sim.release_all()
            sim.reset()
            sim.cmd(f"CAM TO 40 10 {0.8 * size[0]} 0")
            sim.flush()
            use(sim, "New Object (N)")
            sim.click(size[0] - 150, 300)
            [body] = sim.objects()
            placed.append((body["x"], body["y"]))
            assert placed[-1] == pytest.approx((40 + 0.8 * (size[0] / 2 - 150), 10 + 0.8 * (300 - size[1] / 2)), abs=0.5)
            shots.append([Image.open(p).convert("RGB") for p in pictures])
    assert views[1] == pytest.approx(views[0], abs=0.01) and views[0][2:] == pytest.approx([0.8 * s for s in size])
    for fresh, resized in zip(*shots):
        assert fresh.size == resized.size == size
        for image in fresh, resized:
            image.paste(0, (0, 0, 150, 20))  # FPS
        assert max(high for _, high in ImageChops.difference(fresh, resized).getextrema()) <= 3


def test_double_click_on_an_event_keeps_to_the_first_world(ui):
    ui.cmd("SET gravity 0")
    first, second = ui.add(-150, 100, 0, 0, 7.21), ui.add(150, 100, 0, 0, 7.21)
    ui.flush()
    ui.cmd(f"COMPOSE {first} {EARTH} life_ocean=2 life_land=1.5")
    ui.cmd("STEP 1")
    ui.cmd("CAM TO 0 0 1280 0")
    ui.flush()
    low = (40, ui.height - 19)  # the newest line
    move = f"MOUSE MOVE {low[0]} {low[1]}"

    # A new event pushes the line up between the two clicks.
    ui.batch([move, "MOUSE CLICK", f"COMPOSE {second} {EARTH} life_ocean=2 life_land=1.5", "STEP 1", "MOUSE CLICK"])
    ui.flush()
    assert ui.object(second)["name"] in ui.cmd("EVENTS").split(" | ")[0]
    assert tuple(view(ui)[:2]) == pytest.approx((-150, 100), abs=0.5)
    assert ui.ui_get("object_info_name") == ui.object(first)["name"]
    time.sleep(0.7)

    ui.cmd("CAM TO 0 0 1280 0")  # the world is gone by the second click: nothing happens
    ui.flush()
    home = view(ui)
    ui.batch([move, "MOUSE CLICK", f"REMOVE {second}", "STEP 1", "MOUSE CLICK"])
    ui.flush()
    assert view(ui) == home
    assert [body["id"] for body in ui.objects()] == [first]

