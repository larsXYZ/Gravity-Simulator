"""The game used like a person does: mouse, held keys, tools, panels and options."""
import math

import pytest

from sim import G, SimError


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
    assert ui.metrics()["particles"] > 0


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


def test_generate_system(ui):
    use(ui, "Generate system (H)")
    drag_world(ui, 100, 0, 400, 0)
    bodies = ui.objects()
    star = max(bodies, key=lambda o: o["mass"])
    assert star["type"] == "STAR" and len(bodies) > 1
    assert (star["x"], star["y"]) == pytest.approx((100, 0), abs=5)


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


@pytest.mark.xfail(strict=True, reason="syncConfigToWidgets() switches off a drawn boundary whenever autobound is off")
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
        "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability")},
    "fuel_burn": ((0, 125), 10), "max_particles": ((500, 20000), 1), "viz_density": ((0, 80), 1),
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
