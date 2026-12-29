"""The game used like a person does: mouse, held keys, tools, panels and options."""
import math

import json
from pathlib import Path

import pytest

from sim import G, Sim, SimError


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
    (400, "STAR", 2, True, False),
    (500, "STAR", 3, True, False),
    (1000, "STAR", 4, True, True),
    (0, "STAR", 2, True, True),  # a click: the smallest complete system
])
def test_a_generated_system_fits_what_it_can(ui, radius, centre_type, bodies, habitable, belt):
    centre, others, dust = generate(ui, 1, radius)
    big = [o for o in others if o["mass"] > 0.035]  # not asteroids
    assert (centre["type"], len(big)) == (centre_type, bodies)
    worlds = [o for o in big if o["mass"] >= 10]
    assert len(worlds) == habitable and all(w["temp"] == pytest.approx(298, abs=1) for w in worlds)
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


def test_follow_an_object(ui):
    body = ui.add(100, 0, 1, 0, 100)
    use(ui, "Follow object (F)")
    click_world(ui, 100, 0)
    ui.step(200)
    ui.flush()
    assert ui.object(body)["x"] == pytest.approx(300, abs=2)
    assert view(ui)[0] == pytest.approx(ui.object(body)["x"], abs=0.01)
    ui.click(1000, 600)  # empty space lets go
    before = view(ui)[0]
    ui.step(100)
    ui.flush()
    assert view(ui)[0] == before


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
                 Q="Rings (Q)", I="Info (I)", F="Follow object (F)", B="Bound (B)")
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
    ui.ui_set("timestep", 20)
    press("PERIOD")
    assert ui.ui_get("timestep") == "21"
    press("COMMA")
    assert ui.ui_get("timestep") == "20"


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
            for key in ("N", "P", "F2", "PERIOD", "R"):
                press(key)
        assert ui.ui_get("tools") == "Info (I)", box
        assert (ui.cmd("STATE"), ui.cmd("GET layer_gravity")) == (before, "0"), box
    ui.click(640, 650)  # clicking space ends the typing
    ui.tap_key("O")
    assert ui.ui_get("tools") == TOOL_KEYS["O"]
    ui.ui_close("system_insight")
    ui.ui_click("edit_button")


def test_enter_ends_typing_in_the_editor(ui):
    body = ui.add(0, 0, 0, 0, 30)
    ui.select(body)
    ui.ui_click("edit_button")
    boxes = [name for name, w in ui.ui().items() if name.startswith("edit_") and w["kind"] == "EditBox"]
    assert len(boxes) == 9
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
    ui.ui_click("timestep")
    value = ui.ui_get("timestep")
    press_all()
    assert ui.ui_get("timestep") == value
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
    "fuel_burn": ((0, 100), 10), "autobound_size": ((1000, 50000), 1), "max_particles": ((500, 20000), 1), "viz_density": ((0, 80), 1),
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


def test_timestep_slider_survives_other_changes(ui):
    ui.ui_set("timestep", 20)
    ui.press_key("F2")
    assert (ui.ui_get("timestep"), ui.cmd("GET timestep"), ui.cmd("GET layer_gravity")) == ("20", "20", "1")
    ui.cmd("SET timestep 0.5")
    ui.press_key("F2")
    assert ui.cmd("GET timestep") == "0.5", "smaller than a slider step"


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
    ui.ui_set("edit_mass", 1200)
    ui.ui_set("edit_xv", -0.25)
    changed = ui.object(body)
    assert (changed["name"], changed["mass"], changed["type"], changed["xv"]) == ("Drake", 1200, "STAR", -0.25)
    assert ui.ui_get("tools") == "Info (I)"
    ui.ui_click("edit_button")
    assert "object_editor" not in ui.ui() and "object_info" in ui.ui()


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
    ui.cmd("SCENARIO Figure eight")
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
    assert (ui.ui()["fuel_burn"]["max"], ui.ui_get("fuel_burn_label")) == (100, "Fuel burn: 10.0x")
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
    assert " ".join(text.split()) == ("A rare, extremely massive star, so bright that it uses up its fuel "
                                      "in a few million years.")
    shown = ui.ui()
    panel, label = shown["object_info"], shown["object_info_description"]
    below = [w["y"] for n, w in shown.items() if n.startswith("object_info_label_")]
    assert label["x"] + label["width"] <= panel["x"] + panel["width"]
    assert label["y"] + label["height"] <= min(below)

