"""Every scene file in the repository loads and runs."""
import pytest

from sim import ROOT

SCENES = sorted((ROOT / "trailer" / "scenes").glob("*.json")) + sorted((ROOT / "scenarios").glob("*.json")) \
    + sorted((ROOT / "resources" / "scenarios").glob("*.json"))


@pytest.mark.parametrize("scene", SCENES, ids=lambda p: p.stem)
def test_scene_loads_and_runs(sim, scene):
    sim.load(scene)
    sim.cmd("SET timestep 5")
    assert sim.metrics()["bodies"] > 0
    sim.step(150)
    metrics = sim.metrics()
    assert metrics["invalid_bodies"] == 0
    assert metrics["iteration"] >= 150
