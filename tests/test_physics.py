"""Physical laws the simulation has to respect. Heat is off unless a test is about heat."""
import math

import pytest


def drift(before, after):
    return abs(after - before) / abs(before)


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
    sim.load("trailer/scenes/eight_trails.json")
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


def test_roche_breakup_keeps_mass(sim):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add(70, 0, 0, 0.3, 40)  # radii 50 + 7, limit 1.5 x
    sim.flush()
    before = sim.metrics()
    sim.step(1)
    (event,) = sim.history("BREAKUP")
    assert event["id"] == planet
    after = sim.metrics()
    assert after["bodies"] == 1 + 40 // 4
    assert after["mass"] == pytest.approx(before["mass"])
    assert sim.object(star)["type"] == "STAR"


def test_body_outside_roche_limit_is_left_alone(sim):
    sim.cmd("SET gravity 0")
    sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add(100, 0, 0, 0, 40)
    sim.step(100)
    assert sim.metrics()["bodies"] == 2 and not sim.history()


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
