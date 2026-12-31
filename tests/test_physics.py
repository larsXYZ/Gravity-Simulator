"""Physical laws the simulation has to respect. Heat is off unless a test is about heat."""
import json
import math

import pytest

from sim import G


def drift(before, after):
    return abs(after - before) / abs(before)


def separation(sim, a, b):
    a, b = sim.object(a), sim.object(b)
    return math.hypot(b["x"] - a["x"], b["y"] - a["y"])


def test_circular_orbit_stays_circular(sim):
    sim.cmd("SET heat 0")
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 300, 1)
    sim.flush()
    before = sim.metrics()
    for _ in range(10):
        sim.step(1000)
        s, p = sim.object(star), sim.object(planet)
        assert math.hypot(p["x"] - s["x"], p["y"] - s["y"]) == pytest.approx(300, rel=0.01)
    after = sim.metrics()
    assert drift(before["energy"], after["energy"]) < 1e-3
    assert drift(before["angular_momentum"], after["angular_momentum"]) < 1e-3


def test_orbit_period_follows_kepler(sim):
    sim.cmd("SET heat 0")
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 300, 1)
    period = 2 * math.pi * math.sqrt(300 ** 3 / (0.00667 * 1001))
    sim.step(round(period))
    s, p = sim.object(star), sim.object(planet)
    angle = math.atan2(p["y"] - s["y"], p["x"] - s["x"])
    assert abs(angle) < 0.02, "the planet should be back where it started"


def test_figure_eight_keeps_its_symmetry(sim):
    sim.load("trailer/trailer1.4/scenes/eight_trails.json")
    sim.batch(["SET fuel_burn 0", "SET timestep 1"])
    before = sim.metrics()
    sim.step(5000)
    after = sim.metrics()
    assert after["bodies"] == 3
    assert drift(before["energy"], after["energy"]) < 1e-3
    assert math.hypot(after["center_x"] - before["center_x"], after["center_y"] - before["center_y"]) < 1


def test_collision_keeps_mass_and_momentum(sim):
    sim.cmd("SET gravity 0")
    a = sim.add(0, 0, 0.1, 0, 10)
    b = sim.add(60, 1, -0.1, 0, 6)
    sim.flush()
    before = sim.metrics()
    sim.step(600)
    after = sim.metrics()
    assert after["bodies"] == 1
    assert after["mass"] == pytest.approx(before["mass"])
    assert after["momentum_x"] == pytest.approx(before["momentum_x"], rel=1e-3)
    (event,) = sim.history("COLLISION")
    assert (event["id"], event["other"]) == (b, a), "the lighter body is absorbed"


@pytest.mark.parametrize("heavy, light, depth", [(55, 0.01, 0.43), (55, 1, 1), (15, 7.5, 1), (4, 4, 1), (0.01, 0.01, 0.43), (1000, 3, 1)])
def test_bodies_collide_a_little_inside_each_other(sim, heavy, light, depth):
    """Not as soon as their circles touch: at a fixed depth, for tiny ones when the middle of one is at the edge of the other."""
    sim.cmd("SET gravity 0")
    sim.cmd("SET timestep 1")
    a = sim.add(0, 0, 0, 0, heavy, "STAR" if heavy == 1000 else "")
    sim.flush()
    b = sim.add(sim.object(a)["radius"] + 2 * light ** (1 / 3) + 0.5, 0, -0.02, 0, light)
    sim.flush()
    touching = sim.object(a)["radius"] + sim.object(b)["radius"]
    while not sim.history("COLLISION"):
        last = separation(sim, a, b)
        assert last > touching - depth - 0.03, "too deep"
        sim.step(1)
    assert last == pytest.approx(touching - depth, abs=0.03)
    assert len(sim.objects()) == 1


@pytest.mark.parametrize("light, speed, timestep", [(1, 0.05, 1), (0.01, 0.05, 1), (1, 2, 10), (0.01, 1, 10)])
def test_what_only_grazes_collides_too(sim, light, speed, timestep):
    """Less deep than bodies collide otherwise, and at a high speed."""
    sim.batch(["SET gravity 0", f"SET timestep {timestep}"])
    radius = 2 * light ** (1 / 3)
    for i in range(10):  # each a little further on, so that it does not depend on where an update ends
        sim.add(0, 100 * i, 0, 0, 55)
        sim.add(-40 + speed * timestep * i / 10, 100 * i + 7.606 + 0.8 * radius, speed, 0, light)
    sim.flush()
    # Those that overlap in no update were never seen to touch: only some of the fast ones.
    chord = 2 * math.sqrt((7.606 + radius) ** 2 - (7.606 + 0.8 * radius) ** 2)
    sim.step(int(80 / (speed * timestep)))
    assert len(sim.history("COLLISION")) >= math.floor(10 * min(1, chord / (speed * timestep)))


def test_nothing_circles_inside_the_ground(sim):
    sim.cmd("SET timestep 1")
    world = sim.add(0, 0, 0, 0, 55)
    sim.flush()
    sim.add_orbiting(world, sim.object(world)["radius"] + 1.5, 1)  # radius 2: half a unit deep
    sim.step(20)
    assert [o["id"] for o in sim.objects()] == [world]


def test_star_warms_near_planet_more(sim):
    sim.cmd("SET gravity 0")
    sim.add(0, 0, 0, 0, 1000, "STAR")
    near, far = sim.add(400, 0, 0, 0, 10), sim.add(-1600, 0, 0, 0, 10)
    sim.step(5000)
    assert sim.object(near)["temp"] > sim.object(far)["temp"] > 0


@pytest.mark.parametrize("bodies", [2, 60])  # 60 uses several threads
def test_no_forces_without_gravity(sim, bodies):
    sim.cmd("SET gravity 0")
    sim.batch([f"ADD {i * 100} 0 0 0.5 1" for i in range(bodies)])
    sim.step(100)
    for body in sim.objects():
        assert (body["xv"], body["yv"]) == (0, 0.5) and body["y"] == pytest.approx(50, abs=0.01)


@pytest.mark.parametrize("timestep", [1, 10, 50, 75])
@pytest.mark.parametrize("heavy, distance, light", [(1000, 300, 1), (60, 40, 1)], ids=["planet", "moon"])
def test_new_circular_orbit_is_round(sim, heavy, distance, light, timestep):
    """Without the first half kick it would be oval by turning * timestep, from the nearest to the farthest point."""
    sim.reset(heat=0, timestep=timestep)
    center = sim.add(0, 0, 0, 0, heavy)
    body = sim.add_orbiting(center, distance, light)
    turning = math.sqrt(G * (heavy + light) / distance ** 3) * timestep
    distances = []
    for _ in range(40):
        sim.step(max(1, round(2 * math.pi / turning / 40)))
        distances.append(separation(sim, center, body))
    assert (max(distances) - min(distances)) / distance < 0.15 * turning + 0.0001


def test_saving_and_loading_changes_no_orbit(sim, tmp_path):
    def run(saves):
        sim.reset(heat=0, timestep=50, seed=1)
        star = sim.add(0, 0, 0, 0, 1000, "STAR")
        planet = sim.add_orbiting(star, 800, 60)
        sim.add_orbiting(planet, 40, 1)
        for part in range(4):
            sim.step(33)
            if part < saves:
                path = (tmp_path / "middle.json").as_posix()
                sim.cmd(f"DUMP {path}")
                sim.cmd("RESET")
                sim.load(path)
                sim.cmd("SET timestep 50")
        return [[body[k] for k in ("x", "y", "xv", "yv", "mass")] for body in sim.dump()["bodies"]]
    without = run(0)
    assert len(without) == 3
    assert run(3) == without


def test_adding_a_body_keeps_the_momentum(sim):
    """The bodies that were there feel the new one as soon as it feels them."""
    sim.reset(heat=0, timestep=50)
    a = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add_orbiting(a, 500, 30)
    sim.step(3)
    sim.add(0, 200, 0.1, 0, 800, "STAR")
    sim.flush()
    before = sim.metrics()
    sim.step(1)
    after = sim.metrics()
    assert after["bodies"] == 3
    for axis in ("momentum_x", "momentum_y"):
        assert after[axis] == pytest.approx(before[axis], abs=0.001)


def test_merger_keeps_the_momentum(sim):
    sim.reset(heat=0, timestep=50)
    sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add(120, 0, -0.2, 0.05, 300)
    sim.flush()
    before = sim.metrics()
    sim.step_until(lambda s: s.metrics()["bodies"] == 1, limit=20, chunk=1)
    sim.step(2)  # the pull of the merged body must not go on
    after = sim.metrics()
    for axis in ("momentum_x", "momentum_y"):
        assert after[axis] == pytest.approx(before[axis], abs=0.01)


def test_removed_body_pulls_no_longer(sim):
    sim.reset(heat=0, timestep=50)
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 300, 1)
    sim.step(5)
    before = sim.object(planet)
    sim.cmd(f"REMOVE {star}")
    sim.step(2)
    after = sim.object(planet)
    assert (after["xv"], after["yv"]) == (before["xv"], before["yv"])


def test_switching_gravity_on_again_starts_a_round_orbit(sim):
    sim.reset(heat=0, timestep=50)
    planet = sim.add(0, 0, 0, 0, 60)
    moon = sim.add(40, 0, 0, 0, 1)
    sim.cmd("SET gravity 0")
    sim.step(5)
    sim.cmd("SET gravity 1")
    sim.step(1)
    # From rest the first step is half an acceleration times the time squared.
    assert 40 - separation(sim, planet, moon) == pytest.approx(0.5 * G * 61 / 40 ** 2 * 50 ** 2, rel=0.001)


def test_body_put_into_another_merges(sim):
    """It is not thrown out by the huge pull so close to the middle."""
    for offset in (0, 0.05, 1):
        sim.reset(heat=0, timestep=10)
        star = sim.add(0, 0, 0, 0, 1000, "STAR")
        sim.step(1)
        sim.add(offset, 0, 0, 0, 3)
        sim.step(1)
        assert [(o["id"], o["mass"]) for o in sim.objects()] == [(star, 1003)]


@pytest.mark.parametrize("heavy, kind, light", [(1000, "STAR", 40), (1000, "STAR", 250), (60, "", 10), (2000, "BLACKHOLE", 1000)])
def test_body_put_into_a_much_heavier_one_does_not_hurl_it_away(sim, heavy, kind, light):
    """It breaks up in there instead of merging, after a pull from almost no distance."""
    for timestep in (1, 10, 50):
        for offset in (0.01, 1):
            sim.reset(heat=0, timestep=timestep)
            sim.add(0, 0, 0, 0, heavy, kind)
            sim.step(1)
            sim.add(offset, 0, 0, 0, light)
            sim.step(20)
            biggest = max(sim.objects(), key=lambda o: o["mass"])
            assert math.hypot(biggest["xv"], biggest["yv"]) < 0.05, (timestep, offset)
            after = sim.metrics()
            assert after["mass"] == pytest.approx(heavy + light)
            assert math.hypot(after["momentum_x"], after["momentum_y"]) < 0.1


# --- timesteps with a fraction ------------------------------------------------

def ship_place(sim):
    sim.cmd("CAM FOLLOW SHIP 0 0")
    return [float(v) for v in sim.cmd("CAM").split()[:2]]


def spawn_ship(sim, x, y):
    sim.cmd("CAM TO 0 0 1280 0")
    sim.ui_set("tools", "Spawn ship (S)")
    sim.click(*sim.world_to_window(x, y))
    sim.move(*sim.world_to_window(0, 300))


@pytest.mark.parametrize("timestep", [0.5, 1.5])
def test_warmth_does_not_depend_on_a_fraction(sim, timestep):
    def temperatures(dt):
        sim.reset(timestep=dt)
        star = sim.add(0, 0, 0, 0, 1000, "STAR")
        for distance, mass, kind in (200, 5, "ROCKY"), (400, 60, "TERRESTRIAL"), (800, 200, "GASGIANT"):
            sim.add_orbiting(star, distance, mass, kind)
        sim.flush()
        sim.step(round(3000 / dt))
        return [o["temp"] for o in sim.objects()]
    assert temperatures(timestep) == pytest.approx(temperatures(1), rel=0.03)


def test_colonies_wait_as_long_at_a_fraction(sim, tmp_path):
    path = tmp_path / "colony.json"
    path.write_text(json.dumps({"bodies": [dict(x=0, y=0, xv=0, yv=0, mass=50, type="TERRESTRIAL", temp=290, life_level=7, life_timer=0)]}))
    sim.load(path)
    for timestep, timer in (0.5, 50), (1, 150):
        sim.cmd(f"SET timestep {timestep}")
        sim.step(100)
        assert sim.dump()["bodies"][0]["life_timer"] == timer


def test_the_ship_flies_at_a_fraction(sim):
    sim.cmd("SET gravity 0")
    spawn_ship(sim, 0, 0)
    with sim.hold_key("UP"):
        sim.step(40)
    places = [ship_place(sim)[0]]
    for timestep in 1, 0.5:
        sim.cmd(f"SET timestep {timestep}")
        sim.step(100)
        places.append(ship_place(sim)[0])
    assert places[1] - places[0] > 10
    assert places[2] - places[1] == pytest.approx((places[1] - places[0]) / 2, rel=0.01)


def test_the_ship_falls_at_a_fraction(sim):
    def fallen(dt):
        sim.reset(timestep=dt)
        sim.add(0, 0, 0, 0, 1000, "STAR")
        sim.flush()
        spawn_ship(sim, 300, 0)
        sim.step(round(900 / dt))
        return 300 - ship_place(sim)[0]
    assert fallen(1) > 20
    assert fallen(0.5) == pytest.approx(fallen(1), rel=0.02)


def test_the_cannon_cools_down_at_a_fraction(sim):
    sim.batch(["SET gravity 0", "SET timestep 0.5"])
    spawn_ship(sim, -100, 0)
    while "Energy cannon" not in sim.ui_get("ship_tool"):
        sim.press_key("RCTRL")

    def shoot():
        with sim.hold_key("SPACE"):
            sim.step(1)
        sim.step(1)
    shoot()
    sim.step(600)  # that shot is far away
    body = sim.add(0, 0, 0, 0, 5)
    sim.flush()
    shoot()
    sim.step(300)
    sim.flush()
    assert body not in [o["id"] for o in sim.objects()]


@pytest.mark.parametrize("timestep", [1, 0.5])
def test_missiles_do_not_live_for_ever(sim, tmp_path, timestep):
    """They fly less than 1200 units."""
    path = tmp_path / "people.json"
    path.write_text(json.dumps({"bodies": [dict(x=2000, y=0, xv=0, yv=0, mass=50, type="TERRESTRIAL", temp=290, life_level=6)]}))
    sim.load(path)
    sim.batch(["SET gravity 0", f"SET timestep {timestep}"])
    spawn_ship(sim, 0, 0)
    sim.step(round(9000 / timestep))
    assert sim.objects()[0]["life_level"] == 6
    ship_place(sim)  # an error when it was destroyed


# --- explosions ---------------------------------------------------------------

@pytest.mark.parametrize("kind", ["BLACKHOLE", "NEUTRONSTAR", "TERRESTRIAL"])
def test_pieces_start_inside_the_body(sim, kind):
    """Also when the body is smaller than its pieces."""
    hole = sim.add(50, 20, 0, 0, 100, kind)
    sim.flush()
    radius = sim.object(hole)["radius"]
    sim.ui_set("tools", "Explode object (C)")
    sim.click(*sim.world_to_window(50, 20))
    sim.flush()
    pieces = [o for o in sim.objects() if o["id"] != hole]
    assert len(pieces) == 25
    assert all(math.hypot(o["x"] - 50, o["y"] - 20) <= max(0, radius - o["radius"]) + 1e-3 for o in pieces)
    sim.step(300)
    assert sim.metrics()["invalid_bodies"] == 0
