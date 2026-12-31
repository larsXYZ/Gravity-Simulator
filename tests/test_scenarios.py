"""Longer stories: what must happen, not exactly how."""
import json
import math

import pytest


def nearly_burnt_out(sim, tmp_path, mass, fuel=1):
    """A star with little fuel left, so that it dies soon."""
    path = tmp_path / "star.json"
    path.write_text(json.dumps({"bodies": [{"id": 1, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": mass, "type": "STAR",
                                            "fuel": fuel}], "particles": []}))
    sim.load(path)
    return int(sim.cmd("LIST"))


@pytest.mark.parametrize("mass, remnant", [(1000, "WHITEDWARF"), (2490, "WHITEDWARF"), (2700, "NEUTRONSTAR"), (3000, "NEUTRONSTAR"), (3500, "BLACKHOLE")])
def test_star_dies_into_the_right_remnant(sim, tmp_path, mass, remnant):
    star = nearly_burnt_out(sim, tmp_path, mass)
    sim.batch(["SET fuel_burn 10", "SET timestep 5"])
    sim.step_until(lambda s: s.history("STAR_DEATH"), limit=5000, chunk=5)  # small steps: the debris is slow
    assert sim.history("STAR_DEATH")[0]["id"] == star
    sim.step(1)
    assert remnant in [o["type"] for o in sim.objects()]
    sim.step(5)
    assert remnant in [o["type"] for o in sim.objects()] and not sim.history("WHITE_DWARF_COLLAPSE"), "it dies only once"
    assert sim.metrics()["particles"] > 1000, "the explosion leaves dust"


@pytest.mark.parametrize("seed", [3, 5, 6, 8])
def test_pieces_of_a_star_do_not_drive_its_remnant_away(sim, tmp_path, seed):
    """A slow piece stays in the middle of the remnant. Pulling it without being pulled, it would push it along."""
    nearly_burnt_out(sim, tmp_path, 2700)
    sim.batch([f"SET seed {seed}", "SET fuel_burn 10", "SET timestep 50"])
    sim.step_until(lambda s: s.history("STAR_DEATH"), limit=5000, chunk=1)
    sim.step(1)
    before = sim.metrics()
    sim.step(100)  # until some of the pieces take notice of the others again
    after = sim.metrics()
    remnant = next(o for o in sim.objects() if o["type"] == "NEUTRONSTAR")
    assert math.hypot(remnant["xv"], remnant["yv"]) < 0.05
    assert after["mass"] == pytest.approx(before["mass"])
    for axis in ("momentum_x", "momentum_y"):
        assert after[axis] == pytest.approx(before[axis], abs=5)


def test_overweight_white_dwarf_collapses(sim):
    dwarf = sim.add(0, 0, 0, 0, 1600, "WHITEDWARF")
    sim.step(2)
    assert [e["id"] for e in sim.history("WHITE_DWARF_COLLAPSE")] == [dwarf]
    assert "WHITEDWARF" not in [o["type"] for o in sim.objects()]


def test_magnetar_tears_from_afar(sim):
    sim.add(0, 0, 0, 0, 2000, "NEUTRONSTAR", "MAGNETAR")
    world = sim.add(130, 0, 0, 0, 40)  # radii 12.6 + 6.8: inside 10x, far outside 3x
    sim.step(1)
    assert [e["id"] for e in sim.history("BREAKUP")] == [world]


def test_no_colony_ships_at_life_rate_0(sim, tmp_path):
    sim.load("trailer/trailer1.4/scenes/life.json")
    path = tmp_path / "global.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    save = json.loads(path.read_text(encoding="utf8"))
    home = next(b for b in save["bodies"] if b["name"] == "Itaxaxo")
    home.update(life_level=5, life_land=2.8)  # global: sends ships on its own, not only by growing
    path.write_text(json.dumps(save), encoding="utf8")
    sim.load(path)
    sim.batch(["SET timestep 10", "SET life_rate 0"])
    assert any(o["life_level"] == 5 for o in sim.objects())
    sim.step(600)
    assert sim.metrics()["colony_ships"] == 0 and "founded" not in sim.cmd("EVENTS")
    sim.cmd("SET life_rate 1")
    sim.step_until(lambda s: s.metrics()["colony_ships"] > 0, limit=600, chunk=20)


def test_colony_ship_settles_a_world(sim):
    sim.load("trailer/trailer1.4/scenes/life.json")
    sim.batch(["SET timestep 20", "SET life_rate 10"])
    sim.step_until(lambda s: s.metrics()["colony_ships"] > 0, limit=3000, chunk=20)
    assert "founded" not in sim.cmd("EVENTS"), "nothing is settled before the first ship arrives"
    lifeless = {o["id"] for o in sim.objects() if o["life_level"] == 0}
    sim.step_until(lambda s: "Colony of" in s.cmd("EVENTS"), limit=3000, chunk=20)
    settled = [o for o in sim.objects() if o["id"] in lifeless and o["life_level"] >= 6]
    assert len(settled) == 1 and settled[0]["civ_name"]


@pytest.mark.parametrize("timestep", [5, 50])
def test_gas_that_falls_into_a_star_is_new_fuel(sim, tmp_path, timestep):
    """By collision, as a cloud, and pulled off by tides. Rock is none."""
    def fed(made_of, mass, x):
        star = nearly_burnt_out(sim, tmp_path, 1000, fuel=50000)
        sim.batch(["SET fuel_burn 0", f"SET timestep {timestep}"])
        body = sim.add(x, 0, 0, (0.00667 * (1000 + mass) / x) ** 0.5, mass)
        sim.flush()
        assert sim.cmd(f"COMPOSE {body} {made_of}").startswith("OK")
        sim.step_until(lambda s: s.object(star)["mass"] > 1000 + 0.6 * mass, limit=40000, chunk=timestep)
        after = sim.object(star)
        return (after["fuel"] - 50000) / (after["mass"] - 1000)
    assert fed("rock=82 gas=18", 3, 200) == pytest.approx(18, rel=0.01)  # a cloud
    assert not sim.history("COLLISION")
    assert fed("rock=50 gas=50", 3.9, 40) == pytest.approx(50, rel=0.01)
    assert fed("rock=100", 3, 40) == pytest.approx(0, abs=1e-6)
    assert fed("rock=10 gas=90", 200, 100) > 85
    assert sim.history("SHEDDING") or sim.history("BREAKUP")


def test_gas_saves_a_dying_star(sim, tmp_path):
    """It shrinks from a giant towards its normal size and lives on."""
    star = nearly_burnt_out(sim, tmp_path, 1000, fuel=100)
    sim.batch(["SET fuel_burn 1", "SET timestep 1"])
    sim.step(1)  # a loaded star swells with the first update
    swollen = sim.object(star)["radius"]
    giant = sim.add(130, 0, 0, 0, 320)
    sim.flush()
    assert sim.cmd(f"COMPOSE {giant} gas=100").startswith("OK")
    sim.step_until(lambda s: s.object(star)["mass"] > 1319, limit=100, chunk=1)
    sim.step(500)
    o = sim.object(star)
    assert o["type"] == "STAR" and o["fuel"] > 0.2 * 132000 and o["radius"] < swollen
    assert not sim.history("STAR_DEATH")
