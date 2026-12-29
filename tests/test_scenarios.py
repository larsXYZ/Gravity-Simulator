"""Longer stories: what must happen, not exactly how."""
import json

import pytest


def nearly_burnt_out(sim, tmp_path, mass):
    """A star with little fuel left, so that it dies soon."""
    path = tmp_path / "star.json"
    path.write_text(json.dumps({"bodies": [{"id": 1, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": mass, "type": "STAR",
                                            "fuel": 1}], "particles": []}))
    sim.load(path)
    return int(sim.cmd("LIST"))


@pytest.mark.parametrize("mass, remnant", [(1000, "WHITEDWARF"), (3000, "NEUTRONSTAR"), (3500, "BLACKHOLE")])
def test_star_dies_into_the_right_remnant(sim, tmp_path, mass, remnant):
    star = nearly_burnt_out(sim, tmp_path, mass)
    sim.batch(["SET fuel_burn 10", "SET timestep 5"])
    sim.step_until(lambda s: s.history("STAR_DEATH"), limit=5000, chunk=5)  # small steps: the debris is slow
    assert sim.history("STAR_DEATH")[0]["id"] == star
    sim.step(1)
    assert remnant in [o["type"] for o in sim.objects()]
    assert sim.metrics()["particles"] > 1000, "the explosion leaves dust"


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


def test_colony_ship_settles_a_world(sim):
    sim.load("trailer/trailer1.4/scenes/life.json")
    sim.cmd("SET timestep 20")
    sim.step_until(lambda s: s.metrics()["colony_ships"] > 0, limit=3000, chunk=20)
    assert "founded" not in sim.cmd("EVENTS"), "nothing is settled before the first ship arrives"
    lifeless = {o["id"] for o in sim.objects() if o["life_level"] == 0}
    sim.step_until(lambda s: "Colony of" in s.cmd("EVENTS"), limit=3000, chunk=20)
    settled = [o for o in sim.objects() if o["id"] in lifeless and o["life_level"] >= 6]
    assert len(settled) == 1 and settled[0]["civ_name"]
