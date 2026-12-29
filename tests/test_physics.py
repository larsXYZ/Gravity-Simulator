"""Physical laws the simulation has to respect. Heat is off unless a test is about heat."""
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


@pytest.mark.parametrize("timestep", [1, 10, 50])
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
