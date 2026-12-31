"""Gas clouds become part of the body that pulls hardest on them, bit by bit (src/cloud_feeding.h, Space::feedClouds)."""
import math
import time

import pytest

from sim import Sim
from test_composition import check_same, ingredients
from test_planets import EARTH, set_temp
from test_repeatable import state

REACH, NEAR, FAR = 30, 600, 18000  # CloudFeeding
CLOUD = "gas=75 rock=15 water=6 iron=4"


def add_cloud(sim, body, radii, mass=3, made_of=CLOUD):
    """On a circular orbit, so many radii of the body away."""
    cloud = sim.add_orbiting(body, radii * sim.object(body)["radius"], mass)
    sim.flush()
    sim.cmd(f"COMPOSE {cloud} {made_of}")
    return cloud


def world(sim, mass=100, made_of=EARTH, x=0):
    body = sim.add(x, 0, 0, 0, mass)
    sim.flush()
    sim.cmd(f"COMPOSE {body} {made_of}")
    return body


def masses(sim):
    return {o["id"]: o["mass"] for o in sim.objects()}


def time_left(sim, cloud, limit):
    """Time until it is gone."""
    step = float(sim.cmd("GET timestep"))
    return step * sim.step_until(lambda s: str(cloud) not in s.cmd("LIST").split(), int(limit / step), chunk=5)


def expected(radii, mass):
    """The size of the timestep does not matter: the radius shrinks evenly. The largest cloud weighs 5."""
    return (mass / 5) ** (1 / 3) * (NEAR + (radii - 1) / (REACH - 1) * (FAR - NEAR))


def test_nothing_is_lost(sim):
    body = world(sim)
    cloud = add_cloud(sim, body, 8)
    set_temp(sim, {body: 300, cloud: 2000})
    sim.batch(["SET timestep 2", "SET heat 0"])  # nothing radiates
    before, start = ingredients(sim), sim.metrics()
    heat = lambda: sum(o["mass"] * o["temp"] for o in sim.objects())
    warm, o = heat(), sim.object(cloud)
    sim.step(1000)
    half = sim.object(cloud)
    assert 0.2 < half["mass"] < 2 and half["made_of"] == pytest.approx(o["made_of"]), "an even mix goes over"
    assert half["temp"] == pytest.approx(2000, rel=1e-3) and "cloud" in half["class_text"]
    check_same(before, ingredients(sim), rel=1e-5)
    sim.step(2000)
    [end] = sim.objects()
    assert end["id"] == body and end["mass"] == pytest.approx(103)
    check_same(before, ingredients(sim), rel=1e-5)
    after = sim.metrics()
    for part in ("momentum_x", "momentum_y"):
        assert after[part] == pytest.approx(start[part], abs=0.005 * 3 * abs(o["yv"]))
    # Its warmth, and that of its motion as in a collision.
    motion = 450000 * 3 * o["yv"] ** 2
    assert 0.8 * motion < heat() - warm < 1.3 * motion
    assert sim.history() == [] and sim.cmd("EVENTS") == "(none)", "no collision, no news"


def test_reach(sim):
    body = world(sim)
    inside, outside = add_cloud(sim, body, 0.97 * REACH), None
    sim.cmd("SET timestep 5")
    sim.step(20)
    assert sim.object(inside)["mass"] < 3
    sim.cmd(f"REMOVE {inside}")
    outside = add_cloud(sim, body, 1.05 * REACH)
    before = sim.object(outside)["mass"]
    sim.step(200)
    assert sim.object(outside)["mass"] == before


def test_not_without_gravity(sim):
    body = world(sim)
    cloud = add_cloud(sim, body, 5)
    sim.cmd("SET gravity 0")
    sim.step(50)
    assert sim.object(cloud)["mass"] == 3


@pytest.mark.parametrize("radii, mass", [(6, 3), (6, 0.5), (15, 3), (28, 3)])
@pytest.mark.parametrize("timestep", [1, 20])
def test_faster_when_closer(sim, radii, mass, timestep):
    sim.cmd(f"SET timestep {timestep}")
    cloud = add_cloud(sim, world(sim), radii, mass)
    assert time_left(sim, cloud, 1.3 * FAR) == pytest.approx(expected(radii, mass), rel=0.06, abs=5 * timestep)


@pytest.mark.parametrize("kind, mass, radii", [("STAR", 1000, 3), ("GASGIANT", 200, 5), ("WHITEDWARF", 600, 20), ("NEUTRONSTAR", 2600, 20), ("BLACKHOLE", 4000, 5)])
def test_all_heavy_bodies_take_clouds(sim, kind, mass, radii):
    sim.cmd("SET timestep 5")
    body = sim.add(0, 0, 0, 0, mass, kind)
    sim.flush()
    cloud = add_cloud(sim, body, radii, 2)
    sim.step(20)
    now = masses(sim)
    assert now[cloud] < 2 and now[cloud] + now[body] == pytest.approx(mass + 2, rel=1e-6)


def test_the_heavier_cloud_gets_the_lighter_one(sim):
    sim.cmd("SET timestep 5")
    heavy = world(sim, 3, CLOUD)
    light = add_cloud(sim, heavy, 6, 1)
    sim.step(100)
    now = masses(sim)
    assert now[light] < 1 and now[heavy] == pytest.approx(4 - now[light])
    time_left(sim, light, FAR)
    assert masses(sim) == {heavy: pytest.approx(4)}


def test_one_of_two_equal_clouds_grows(sim):
    sim.cmd("SET timestep 5")
    first = world(sim, 2, CLOUD)
    second = add_cloud(sim, first, 6, 2)
    time_left(sim, second, FAR)
    assert masses(sim) == {first: pytest.approx(4)}


def test_asteroids_take_none(sim):
    asteroid = world(sim, 4.5)
    cloud = add_cloud(sim, asteroid, 10, 1)
    sim.step(200)
    assert masses(sim) == {asteroid: 4.5, cloud: 1}


def test_nothing_becomes_a_lump_on_the_way(sim):
    """With hardly enough gas for a cloud it would be a rock as soon as it gave its gas first."""
    cloud = add_cloud(sim, world(sim), 6, 3, "rock=53 iron=25 water=4 gas=18")
    sim.cmd("SET timestep 10")
    while str(cloud) in sim.cmd("LIST").split():
        o = sim.object(cloud)
        assert "cloud" in o["class_text"] and o["radius"] == pytest.approx(8 * o["mass"] ** (1 / 3), rel=1e-3)
        sim.step(10)


def test_no_life_and_no_news_come_with_it(sim):
    sim.cmd("SET timestep 5")
    sun = sim.add(0, 0, 0, 0, 1750, "STAR")
    planet = sim.add_orbiting(sun, 1908, 30)
    sim.flush()
    sim.cmd(f"COMPOSE {planet} {EARTH.replace('luck=0.6', 'luck=0')}")
    cloud = add_cloud(sim, planet, 5, 3, CLOUD + " life_ground=0.5 life_atmosphere=0.5")
    set_temp(sim, {planet: 290, cloud: 290})
    sim.cmd("SET timestep 5")
    time_left(sim, cloud, FAR)
    o = sim.object(planet)
    assert o["mass"] == pytest.approx(33, rel=1e-3) and max(o["life"].values()) == 0
    assert sim.history() == [] and sim.cmd("EVENTS") == "(none)"


def test_saved_and_loaded_on_the_way(sim, tmp_path):
    sim.cmd("SET timestep 5")
    cloud = add_cloud(sim, world(sim), 8)
    sim.step(200)
    assert 0.5 < sim.object(cloud)["mass"] < 2.9
    path = (tmp_path / "half.json").as_posix()
    sim.cmd(f"DUMP {path}")
    sim.step(100)
    straight = state(sim)
    sim.load(path)
    sim.step(100)
    for now, before in zip(state(sim)[0], straight[0], strict=True):
        for key in ("x", "y", "xv", "yv", "mass", "temp", "made_gas"):
            assert now[key] == pytest.approx(before[key], rel=1e-4, abs=1e-4), key


def cloud_field(sim):
    """Heavy bodies among many clouds, enough for several threads."""
    commands = [f"ADD {x} 0 0 0 {mass} {kind}" for x, mass, kind in ((0, 1000, "STAR"), (900, 200, "GASGIANT"), (-700, 40, ""))]
    for i in range(90):
        angle, distance = i * 2.4, 120 + 12 * i
        speed = math.sqrt(0.00667 * 1000 / distance)
        commands.append(f"ADD {distance * math.cos(angle)} {distance * math.sin(angle)} {-speed * math.sin(angle)} {speed * math.cos(angle)} {0.5 + i % 9 / 2}")
    ids = [int(r.split()[1]) for r in sim.batch(commands)]
    sim.flush()
    sim.batch([f"COMPOSE {i} {CLOUD}" for i in ids[3:]])


def test_the_same_on_any_number_of_threads(sim):
    def run(game):
        game.reset(seed=42, timestep=5)
        cloud_field(game)
        game.step(400)
        return state(game)
    first = run(sim)
    assert sum(b["mass"] < 5 for b in first[0]) > 50 and sim.object(int(sim.cmd("LIST").split()[0]))["mass"] > 1010
    assert run(sim) == first
    with Sim(threads=1) as other:
        assert run(other) == first


def test_system_insight_has_no_clouds(sim):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.flush()
    lump = sim.add(3000, 0, 0, 0, 4.5)
    far = sim.add(-3000, 0, 0, 0, 3)
    sim.flush()
    sim.batch([f"COMPOSE {far} {CLOUD}", f"COMPOSE {lump} rock=70 iron=30"])
    sim.ui_click("insight_button")
    names = lambda: [row.split("\t")[0] for row in sim.ui()["insight_table"]["items"]]
    assert names() == [sim.object(star)["name"], sim.object(lump)["name"]]
    assert sim.ui_get("insight_count") == "Showing 2 / 2"
    assert "Gas cloud" not in sim.ui()["insight_type"]["items"]

    sim.ui_click("insight_table", sim.object(lump)["name"])
    sim.cmd(f"COMPOSE {lump} {CLOUD}")  # the selected one becomes a cloud
    until = time.monotonic() + 10  # the table looks again every 2 seconds
    while len(names()) > 1 and time.monotonic() < until:
        time.sleep(0.1)
    assert names() == [sim.object(star)["name"]] and sim.ui_get("insight_count") == "Showing 1 / 1"
    sim.ui_close("system_insight")
