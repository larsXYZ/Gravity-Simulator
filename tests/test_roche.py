"""Tides: stretching, shedding and breakup (src/roche_limit.h). Masses 40 at 1000: shedding below 90, breakup below 70."""
import json
import math

import pytest

from sim import G, Sim


def add_pass(sim, heavy_mass, heavy_type, mass, closest, start, farthest):
    """A body falling in from start on an orbit between closest and farthest. Returns (heavy, body)."""
    axis, mu = (closest + farthest) / 2, G * (heavy_mass + mass)
    speed = math.sqrt(mu * (2 / start - 1 / axis))
    across = math.sqrt(mu * closest * farthest / axis) / start
    inwards = math.sqrt(speed ** 2 - across ** 2)
    share = mass / (heavy_mass + mass)
    heavy = sim.add(0, 0, inwards * share, -across * share, heavy_mass, heavy_type)
    body = sim.add(start, 0, -inwards * (1 - share), across * (1 - share), mass)
    sim.flush()
    return heavy, body


def kinds(sim):
    return [e["kind"] for e in sim.history()]


def check_conserved(before, after):
    assert after["mass"] == pytest.approx(before["mass"], rel=1e-9)
    typical = 40 * 0.3  # momentum of the planet; the total starts near zero
    for axis in ("momentum_x", "momentum_y"):
        assert after[axis] == pytest.approx(before[axis], abs=0.01 * typical)


def test_grazing_pass_leaves_a_smaller_survivor(sim):
    star, planet = add_pass(sim, 1000, "STAR", 40, closest=78, start=200, farthest=500)
    before = sim.metrics()
    sim.step(2000)
    (event,) = sim.history()
    assert (event["kind"], event["id"], event["other"]) == ("SHEDDING", planet, star)
    survivor = sim.object(planet)
    assert 25 < survivor["mass"] < 38
    assert survivor["radius"] == pytest.approx(survivor["mass"] ** (1 / 3) / 0.5, rel=1e-6)
    assert sim.object(star)["mass"] == pytest.approx(1040 - survivor["mass"])
    assert sim.metrics()["particles"] > 50
    check_conserved(before, sim.metrics())


def test_deep_pass_breaks_the_body_up(sim):
    star, planet = add_pass(sim, 1000, "STAR", 40, closest=62, start=200, farthest=500)
    before = sim.metrics()
    sim.step_until(lambda s: "BREAKUP" in kinds(s), limit=1500, chunk=5)
    assert kinds(sim) == ["SHEDDING", "BREAKUP"]
    assert sim.history("BREAKUP")[0]["other"] == star
    pieces = [o for o in sim.objects() if o["id"] != star]
    assert len(pieces) == 10 and planet not in [p["id"] for p in pieces]  # 40 less a few, in pieces below 4
    assert all(p["mass"] < 4 for p in pieces)
    check_conserved(before, sim.metrics())
    sim.step(3000)
    assert kinds(sim).count("BREAKUP") == 1, "pieces do not break up again"
    check_conserved(before, sim.metrics())


def test_pieces_lie_along_the_path(sim):
    sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add(65, 0, 0, 0.3, 40)  # moving along y
    sim.step(100)  # they start as the body and draw apart
    pieces = [o for o in sim.objects() if o["mass"] < 4]
    length, width = (max(p[k] for p in pieces) - min(p[k] for p in pieces) for k in ("y", "x"))
    assert length > 2 * width
    assert max(pieces, key=lambda p: p["y"])["yv"] > min(pieces, key=lambda p: p["y"])["yv"], "the line grows"


def test_stream_grows_out_of_the_body(sim):
    for timestep in (1, 5, 20):
        sim.reset(timestep=timestep)
        star = sim.add(0, 0, 0, 0, 1000, "STAR")
        planet = sim.add_orbiting(star, 78, 40)
        sim.step(400 // timestep)
        s, p = sim.object(star), sim.object(planet)
        distance = math.hypot(s["x"] - p["x"], s["y"] - p["y"])
        inward = ((s["x"] - p["x"]) / distance, (s["y"] - p["y"]) / distance)
        dust = [((d["x"] - p["x"]) * inward[0] + (d["y"] - p["y"]) * inward[1],
                 math.hypot(d["x"] - p["x"], d["y"] - p["y"]), d["temp"]) for d in sim.dump()["particles"]]
        for side in (1, -1):
            radii = sorted(r / p["radius"] for out, r, _ in dust if out * side > 0 and r < 2.5 * p["radius"])
            assert radii[0] < 1.1, "starts inside the stretched outline"
            assert max(b - a for a, b in zip(radii, radii[1:])) < 0.4, "without a gap (dust is 0.3 radii wide on each side)"
        near = [t for _, r, t in dust if r < 1.5 * p["radius"]]
        assert sum(near) / len(near) == pytest.approx(p["temp"], rel=0.08), "as hot as the body"


def test_stretching_heats_and_then_it_cools(sim):
    temps = {}
    for timestep in (1, 5):
        sim.reset(timestep=timestep)
        _, planet = add_pass(sim, 1000, "STAR", 40, closest=78, start=200, farthest=500)
        sim.step(400 // timestep)
        assert sim.object(planet)["temp"] < 100, "no heat outside the stretching zone"
        sim.step_until(lambda s: s.history("SHEDDING"), limit=1000 // timestep, chunk=1)
        assert sim.object(planet)["temp"] > 900, "glows before it sheds"
        sim.step(200 // timestep)
        temps[timestep] = sim.object(planet)["temp"]
        sim.step(400 // timestep)
        peak = sim.object(planet)["temp"]
        assert peak < 5000
        sim.step(2000 // timestep)
        assert sim.object(planet)["temp"] < 0.9 * peak
    assert temps[1] == pytest.approx(temps[5], rel=0.05)


def test_no_tidal_heat_on_ordinary_orbits_or_without_heat(sim):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 125, 40)  # stretching starts at 120
    light = sim.add_orbiting(star, 80, 3, angle=3)
    sim.step(300)
    assert sim.object(planet)["temp"] < 100 and sim.object(light)["temp"] < 200  # only starlight
    sim.reset(heat=0)
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 80, 40)
    sim.step(300)
    assert sim.object(planet)["temp"] == 0


def test_star_is_heated_only_a_little(sim):
    hole = sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
    star = sim.add_orbiting(hole, 300, 900, "STAR")
    sim.flush()
    before = sim.object(star)["temp"]
    sim.step(300)
    assert before < sim.object(star)["temp"] < 1.25 * before


def test_pieces_are_as_hot_as_the_body(sim):
    star, planet = add_pass(sim, 1000, "STAR", 40, closest=62, start=200, farthest=500)
    sim.step(600)
    body = 0
    while not sim.history("BREAKUP"):
        body = sim.object(planet)["temp"]
        sim.step(1)
    pieces = [o["temp"] for o in sim.objects() if o["id"] != star]
    assert body > 3000 and all(0.85 * body < t < 1.15 * body for t in pieces)


def limits(sim, heavy, body):
    """Radius of the shedding zone and distance."""
    h, b = sim.object(heavy), sim.object(body)
    return 4.5 * b["radius"] * (h["mass"] / b["mass"]) ** (1 / 3), math.hypot(b["x"] - h["x"], b["y"] - h["y"])


@pytest.mark.parametrize("heavy, kind, mass, distance, types", [
    (2518, "STAR", 100.5, 190, ("GASGIANT", "TERRESTRIAL")),
    (4000, "BLACKHOLE", 402, 270, ("BROWNDWARF", "GASGIANT")),
    (4000, "BLACKHOLE", 602, 340, ("STAR", "BROWNDWARF"))])
def test_limit_does_not_jump_when_the_type_changes(sim, heavy, kind, mass, distance, types):
    heavy = sim.add(0, 0, 0, 0, heavy, kind)
    body = sim.add_orbiting(heavy, distance, mass)
    sim.flush()
    before = sim.metrics()
    sim.cmd("SET timestep 5")
    assert sim.object(body)["type"] == types[0]
    limit, _ = limits(sim, heavy, body)
    for _ in range(60):
        sim.step(1)
        now, _ = limits(sim, heavy, body)
        assert now == pytest.approx(limit, rel=0.005)
        limit = now
    assert sim.object(body)["type"] == types[1] and kinds(sim) == ["SHEDDING"]
    assert sim.metrics()["mass"] == pytest.approx(before["mass"], rel=1e-9)
    for axis in ("momentum_x", "momentum_y"):
        assert sim.metrics()[axis] == pytest.approx(before[axis], abs=0.01 * mass * 0.3)


def test_survivor_shrinks_slowly_to_its_normal_size(sim):
    star, planet = add_pass(sim, 2518, "STAR", 101, closest=185, start=230, farthest=900)
    sim.cmd("SET timestep 10")
    radius, sizes = sim.object(planet)["radius"], []
    for _ in range(1200):
        sim.step(1)
        now = sim.object(planet)
        assert 0.99 * radius < now["radius"] <= radius
        radius = now["radius"]
        sizes.append(radius * 0.5 / now["mass"] ** (1 / 3))
    assert kinds(sim) == ["SHEDDING"] and now["type"] == "TERRESTRIAL"
    assert sizes[0] == pytest.approx(5 / 3, rel=1e-3) and sizes[-1] == pytest.approx(1, abs=0.001)


def test_stretch_takes_time(sim):
    """Also when the tide begins or ends at once: a body put close to a star, and the star removed."""
    grown = []
    for timestep in (1, 5, 10):
        sim.reset(timestep=timestep)
        star = sim.add(0, 0, 0, 0, 1000, "STAR")
        planet = sim.add_orbiting(star, 80, 40)
        shape = lambda: next(b for b in sim.dump()["bodies"] if b["id"] == planet).get("tidal_stretch", 0)
        sim.step(1)
        assert 0 < shape() < 0.4 * timestep / 80
        sim.step(100 // timestep - 1)
        grown.append(shape())
        sim.step(400 // timestep)
        full = shape()
        assert full > 0.2
        sim.cmd(f"REMOVE {star}")
        sim.step(1)
        assert 0.85 * full < shape() < full
        sim.step(2000 // timestep)
        assert shape() == 0
    assert grown == pytest.approx([grown[0]] * 3, rel=0.05)


def test_shape_is_saved(sim, tmp_path):
    star = sim.add(0, 0, 0, 0, 2518, "STAR")
    planet = sim.add_orbiting(star, 190, 100.5)
    sim.cmd("SET timestep 5")
    sim.step(60)
    path = tmp_path / "scene.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    body = lambda: next(b for b in sim.dump()["bodies"] if b["id"] == planet)
    saved, radius = body(), sim.object(planet)["radius"]
    assert saved["tidal_stretch"] > 0.05 and saved["swelling"] == pytest.approx(5 / 3, rel=1e-3)
    sim.step(20)
    later = body()

    sim.reset(timestep=5)
    sim.load(path)
    keys = ("tidal_stretch", "tidal_angle", "swelling")
    assert {k: body()[k] for k in keys} == {k: saved[k] for k in keys}
    assert sim.object(planet)["radius"] == pytest.approx(radius, rel=1e-9)
    sim.step(20)
    assert {k: body()[k] for k in keys} == pytest.approx({k: later[k] for k in keys}, rel=0.01)

    # A file from before: normal size, round.
    scene = json.loads(path.read_text())
    for b in scene["bodies"]:
        for k in keys:
            b.pop(k, None)
    path.write_text(json.dumps(scene))
    sim.load(path)
    assert not set(keys) & set(body()) and sim.object(planet)["radius"] == pytest.approx(saved["mass"] ** (1 / 3) / 0.5)


def test_moon_at_a_gas_giant(sim):
    giant, moon = add_pass(sim, 300, "GASGIANT", 5, closest=52, start=100, farthest=200)
    sim.step(1500)
    assert kinds(sim) == ["SHEDDING"] and 4 <= sim.object(moon)["mass"] < 5
    sim.reset()
    add_pass(sim, 300, "GASGIANT", 5, closest=40, start=100, farthest=200)
    sim.step(1000)
    assert "BREAKUP" in kinds(sim)


def test_shedding_ends_with_a_small_survivor(sim):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 78, 40)
    sim.cmd("SET timestep 5")
    sim.step(2000)
    assert kinds(sim) == ["SHEDDING"], "one event for the whole episode, and no pop at the end"
    assert sim.object(planet)["mass"] == pytest.approx(4)
    assert sim.metrics()["mass"] == pytest.approx(1040)


def test_leaving_and_returning_is_a_new_episode(sim):
    add_pass(sim, 1000, "STAR", 40, closest=80, start=200, farthest=300)
    sim.cmd("SET timestep 5")
    sim.step(1600)  # two passes
    assert kinds(sim) == ["SHEDDING", "SHEDDING"]


def test_timestep_does_not_change_the_loss(sim):
    left = []
    for timestep in (0.5, 1, 5):
        sim.reset(timestep=timestep)
        _, planet = add_pass(sim, 1000, "STAR", 40, closest=78, start=200, farthest=500)
        sim.step(round(1500 / timestep))
        left.append(sim.object(planet)["mass"])
    assert left == pytest.approx([left[0]] * 3, rel=0.01)


def test_nothing_happens_outside_the_zone(sim):
    sim.cmd("SET gravity 0")
    sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add(93, 0, 0, 0, 40)
    sim.step(100)
    assert not sim.history() and sim.object(planet)["mass"] == 40


def test_similar_stars_do_not_tear_each_other(sim):
    a = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add_orbiting(a, 120, 900, "STAR")  # nearly touching
    sim.step(2000)
    assert set(kinds(sim)) <= {"COLLISION"}


def test_dying_star_is_not_refuelled(sim):
    hole = sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
    star = sim.add_orbiting(hole, 330, 620, "STAR")
    sim.flush()
    fuel = sim.object(star)["fuel"]
    sim.step_until(lambda s: s.object(star)["type"] != "STAR", limit=5000, chunk=20)
    after = sim.object(star)
    assert after["type"] == "BROWNDWARF"
    assert after["fuel"] == pytest.approx(fuel * after["mass"] / 620, rel=1e-3)


def test_streams_leave_room_for_explosions(sim):
    sim.cmd("SET max_particles 200")
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add_orbiting(star, 78, 60)
    for _ in range(20):
        sim.step(100)
        assert sim.metrics()["particles"] <= 140


def test_same_seed_same_result(sim):
    def run():
        sim.reset(seed=5)
        add_pass(sim, 1000, "STAR", 40, closest=62, start=200, farthest=500)
        sim.step(1500)
        dump = sim.dump()
        for body in dump["bodies"]:
            for key in ("id", "name", "civ_id"):
                body.pop(key)
        return dump["bodies"], dump["particles"]
    assert run() == run()


def test_thread_count_does_not_matter(sim):
    def run(sim):
        sim.reset(seed=5, timestep=5)
        star = sim.add(0, 0, 0, 0, 2518, "STAR")
        for i in range(60):  # enough bodies for several threads
            sim.add_orbiting(star, 170 + 5 * i, 100.2, angle=2.4 * i)
        sim.step(60)
        assert {"SHEDDING"} <= set(kinds(sim))
        dump = sim.dump()
        for body in dump["bodies"]:
            for key in ("id", "name", "civ_id"):
                body.pop(key)
        return dump["bodies"], dump["particles"]
    first = run(sim)
    with Sim(threads=1) as other:
        assert run(other) == first


@pytest.mark.parametrize("seed, radius", [(1, 300), (2, 1000), (3, 1800)])
def test_generated_worlds_keep_their_mass(sim, seed, radius):
    sim.reset(seed=seed)
    sim.cmd("CAM TO 0 0 5000 0")
    sim.ui_set("tools", "Generate system (H)")
    sim.drag(*sim.world_to_window(0, 0), *sim.world_to_window(radius, 0))
    sim.ui_set("tools", "New Object (N)")
    sim.flush()
    before = {o["id"]: o for o in sim.objects()}
    star = max(before.values(), key=lambda o: o["mass"])
    world = max((o for o in before.values() if o is not star), key=lambda o: o["mass"])
    near = [o for o in before.values() if o not in (star, world)
            and math.hypot(o["x"] - world["x"], o["y"] - world["y"]) < 0.35 * math.hypot(world["x"] - star["x"], world["y"] - star["y"])
            * (world["mass"] / (3 * star["mass"])) ** (1 / 3)]
    assert near, "the habitable world has a moon"
    for heavy in (star, world):  # also moons too light to be torn start outside the zone
        limit = 4.5 * 2 * heavy["mass"] ** (1 / 3)
        assert all(math.hypot(o["x"] - heavy["x"], o["y"] - heavy["y"]) > limit for o in before.values() if o["mass"] < heavy["mass"])

    sim.cmd("SET timestep 10")
    sim.step(4000)  # many orbits of the moons
    assert not {"SHEDDING", "BREAKUP"} & set(kinds(sim))
    after = {o["id"]: o["mass"] for o in sim.objects()}
    for body in [star, world, *near]:
        assert after[body["id"]] >= body["mass"] * 0.999
