"""What impacts on worlds throw up. It is only seen: the bodies play out the same with and without it."""
import json
import math

from sim import G


def impact(sim, mass=1.2, speed=0.3, aim=0.0, max_particles=10000, target=24, type=""):
    """A body comes from the left, at the height aim (in radii of the other one), and hits. Returns the survivor and its dust,
    with x, y, xv, yv compared with it, right after the impact."""
    sim.reset(heat=0, fuel_burn=0, max_particles=max_particles, seed=3)
    big = sim.add(0, 0, 0.1, -0.05, target, type)
    sim.flush()
    radius = sim.object(big)["radius"]
    sim.add(-1.6 * radius, aim * radius, 0.1 + speed, -0.05, mass)
    sim.step_until(lambda s: s.history("COLLISION"), 1000, chunk=1)
    body, dust = sim.object(big), sim.dump()["particles"]
    for d in dust:
        for key in ("x", "y", "xv", "yv"):
            d[key] -= body[key]
    return body, dust


def test_a_harder_hit_throws_up_more(sim):
    puff, slow, fast, most = (len(impact(sim, *hit)[1]) for hit in ((0.008, 0.2), (1.2, 0.1), (1.2, 0.25), (12, 1.0)))
    assert 0 < puff < 60 < slow < 0.75 * fast, (puff, slow, fast)
    assert 1000 < fast < 2500, fast
    assert 2000 <= most < 2600, "one impact has a limit"


def test_it_is_a_fan_away_from_the_surface(sim):
    body, dust = impact(sim)
    fan = [d for d in dust if d["size"] < 1.9]  # the cloud of the small body itself has size 2
    assert len(fan) > 1000
    for d in fan:
        assert math.hypot(d["x"], d["y"]) > body["radius"], "started inside"
        assert d["x"] * d["xv"] + d["y"] * d["yv"] > 0, "flies into the ground"
        assert d["x"] < 0, "on the side of the impact"
    escape = math.sqrt(2 * G * body["mass"] / body["radius"])
    speeds = sorted(math.hypot(d["xv"], d["yv"]) / escape for d in fan)
    assert speeds[len(fan) // 10] < 0.4 and 1.0 < speeds[-1] < 2.1, "most falls back, some escapes"
    assert abs(sum(d["yv"] for d in fan)) < 0.1 * abs(sum(d["xv"] for d in fan)), "straight down: an even fan"


def test_part_of_it_falls_back(sim):
    dust = len(impact(sim)[1])
    sim.step(400)
    assert 0.05 * dust < sim.metrics()["particles"] < 0.6 * dust


def test_a_grazing_hit_throws_it_forwards(sim):
    def forwards(aim):
        """How far the middle of the fan leans from straight up towards where the small one was going."""
        _, dust = impact(sim, aim=aim)
        fan = [d for d in dust if d["size"] < 1.9]
        x, y, xv, yv = (sum(d[key] for d in fan) for key in ("x", "y", "xv", "yv"))
        return (x * yv - y * xv) / (math.hypot(x, y) * math.hypot(xv, yv))
    assert abs(forwards(0)) < 0.05
    assert forwards(1.0) < -0.1 and forwards(-1.0) > 0.1


def test_stars_swallow_it(sim):
    assert len(impact(sim, target=1000, type="STAR")[1]) < 100


def test_a_body_on_top_of_another(sim):
    """No direction to throw anything: the dust must still have places that are numbers."""
    sim.reset(heat=0)
    for mass in (24, 2):
        sim.add(0, 0, 0.3 if mass == 2 else 0, 0, mass)
    sim.step(1)
    dust = sim.dump()["particles"]
    assert len(sim.objects()) == 1 and len(dust) > 500
    assert all(5 < math.hypot(d["x"], d["y"]) < 50 for d in dust)


def test_it_keeps_to_max_particles(sim):
    assert len(impact(sim, mass=12, speed=1.0, max_particles=300)[1]) <= 300
    assert impact(sim, max_particles=0)[1] == []


def test_bodies_do_not_change_with_the_dust(sim, tmp_path):
    """Impacts, then a star that explodes: its remnant and pieces are drawn at random."""
    scene = [{"x": i * 400, "y": 0, "xv": 0, "yv": 0, "mass": 40, "type": "TERRESTRIAL", "temp": 280} for i in range(6)]
    scene += [{"x": i * 400 - 40, "y": 5, "xv": 0.3, "yv": 0, "mass": 2, "type": "ROCKY", "temp": 200} for i in range(6)]
    scene.append({"x": 0, "y": 6000, "xv": 0, "yv": 0, "mass": 1000, "type": "STAR", "temp": 15000, "fuel": 1})
    for id, body in enumerate(scene):
        body["id"] = id
    path = tmp_path / "scene.json"
    path.write_text(json.dumps({"bodies": scene, "particles": []}))

    def run(max_particles):
        sim.reset(seed=5)
        sim.load(path)
        sim.batch([f"SET max_particles {max_particles}", "SET fuel_burn 0", "SET timestep 5", "SEED 5"])
        sim.step(100)
        impacts, dust = len(sim.history("COLLISION")), sim.metrics()["particles"]
        sim.cmd("SET fuel_burn 10")
        sim.step(20)
        assert impacts == 6 and sim.history("STAR_DEATH")
        return [{k: v for k, v in b.items() if k != "id"} for b in sim.dump()["bodies"]], dust  # ids go on counting

    (with_dust, much), (without, none) = run(10000), run(0)
    assert much > 1000 and none == 0
    assert len(without) > 50 and with_dust == without
