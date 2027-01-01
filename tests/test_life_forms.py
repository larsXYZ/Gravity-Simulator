"""Forms of life in the game: kept in files, brought by asteroids and by the pieces of broken worlds.

The rules themselves (which form, by what chance, dormant in the ground) are tested in tests/unit.
"""
import json
import time

import pytest

from sim import Sim
from test_interface import edit, info_rows, look_and_select, ui  # noqa: F401
from test_planets import EARTH, LIVING, SECOND, edited, set_temp, sun, world  # noqa: F401
from test_repeatable import state

BARREN = "rock=67 iron=30 water=3 isotopes=0.25 n2=78 co2=12 core=5500 luck=0"
ICY = "rock=25 iron=5 water=60 carbon=10 core=60 luck=0"
FORMS = {
    "carbon": (LIVING, 1908),
    "methane": ("rock=47 iron=8 water=35 carbon=4 methane=6 n2=100 ch4=9 core=2000 life_ground=0.9 life_ocean=2.9 life_land=2.8", 5800),
    "sulphur": ("rock=61.5 iron=23 sulphur=15 isotopes=0.25 n2=2 co2=2 core=5000 life_ground=0.9 life_ocean=2.9 life_land=2.8", 1200),
    "exotic": ("rock=35 iron=25 gold=40 core=3000 life_ground=0.9 life_land=2.8", 1908),
}


def drop(sim, target, made_of, mass=0.005, away=5):
    """A body that falls on the target within some updates."""
    o = sim.object(target)
    body = sim.add(o["x"] + away, o["y"], o["xv"] - 0.05, o["yv"], mass)
    sim.flush()
    sim.cmd(f"COMPOSE {body} {made_of}")
    sim.step_until(lambda s: any(e["id"] == body for e in s.history("COLLISION")), limit=400, chunk=5)
    return body


def test_every_form_is_kept_in_files(sim, sun, tmp_path):
    ids = {}
    for i, (form, (made_of, distance)) in enumerate(FORMS.items()):
        ids[form] = sim.add_orbiting(sun, distance, 7, angle=i)
        sim.flush()
        sim.cmd(f"COMPOSE {ids[form]} {made_of}")
    set_temp(sim, {ids[form]: temp for form, temp in dict(carbon=290, methane=102, sulphur=450, exotic=280).items()})
    sim.step(20 * SECOND)
    for form, body in ids.items():
        o = sim.object(body)
        assert o["life_form"] == form and o["life"]["land"] > 2.5 and o["life_level"] >= 3, o
    saved = {b["id"]: b.get("life_form") for b in sim.dump()["bodies"]}
    assert saved == {sun: None, ids["carbon"]: None, ids["methane"]: "methane", ids["sulphur"]: "sulphur", ids["exotic"]: "exotic"}
    before = state(sim)
    path = tmp_path / "forms.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    sim.load(path)
    assert state(sim) == before and all(sim.object(body)["life_form"] == form for form, body in ids.items())


def test_a_file_without_a_form_has_carbon_based_life(sim, sun, tmp_path):
    earth = world(sim, sun, LIVING, temp=292)
    edited(sim, tmp_path, luck=0)
    sim.step(20 * SECOND)
    o = sim.object(earth)
    assert o["life_form"] == "carbon" and o["life"]["land"] > 2.5 and o["luck"] == 0


def test_compose_takes_a_form(sim, sun):
    body = world(sim, sun, EARTH)
    sim.cmd(f"COMPOSE {body} life_ground=0.5 life_form=exotic")
    assert sim.object(body)["life_form"] == "exotic"
    sim.cmd(f"COMPOSE {body} life_ground=0.5")
    assert sim.object(body)["life_form"] == "carbon"
    assert sim.ask(f"COMPOSE {body} life_form=wood").startswith("ERR")


def test_an_asteroid_turns_a_world_green(sim, sun):
    planet = world(sim, sun, BARREN, temp=290)
    sim.step(100 * SECOND)
    assert sim.object(planet)["life_level"] == 0, "no luck"
    asteroid = drop(sim, planet, ICY + " life_ground=0.5")
    sim.step(2)
    name = sim.object(planet)["name"]
    assert sim.object(planet)["life"]["ground"] == pytest.approx(0.3, abs=0.02)
    assert [(e["id"], e["other"]) for e in sim.history("LIFE_BROUGHT")] == [(planet, asteroid)]
    assert f"An asteroid brought life to {name}" in sim.cmd("EVENTS") and f"First life on {name}" not in sim.cmd("EVENTS")
    steps = sim.step_until(lambda s: s.object(planet)["life"]["land"] >= 1, limit=200 * SECOND, chunk=5 * SECOND)
    assert 40 < steps / SECOND < 150
    # A second one is no news
    drop(sim, planet, ICY + " life_ground=0.5")
    sim.step(2)
    assert len(sim.history("LIFE_BROUGHT")) == 1 and sim.cmd("EVENTS").count("brought life") == 1


def test_an_asteroid_without_life_brings_none(sim, sun):
    planet = world(sim, sun, BARREN, temp=290)
    drop(sim, planet, ICY)
    sim.step(100 * SECOND)
    assert sim.object(planet)["life_level"] == 0 and not sim.history("LIFE_BROUGHT")


def test_life_never_takes_the_place_of_another_form(sim, sun):
    planet = world(sim, sun, LIVING, temp=292)
    drop(sim, planet, ICY + " life_ground=0.5 life_form=exotic")
    sim.step(2)
    o = sim.object(planet)
    assert o["life_form"] == "carbon" and o["life"]["land"] > 2 and not sim.history("LIFE_BROUGHT")


def test_life_dies_at_once_on_a_world_for_another_form(sim, sun):
    """And does not keep the world's own form from starting."""
    planet = world(sim, sun, FORMS["sulphur"][0].split(" life_")[0] + " luck=0.8", 1200, temp=450)
    drop(sim, planet, ICY + " life_ground=0.5")
    sim.step(2)
    assert max(sim.object(planet)["life"].values()) < 0.01 and not sim.history("LIFE_BROUGHT") and "brought life" not in sim.cmd("EVENTS")
    sim.step(60 * SECOND)
    o = sim.object(planet)
    assert o["life_form"] == "sulphur" and o["life"]["ocean"] > 0.5, o


def test_life_on_asteroids_is_not_announced(sim, sun):
    first, second = (sim.add_orbiting(sun, 3000, 0.004, angle=a) for a in (0, 2))
    sim.flush()
    sim.cmd(f"COMPOSE {first} {ICY.replace('luck=0', 'luck=0.95')}")
    sim.cmd(f"COMPOSE {second} {ICY}")
    sim.step(60 * SECOND)
    ground = lambda body: sim.object(body)["life"]["ground"]
    assert ground(first) >= 0.05 and ground(second) == 0
    drop(sim, second, ICY + " life_ground=0.5", mass=0.001, away=1)
    sim.step(2)
    assert ground(second) >= 0.05 and sim.cmd("EVENTS") == "(none)"
    assert sim.object(first)["life_level"] == sim.object(second)["life_level"] == 0, "dormant life is not alive"


DORMANT = "Dormant life, in the ground"


def life_rows(ui, body):
    look_and_select(ui, body)
    return {label: value for label, value in info_rows(ui) if "ife" in label}


def insight(ui, life):
    """The names that System Insight lists with this choice in its life filter."""
    ui.ui_set("insight_life", life)
    ui.flush()
    return {row.split("\t")[0]: row.split("\t")[-1] for row in ui.ui()["insight_table"]["items"]}


def test_life_on_an_asteroid_is_dormant(ui, tmp_path):
    sun = ui.add(0, 0, 0, 0, 1750, "STAR")
    asteroid, frozen, barren = (ui.add_orbiting(sun, d, m, angle=a) for d, m, a in ((1900, 4, 0), (5000, 5.5, 2), (2500, 3, 4)))
    ui.flush()
    ui.cmd(f"COMPOSE {asteroid} {ICY} life_ground=0.9")
    ui.cmd(f"COMPOSE {frozen} rock=75 iron=24 water=1 core=300 luck=0 life_ground=0.9")
    ui.cmd(f"COMPOSE {barren} {ICY}")
    set_temp(ui, {frozen: 110})
    ui.step(20)
    name = {body: ui.object(body)["name"] for body in (asteroid, frozen, barren)}

    o = ui.object(asteroid)
    assert o["life_level"] == 0 and o["life"]["ground"] > 0.5, o
    assert life_rows(ui, asteroid) == {"Life": DORMANT, "Kind of life": "Carbon-based"}
    assert "object_info_flavor" not in ui.ui()
    assert life_rows(ui, barren) == {}
    assert life_rows(ui, frozen)["Life"] == "Single celled, in the ground, dormant" and ui.object(frozen)["life_level"] == 1

    ui.ui_click("insight_button")
    ui.flush()
    lifeless, living = insight(ui, "Lifeless"), insight(ui, "Living")
    assert lifeless[name[asteroid]] == lifeless[name[barren]] == "-" and name[frozen] not in lifeless
    assert living == {name[frozen]: "Unicellular"}
    insight(ui, "Any life")
    ui.ui_close("system_insight")

    # No ring in the Life layer either
    def picture(layer):
        ui.cmd(f"SET layer_life {layer}")
        ui.flush()
        ui.shot(tmp_path / f"{layer}.png")
        return (tmp_path / f"{layer}.png").read_bytes()
    for body, ring in ((asteroid, False), (frozen, True)):
        ui.ui_close("object_info") if "object_info" in ui.ui() else None
        o = ui.object(body)
        ui.cmd(f"CAM TO {o['x']} {o['y']} 100 0")
        ui.cmd("SET gui 0")
        assert (picture(0) != picture(1)) == ring
        ui.cmd("SET gui 1")


def test_a_colony_lives_above_dormant_life(ui):
    sun = ui.add(0, 0, 0, 0, 1750, "STAR")
    asteroid = ui.add_orbiting(sun, 1900, 4)
    ui.flush()
    ui.cmd(f"COMPOSE {asteroid} {ICY} life_ground=0.9")
    look_and_select(ui, asteroid)
    edit(ui, "edit_life", "Colony")
    ui.step(5)
    assert ui.object(asteroid)["life_level"] == 7
    assert life_rows(ui, asteroid)["Life"].splitlines() == ["Colony", DORMANT]


GOLD = "rock=35 iron=25 gold=40 core=3000 luck=0.95 life_form=exotic"


def test_life_on_an_asteroid_stays_in_the_ground(sim, sun):
    """Also on a gold one, whose kind of life would cover the land of a world and turn into people."""
    asteroid, world_ = (sim.add_orbiting(sun, 1908, mass, angle=angle) for mass, angle in ((4.9, 0), (5.5, 3)))
    sim.flush()
    for body in (asteroid, world_):
        sim.cmd(f"COMPOSE {body} {GOLD} life_ground=0.9 life_land=0.5")
    sim.step(400 * SECOND)
    assert sim.object(world_)["life"]["land"] > 2, "for comparison"
    o = sim.object(asteroid)
    assert o["life"]["ground"] > 0.8 and max(v for place, v in o["life"].items() if place != "ground") == 0, o
    sim.cmd(f"REMOVE {world_}")  # its people would come
    sim.cmd("SET life_rate 10")
    sim.step(400 * SECOND)
    o = sim.object(asteroid)
    assert o["life_level"] == 0 and o["civ_id"] == -1 and o["life"]["land"] == 0, o


@pytest.mark.parametrize("life", (0, 0.9))
def test_a_colony_on_a_gold_asteroid_lives_on(sim, sun, tmp_path, life):
    for i in range(8):
        sim.add_orbiting(sun, 2000 + 90 * i, 8, angle=i)
    asteroid = sim.add_orbiting(sun, 1908, 4, angle=0.5)
    sim.flush()
    sim.cmd(f"COMPOSE {asteroid} {GOLD} life_ground={life} luck=0")
    edited(sim, tmp_path, life_level=7, civ_name="Testers", civ_id=40, life_biomass=100, temp=250)
    sim.cmd("SET timestep 10")
    sim.step(1)
    o = sim.object(asteroid)
    assert o["life_level"] == 7 and (o["supported_biomass"] > 90000 if life else o["supported_biomass"] == 0), o
    sim.step_until(lambda s: sum(o["life_level"] >= 6 for o in s.objects()) > 1, limit=12000, chunk=100)
    o = sim.object(asteroid)
    assert o["life_level"] == 6 and o["civ_name"] == "Testers" and o["biomass"] > 1000, o


def test_the_editor_can_take_dormant_life_away(ui):
    asteroid = ui.add(0, 0, 0, 0, 4)
    ui.flush()
    ui.cmd(f"COMPOSE {asteroid} {ICY} life_ground=0.9")
    ui.step(5)
    look_and_select(ui, asteroid)
    ui.ui_click("edit_button")
    time.sleep(1.2)  # the list waits a second after a click before it follows the body
    ui.flush()
    ui.ui_set("edit_life", "Lifeless")
    assert max(ui.object(asteroid)["life"].values()) == 0


def test_dormant_life_wakes_when_its_asteroid_becomes_a_world(sim, sun):
    asteroid = sim.add_orbiting(sun, 1908, 4.95)
    sim.flush()
    sim.cmd(f"COMPOSE {asteroid} {BARREN} life_ground=0.5")
    set_temp(sim, {asteroid: 290})
    sim.step(10)
    before = sim.object(asteroid)
    assert before["life_level"] == 0 and before["life"]["ground"] > 0.3 and sim.cmd("EVENTS") == "(none)"
    drop(sim, asteroid, ICY, mass=0.1)
    sim.step(2)
    o = sim.object(asteroid)
    assert o["mass"] > 5 and o["life_level"] == 1 and not sim.history("LIFE_BROUGHT")
    assert sim.cmd("EVENTS") == f"First life on {o['name']}"


def test_a_world_that_becomes_an_asteroid_tells_nothing(ui):
    """Its life goes on in the ground. No news either when it is a world again."""
    sun = ui.add(0, 0, 0, 0, 1750, "STAR")
    body = ui.add_orbiting(sun, 1908, 5.5)
    ui.flush()
    ui.cmd(f"COMPOSE {body} {BARREN} life_ground=0.5")
    ui.step(5)
    news = ui.cmd("EVENTS")
    assert ui.object(body)["life_level"] == 1 and news.startswith("First life on ")
    look_and_select(ui, body)
    for mass, level in ((4, 0), (5.5, 1)):
        edit(ui, "edit_mass", mass)
        assert ui.object(body)["life_level"] == level, "at once, also while paused"
        ui.step(5)
        assert ui.object(body)["life_level"] == level and ui.cmd("EVENTS") == news


@pytest.mark.parametrize("old", ({"life_natural": 1, "life_ground": 0.9, "life_ocean": 0, "life_land": 0}, {}))
def test_an_old_file_with_life_on_an_asteroid(ui, tmp_path, old):
    """Of the last version, and from before life had places."""
    sun = dict(id=1, name="Sun", type="STAR", x=0, y=0, xv=0, yv=0, mass=1750)
    asteroid = dict(id=2, name="Rock", type="ROCKY", x=1900, y=0, xv=0, yv=2.4, mass=3, temp=280, life_level=1, **old)
    if old:
        asteroid.update(core=300, made_rock=0.6, made_water=0.4, luck=0)
    path = tmp_path / "old.json"
    path.write_text(json.dumps({"bodies": [sun, asteroid]}), encoding="utf8")
    ui.load(path)
    for _ in range(2):
        o = ui.object(2)
        assert o["life_level"] == 0 and o["life"]["ground"] > 0.3, o
        assert life_rows(ui, 2)["Life"] == DORMANT
        ui.step(20)
    assert ui.cmd("EVENTS") == "(none)"

    # And kept in a new one
    ui.cmd(f"DUMP {path.as_posix()}")
    before = state(ui)
    ui.load(path)
    assert state(ui) == before and ui.object(2)["life"]["ground"] > 0.3


def test_life_comes_with_a_heavier_body(sim, sun):
    planet = world(sim, sun, BARREN, temp=290)
    other = drop(sim, planet, "rock=80 iron=15 water=5 luck=0 life_ground=0.5", mass=5.5)
    sim.step(2)
    assert sim.history("LIFE_BROUGHT")[0]["other"] == other
    assert "Life came to " + sim.object(planet)["name"] + " with " in sim.cmd("EVENTS")


def test_life_is_dormant_in_the_cold(sim, sun):
    planet = world(sim, sun, "rock=75 iron=24 water=1 core=300 luck=0 life_ground=0.9", 5000, 5.5, 110)
    sim.step(400 * SECOND)
    o = sim.object(planet)
    assert o["temp"] < 130 and o["life"]["ground"] == pytest.approx(0.3, abs=0.01) and o["life_level"] == 1


def explode(sim, body):
    o = sim.object(body)
    sim.cmd(f"CAM TO {o['x']} {o['y']} 100 0")
    sim.ui_set("tools", "Explode object (C)")
    sim.click(sim.width / 2, sim.height / 2)
    sim.flush()


def pieces_of(sim, mass=40, made_of=LIVING, seed=1):
    sim.reset(timestep=10, seed=seed)
    body = sim.add(0, 0, 0, 0, mass)
    sim.flush()
    sim.cmd(f"COMPOSE {body} {made_of} luck=0")
    sim.step(1)
    explode(sim, body)
    sim.step(1)
    return [o for o in sim.objects() if o["id"] != body]


def test_pieces_carry_the_life_in_the_ground(sim):
    pieces = pieces_of(sim)
    assert len(pieces) >= 8
    alive = [o for o in pieces if o["life"]["ground"] >= 0.05]
    assert 1 <= len(alive) < len(pieces), "the hottest ones have burnt"
    assert all(o["life"][place] == 0 for o in pieces for place in ("land", "ocean", "under_ice", "atmosphere"))
    assert max(o["temp"] for o in alive) < min(o["temp"] for o in pieces if o not in alive)
    assert not any(max(o["life"].values()) for o in pieces_of(sim, made_of=EARTH + " life_land=2.9 life_ocean=2.9"))
    exotic = [o for o in pieces_of(sim, made_of=FORMS["exotic"][0]) if o["life"]["ground"] >= 0.05]
    assert exotic and all(o["life_form"] == "exotic" for o in exotic)


def test_pieces_of_a_torn_world_carry_it_too(sim):
    sim.reset(timestep=10)
    heavy = sim.add(0, 0, 0, 0, 2000, "BLACKHOLE")
    body = sim.add_orbiting(heavy, 60, 40)
    sim.flush()
    sim.cmd(f"COMPOSE {body} {LIVING}")
    sim.step_until(lambda s: s.history("BREAKUP"), limit=2000, chunk=1)
    pieces = [o for o in sim.objects() if o["id"] not in (heavy, body)]
    assert pieces and sum(o["life"]["ground"] >= 0.05 for o in pieces) > len(pieces) / 2, pieces


def test_pieces_say_nothing_until_they_hit_something(sim, tmp_path):
    alive = [o for o in pieces_of(sim) if o["life"]["ground"] >= 0.05]
    path = tmp_path / "pieces.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    saved = {b["id"]: b for b in json.loads(path.read_text(encoding="utf8"))["bodies"]}
    assert all(saved[o["id"]]["piece"] == 1 for o in alive)
    sim.load(path)  # a loaded game tells about all that lives there, but not about these
    sim.cmd("SET timestep 10")
    sim.step(5 * SECOND)
    assert any(o["life"]["ground"] >= 0.05 for o in sim.objects()) and all(o["life_level"] == 0 for o in sim.objects() if o["mass"] < 5) and sim.cmd("EVENTS") == "(none)"

    # One of them falls on a world
    [piece] = [b for b in saved.values() if b["id"] == alive[0]["id"]]
    planet = dict(id=900, name="Target", type="TERRESTRIAL", x=0, y=0, xv=0, yv=0, mass=30, temp=290, core=5500, made_rock=0.7, made_iron=0.3, luck=0)
    piece.update(x=8, y=0, xv=0, yv=0, temp=400, mass=3)  # too light to be torn
    path.write_text(json.dumps({"bodies": [planet, piece]}), encoding="utf8")
    sim.load(path)
    sim.cmd("SET timestep 10")
    sim.step(200)
    assert sim.history("COLLISION") and sim.cmd("EVENTS") == "An asteroid brought life to Target"


def test_same_life_on_any_number_of_threads():
    def run(threads):
        with Sim(threads=threads, seed=6) as sim:
            sim.reset(seed=6, timestep=20)
            sim.add(0, 0, 0, 0, 1750, "STAR")
            sim.batch([f"ADD {900 + 170 * (i % 30)} {(i // 30 - 1) * 400} 0 {0.05} {0.005 if i % 3 else 2}" for i in range(80)])
            sim.step(3000)
            return state(sim)
    assert run(1) == run(4)
