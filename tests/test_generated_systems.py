"""What goes on in generated systems: about half of the worlds are dead, and half of the mild ones come alive.

The counting is that of tools/survey_systems.py, which looks at more systems and for longer.
"""
import math
import sys
from pathlib import Path

import pytest

from sim import Sim, world_radius

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
from survey_systems import DEAD, SMALL_BODY, generate, going_on  # noqa: E402

RADII = [500, 1000, 1500, 2500, 4500, 7000]
MINUTES, TIMESTEP = 8, 20
apart = lambda a, b: math.hypot(a["x"] - b["x"], a["y"] - b["y"])


@pytest.fixture(scope="module")
def systems():
    """24 systems, each with its star, its worlds at the start, its asteroids, and its worlds after some minutes."""
    found = []
    with Sim() as sim:
        for i in range(24):
            star, start = generate(sim, 100 + i, RADII[i % len(RADII)])
            asteroids = [o for o in sim.objects() if o["mass"] < SMALL_BODY]
            # They change nothing on the worlds, and take most of the time.
            sim.batch([f"REMOVE {o['id']}" for o in asteroids] + [f"SET timestep {TIMESTEP}", "SET max_particles 0"])
            sim.step(MINUTES * 60 * 600 // TIMESTEP)
            found.append((star, start, asteroids, [o for o in sim.objects() if o["mass"] >= SMALL_BODY and o["id"] != star["id"]]))
    return found


def test_about_half_of_the_worlds_are_dead(systems):
    worlds = [o for _, _, _, now in systems for o in now]
    assert len(worlds) > 80
    active = sum(going_on(o) not in DEAD for o in worlds) / len(worlds)
    assert 0.4 < active < 0.75, active


def test_half_of_the_mild_worlds_come_alive(systems):
    """Those with luck: their land is green after some minutes, and the others stay without life."""
    pairs = [(o, next(n for n in now if n["id"] == o["id"])) for _, start, _, now in systems for o in start if o["class"] == "Earth-like"]
    assert len(pairs) > 20 and {o["luck"] > 0.5 for o, _ in pairs} == {True, False}
    for first, now in pairs:
        assert (now["life"]["land"] >= 1) == (first["luck"] > 0.5), now


def test_life_leaves_its_world_warm_enough(systems):
    """Life turns CO2 into oxygen, which keeps less warmth."""
    temps = sorted(o["temp"] for _, _, _, now in systems for o in now if o["mass"] >= 20 and o["life"]["land"] >= 1)
    assert temps[0] > 250 and temps[len(temps) // 4] > 268, temps


def test_systems_differ(systems):
    assert len({frozenset(o["class"] for o in start) for _, start, _, _ in systems}) > 12
    giants = sum(any(o["type"] == "GASGIANT" for o in start) for _, start, _, _ in systems)
    assert 2 <= giants <= 16, giants


def test_what_is_in_the_belt_is_an_asteroid(systems):
    asteroids = [o for _, _, found, _ in systems for o in found]
    assert len(asteroids) > 200 and all(o["mass"] < 0.01 and "steroid" in o["class"] for o in asteroids)


def test_planets_are_round_worlds(systems):
    """So is a moon of the habitable world where there is room for one; other moons are asteroids."""
    heavy_moons = 0
    for star, start, _, _ in systems:
        for o in start:
            assert o["moon"] or o["mass"] >= 5, o
            assert o["mass"] >= 5 or "asteroid" in o["class"].lower(), o["class"]
            assert o["class"] != "Earth-like" or o["mass"] >= 5
            heavy_moons += o["moon"] and o["mass"] >= 5
        assert max(o["mass"] for o in start) >= 20, "a terrestrial world"
    assert heavy_moons >= 10


def test_a_heavy_moon_circles_with_its_planet_without_being_heated(systems):
    for star, start, _, now in systems:
        for first in start:
            if first["moon"] and first["mass"] >= 5:
                moon = next(o for o in now if o["id"] == first["id"])
                assert moon["temp"] < 400, moon


@pytest.mark.parametrize("radius", [300, 400, 1000, 2500])
def test_large_worlds_keep_their_distance(sim, radius):
    """Worlds with much water are larger, so tides reach them farther out: none starts where it would be torn or heated."""
    sizes = []
    for seed in range(1, 41):
        star, start = generate(sim, seed, radius)
        for o in start:
            assert o["type"] == "GASGIANT" or o["radius"] == pytest.approx(world_radius(o), rel=1e-4), o
            if o["mass"] < 4 or o["type"] == "GASGIANT":
                continue
            sizes.append(o["radius"] / o["mass"] ** (1 / 3) / 2)
            heavy = min((p for p in start if not p["moon"]), key=lambda p: apart(o, p)) if o["moon"] else star
            mild = o["moon"] or o["mass"] >= 20
            assert apart(o, heavy) > (0.92 * 6 if mild else 4.5) * o["radius"] * (heavy["mass"] / o["mass"]) ** (1 / 3), (seed, o)
            assert not o["moon"] or apart(o, heavy) > 2.8 * (o["radius"] + heavy["radius"]), (seed, o)
    assert min(sizes) < 0.92 and max(sizes) > (1.05 if radius > 300 else 1), "of all sizes"


def test_all_planets_stay(systems):
    for star, start, _, now in systems:
        assert {o["id"] for o in start} == {o["id"] for o in now}, star
