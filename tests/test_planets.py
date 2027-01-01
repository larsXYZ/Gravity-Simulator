"""Planets live: core, air, seas, magnetic field and life in places, and civilizations on top of life on land.

The rules themselves are tested against Planet-Lab in tests/unit. Here: that bodies in the game live by them.
"""
import json

import pytest

from sim import Sim, world_radius
from test_repeatable import state

EARTH = "rock=64.45 iron=30 water=5 carbon=0.1 sulphur=0.2 isotopes=0.25 n2=78 co2=7 o2=21 core=5500 luck=0.6"  # luck enough for life
LIVING = EARTH + " life_ground=0.9 life_ocean=2.9 life_land=2.8"
SECOND = 60  # updates at timestep 10


@pytest.fixture
def sun(sim):
    sim.cmd("SET timestep 10")
    return sim.add(0, 0, 0, 0, 1750, "STAR")


def world(sim, sun, made_of, distance=1908, mass=7.21, temp=None):
    body = sim.add_orbiting(sun, distance, mass)
    sim.flush()
    assert sim.cmd(f"COMPOSE {body} {made_of}").startswith("OK")
    if temp:
        set_temp(sim, {body: temp})
    return body


def set_temp(sim, temps):
    path = sim.folder.name.replace("\\", "/") + "/temp.json"
    sim.cmd(f"DUMP {path}")
    with open(path, encoding="utf8") as f:
        save = json.load(f)
    for b in save["bodies"]:
        b["temp"] = temps.get(b["id"], b["temp"])
    with open(path, "w", encoding="utf8") as f:
        json.dump(save, f)
    sim.load(path)
    sim.cmd("SET timestep 10")


def test_a_good_world_stays_good(sim, sun):
    earth = world(sim, sun, LIVING, temp=292)
    for _ in range(4):
        sim.step(60 * SECOND)
        o = sim.object(earth)
        assert 285 < o["temp"] < 305 and o["class"] == "Earth-like" and o["ocean_text"] == "open water", o
        assert o["life"]["land"] > 2.5 and o["life"]["ocean"] > 2.7 and o["field"] > 0.8 and o["air"]["o2"] > 5
    assert o["starlight"] == pytest.approx(sim.object(sun)["temp"], rel=0.05) and o["warmth"] == pytest.approx(281, abs=6)


def test_a_small_world_without_isotopes_dries_out(sim, sun):
    mars = world(sim, sun, "rock=75 iron=21 water=4 n2=25 co2=120 core=4300 life_ocean=1.2 life_land=0.3 life_ground=0.4", 2200, 0.24, 288)
    start = sim.object(mars)
    assert start["field"] > 0.5 and start["atmosphere"] == 145
    sim.step(200 * SECOND)
    end = sim.object(mars)
    assert end["field"] < 0.05 and end["atmosphere"] < 5 and end["made_of"]["water"] < 0.01
    assert end["made_of"]["rock"] - start["made_of"]["rock"] == pytest.approx(
        sum(start["made_of"][p] - end["made_of"][p] for p in ("water", "isotopes")), abs=1e-6)
    assert end["life"]["land"] == 0 and end["life"]["ocean"] < 0.05


def test_life_starts_spreads_and_becomes_people(sim, sun):
    planet = world(sim, sun, EARTH.replace("o2=21", "o2=0"), temp=290)
    seen, order, people = [], {}, {}
    for second in range(0, 420, 5):
        sim.step(5 * SECOND)
        o = sim.object(planet)
        for place, value in o["life"].items():
            if value >= 0.05:
                order.setdefault(place, second)
        people.setdefault(o["life_level"], second)
        seen.append(o)
        if o["life_level"] >= 5:
            break
    assert order["ocean"] < order["ground"] <= order["land"], order
    levels = list(people)  # tribes can unify within these 5 seconds
    assert levels == sorted(levels) and {1, 2, 3} <= set(levels) and max(levels) >= 5, people
    assert seen[-1]["civ_name"] and seen[-1]["civ_id"] > 0 and seen[-1]["air"]["o2"] > 3
    assert all(o["civ_id"] == -1 and not o["civ_name"] for o in seen if o["life_level"] < 4)


def test_life_rate(sim, sun):
    planet = world(sim, sun, EARTH.replace("o2=21", "o2=0"), temp=290)
    path = sim.folder.name.replace("\\", "/") + "/start.json"
    sim.cmd(f"DUMP {path}")

    def life_after(rate):
        sim.load(path)
        sim.batch([f"SET life_rate {rate}", "SET timestep 10"])
        sim.step(40 * SECOND)
        return sim.object(planet)["life"]["ocean"]
    assert life_after(0) == 0
    assert life_after(10) > 2 > life_after(1) > 0.05
    for value, stored in ((25, "10"), (-1, "0"), (0.5, "0.5")):
        sim.cmd(f"SET life_rate {value}")
        assert sim.cmd("GET life_rate") == stored
    assert sim.dump()["config"]["life_rate"] == 0.5
    sim.cmd("SET life_rate 1")


def test_life_under_the_ice_and_none_in_the_cold_dark(sim, sun):
    hidden = world(sim, sun, "rock=62.45 iron=24 water=13 isotopes=0.55 n2=2 core=5200 luck=0.6", 4300, 6.2, 135)
    dead = world(sim, sun, "rock=70 iron=17 water=13 core=300", 6000, 5.5, 100)
    sim.step(150 * SECOND)
    ice, rock = sim.object(hidden), sim.object(dead)
    assert ice["class"] == "Ice world" and ice["life"]["under_ice"] > 1 and ice["life"]["land"] == 0 and ice["life_level"] == 2
    assert rock["life_level"] == 0 and max(rock["life"].values()) == 0


def test_a_hit_kills_the_land_first(sim, sun):
    earth = world(sim, sun, LIVING, temp=292)
    o = sim.object(earth)
    sim.add(o["x"] + 4, o["y"], o["xv"], o["yv"], 0.15)
    sim.step(5)
    hit = sim.object(earth)
    assert hit["mass"] == pytest.approx(7.36)
    lost = {p: hit["life"][p] / o["life"][p] for p in ("ground", "ocean", "land")}
    assert lost["land"] < lost["ocean"] < lost["ground"] and lost["land"] < 0.97
    assert hit["core"] > o["core"]


def test_iron_wakes_a_dead_core(sim, sun):
    planet = world(sim, sun, "rock=80 iron=20 core=1000", 2200, 5.5, 230)
    o = sim.object(planet)
    iron = sim.add(o["x"] + 2, o["y"], o["xv"], o["yv"], 0.44)
    sim.cmd(f"COMPOSE {iron} iron=90 rock=10")
    sim.step(5)
    assert o["field"] == 0 and sim.object(planet)["field"] > 0.5


def test_people_fall_with_their_land_and_new_ones_get_their_own_id(sim, sun):
    planet = world(sim, sun, LIVING, temp=292)
    sim.cmd("SET life_rate 10")
    until = lambda level: sim.step_until(lambda s: s.object(planet)["life_level"] >= level, limit=200 * SECOND, chunk=SECOND)
    until(4)
    first = sim.object(planet)
    sim.cmd(f"COMPOSE {planet} life_ocean=2.9 life_land=0.2")
    sim.step(3)
    fallen = sim.object(planet)
    assert fallen["life_level"] == 3 and fallen["civ_id"] == -1 and not fallen["civ_name"] and fallen["life"]["ocean"] > 2
    until(4)
    second = sim.object(planet)
    assert second["civ_id"] > first["civ_id"] > 0 and second["civ_name"]
    assert sim.cmd("EVENTS").count("emerge") == 2 or "unify" in sim.cmd("EVENTS")
    sim.cmd("SET life_rate 1")


def test_a_colony_lives_on_a_dead_world(sim, tmp_path):
    path = tmp_path / "colony.json"
    path.write_text(json.dumps({"bodies": [{"id": 1, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": 5, "type": "ROCKY", "temp": 80,
                                            "life_level": 7, "civ_name": "Testers", "civ_id": 40}]}))
    sim.load(path)
    sim.cmd("SET timestep 10")
    sim.step(60 * SECOND)
    [o] = sim.objects()
    assert o["life_level"] >= 6 and (o["civ_name"], o["civ_id"]) == ("Testers", 40) and max(o["life"].values()) == 0


def test_old_files_keep_living_worlds_alive(sim, tmp_path):
    """A file from before planets had cores and seas."""
    path = tmp_path / "old.json"
    old = dict(yv=0, xv=0, type="TERRESTRIAL", temp=298, atmo_cur=300, atmo_pot=300)
    path.write_text(json.dumps({"bodies": [
        {"id": 0, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": 1750, "type": "STAR", "fuel": 175000},
        *({**old, "id": i, "x": x, "y": y, "mass": mass, "life_level": level, "life_biomass": 50000}
          for i, x, y, mass, level in ((1, 2230, 0, 20, 1), (2, -2230, 0, 7, 3), (3, 0, 2230, 40, 5)))]}))
    sim.batch(["SET gravity 0", "SET fuel_burn 0"])
    sim.load(path)
    sim.cmd("SET timestep 20")
    assert [o["life_level"] for o in sim.objects()] == [0, 1, 3, 5]
    for _ in range(5):
        sim.step(60 * SECOND)
        for o in sim.objects()[1:]:
            assert o["life"]["ocean"] > 0.5 and o["ocean_text"].startswith("open water") and 265 < o["temp"] < 310, o
    assert sim.objects()[3]["life_level"] >= 5


def edited(sim, tmp_path, **changes):
    """Saves, changes the last body (None: leaves that field out) and loads."""
    path = tmp_path / "edited.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    save = json.loads(path.read_text(encoding="utf8"))
    save["bodies"][-1].update(changes)
    save["bodies"][-1] = {k: v for k, v in save["bodies"][-1].items() if v is not None}
    path.write_text(json.dumps(save), encoding="utf8")
    sim.load(path)
    sim.cmd("SET timestep 10")


def test_a_lost_sea_leaves_its_floor(sim, sun, tmp_path):
    dead = world(sim, sun, EARTH, 1000, temp=290)
    sim.step(1)
    cover = sim.object(dead)["sea"]["cover"]
    assert cover > 0.6 and sim.object(dead)["sea_floor"] == pytest.approx(cover, abs=0.01)
    assert "sea_floor" not in sim.dump()["bodies"][-1], "only of worlds with bare floor"
    sim.step(30 * SECOND)
    o = sim.object(dead)
    assert o["temp"] > 450 and o["sea_floor"] == pytest.approx(cover, abs=0.01), "no life, so it stays"
    assert sim.dump()["bodies"][-1]["sea_floor"] == pytest.approx(o["sea_floor"], abs=1e-6)
    before = state(sim)
    edited(sim, tmp_path)
    assert state(sim) == before
    sim.cmd(f"COMPOSE {dead} {EARTH}")
    assert sim.object(dead)["sea_floor"] == 0, "a new world"


def test_life_on_land_covers_the_sea_floor(sim, sun, tmp_path):
    def floor_after(seconds, life, rate=1):
        earth = world(sim, sun, LIVING.replace("water=5", "water=1") if life else EARTH.replace("water=5", "water=1"), temp=292)
        edited(sim, tmp_path, sea_floor=0.67)
        sim.cmd(f"SET life_rate {rate}")
        sim.step(seconds * SECOND)
        o = sim.object(earth)
        sim.cmd(f"REMOVE {earth}")
        sim.step(1)
        return o["sea_floor"], o["sea"]["cover"]
    assert floor_after(20, life=False)[0] == pytest.approx(0.67)
    assert floor_after(20, life=True, rate=0)[0] == pytest.approx(0.67)
    assert floor_after(20, life=True)[0] == pytest.approx(0.67 - 20 / 110, abs=0.01)
    assert floor_after(20, life=True, rate=2)[0] == pytest.approx(0.67 - 40 / 110, abs=0.01)
    floor, sea = floor_after(75, life=True)
    assert floor == pytest.approx(sea, abs=0.01) and sea > 0.1, "never below the sea"


def test_the_sea_floor_is_only_a_look(sim, sun, tmp_path):
    world(sim, sun, LIVING.replace("water=5", "water=1"), temp=292)
    runs = []
    for floor in 0.9, None:
        edited(sim, tmp_path, sea_floor=floor)
        sim.cmd("SEED 5")
        sim.step(100)
        bodies, *rest = state(sim)
        runs.append(([b.pop("sea_floor", None) for b in bodies], bodies, rest))
        sim.load(tmp_path / "edited.json")
    assert runs[0][0][-1] > 0.8 and runs[1][0][-1] is None
    assert runs[0][1:] == runs[1][1:]


def test_a_saved_scene_goes_on_exactly_as_it_was(sim, sun, tmp_path):
    world(sim, sun, LIVING, temp=292)
    world(sim, sun, "rock=62.45 iron=24 water=13 isotopes=0.55 n2=2 core=5200 life_under_ice=1", 4300, 1.2)
    world(sim, sun, "Methane world", 5800, 0.05)
    world(sim, sun, "Jupiter-like", 8000, 200)
    sim.step(300)
    path = (tmp_path / "save.json").as_posix()
    sim.cmd(f"DUMP {path}")
    before = state(sim)
    sim.load(path)
    assert state(sim) == before
    results = []
    for _ in range(2):
        sim.load(path)
        sim.batch(["SEED 5", "SET timestep 10"])
        sim.step(500)
        results.append(state(sim))
    assert results[0] == results[1]


def test_same_worlds_on_any_number_of_threads():
    def run(threads):
        with Sim(threads=threads, seed=4) as sim:
            sim.reset(seed=4, timestep=10)
            sim.add(0, 0, 0, 0, 1750, "STAR")
            sim.batch([f"ADD {1400 + 40 * (i % 30)} {(i // 30 - 1) * 400} 0 {0.05} {1 + i % 25}" for i in range(80)])
            sim.step(1200)
            return state(sim)
    assert run(1) == run(4)


def test_a_saved_body_keeps_its_type_over_new_limits(sim, tmp_path):
    """The limits were 15 and 100 before. A body keeps its size until its mass changes."""
    path = tmp_path / "old.json"
    bodies = [(1, 110, "GASGIANT"), (2, 17, "TERRESTRIAL"), (3, 3, "ROCKY")]
    path.write_text(json.dumps({"bodies": [{"id": i, "x": 1000 * i, "y": 0, "xv": 0, "yv": 0, "mass": mass, "type": kind, "temp": 100}
                                           for i, mass, kind in bodies]}))
    sim.load(path)
    sim.step(100)
    for i, mass, kind in bodies:
        o = sim.object(i)
        assert (o["mass"], o["type"]) == (mass, kind) and o["radius"] == pytest.approx(mass ** (1 / 3) / 0.3 if kind == "GASGIANT" else world_radius(o), rel=1e-3)
    assert "asteroid" in sim.object(3)["class"].lower()


def test_no_star_is_dark(sim):
    sim.cmd("SET timestep 10")
    lonely = sim.add(0, 0, 0, 0, 5.6)
    sim.flush()
    sim.cmd(f"COMPOSE {lonely} rock=71.33 iron=20 water=7 isotopes=1.2 n2=60 co2=10 core=9500 luck=0.6")
    sim.step(480 * SECOND)  # a heavy one warms up slowly
    o = sim.object(lonely)
    assert o["class"] == "Radioactive world" and o["ocean_text"].startswith("open water") and o["starlight"] == o["life_light"] == 0
    assert o["life"]["ocean"] > 1.5 and 0.3 < o["life"]["land"] <= 1.5
