"""The scenario menu, the files in it, and saving your own."""
import json
import math
import re
import shutil
import tempfile
from pathlib import Path

import pytest

from sim import ROOT, Sim

def read(folder):
    return {p.stem: (p, json.loads(p.read_text(encoding="utf8"))) for p in (ROOT / folder).glob("*.json")}


SHIPPED = read("resources/scenarios")  # what comes with the game
# Scenes for tests only, not shipped. start() puts them into the test's own folder.
TEST_SCENES = {name: scene for name, scene in read("scenarios").items() if "scenario" in scene[1]}
SCENES = {name: save for name, (_, save) in (SHIPPED | TEST_SCENES).items()}
LAYERS = re.findall(r"bool layer_(\w+)", (ROOT / "src" / "sim_config.h").read_text(encoding="utf8"))
SHIPPED_ORDER = ["sol", "life_arrives", "neighbours", "torn_apart"]
SHIPPED_TITLES = ["Sol", "Life arrives", "Neighbours", "Torn apart"]
PLANETS = ["Mercury", "Venus", "Earth", "Mars", "Jupiter", "Saturn", "Uranus", "Neptune"]


@pytest.fixture
def folder(game):
    """The player's scenario folder, empty before and after. Closes what is open."""
    path = Path(game.cmd("SCENARIO FOLDER"))
    assert Path(tempfile.gettempdir()).resolve() in path.resolve().parents, "never the user's own folder"
    path.mkdir(parents=True, exist_ok=True)

    def clear():
        for file in path.iterdir():
            file.unlink()
    clear()
    yield path
    clear()
    game.release_all()
    game.cmd("SET gui 1")
    while windows := [name for name, w in game.ui().items() if w["kind"] == "ChildWindow"]:
        game.ui_close(windows[-1])


def put(sim, name, folder=None):
    """Copy a test scene into the player's folder of this hidden game."""
    folder = folder or Path(sim.cmd("SCENARIO FOLDER"))
    assert Path(tempfile.gettempdir()).resolve() in folder.resolve().parents, "never the user's own folder"
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copy(TEST_SCENES[name][0], folder)


def start(sim, name):
    if name in TEST_SCENES:
        put(sim, name)
    sim.cmd(f"SCENARIO {name}")
    sim.cmd("PAUSE")
    sim.flush()


def view(sim):
    return [float(v) for v in sim.cmd("CAM").split()[:4]]


def listed(sim, own=None):
    entries = json.loads(sim.cmd("SCENARIO LIST"))
    return [e["title"] for e in entries if own is None or (e["folder"] == "player") == own]


def rows(sim):
    """Buttons in the list, from top to bottom."""
    found = [(w["y"], name) for name, w in sim.ui().items() if name.startswith("scenario_") and w["kind"] == "Button"]
    return [name for _, name in sorted(found) if name not in ("scenario_replace", "scenario_cancel")]


def layers(sim):
    return {name for name in LAYERS if sim.cmd(f"GET layer_{name}") == "1"}


def named(sim):
    return {o["name"]: o for o in sim.objects()}


def distance(a, b):
    return math.hypot(a["x"] - b["x"], a["y"] - b["y"])


# --- menu ---------------------------------------------------------------------

@pytest.mark.parametrize("size", [(1280, 720), (1920, 1080), (800, 600)], ids=lambda s: f"{s[0]}x{s[1]}")
def test_menu_covers_nothing(size):
    with Sim(*size) as sim:
        before = sim.ui()
        icons = [before[n] for n in ("clear_button", "scenario_button", "insight_button", "options_button")]
        assert [b["x"] - a["x"] for a, b in zip(icons, icons[1:])] == [33, 33, 33]
        sim.ui_click("scenario_button")
        menu = sim.ui()["scenarios"]
        assert menu["x"] >= 0 and menu["y"] >= 0
        for name, w in before.items():
            apart = (w["x"] + w["width"] <= menu["x"] or menu["x"] + menu["width"] <= w["x"]
                     or w["y"] + w["height"] <= menu["y"] or menu["y"] + menu["height"] <= w["y"])
            assert apart, f"covers {name}"
        sim.ui_click("scenario_button")
        assert "scenarios" not in sim.ui()
        # Beside the edit icon, which is there while Object Info is open.
        start(sim, "trojans")
        shown = sim.ui()
        xs = [shown[n]["x"] for n in ("clear_button", "scenario_button", "insight_button", "edit_button", "options_button")]
        assert [b - a for a, b in zip(xs, xs[1:])] == [33] * 4


def test_what_comes_with_the_game(sim, folder):
    assert set(SHIPPED) == set(SHIPPED_ORDER) and listed(sim) == SHIPPED_TITLES
    sim.ui_click("scenario_button")
    assert rows(sim) == [f"scenario_{n}" for n in SHIPPED_ORDER]
    shown = sim.ui()
    assert [shown[n]["text"] for n in rows(sim)] == SHIPPED_TITLES
    menu, last, save = shown["scenarios"], shown["scenario_torn_apart"], shown["save_scenario_button"]
    assert menu["y"] < shown["scenario_sol"]["y"] and last["y"] + last["height"] <= save["y"], "all seen without scrolling"
    assert all(len(save["scenario"]["description"]) <= 75 for _, save in SHIPPED.values()), "there is room for two lines"
    assert not {"scenarios_own", "scenarios_included", "scenarios_line"} & set(sim.ui())
    sim.ui_close("scenarios")
    assert "scenarios" not in sim.ui()


def test_choosing_replaces_an_empty_space_at_once(sim, folder):
    sim.ui_click("scenario_button")
    sim.ui_click("scenario_sol")
    sim.flush()
    assert not {"scenarios", "scenario_question"} & set(sim.ui())
    assert {"Sun", "Moon", *PLANETS} == set(named(sim))
    assert sim.cmd("STATE").startswith("running")


@pytest.mark.parametrize("name", SHIPPED_ORDER)
def test_every_row_loads_its_scenario(sim, folder, name):
    sim.ui_click("scenario_button")
    sim.ui_click(f"scenario_{name}")
    sim.flush()
    assert "scenarios" not in sim.ui()
    assert len(sim.objects()) == len(SCENES[name]["bodies"])


def test_question_when_something_is_there(sim, folder):
    body = sim.add(0, 0, 0, 0, 10)
    sim.flush()
    for answer in ("scenario_cancel", "scenario_replace"):
        sim.ui_click("scenario_button")
        sim.ui_click("scenario_sol")
        sim.flush()
        assert "scenario_question" in sim.ui() and "scenarios" not in sim.ui()
        assert [o["id"] for o in sim.objects()] == [body]
        sim.ui_click(answer)
        sim.flush()
        assert "scenario_question" not in sim.ui()
        assert sim.metrics()["bodies"] == (1 if answer == "scenario_cancel" else 10)


# --- the player's folder ------------------------------------------------------

def test_a_dropped_file_appears_and_loads(sim, folder):
    sim.ui_click("scenario_button")
    sim.ui_click("scenario_button")
    sim.add(5, 6, 0, 0, 7)
    sim.batch(["SET timestep 3", "SET layer_trails 1", "CAM TO 5 6 400 0"])
    sim.flush()
    saved = view(sim)
    sim.cmd(f"DUMP {(folder / 'my_system.json').as_posix()}")  # a plain save, like F5
    sim.reset()
    sim.ui_click("scenario_button")
    assert rows(sim)[-1] == "scenario_my_system" and "scenarios_own" in sim.ui()
    assert sim.ui()["scenario_my_system"]["text"] == "My system"
    start(sim, "my system")
    [body] = sim.objects()
    assert (body["x"], body["y"], body["mass"]) == (5, 6, 7)
    assert (sim.cmd("GET timestep"), layers(sim), view(sim)) == ("3", {"trails"}, pytest.approx(saved))


def test_same_name_as_a_built_in_one(sim, folder):
    sim.add(0, 0, 0, 0, 7)
    sim.flush()
    sim.cmd(f"DUMP {(folder / 'sol.json').as_posix()}")
    assert [t.lower() for t in listed(sim)].count("sol") == 2
    start(sim, "sol")
    assert "Jupiter" in named(sim), "the built-in one is preferred"


def test_broken_files_are_left_out_with_one_warning(game, folder):
    game.reset()
    before = game.errors()
    (folder / "broken.json").write_text('{"bodies": [{"x": 1', encoding="utf8")
    (folder / "empty.json").write_text("", encoding="utf8")
    (folder / "notes.txt").write_text("{}", encoding="utf8")
    for _ in range(3):
        assert listed(game, own=True) == []
    new = [e for e in game.errors() if e not in before and "Not a save file" in e]
    assert sorted(e.split(": ")[-1] for e in new) == ["broken.json", "empty.json"]
    # Looks like a save file, but cannot be loaded: nothing is lost.
    (folder / "bad_body.json").write_text('{"bodies": [{"x": 1}]}', encoding="utf8")
    body = game.add(0, 0, 0, 0, 5)
    game.flush()
    assert game.ask("SCENARIO bad body").startswith("ERR")
    assert [o["id"] for o in game.objects()] == [body]


def test_many_files_scroll(sim, folder):
    for i in range(30):
        (folder / f"a_rather_long_file_name_that_does_not_fit_on_any_button_at_all_{i:02}.json").write_text('{"bodies": []}')
    sim.ui_click("scenario_button")
    shown = sim.ui()
    menu, last = shown["scenarios"], shown[rows(sim)[-1]]
    assert menu["y"] >= 0 and menu["y"] + menu["height"] < shown["scenario_button"]["y"]
    assert last["name"].endswith("_29") and last["text"].endswith("...")
    assert last["y"] > menu["y"] + menu["height"]
    for _ in range(40):
        sim.wheel(-1, menu["x"] + 200, menu["y"] + 100)
    shown = sim.ui()
    last = shown[last["name"]]
    assert last["y"] + last["height"] <= shown["save_scenario_button"]["y"]
    sim.ui_click(last["name"])
    assert "scenarios" not in sim.ui()


def test_own_scenarios_are_set_apart(sim, folder):
    (folder / "mine.json").write_text('{"bodies": []}')
    sim.ui_click("scenario_button")
    shown = sim.ui()
    names = rows(sim)
    last_of_game, first_own = shown[names[len(SHIPPED) - 1]], shown[names[len(SHIPPED)]]
    included, line, own = shown["scenarios_included"], shown["scenarios_line"], shown["scenarios_own"]
    assert (included["text"], own["text"]) == ("Included", "Your own")
    assert included["y"] < shown[names[0]]["y"]
    assert last_of_game["y"] + last_of_game["height"] + 5 <= line["y"] < own["y"] < first_own["y"]
    assert line["height"] == 1


def delete_buttons(sim):
    return {n for n in sim.ui() if n.startswith("delete_scenario_") and n.removeprefix("delete_scenario_") not in
            ("question", "ok", "cancel")}


def test_only_your_own_can_be_deleted_and_it_asks_first(sim, folder):
    recycled = folder.parent / "recycled"
    shutil.rmtree(recycled, ignore_errors=True)
    for name in ("mine", "sol"):  # the second is also the name of one of the game's
        (folder / f"{name}.json").write_text('{"bodies": []}')
    sim.ui_click("scenario_button")
    assert delete_buttons(sim) == {"delete_scenario_mine", "delete_scenario_sol"}
    shown = sim.ui()
    row, button = shown["scenario_mine"], shown["delete_scenario_mine"]
    assert button["y"] == row["y"] and button["x"] == row["x"] + row["width"]

    sim.ui_click("delete_scenario_mine")
    assert sim.ui()["delete_scenario_question"]["text"] == 'Delete "Mine"?'
    assert (folder / "mine.json").exists()
    sim.ui_click("delete_scenario_cancel")
    assert "delete_scenario_question" not in sim.ui() and (folder / "mine.json").exists()

    sim.ui_click("delete_scenario_mine")
    sim.ui_click("delete_scenario_ok")
    sim.flush()
    shown = sim.ui()
    assert "delete_scenario_question" not in shown and "scenarios" in shown
    assert not (folder / "mine.json").exists() and "scenario_mine" not in shown
    assert (recycled / "mine.json").read_text() == '{"bodies": []}', "not deleted for good"

    sim.ui_click("delete_scenario_sol")
    sim.ui_click("delete_scenario_ok")
    sim.flush()
    assert listed(sim, own=True) == [] and listed(sim) == SHIPPED_TITLES
    assert not {"scenarios_own", "scenarios_included", "scenarios_line"} & set(sim.ui())
    assert (ROOT / "resources" / "scenarios" / "sol.json").exists()


def test_deleting_keeps_the_place_in_a_long_list(sim, folder):
    for i in range(30):
        (folder / f"own_{i:02}.json").write_text('{"bodies": []}')
    sim.ui_click("scenario_button")
    menu = sim.ui()["scenarios"]
    for _ in range(40):
        sim.wheel(-1, menu["x"] + 100, menu["y"] + 100)
    shown = sim.ui()
    before, button = shown["scenario_own_20"]["y"], shown["delete_scenario_own_25"]
    assert button["x"] + button["width"] <= menu["x"] + menu["width"] - 15, "beside the scrollbar"
    sim.ui_click("delete_scenario_own_25")
    sim.ui_click("delete_scenario_ok")
    sim.flush()
    # One row less below: the list moves down by it, and does not jump to the top.
    assert sim.ui()["scenario_own_20"]["y"] == before + 18


def test_a_failed_delete_is_reported(game, folder):
    game.reset()
    (folder / "gone.json").write_text('{"bodies": []}')
    game.ui_click("scenario_button")
    game.ui_click("delete_scenario_gone")
    (folder / "gone.json").unlink()  # removed by someone else meanwhile
    game.ui_click("delete_scenario_ok")
    game.flush()
    assert any("Could not delete the scenario" in e for e in game.errors())
    assert "scenario_gone" not in game.ui()


def test_an_installed_copy_and_no_scenarios_at_all(tmp_path):
    with Sim() as original:
        exe = original.exe
    copy = tmp_path / "installed" / "bin"
    copy.mkdir(parents=True)
    for file in exe.parent.iterdir():
        if file.suffix in (".exe", ".dll", ".ttf") and file.name != "UnitTests.exe":
            shutil.copy(file, copy)
    shutil.copytree(ROOT / "resources", copy / "resources")
    for name in ("trojans", "figure_eight", "flower"):  # several, to see them sorted by "order"
        shutil.copy(TEST_SCENES[name][0], copy / "resources" / "scenarios")
    with Sim(exe=copy / exe.name) as sim:
        order = sorted([*SHIPPED, "trojans", "figure_eight", "flower"], key=lambda n: (SCENES[n]["scenario"]["order"], SCENES[n]["scenario"]["title"]))
        assert listed(sim) == [SCENES[n]["scenario"]["title"] for n in order]
        sim.ui_click("scenario_button")
        assert rows(sim) == [f"scenario_{n}" for n in order]
        sim.cmd("SCENARIO sol")
        assert "Saturn" in named(sim)
    shutil.rmtree(copy / "resources" / "scenarios")
    with Sim(exe=copy / exe.name) as sim:
        sim.ui_click("scenario_button")
        assert "No scenarios" in sim.ui_get("scenarios_empty") and rows(sim) == []
        assert not sim.errors()


def test_names_cannot_leave_the_folder(sim, folder):
    outside = folder.parent / "outside.json"
    outside.write_text('{"bodies": []}')
    for name in ("../outside", "..\\outside", str(outside), "", "nope"):
        assert sim.ask(f"SCENARIO {name}").startswith("ERR"), name


# --- what a scenario changes --------------------------------------------------

@pytest.mark.parametrize("name", sorted(SCENES))
def test_scenario_starts_and_runs(sim, name):
    wanted = SCENES[name]["scenario"]
    start(sim, name)
    assert float(sim.cmd("GET timestep")) == wanted["timestep"]
    assert layers(sim) == set(wanted["layers"].split())
    assert ("object_info" in sim.ui()) == ("select" in wanted)
    if "select" in wanted:
        assert sim.ui_get("object_info_name") == wanted["select"]
    before = sim.metrics()["bodies"]
    if name == "dying_star":  # slow afterwards, with hundreds of fragments
        sim.step_until(lambda s: s.history("STAR_DEATH"), limit=1600, chunk=10)
        sim.step(1)
        assert "BLACKHOLE" in [o["type"] for o in sim.objects()]
    elif name == "torn_apart":
        sim.step(1000)
        assert sim.history("BREAKUP")
    else:
        sim.step(1000)
        lost = {e["id"] for e in sim.history() if e["kind"] != "LIFE_BROUGHT"}
        assert sim.metrics()["bodies"] == before - len(lost)
        assert not lost or name in ("l1_and_l2", "life_arrives")  # a station may fall onto the planet; the asteroid does
    assert sim.metrics()["invalid_bodies"] == 0


def test_options_stay_the_users(sim, folder):
    options = folder.parent / "options.json"
    sim.batch(["SET layer_life 1", "SET fuel_burn 2"])
    before = options.read_bytes()
    for name in SCENES:
        start(sim, name)
    assert options.read_bytes() == before

    # Changing one option saves that one, not what the scenario chose.
    start(sim, "flower")
    sim.cmd("SET bloom 0")
    saved = json.loads(options.read_text())
    assert (saved["bloom_enabled"], saved["layer_life"], saved["layer_trails"], saved["fuel_burn_rate"]) == (0, 1, 0, 2)
    sim.ui_click("clear_button")
    sim.flush()
    assert layers(sim) == {"life"} and (sim.cmd("GET heat"), sim.cmd("GET fuel_burn")) == ("1", "2")


def test_dragging_after_loading(sim, folder):
    """Loading set the view but not the zoom of the mouse, so a drag moved too far or too little."""
    for load in (lambda: start(sim, "flower"), lambda: sim.load("trailer/trailer1.4/scenes/flower.json")):
        load()
        point = sim.world_to_window(0, 0)
        sim.drag(600, 400, 500, 350, button="RIGHT")
        assert sim.world_to_window(0, 0) == (point[0] - 100, point[1] - 50)


@pytest.mark.parametrize("size", [(1280, 720), (800, 600), (700, 900)], ids=lambda s: f"{s[0]}x{s[1]}")
def test_view_is_not_stretched(size):
    with Sim(*size) as sim:
        for name, save in SCENES.items():
            start(sim, name)
            x, y, w, h = view(sim)
            assert w / h == pytest.approx(size[0] / size[1], rel=1e-3)
            assert w >= save["camera"]["w"] * 0.999 and h >= save["camera"]["h"] * 0.999
            assert (x, y) == pytest.approx((save["camera"]["cx"], save["camera"]["cy"]))


# --- the scenarios themselves -------------------------------------------------

def test_sol_shows_the_right_kinds_of_bodies(sim):
    start(sim, "sol")
    sim.ui_click("insight_button")
    sim.flush()
    shown = {row.split("\t")[0]: row.split("\t")[1:3] for row in sim.ui()["insight_table"]["items"]}
    sim.ui_close("system_insight")
    assert set(shown) == {"Sun", "Moon", *PLANETS}
    types = {name: kind for name, (kind, _) in shown.items()}
    assert types["Sun"] == "Yellow dwarf" and types["Earth"] == "Earth-like" and types["Jupiter"] == "Jupiter-like"
    assert "Asteroid" not in types.values()
    assert all(float(mass) >= 1 for _, mass in shown.values()), shown
    bodies = named(sim)
    rocky = max(bodies[n]["radius"] for n in PLANETS[:4])
    assert all(bodies[n]["radius"] > 1.3 * rocky for n in PLANETS[4:])
    assert max(PLANETS, key=lambda n: bodies[n]["radius"]) == "Jupiter"


def test_sol(sim):
    start(sim, "sol")
    first = named(sim)
    assert set(first) == {"Sun", "Moon", *PLANETS}
    grains = sim.metrics()["particles"]
    assert (first["Sun"]["type"], 5500 < first["Sun"]["temp"] < 6000) == ("STAR", True), "yellow"
    # The first 4000 steps; all 100,000: tools/make_solar_system.py --check
    sim.step(4000)
    now = named(sim)
    assert {n: o["id"] for n, o in now.items()} == {n: o["id"] for n, o in first.items()}
    far = [distance(now[n], now["Sun"]) for n in PLANETS]
    assert far == sorted(far)
    assert 75 < distance(now["Moon"], now["Earth"]) < 100
    assert now["Earth"]["life_level"] >= 1 and 280 < now["Earth"]["temp"] < 310, "mild"
    assert sim.metrics()["particles"] > 0.7 * grains


def test_the_sun_stays_a_yellow_dwarf(sim):
    """Also when the player's own fuel burn is on: the scenario turns it off, or the Sun would become a red giant."""
    sim.cmd("SET fuel_burn 1")
    start(sim, "sol")
    sun = named(sim)["Sun"]
    sim.select(sun["id"])
    sim.cmd("SET timestep 50")  # 3001 steps are 5000 of the scenario
    for steps in (0, 1, 3000):
        if steps:
            sim.step(steps)
        sim.flush()
        shown = sim.ui()
        rows = {shown[f"object_info_label_{i}"]["text"]: shown[f"object_info_value_{i}"]["text"] for i in range(1, 9)}
        assert (rows["Type"], rows["Fuel"]) == ("Yellow dwarf", "100%")
        now = sim.object(sun["id"])
        assert 5600 < now["temp"] < 5800 and now["radius"] == pytest.approx(sun["radius"])


@pytest.mark.parametrize("name", sorted(set(SCENES) - {"dying_star", "figure_eight", "torn_apart"}))
def test_no_scenario_starts_in_tidal_trouble(name):
    k = float(re.search(r"STRETCH_K = ([\d.]+)", (ROOT / "src" / "roche_limit.h").read_text(encoding="utf8"))[1])
    bodies = SCENES[name]["bodies"]
    density = dict(ROCKY=0.5, TERRESTRIAL=0.5, GASGIANT=0.3)
    for b in bodies:
        for heavy in bodies:
            if b["mass"] >= 0.1 and heavy["mass"] > b["mass"]:
                limit = k * b["mass"] ** (1 / 3) / density[b["type"]] * (heavy["mass"] / b["mass"]) ** (1 / 3)
                assert distance(b, heavy) >= limit, (b["name"], heavy["name"])


def seconds(sim, n):
    """Updates in so many seconds of play."""
    sim.step(round(n * 60))


@pytest.fixture(params=[1, 2, 3], ids=lambda n: f"seed{n}")
def seeded(sim, folder, request):
    """Starts a scenario of the game with other random numbers."""
    def begin(name):
        save = json.loads(SHIPPED[name][0].read_text(encoding="utf8"))
        save["config"]["rng_seed"] = request.param
        save["scenario"]["title"] = "Again"
        (folder / "again.json").write_text(json.dumps(save), encoding="utf8")
        start(sim, "Again")
    return begin


def test_life_arrives(sim, seeded):
    seeded("life_arrives")
    dune = named(sim)["Dune"]
    assert dune["class"] == "Desert world" and dune["life_level"] == 0
    seconds(sim, 12)
    assert named(sim)["Dune"]["life_level"] == 0 and not sim.history()
    seconds(sim, 3)
    [brought] = sim.history("LIFE_BROUGHT")
    assert brought["id"] == dune["id"]
    seconds(sim, 75)
    now = named(sim)["Dune"]
    assert now["life_level"] == 3 and now["life"]["land"] > 1.5, "the land is green after a minute and a half"
    seconds(sim, 210)
    now = named(sim)["Dune"]
    assert now["life_level"] >= 4 and now["civ_name"], "people after five minutes at most"
    assert 275 < now["temp"] < 305


@pytest.mark.parametrize("timestep", [1, 5, 20, 50])
def test_the_asteroid_hits_at_any_speed(sim, timestep):
    start(sim, "life_arrives")
    sim.cmd(f"SET timestep {timestep}")
    sim.step(8000 // timestep)
    assert sim.history("LIFE_BROUGHT")


def test_neighbours_are_settled_one_after_another(sim, seeded):
    seeded("neighbours")
    assert [n for n, o in named(sim).items() if o["life_level"]] == ["Haven"]
    settled = {}
    for second in range(5, 125, 5):
        seconds(sim, 5)
        for name, o in named(sim).items():
            if o["life_level"] and name != "Haven":
                settled.setdefault(name, second)
    assert set(settled) == {"Flint", "Cinder", "Tide"}
    first, second, third = sorted(settled.values())
    assert first <= 20 and second >= first + 15 and third >= second + 15
    sim.step(20000)
    assert sim.history() == [] and set(named(sim)) == {"Sun", "Haven", *settled}, "nothing collides or is torn"
    assert all(o["civ_id"] == 1 for n, o in named(sim).items() if n != "Sun")


SHIPPED_TIMESTEPS = dict(sol=30, life_arrives=10, neighbours=7, torn_apart=5)


@pytest.mark.parametrize("name, button", [("sol", "speed_fast"), ("life_arrives", "speed_play"),
                                          ("neighbours", "speed_play"), ("torn_apart", "speed_play")])
def test_a_scenario_keeps_its_own_timestep(sim, name, button):
    """Also after pausing and going on: the nearest button is only lit."""
    wanted = SHIPPED_TIMESTEPS[name]
    start(sim, name)
    for paused in (True, False, True):
        assert float(sim.cmd("GET timestep")) == wanted
        assert sim.ui_get(button) == ("back" if paused else "chosen")
        assert sim.ui_get("speed_pause") == ("paused" if paused else "")
        sim.ui_click("speed_pause")
    assert sim.cmd("GET paused") == "0"
    first = sim.metrics()
    sim.flush()
    last = sim.metrics()
    sim.cmd("PAUSE")
    assert (last["time"] - first["time"]) / (last["iteration"] - first["iteration"]) == pytest.approx(wanted)


def test_torn_apart(sim, seeded):
    seeded("torn_apart")
    names = {o["id"]: n for n, o in named(sim).items()}
    torn = lambda: [names[e["id"]] for e in sim.history("BREAKUP") if e["id"] in names]
    seconds(sim, 15)
    assert torn() == ["Ember"]
    seconds(sim, 40)
    assert torn() == ["Ember", "Dune"]
    tide = named(sim)["Tide"]
    assert tide["mass"] == 40 and tide["temp"] > 700, "came close too, but was only stretched and heated"
    seconds(sim, 145)
    assert torn()[:3] == ["Ember", "Dune", "Rust"] and "Tide" in torn()
    left = named(sim)
    assert "Hole" in left and left["Star"]["type"] == "STAR"
    assert sim.metrics()["invalid_bodies"] == 0


def test_trojans_stay_at_l4_and_l5(sim):
    start(sim, "trojans")
    for _ in range(2):
        sim.step(5000)  # 5 orbits
        bodies = named(sim)
        sun, jupiter = bodies.pop("Sun"), bodies.pop("Jupiter")
        assert len(bodies) == 40
        ahead = math.atan2(jupiter["y"] - sun["y"], jupiter["x"] - sun["x"])
        for name, b in bodies.items():
            angle = math.degrees(math.atan2(b["y"] - sun["y"], b["x"] - sun["x"]) - ahead + math.pi) % 360 - 180
            assert abs(angle - (60 if name.startswith("Greek") else -60)) < 25, name
            assert distance(b, sun) == pytest.approx(distance(jupiter, sun), rel=0.1)


def test_stations_leave_l1_and_l2_one_after_another(sim):
    start(sim, "l1_and_l2")
    left = {}
    for step in range(0, 6000, 50):
        bodies = named(sim)
        sun, earth = bodies["Sun"], bodies["Earth"]
        away = distance(sun, earth)
        for i in (1, 2, 3):
            for name, side in ((f"Dawn {i}", -1), (f"Dusk {i}", 1)):
                if name in left:
                    continue
                if name in bodies:
                    # L1 and L2 are about 80 from Earth, on the line from the Sun.
                    x = earth["x"] + (earth["x"] - sun["x"]) / away * 80 * side
                    y = earth["y"] + (earth["y"] - sun["y"]) / away * 80 * side
                    if math.hypot(bodies[name]["x"] - x, bodies[name]["y"] - y) < 35:
                        continue
                left[name] = step
        if len(left) == 6:
            break
        sim.step(50)
    assert len(left) == 6
    for name in ("Dawn", "Dusk"):
        assert 200 < left[f"{name} 1"] < left[f"{name} 2"] < left[f"{name} 3"], left


def test_moons_on_one_orbit_never_meet(sim):
    start(sim, "shared_orbit")
    angles = []
    for _ in range(150):
        saturn, janus, epimetheus = (named(sim)[n] for n in ("Saturn", "Janus", "Epimetheus"))
        a, b = (math.atan2(m["y"] - saturn["y"], m["x"] - saturn["x"]) for m in (janus, epimetheus))
        angles.append(math.degrees(b - a) % 360)
        sim.step(100)
    assert 10 < min(angles) < 45 and 315 < max(angles) < 350, "comes close from both sides"
    assert all(abs(a - b) < 60 for a, b in zip(angles, angles[1:])), "without passing"


# --- save as scenario ---------------------------------------------------------

def open_dialog(sim):
    sim.flush()
    if "scenarios" not in sim.ui():
        sim.ui_click("scenario_button")
    sim.ui_click("save_scenario_button")


def type_title(sim, title):
    """Enter saves."""
    sim.ui_set("save_scenario_title", title)
    sim.flush()


def test_save_through_the_dialog(sim, folder):
    sim.add(10, 20, 0, 0.5, 30)
    sim.add(-90, 0, 0, 0, 5)
    sim.batch(["SET timestep 7", "SET layer_trails 1", "SET layer_gravity 1", "CAM TO 15 25 640 0"])
    sim.flush()
    before, saved = sim.objects(), view(sim)
    open_dialog(sim)
    sim.ui_set("save_scenario_description", "Two worlds")
    sim.flush()
    assert "title is needed" in sim.ui_get("save_scenario_message")
    sim.ui_click("save_scenario_cancel")
    assert "save_scenario" not in sim.ui() and listed(sim, own=True) == []

    open_dialog(sim)
    assert sim.ui_get("save_scenario_title") == sim.ui_get("save_scenario_description") == ""
    sim.ui_set("save_scenario_description", "Two worlds")
    type_title(sim, "Mine")
    shown = sim.ui()
    assert "save_scenario" not in shown and "scenario_Mine" in shown, "the list shows it at once"
    assert shown["save_message"]["text"] == "Scenario saved"
    row, menu = shown["scenario_Mine"], shown["scenarios"]
    assert menu["y"] < row["y"] and row["y"] + row["height"] <= shown["save_scenario_button"]["y"]
    assert json.loads(sim.cmd("SCENARIO LIST"))[-1] == dict(title="Mine", description="Two worlds", file="Mine", folder="player")
    assert [p.name for p in folder.iterdir()] == ["Mine.json"]

    sim.reset()
    start(sim, "mine")
    keys = ("id", "name", "mass", "type")
    assert [[o[k] for k in keys] for o in sim.objects()] == [[o[k] for k in keys] for o in before]
    assert (sim.cmd("GET timestep"), layers(sim), view(sim)) == ("7", {"trails", "gravity"}, pytest.approx(saved))


def test_saving_keeps_the_selected_body_and_the_layers(sim, folder):
    start(sim, "shared_orbit")
    sim.cmd("SCENARIO SAVE copy")
    old, new = (json.loads((path / f"{name}.json").read_text(encoding="utf8"))["scenario"]
                for path, name in ((ROOT / "scenarios", "shared_orbit"), (folder, "copy")))
    assert set(new["layers"].split()) == set(old["layers"].split())
    sim.reset()
    start(sim, "copy")
    assert sim.ui_get("object_info_name") == "Janus"


TITLES = ['Say "hi"', "back\\slash", "a/b", "../up", "CON", "com1", "x" * 200, "Ærlig Ø", "bodies", "config", "{}", "...", "é" * 100]


@pytest.mark.parametrize("title", TITLES, ids=lambda t: ascii(t[:12]))
def test_any_title_works(sim, folder, title):
    sim.add(1, 2, 0, 0, 9)
    sim.flush()
    around = set(folder.parent.iterdir())
    sim.cmd(f"SCENARIO SAVE {title}")
    assert listed(sim, own=True) == [title]
    [file] = folder.iterdir()
    assert set(folder.parent.iterdir()) == around
    assert file.suffix == ".json" and len(file.name.encode("utf8")) <= 80
    assert file.stem.lower() not in ("con", "com1") and not set(file.stem) & set('\\/:*?"<>|.{}')
    assert json.loads(file.read_text(encoding="utf8"))["scenario"]["title"] == title
    sim.reset()
    start(sim, title)
    [body] = sim.objects()
    assert (body["x"], body["mass"]) == (1, 9)


def test_replacing_asks_first(sim, folder):
    sim.add(0, 0, 0, 0, 5)
    sim.flush()
    sim.cmd("SCENARIO SAVE Mine")
    file = folder / "Mine.json"
    old = file.read_bytes()
    sim.add(100, 0, 0, 0, 6)
    assert "exists" in sim.ask("SCENARIO SAVE Mine")

    open_dialog(sim)
    type_title(sim, "Mine")
    assert "Replace it?" in sim.ui_get("save_scenario_message") and sim.ui_get("save_scenario_ok") == "Replace"
    sim.press_key("ENTER")
    assert file.read_bytes() == old, "only the button answers the question"
    sim.ui_click("save_scenario_cancel")
    assert file.read_bytes() == old

    open_dialog(sim)
    type_title(sim, "Mine")
    sim.ui_click("save_scenario_ok")
    sim.flush()
    assert len(json.loads(file.read_text())["bodies"]) == 2
    assert [p.name for p in folder.iterdir()] == ["Mine.json"]
    sim.cmd("SCENARIO SAVE REPLACE Mine")


def test_nothing_to_save(sim, folder):
    sim.ui_click("scenario_button")
    assert sim.ui()["save_scenario_button"]["enabled"] is False
    assert "empty" in sim.ask("SCENARIO SAVE Nothing")
    assert list(folder.iterdir()) == []


@pytest.mark.parametrize("size", [(800, 600), (1280, 720), (1920, 1080)], ids=lambda s: f"{s[0]}x{s[1]}")
def test_menu_with_none_a_few_and_many_of_your_own(size):
    with Sim(*size) as sim:
        folder = Path(sim.cmd("SCENARIO FOLDER"))
        assert Path(tempfile.gettempdir()).resolve() in folder.resolve().parents
        sim.add(0, 0, 0, 0, 5)
        for own in (0, 2, 30):
            for i in range(own):
                (folder / f"own_{i:02}.json").write_text('{"bodies": []}')
            sim.ui_click("scenario_button")
            shown = sim.ui()
            menu, names = shown["scenarios"], rows(sim)
            assert len(names) == len(SHIPPED) + own
            assert menu["x"] >= 0 and menu["y"] >= 0 and menu["y"] + menu["height"] <= shown["scenario_button"]["y"]
            assert shown[names[0]]["y"] > menu["y"]
            sim.ui_click("scenario_button")
        # Saving scrolls to the new one, wherever it sorts.
        for title in ("aaa first", "own 15 b", "zzz last"):
            open_dialog(sim)
            type_title(sim, title)
            shown = sim.ui()
            row, button = shown[f"scenario_{title.replace(' ', '_')}"], shown["save_scenario_button"]
            assert shown["scenarios"]["y"] + 20 <= row["y"] and row["y"] + row["height"] <= button["y"] - 30, title
            sim.ui_close("scenarios")


def test_typing_does_not_press_hotkeys(sim, folder):
    sim.add(0, 0, 0, 0, 5)
    open_dialog(sim)
    tool, state = sim.ui_get("tools"), sim.cmd("STATE").split()[0]
    sim.ui_click("save_scenario_title")
    for key in "PRDOSF":
        sim.press_key(key)
    assert (sim.ui_get("tools"), sim.cmd("STATE").split()[0], sim.metrics()["bodies"]) == (tool, state, 1)
    sim.press_key("ESCAPE")
    shown = sim.ui()
    assert "save_scenario" not in shown and "quit_dialog" not in shown
    assert list(folder.iterdir()) == []


def test_a_failed_save_keeps_the_old_file(game, folder):
    game.reset()
    game.add(0, 0, 0, 0, 5)
    game.flush()
    game.cmd("SCENARIO SAVE Mine")
    old = (folder / "Mine.json").read_bytes()
    blocked = folder / "Mine.json.tmp"  # in the way of the new file
    (blocked / "x").mkdir(parents=True)
    try:
        assert game.ask("SCENARIO SAVE REPLACE Mine").startswith("ERR cannot write")
        open_dialog(game)
        type_title(game, "Mine")
        game.ui_click("save_scenario_ok")
        game.flush()
        assert "Not saved" in game.ui_get("save_scenario_message")
        assert any("Could not save the scenario" in e for e in game.errors())
        assert (folder / "Mine.json").read_bytes() == old
    finally:
        (blocked / "x").rmdir()
        blocked.rmdir()
