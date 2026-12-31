"""What a body is: what it is made of says what it can be, its mass says which of them (typeOf in src/composition.cpp)."""
import json
import math

import pytest

from sim import ROOT, Sim, world_radius
from test_planets import EARTH, LIVING, set_temp

ROCK = "rock=70 iron=30"
GOLD = "gold=40 rock=35 iron=25"


def add(sim, mass, made_of, x=0.0, y=0.0, xv=0.0, yv=0.0):
    solid = "gas" not in made_of
    body = sim.add(x, y, xv, yv, mass, "TERRESTRIAL" if solid and mass >= 120 else "")
    sim.flush()
    assert sim.cmd(f"COMPOSE {body} {made_of}").startswith("OK")
    return body


def feed(sim, body, mass, made_of):
    """Something of this mass falls into it, softly."""
    o = sim.object(body)
    other = add(sim, mass, made_of, o["x"], o["y"], o["xv"], o["yv"])
    sim.step(2)
    assert other not in [b["id"] for b in sim.objects()]
    return sim.object(body)


def edit(sim, body, box, value):
    sim.cmd(f"CAM FOLLOW {body} 400 0")
    sim.flush()
    sim.select(body)
    if "object_editor" not in sim.ui():
        sim.ui_click("edit_button")
    sim.ui_set(f"edit_{box}", value)
    sim.flush()
    return sim.object(body)


@pytest.fixture(autouse=True)
def closed_editor(sim):
    yield
    if "object_editor" in sim.ui():
        sim.ui_click("edit_button")


# --- solid worlds -------------------------------------------------------------

@pytest.mark.parametrize("made_of", [ROCK, GOLD, EARTH])
def test_solid_worlds_grow_without_a_jump(sim, made_of):
    body = add(sim, 100, made_of)
    for mass in range(119, 600, 20):
        before = sim.object(body)
        o = feed(sim, body, mass - before["mass"], made_of)
        assert o["type"] == "TERRESTRIAL" and o["fuel"] == 0 and o["mass"] == pytest.approx(mass)
        assert o["radius"] == pytest.approx(world_radius(o), rel=1e-3)
        assert o["radius"] / before["radius"] == pytest.approx((mass / before["mass"]) ** (1 / 3), rel=0.01)


@pytest.mark.parametrize("by_hand", [False, True])
def test_a_solid_world_is_crushed_at_600(sim, by_hand):
    body = add(sim, 590, LIVING)
    assert sim.object(body)["class"] == "Mega-Earth"
    before = sim.metrics()
    o = edit(sim, body, "mass", 610) if by_hand else feed(sim, body, 20, ROCK)
    assert (o["type"], o["class"], o["mass"], o["fuel"]) == ("WHITEDWARF", "", 610, 0)
    assert o["radius"] == pytest.approx(610 ** (1 / 3) / 0.9, rel=1e-5) and o["temp"] == pytest.approx(25000, rel=0.03)  # the last pieces of what fell on it are cold
    assert o["life_level"] == 0 and o["civ_id"] == -1 and not any(o["made_of"].values())
    assert sim.ask(f"COMPOSE {body} gas=100").startswith("ERR")
    after = sim.metrics()
    assert after["mass"] == pytest.approx(before["mass"] + 20) and after["remnants"] == pytest.approx(610)
    sim.step(50)
    assert [b["type"] for b in sim.objects()] == ["WHITEDWARF"] and not sim.history("STAR_DEATH")
    if by_hand:
        assert edit(sim, body, "mass", 30)["type"] == "WHITEDWARF"  # remnants stay what they are
    path = sim.folder.name.replace("\\", "/") + "/dwarf.json"
    sim.cmd(f"DUMP {path}")
    before = sim.object(body)
    sim.load(path)
    for key in ("type", "mass", "radius", "temp"):
        assert sim.object(body)[key] == pytest.approx(before[key], rel=1e-6) if key != "type" else before[key]


def test_a_white_dwarf_of_rock_follows_the_rules_of_white_dwarfs(sim):
    body = add(sim, 590, ROCK)
    assert edit(sim, body, "mass", 1600)["type"] == "WHITEDWARF"
    sim.step(2)
    assert [e["id"] for e in sim.history("WHITE_DWARF_COLLAPSE")] == [body]


@pytest.mark.parametrize("mass", [130, 580])
def test_seas_and_life_on_heavy_worlds(sim, mass):
    sun = sim.add(0, 0, 0, 0, 1750, "STAR")
    body = sim.add_orbiting(sun, 1908, mass, "TERRESTRIAL")
    sim.flush()
    sim.cmd(f"COMPOSE {body} {LIVING}")
    set_temp(sim, {body: 292})
    sim.step(6000)
    o = sim.object(body)
    assert (o["type"], o["class"], o["ocean_text"]) == ("TERRESTRIAL", "Mega-Earth", "open water"), o
    assert 270 < o["temp"] < 320 and o["life"]["land"] > 2 and o["life"]["ocean"] > 2, o


def test_people_live_on_a_heavy_world(sim):
    sun = sim.add(0, 0, 0, 0, 1750, "STAR")
    home = sim.add_orbiting(sun, 1908, 60)
    sim.flush()
    sim.cmd(f"COMPOSE {home} {LIVING}")
    save = sim.dump()
    for b in save["bodies"]:
        if b["id"] == home:
            b.update(temp=292, life_level=5, civ_name="Testers", civ_id=1)
    path = sim.folder.name.replace("\\", "/") + "/people.json"
    with open(path, "w", encoding="utf8") as f:
        json.dump(save, f)
    sim.load(path)
    sim.cmd("SET timestep 10")
    o = edit(sim, home, "mass", 200)
    assert o["temp"] == pytest.approx(292, rel=1e-3) and o["life_level"] == 5
    sim.step(3000)
    o = sim.object(home)
    assert o["life_level"] >= 5 and o["civ_name"] == "Testers" and o["type"] == "TERRESTRIAL", o


def test_colonies_settle_heavy_worlds(sim):
    sun = sim.add(0, 0, 0, 0, 1750, "STAR")
    home, target = sim.add_orbiting(sun, 1200, 30), sim.add_orbiting(sun, 1900, 300, "TERRESTRIAL", 2.0)
    sim.flush()
    sim.cmd(f"COMPOSE {home} {LIVING}")
    sim.cmd(f"COMPOSE {target} {ROCK}")
    save = sim.dump()
    for b in save["bodies"]:
        if b["id"] == home:
            b.update(temp=292, life_level=6, life_biomass=90000, civ_name="Testers", civ_id=1)
    path = sim.folder.name.replace("\\", "/") + "/colony.json"
    with open(path, "w", encoding="utf8") as f:
        json.dump(save, f)
    sim.load(path)
    sim.batch(["SET timestep 20", "SET life_rate 10"])
    sim.step_until(lambda s: s.object(target)["life_level"] >= 6, limit=12000, chunk=50)
    assert sim.object(target)["type"] == "TERRESTRIAL" and sim.object(target)["mass"] == pytest.approx(300)
    sim.cmd("SET life_rate 1")


@pytest.mark.parametrize("distance, happens", [(160, None), (132, "SHEDDING"), (95, "BREAKUP")])
def test_tides_on_a_heavy_solid_world(sim, distance, happens):
    """Limits for its radius of 13: shedding below 143, breakup below 111. A gas giant would shed from 238."""
    hole = sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
    body = sim.add_orbiting(hole, distance, 300, "TERRESTRIAL")
    sim.flush()
    sim.cmd(f"COMPOSE {body} {ROCK}")
    before = sim.metrics()
    sim.batch(["SET timestep 5"])
    sim.step(40)
    assert [e["kind"] for e in sim.history()][:1] == ([happens] if happens else [])
    assert sim.metrics()["mass"] == pytest.approx(before["mass"], rel=1e-6)
    if happens != "BREAKUP":
        o = sim.object(body)
        assert o["type"] == "TERRESTRIAL" and o["radius"] == pytest.approx(world_radius(o), rel=1e-3)


# --- gas ----------------------------------------------------------------------

def test_giants_light_up_when_they_have_grown_enough(sim):
    giant = add(sim, 396, "gas=90 rock=10")
    o = feed(sim, giant, 8, "gas=90 rock=10")
    assert o["type"] == "BROWNDWARF" and o["fuel"] == pytest.approx(404 * 4, rel=0.01)
    o = feed(sim, giant, 200, ROCK)
    assert o["type"] == "STAR" and o["fuel"] == pytest.approx(604 * 100, rel=0.01)


def cloud_radius(o):
    return 8 * o["mass"] ** (1 / 3)


@pytest.mark.parametrize("made_of, cloud", [("gas=100", True), ("rock=84 gas=16", True), ("rock=86 gas=14", False)])
def test_a_small_body_rich_in_gas_is_a_cloud(sim, made_of, cloud):
    o = sim.object(add(sim, 4.9, made_of))
    assert o["type"] == "ROCKY" and ("cloud" in o["class_text"]) == cloud
    assert o["radius"] == pytest.approx(cloud_radius(o) if cloud else world_radius(o), rel=1e-4)
    o = sim.object(add(sim, 5.1, made_of, x=500))
    assert "cloud" not in o["class_text"] and o["radius"] == pytest.approx(world_radius(o), rel=1e-4)


def test_clouds_pull_together_slowly_when_they_are_heavy_enough(sim):
    cloud = add(sim, 3, "gas=100")
    o = feed(sim, cloud, 1.5, "gas=100")
    assert o["radius"] == pytest.approx(cloud_radius(o), rel=1e-3)
    o, sizes = feed(sim, cloud, 1.5, "gas=100"), []
    assert o["class"] == "Gas dwarf" and o["radius"] > 0.95 * cloud_radius(o)
    sim.cmd("SET timestep 1")
    for _ in range(15):
        sim.step(100)
        sizes.append(sim.object(cloud)["radius"])
    assert sizes == sorted(sizes, reverse=True) and sizes[0] > 1.5 * world_radius(o)
    assert sizes[-1] == pytest.approx(world_radius(o), rel=1e-3)


def test_pieces_of_a_torn_star_puff_up_slowly(sim, tmp_path):
    hole = sim.add(0, 0, 0, 0, 6000, "BLACKHOLE")
    sim.add_orbiting(hole, 330, 900)
    sim.cmd("SET timestep 10")
    sim.step_until(lambda s: s.history("BREAKUP"), limit=200, chunk=1)
    pieces = lambda: [b for b in sim.objects() if b["id"] != hole]
    size = lambda b: b["radius"] / world_radius(b)
    assert len(pieces()) > 200 and all(b["mass"] < 5 and "cloud" in b["class_text"] and size(b) < 1.01 for b in pieces())
    sim.step(60)
    assert all(size(b) < 1.3 for b in pieces())
    path = tmp_path / "torn.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    before = sorted(b["radius"] for b in pieces())
    sim.load(path)
    assert sorted(b["radius"] for b in pieces()) == pytest.approx(before, rel=1e-6)
    sim.step(600)  # before the hole has taken them all
    assert max(size(b) for b in pieces() if b["mass"] < 5) > 2


def test_clouds_are_drawn_soft_and_faint(sim, tmp_path):
    from PIL import Image
    sim.batch(["SET gravity 0", "SET gui 0", "SET bloom 0"])
    add(sim, 4, "gas=100")
    sim.cmd("CAM TO 0 0 64 0")
    image = Image.open(sim.shot(tmp_path / "cloud.png")).convert("L")
    row = [image.getpixel((x, image.height // 2)) for x in range(image.width // 2, image.width)]
    sim.batch(["SET gravity 1", "SET gui 1", "SET bloom 1"])
    assert 40 < row[0] < 150 and row[-1] < 5
    assert max(abs(a - b) for a, b in zip(row, row[4:])) < 6  # no edge


def test_a_burnt_out_brown_dwarf_stays_dark(sim):
    dwarf = sim.add(0, 0, 0, 0, 500, "BROWNDWARF")
    sim.batch(["SET fuel_burn 10", "SET timestep 50"])
    sim.step_until(lambda s: s.object(dwarf)["type"] == "GASGIANT", limit=2000, chunk=50)
    o = feed(sim, dwarf, 1, "gas=100")
    assert (o["type"], o["fuel"]) == ("GASGIANT", 0)


def test_what_burns_goes_on_burning(sim):
    star = sim.add(0, 0, 0, 0, 650, "STAR")
    for _ in range(9):
        o = feed(sim, star, 500, GOLD)
    assert o["type"] == "STAR" and o["made_of"]["gas"] < 0.15 and 0 < o["fuel"] < 65001


@pytest.mark.parametrize("name", ["Saturn", "Uranus", "Neptune"])
def test_a_light_giant_hit_by_a_grain_stays_a_giant(sim, name):
    sim.load(str(ROOT / "resources/scenarios/sol.json"))
    before = next(o for o in sim.objects() if o["name"] == name)
    after = feed(sim, before["id"], 0.05, ROCK)
    assert (after["type"], after["class"]) == ("GASGIANT", before["class"])
    assert after["radius"] == pytest.approx(before["radius"], rel=0.01)


# --- by hand ------------------------------------------------------------------

def test_a_star_typed_lighter_has_no_jump_in_size(sim):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.step(1)
    last = None
    for mass in (700, 500, 399, 200, 121, 119, 50, 15, 6):
        o = edit(sim, star, "mass", mass)
        assert o["type"] == ("STAR" if mass >= 600 else "BROWNDWARF" if mass >= 400 else "GASGIANT"), mass
        assert 100 < o["temp"] < 5000, (mass, o["temp"])
        if last and last["type"] == "GASGIANT":
            assert o["radius"] == pytest.approx(mass ** (1 / 3) / 0.3, rel=1e-4)
        last = o
        sim.step(5)
        assert len(sim.objects()) == 1
    assert edit(sim, star, "mass", 3)["type"] == "ROCKY"  # an asteroid


def test_typed_giants_light_up_and_shine_at_once(sim):
    giant = add(sim, 200, "Jupiter-like")
    assert edit(sim, giant, "mass", 500)["type"] == "BROWNDWARF"
    o = edit(sim, giant, "mass", 700)
    placed = sim.object(sim.add(5000, 0, 0, 0, 700, "STAR"))
    for key in ("type", "fuel", "radius", "temp"):
        assert o[key] == placed[key] if key == "type" else o[key] == pytest.approx(placed[key], rel=0.01), key
    sim.step(20)
    assert not sim.history("STAR_DEATH")


def test_gas_makes_a_giant_of_a_heavy_world(sim):
    body = add(sim, 500, ROCK)
    assert sim.object(body)["type"] == "TERRESTRIAL"
    assert sim.cmd(f"COMPOSE {body} rock=86 gas=14").startswith("OK") and sim.object(body)["type"] == "TERRESTRIAL"
    sim.cmd(f"COMPOSE {body} rock=80 gas=20")
    o = sim.object(body)
    assert o["type"] == "BROWNDWARF" and o["fuel"] == 2000 and o["temp"] > 900


def test_masses_that_make_no_sense_are_refused():
    with Sim() as game:  # one of its own: refused numbers are reported
        game.reset()
        body = add(game, 30, ROCK)
        for typed in ("0", "-5", "10001", "1000000", "nan", "inf", "much"):
            assert edit(game, body, "mass", typed)["mass"] == 30, typed
        assert "Invalid number ignored" in " ".join(game.errors())
        assert edit(game, body, "mass", 31)["mass"] == 31


def test_a_black_hole_can_be_as_heavy_as_one_likes(sim):
    hole = sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
    sim.flush()
    assert edit(sim, hole, "mass", 1000000)["mass"] == 1000000


def test_mass_keeps_the_temperature_and_temperature_changes_the_kind(sim):
    """Also while paused."""
    body = add(sim, 30, EARTH)
    assert edit(sim, body, "temperature", 1500)["class"] == "Lava world"
    assert edit(sim, body, "mass", 60)["temp"] == pytest.approx(1500)
    assert edit(sim, body, "temperature", 100)["class"] == "Ice world"


def test_fuel_is_never_shown_as_more_than_full(sim):
    star = sim.add(0, 0, 0, 0, 700, "STAR")
    sim.step(1)
    o = edit(sim, star, "mass", 500)
    assert o["type"] == "BROWNDWARF" and o["fuel"] > 60000  # it keeps what it has
    texts = [w.get("text", "") for w in sim.ui().values()]
    assert "100%" in texts and not [t for t in texts if t.endswith("%") and t[:-1].isdigit() and int(t[:-1]) > 100]


# --- nothing solid in a cloud -------------------------------------------------

def hit(sim, tmp_path, made_of):
    """A body too light to be torn (below 4) falls on a world. The dust it makes, and how many pixels of space around the world light up."""
    from PIL import Image
    sim.reset()
    sim.batch(["SET gui 0", "SET bloom 0", "SET gravity 0", "CAM TO 0 0 320 0"])
    world = add(sim, 100, ROCK)
    body = add(sim, 3.9, made_of, x=40, xv=-0.2)
    sim.step_until(lambda s: body not in [b["id"] for b in s.objects()], limit=300, chunk=1)
    dust = sim.metrics()["particles"]
    sim.step(8)  # the flash is at its widest
    image = Image.open(sim.shot(tmp_path / "hit.png")).convert("L")
    scale = image.width / 320
    reach = (sim.object(world)["radius"] + 2) * scale
    px = image.load()
    lit = sum(px[x, y] > 40 for x in range(image.width) for y in range(image.height)
              if math.hypot(x - image.width / 2, y - image.height / 2) > reach)
    sim.batch(["SET gui 1", "SET bloom 1", "SET gravity 1"])
    return dust, lit


def test_a_cloud_hits_like_rock_of_its_mass(sim, tmp_path):
    rock_dust, rock_lit = hit(sim, tmp_path, "rock=100")
    cloud_dust, cloud_lit = hit(sim, tmp_path, "gas=100")
    assert cloud_dust < 1.6 * rock_dust, (cloud_dust, rock_dust)
    assert cloud_lit < 1.6 * rock_lit, (cloud_lit, rock_lit)


@pytest.mark.parametrize("made_of, lands", [("rock=100", True), ("gas=100", False)])
def test_the_ship_cannot_land_on_a_cloud(sim, made_of, lands):
    sim.reset()
    body = add(sim, 4, made_of)
    top = sim.object(body)["radius"] + 3
    sim.cmd("CAM TO 0 0 320 0")
    sim.flush()
    sim.ui_set("tools", "Spawn ship (S)")
    sim.click(*sim.world_to_window(0, -top))
    sim.step(400)
    ids = [b["id"] for b in sim.objects()]
    # The shield breaks the cloud up, as it does with anything that cannot be landed on
    assert (body in ids) == lands
    assert not sim.ask("CAM FOLLOW SHIP 0 0").startswith("ERR")


@pytest.mark.parametrize("made_of, settled", [("rock=70 iron=30", True), ("gas=100", False)])
def test_colony_ships_do_not_settle_clouds(sim, made_of, settled):
    """With only a cloud around, a people that has ships founds no colony."""
    sun = sim.add(0, 0, 0, 0, 1750, "STAR")
    home, target = sim.add_orbiting(sun, 1200, 30), sim.add_orbiting(sun, 1400, 4, angle=-0.4)
    sim.flush()
    sim.cmd(f"COMPOSE {home} {LIVING}")
    sim.cmd(f"COMPOSE {target} {made_of}")
    save = sim.dump()
    for b in save["bodies"]:
        if b["id"] == home:
            b.update(temp=292, life_level=6, life_biomass=90000, civ_name="Testers", civ_id=1)
    path = sim.folder.name.replace("\\", "/") + "/clouds.json"
    with open(path, "w", encoding="utf8") as f:
        json.dump(save, f)
    sim.load(path)
    sim.batch(["SET timestep 20", "SET life_rate 10"])
    for _ in range(40):
        sim.step(50)
        if "founded on" in sim.cmd("EVENTS"):
            break
    sim.cmd("SET life_rate 1")
    assert ("founded on" in sim.cmd("EVENTS")) == settled
