"""Tides: stretching, shedding and breakup (src/roche_limit.h). Masses 40 at 1000: shedding below 90, breakup below 70."""
import json
import math

import pytest

from sim import G, Sim, world_radius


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
    assert survivor["radius"] == pytest.approx(world_radius(survivor), rel=1e-5)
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


def near_breakup(sim):
    """Steps to the breakup in a deep pass. Returns the star and the dust of the streams (as remove_at, which is unique)."""
    star, _ = add_pass(sim, 1000, "STAR", 40, closest=62, start=200, farthest=500)
    while not sim.history("BREAKUP"):
        streams = {d["remove_at"] for d in sim.dump()["particles"]}
        sim.step(1)
    return star, streams


@pytest.mark.parametrize("timestep", [1, 5, 20])
def test_debris_stays_joined_to_the_streams(sim, timestep):
    sim.reset(timestep=timestep)
    star, streams = near_breakup(sim)
    for wait in (0, 60, 60):
        sim.step(wait // timestep)
        s = sim.object(star)
        pieces = [o for o in sim.objects() if o["id"] != star]
        x, y = (sum(p[k] for p in pieces) / len(pieces) for k in ("x", "y"))
        dust = [(d["x"] - x, d["y"] - y, d["remove_at"] in streams) for d in sim.dump()["particles"]]
        for side in (1, -1):  # towards the star and away from it
            here = [d for d in dust if (d[0] * (s["x"] - x) + d[1] * (s["y"] - y)) * side > 0]
            stream, debris = ([d for d in here if d[2] == kind] for kind in (True, False))
            if not stream:
                assert wait and side == 1, "only the star swallows a stream"
                continue
            distances = sorted(min(math.dist(d[:2], t[:2]) for t in stream) for d in debris)
            assert distances[9] < 2, "ten particles of the debris (radius 6.7) reach the stream"


def just_before_breakup(sim, *body, **path):
    """The arguments of add_pass, at timestep 5. The next step tears the body. Returns (heavy, body)."""
    def start():
        sim.reset(timestep=5, gui=0)
        return add_pass(sim, *body, **path)
    start()
    sim.step_until(lambda s: s.history("BREAKUP"), limit=3000, chunk=20)
    steps = sim.history("BREAKUP")[0]["iteration"] - 1
    pair = start()
    sim.step(steps)
    assert not sim.history("BREAKUP")
    return pair


@pytest.mark.parametrize("heavy, kind, mass, closest", [(1000, "STAR", 40, 62), (4000, "BLACKHOLE", 40, 95), (400, "", 8, 44)])
def test_pieces_take_over_the_stretched_shape(sim, heavy, kind, mass, closest):
    center, planet = just_before_breakup(sim, heavy, kind, mass, closest=closest, start=3 * closest, farthest=8 * closest)
    before, radius = sim.metrics(), sim.object(planet)["radius"]
    body = min(sim.dump()["bodies"], key=lambda b: b["mass"])
    sim.step(1)
    after = sim.metrics()
    assert after["mass"] == pytest.approx(before["mass"], rel=1e-9)
    for axis in ("momentum_x", "momentum_y"):
        assert after[axis] == pytest.approx(before[axis], abs=1e-4 * mass)

    pieces = [o for o in sim.objects() if o["id"] != center]
    x, y, xv, yv = (sum(p[k] for p in pieces) / len(pieces) for k in ("x", "y", "xv", "yv"))
    c, s = math.cos(body["tidal_angle"]), math.sin(body["tidal_angle"])
    length = radius * (1 + body["tidal_stretch"])
    width = radius / math.sqrt(1 + body["tidal_stretch"])
    places = []
    for p in pieces:
        along, across = (p["x"] - x) * c + (p["y"] - y) * s, (p["y"] - y) * c - (p["x"] - x) * s
        places.append((along, (p["xv"] - xv) * c + (p["yv"] - yv) * s))
        assert abs(along) + p["radius"] < 1.1 * length and abs(across) + p["radius"] < 1.1 * width, "inside the outline"
    places.sort()
    assert places[-1][0] - places[0][0] > length - pieces[0]["radius"], "from tip to tip"
    speeds = [v for _, v in places]
    assert speeds == sorted(speeds) and speeds[0] < 0 < speeds[-1], "drawn out towards both tips"


def test_torn_body_looks_no_wider(sim, tmp_path):
    """The glow of the pieces, which start on top of each other, must not add up to a bulge."""
    from PIL import Image
    hole, _ = just_before_breakup(sim, 2518, "BLACKHOLE", 120, closest=130, start=300, farthest=1200)

    def bright(name):
        others = [o for o in sim.objects() if o["id"] != hole]
        x, y = (sum(o[k] for o in others) / len(others) for k in ("x", "y"))
        sim.cmd(f"CAM TO {x} {y} 130 0")
        sim.flush()
        return sum(Image.open(sim.shot(tmp_path / name)).convert("L").histogram()[150:])

    before = bright("before.png")
    sim.step(1)
    assert sim.history("BREAKUP")
    assert bright("after.png") == pytest.approx(before, rel=0.2)


@pytest.mark.parametrize("mass, type, closest", [(40, "TERRESTRIAL", 95), (300, "GASGIANT", 150), (900, "STAR", 230)])
def test_light_passes_smoothly_to_the_pieces(sim, tmp_path, mass, type, closest):
    """Neither the glow around a torn body nor its colour jumps when it breaks up."""
    import numpy as np
    from PIL import Image
    hole, body = just_before_breakup(sim, 4000, "BLACKHOLE", mass, closest=closest, start=4 * closest, farthest=8 * closest)
    assert sim.object(body)["type"] == type
    width = 20 * sim.object(body)["radius"]

    def look(name):
        others = [o for o in sim.objects() if o["id"] != hole]
        x, y = (sum(o[k] * o["mass"] for o in others) / sum(o["mass"] for o in others) for k in ("x", "y"))
        sim.cmd(f"CAM TO {x} {y} {width} 0")
        sim.flush()
        pixels = np.asarray(Image.open(sim.shot(tmp_path / name)).convert("RGB")).astype(float)
        return pixels[60:660, 340:940].mean(), pixels[340:380, 620:660].mean((0, 1))

    looks = [look("before.png")]
    for i in range(6):
        sim.step(1)
        assert sim.history("BREAKUP")
        looks.append(look(f"after_{i}.png"))
    for (light, color), (next_light, next_color) in zip(looks, looks[1:]):
        assert next_light == pytest.approx(light, rel=0.12), [round(l, 1) for l, _ in looks]
        assert np.abs(next_color - color).max() < 12, [c.round() for _, c in looks]
    sim.step(150)
    assert sim.metrics()["effects"] == 0


@pytest.mark.parametrize("heavy, kind", [(4000, "BLACKHOLE"), (900, "NEUTRONSTAR MAGNETAR")])
def test_no_tides_without_gravity(sim, heavy, kind):
    """No stretching, heat, shedding or breakup, and what was stretched becomes round again."""
    sim.add(0, 0, 0, 0, heavy, kind)
    body = sim.add(60, 0, 0, 0, 40)
    sim.cmd("SET gravity 0")
    sim.cmd("SET heat 0")
    sim.flush()
    temp = sim.object(body)["temp"]
    sim.step(300)
    assert not sim.history() and sim.metrics()["particles"] == 0
    saved = next(b for b in sim.dump()["bodies"] if b["id"] == body)
    assert "tidal_stretch" not in saved
    assert (saved["mass"], saved["x"]) == (40, 60) and sim.object(body)["temp"] <= temp
    sim.cmd("SET gravity 1")
    sim.step(5)
    assert "BREAKUP" in kinds(sim)


def test_stretched_body_relaxes_when_gravity_is_switched_off(sim):
    hole = sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
    body = sim.add_orbiting(hole, 130, 40)
    sim.step(200)
    assert "SHEDDING" in kinds(sim)
    stretch = lambda: next(b for b in sim.dump()["bodies"] if b["id"] == body).get("tidal_stretch", 0)
    before, mass, count = stretch(), sim.object(body)["mass"], len(sim.history())
    assert before > 0.05
    sim.cmd("SET gravity 0")
    sim.step(100)
    assert stretch() == pytest.approx(before / math.e, rel=0.05)
    sim.step(1500)
    assert stretch() == 0 and sim.object(body)["mass"] == mass and len(sim.history()) == count


def test_pieces_are_drawn_out_into_a_ring(sim):
    left, widest = [], []
    for seed in (1, 2, 3):  # how many pieces merge or fall in is chance: 5 to 15 of them are left
        sim.reset(timestep=5, seed=seed)
        hole = sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
        sim.cmd(f"COMPOSE {sim.add_orbiting(hole, 110, 40)} Earth-like")
        sim.step(4000)
        assert kinds(sim)[0] == "BREAKUP"
        h = sim.object(hole)
        pieces = [o for o in sim.objects() if o["id"] != hole]
        angles = sorted(math.atan2(o["y"] - h["y"], o["x"] - h["x"]) for o in pieces)
        left.append(len(pieces))
        widest.append(max(b - a for a, b in zip(angles, angles[1:] + [angles[0] + 2 * math.pi])))
    assert sum(left) >= 18 and sorted(widest)[1] < math.pi, "all around the black hole"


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
            assert radii[0] < 1.25, "starts inside the stretched outline"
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
    (2518, "STAR", 120.5, 190, ("GASGIANT", "TERRESTRIAL")),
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
    star, planet = add_pass(sim, 2518, "STAR", 121, closest=185, start=230, farthest=900)
    sim.batch(["SET timestep 2", f"COMPOSE {planet} gas=100"])  # only gas, so that it is of the same mix all the time
    radius, sizes = sim.object(planet)["radius"], []
    for _ in range(6000):
        sim.step(1)
        now = sim.object(planet)
        assert 0.99 * radius < now["radius"] <= radius
        radius = now["radius"]
        sizes.append(radius / world_radius(now))
    assert kinds(sim) == ["SHEDDING"] and now["type"] == "TERRESTRIAL"
    assert sizes[0] == pytest.approx(5 / 3, rel=0.02) and sizes[-1] == pytest.approx(1, abs=0.001)


def test_former_gas_cloud_is_soon_small(sim):
    """A cloud that lost its gas to tides is as wide as a cloud only while it sheds.
    The heavy body is small, so that the cloud is out of reach of cloud feeding."""
    _, cloud = add_pass(sim, 1000, "NEUTRONSTAR", 4.9, closest=300, start=380, farthest=600)
    sim.batch(["SET timestep 5", f"COMPOSE {cloud} rock=53 iron=25 water=4 gas=18"])
    wide = sim.object(cloud)["radius"]
    sim.step_until(lambda s: s.history("SHEDDING"), limit=1000, chunk=2)
    mass = sim.object(cloud)["mass"]
    for _ in range(1500):
        sim.step(2)
        before, mass = mass, sim.object(cloud)["mass"]
        if mass == before:
            break
    assert mass == before, "the shedding ends"
    now = sim.object(cloud)
    assert "cloud" not in now["class_text"] and now["radius"] > 0.8 * wide, "no jump"
    sim.step(600 // 5)
    now = sim.object(cloud)
    assert now["mass"] == mass, "it sheds no more"
    assert now["radius"] == pytest.approx(world_radius(now), rel=0.1)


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
    planet = sim.add_orbiting(star, 190, 120.5)
    sim.batch(["SET timestep 5", f"COMPOSE {planet} gas=100"])
    sim.step(60)
    path = tmp_path / "scene.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    body = lambda: next(b for b in sim.dump()["bodies"] if b["id"] == planet)
    saved, radius = body(), sim.object(planet)["radius"]
    assert saved["tidal_stretch"] > 0.05 and saved["swelling"] == pytest.approx(5 / 3, rel=0.02)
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
    assert not set(keys) & set(body()) and sim.object(planet)["radius"] == pytest.approx(world_radius(sim.object(planet)), rel=1e-5)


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


@pytest.mark.parametrize("kind, closest, timestep", [("Earth-like", 62, 1), ("Ocean world", 62, 5), ("Greenhouse world", 66, 1)])
def test_air_goes_before_the_world_breaks(sim, kind, closest, timestep):
    sim.reset(timestep=timestep)
    _, planet = add_pass(sim, 1000, "STAR", 40, closest=closest, start=200, farthest=500)
    sim.cmd(f"COMPOSE {planet} {kind}")
    sim.flush()
    full = sim.object(planet)["atmosphere"]
    sim.step_until(lambda s: s.history("SHEDDING"), limit=1500, chunk=4)
    assert sim.object(planet)["atmosphere"] > 0.9 * full, "stretching alone takes none"
    sim.step(80 // timestep)
    assert not sim.history("BREAKUP")
    assert sim.object(planet)["atmosphere"] < 0.02 * full
    assert sim.object(planet)["mass"] > 38
    sim.step_until(lambda s: s.history("BREAKUP"), limit=1500, chunk=4)


def test_air_stays_outside_the_shedding_zone(sim):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 97, 40)  # stretched, sheds below 90
    sim.cmd(f"COMPOSE {planet} n2=78 rock=68 iron=32")
    sim.step(300)
    assert not sim.history("SHEDDING")
    assert sim.object(planet)["atmosphere"] > 75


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
            sim.add_orbiting(star, 170 + 5 * i, 120.2, angle=2.4 * i)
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


@pytest.mark.parametrize("seed, radius", [(4, 300), (1, 500), (2, 1000), (3, 1800)])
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
    assert near or star["type"] == "BROWNDWARF", "the habitable world has a moon"
    for heavy in (star, world):  # also moons too light to be torn start outside the zone
        limit = 4.5 * 2 * heavy["mass"] ** (1 / 3)
        assert all(math.hypot(o["x"] - heavy["x"], o["y"] - heavy["y"]) > limit for o in before.values() if o["mass"] < heavy["mass"])

    sim.cmd("SET timestep 10")
    sim.step(4000)  # many orbits of the moons
    assert not {"SHEDDING", "BREAKUP"} & set(kinds(sim))
    after = {o["id"]: o["mass"] for o in sim.objects()}
    for body in [star, world, *near]:
        assert after[body["id"]] >= body["mass"] * 0.999


# --- dust when max_particles is reached -----------------------------------------

LIMIT = 3000


def load_with_dust(sim, folder, dust, limit=LIMIT):
    """The present scene with this dust, given as (x, y, remove_at)."""
    scene = sim.dump()
    scene["particles"] = [{"x": x, "y": y, "xv": 0, "yv": 0, "size": 2, "temp": 1000, "remove_at": end, "ice": 0} for x, y, end in dust]
    scene["config"]["max_particles"] = limit
    path = folder / "scene.json"
    path.write_text(json.dumps(scene))
    sim.load(path)
    sim.cmd("SET gui 0")


def far_dust(count=LIMIT, end=70000):
    return [(20000 + i % 100 * 50, 20000 + i // 100 * 50, end + i) for i in range(count)]


def brown_dwarf_at_a_hole(sim):
    sim.reset(timestep=5, gui=0)
    return add_pass(sim, 1791, "BLACKHOLE", 400, closest=109, start=354, farthest=680)


def until_breakup(sim):
    """One step at a time. Returns the largest number of particles seen."""
    most = 0
    while not sim.history("BREAKUP"):
        sim.step(1)
        most = max(most, sim.metrics()["particles"])
    return most


def test_breakup_has_its_dust_at_the_limit(sim, tmp_path):
    hole, _ = brown_dwarf_at_a_hole(sim)
    load_with_dust(sim, tmp_path, far_dust())
    sim.cmd("CAM TO 0 0 1500 0")
    sim.flush()
    assert until_breakup(sim) <= LIMIT
    h = sim.object(hole)
    ends = [d["remove_at"] for d in sim.dump()["particles"] if math.hypot(d["x"] - h["x"], d["y"] - h["y"]) < 1000]
    assert len(ends) > 2000, "streams and debris"
    for _ in range(10):
        sim.step(20)
        assert sim.metrics()["particles"] <= LIMIT


def test_explosion_has_its_dust_at_the_limit(sim, tmp_path):
    sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add(60, 0, -0.5, 0, 90)
    sim.flush()
    load_with_dust(sim, tmp_path, far_dust())
    sim.step_until(lambda s: s.history("COLLISION"), limit=500, chunk=1)
    dust = sim.dump()["particles"]
    assert len(dust) <= LIMIT and sum(d["x"] < 1000 for d in dust) > 50


def ends(sim):
    return {round(d["remove_at"]) for d in sim.dump()["particles"]}


def test_dust_out_of_sight_goes_first(sim, tmp_path):
    """Rings and belts, which are made to last, stay too."""
    brown_dwarf_at_a_hole(sim)
    belt = [(-20000 - i, 0, 1000000 + i) for i in range(1000)]
    seen = [(-1800 + i % 100 * 8, -900 + i // 100 * 8, 60000 + i) for i in range(500)]
    load_with_dust(sim, tmp_path, belt + seen + far_dust(4500), limit=6000)
    sim.cmd("CAM TO 0 0 4000 0")
    sim.flush()
    assert until_breakup(sim) <= 6000
    left = ends(sim)
    assert {end for _, _, end in belt + seen} <= left
    assert len({end for _, _, end in far_dust(4500)} - left) > 2000


def test_a_breakup_takes_little_of_the_dust_in_sight(sim, tmp_path):
    brown_dwarf_at_a_hole(sim)
    seen = [(-1800 + i % 100 * 8, -900 + i // 100 * 8, 60000 + i) for i in range(LIMIT)]
    load_with_dust(sim, tmp_path, seen)
    sim.cmd("CAM TO 0 0 4000 0")
    sim.flush()
    start = int(sim.cmd("STATE").split()[3])
    until_breakup(sim)
    updates = sim.history("BREAKUP")[0]["iteration"] - start
    sim.load(tmp_path / "scene.json")
    sim.cmd("CAM TO 0 0 4000 0")
    sim.flush()
    sim.step(updates - 10)
    while not sim.history("BREAKUP"):
        before = ends(sim)
        sim.step(1)
        gone = before - ends(sim)
        assert len(gone) <= 0.1 * LIMIT + 5, "at a time (a few are swallowed)"
    assert len(gone) > 100, "but it has its dust"


def test_the_particle_limit_does_not_change_the_bodies(sim):
    def run(limit):
        sim.reset(seed=5, timestep=5, max_particles=limit)
        add_pass(sim, 1791, "BLACKHOLE", 400, closest=109, start=354, farthest=680)
        sim.add(-700, 0, 0.5, 0, 90)
        sim.add(-600, 0, 0, 0, 200)
        sim.step(800)
        assert {"SHEDDING", "BREAKUP", "COLLISION"} <= set(kinds(sim))
        assert sim.metrics()["particles"] <= limit
        bodies = sim.dump()["bodies"]
        for body in bodies:
            for key in ("id", "name", "civ_id"):
                body.pop(key)
        return bodies
    assert run(0) == run(300) == run(10000)


# --- light of torn stars ----------------------------------------------------------

def test_torn_star_shines_and_then_fades(sim, tmp_path):
    from PIL import Image
    hole, _ = brown_dwarf_at_a_hole(sim)
    until_breakup(sim)
    updates = sim.history("BREAKUP")[0]["iteration"]

    def light():
        """Around the pieces, not of them: the darker half of the picture."""
        pieces = [o for o in sim.objects() if o["id"] != hole]
        x, y = (sum(o[k] for o in pieces) / len(pieces) for k in ("x", "y"))
        sim.cmd(f"CAM TO {x} {y} 400 0")
        sim.flush()
        pixels = sorted(Image.open(sim.shot(tmp_path / "light.png")).convert("L").resize((160, 90)).getdata())
        return sum(pixels[len(pixels) // 2:len(pixels) * 3 // 4]) / (len(pixels) // 4)

    hole, _ = brown_dwarf_at_a_hole(sim)
    sim.step(updates - 1)
    before = light()
    sim.step(1)
    assert light() < 2.5 * before + 10, "no flash"
    sim.step(30)
    assert light() > 1.5 * before, "hot matter is laid open"
    temps = [o["temp"] for o in sim.objects() if o["id"] != hole]
    assert max(temps) < 5500, "only seen, the pieces are as hot as before"
    sim.step(1500)
    assert light() < before


def test_inner_heat_of_dust_is_only_for_stars_and_is_saved(sim, tmp_path):
    def inner():
        return [d.get("inner_heat", 0) for d in sim.dump()["particles"]]
    brown_dwarf_at_a_hole(sim)
    until_breakup(sim)
    first = inner()
    assert sum(h > 2000 for h in first) > 1000
    sim.cmd(f"DUMP {(tmp_path / 'saved.json').as_posix()}")
    sim.load(tmp_path / "saved.json")
    assert sorted(inner()) == pytest.approx(sorted(first))
    sim.step(1000)
    assert max(inner()) < 0.15 * max(first), "cools"

    sim.reset(timestep=5)
    add_pass(sim, 1000, "STAR", 40, closest=62, start=200, farthest=500)
    until_breakup(sim)
    assert max(inner()) == 0, "a planet"
