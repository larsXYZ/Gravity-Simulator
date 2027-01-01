"""What bodies are made of: nothing is lost when they collide, are torn or explode, and it changes nothing else."""
import json
import math

import pytest

from sim import ROOT, Sim
from test_repeatable import disk, state

EARTH = "rock=65 iron=30 water=5"


def ingredients(sim):
    sim.flush()
    metrics = sim.metrics()
    assert sum(metrics["ingredients"].values()) + metrics["remnants"] == pytest.approx(metrics["mass"], rel=1e-6)
    return metrics["ingredients"]


def check_same(before, after, rel=1e-6):
    """Near a star water and isotopes turn into rock, and methane into carbon (soot): counted together."""
    for parts in (("rock", "water", "isotopes"), ("carbon", "methane"), ("iron",), ("gas",), ("gold",), ("gems",), ("sulphur",)):
        assert sum(after[p] for p in parts) == pytest.approx(sum(before[p] for p in parts), rel=rel, abs=1e-6), parts


def compose(sim, body, made_of):
    return sim.cmd(f"COMPOSE {body} {made_of}")[3:]


# --- nothing is lost ----------------------------------------------------------

def test_collision_mixes(sim):
    big, small = sim.add(0, 0, 0, 0, 30), sim.add(8, 0, 0, 0, 10)
    compose(sim, big, EARTH + " n2=100 co2=0")
    compose(sim, small, "water=60 gold=40 co2=80")
    before = ingredients(sim)
    sim.step(5)
    [merged] = sim.objects()
    assert merged["id"] == big
    check_same(before, ingredients(sim))
    assert merged["made_of"]["gold"] == pytest.approx(0.1)
    assert merged["made_of"]["water"] == pytest.approx((0.05 * 30 + 0.6 * 10) / 40)
    # Some of the air is blown away, some comes with the other body and its ice.
    assert 30 < merged["air"]["n2"] < 100 and merged["air"]["co2"] > 20


def test_shedding_takes_the_outer_layers(sim):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 78, 40)
    compose(sim, planet, "gas=20 water=20 rock=40 iron=20")
    before = ingredients(sim)
    sim.step(300)
    check_same(before, ingredients(sim))
    shed = sim.object(planet)
    assert shed["mass"] < 39
    assert shed["made_of"]["gas"] < 0.2 and shed["made_of"]["rock"] > 0.4
    sim.cmd("SET timestep 5")
    sim.step(1500)
    check_same(before, ingredients(sim))
    core = sim.object(planet)
    assert core["mass"] < 10 and max(core["made_of"]["gas"], core["made_of"]["water"]) < 1e-9
    assert core["made_of"]["rock"] >= 2 * core["made_of"]["iron"]  # and the water that the star has dried


def test_breakup_makes_different_pieces(sim):
    sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add(65, 0, 0, 0.3, 40)
    compose(sim, planet, EARTH)
    before = ingredients(sim)
    sim.step(5)
    assert sim.history("BREAKUP")
    check_same(before, ingredients(sim))
    iron = [o["made_of"]["iron"] for o in sim.objects() if o["type"] == "ROCKY"]
    assert len(iron) > 5 and max(iron) > 0.6 and min(iron) < 0.2


def test_exploded_world_leaves_all_it_was_made_of(sim):
    planet = sim.add(0, 0, 0, 0, 40)
    compose(sim, planet, "carbon=85 rock=10 iron=5")
    before = ingredients(sim)
    sim.cmd("CAM TO 0 0 200 0")
    sim.ui_set("tools", "Explode object (C)")
    sim.click(*sim.world_to_window(0, 0))
    sim.step(1)
    pieces = sim.objects()
    assert len(pieces) == 10
    check_same(before, ingredients(sim))
    assert all(o["made_of"]["carbon"] == pytest.approx(0.85) for o in pieces)


def test_dead_star_leaves_ash_and_a_remnant_without_ingredients(sim):
    sim.add(0, 0, 0, 0, 1000, "STAR")
    assert ingredients(sim)["gas"] == 1000
    sim.batch(["SET fuel_burn 1000", "SET timestep 5"])
    sim.step_until(lambda s: s.history("STAR_DEATH"), limit=10000, chunk=5)
    sim.step(1)
    after = ingredients(sim)
    metrics = sim.metrics()
    assert after["gas"] == 0 and metrics["remnants"] == pytest.approx(600)
    assert [after[p] / 400 for p in ("rock", "iron", "water", "carbon")] == pytest.approx([.45, .30, .10, .145], abs=0.06)
    assert metrics["mass"] == pytest.approx(1000)


def test_remnant_swallows_ingredients(sim):
    sim.add(0, 0, 0, 0, 1000, "WHITEDWARF")
    sim.add(5, 0, 0, 0, 3)
    sim.step(3)
    [dwarf] = sim.objects()
    assert dwarf["class"] == "" and sum(dwarf["made_of"].values()) == 0
    assert sim.ask(f"COMPOSE {dwarf['id']} Gold world").startswith("ERR")


def test_editing_the_mass_keeps_the_shares(sim):
    body = sim.add(0, 0, 0, 0, 30)
    sim.flush()
    compose(sim, body, EARTH)
    before = sim.object(body)["made_of"]
    sim.cmd("CAM TO 0 0 300 0")
    sim.select(body)
    sim.ui_click("edit_button")
    sim.ui_set("edit_mass", 120)
    after = sim.object(body)
    assert (after["mass"], after["made_of"], after["class"]) == (120, pytest.approx(before, abs=1e-6), "Mega-Earth")


# --- commands, save files, history --------------------------------------------

def test_compose(sim):
    body = sim.add(0, 0, 0, 0, 30)
    assert compose(sim, body, "diamond WORLD") == "Diamond world"
    diamond = sim.object(body)
    assert diamond["super_rare"] and len(diamond["class_text"]) > 20
    assert compose(sim, body, "iron=3 rock=1") == "Iron world"
    iron = sim.object(body)
    assert iron["made_of"]["iron"] == 0.75 and iron["air"] == diamond["air"] and not iron["super_rare"]
    for wrong in ("", "cheese=5", "rock", "rock=-1", "rock=x", "rock=0", "Cheese world", "life_moon=1"):
        assert sim.ask(f"COMPOSE {body} {wrong}").startswith("ERR"), wrong
    assert sim.ask("COMPOSE 999999 Gold world").startswith("ERR")
    compose(sim, body, "n2=70 o2=20 core=5000 luck=0.9 life_ocean=2 life_land=1.5")
    now = sim.object(body)
    assert now["made_of"] == iron["made_of"] and (now["air"]["n2"], now["air"]["co2"], now["atmosphere"], now["core"], now["luck"]) == (70, 0, 90, 5000, 0.9)
    assert now["life"] == {"ground": 0, "ocean": 2, "under_ice": 0, "land": 1.5, "atmosphere": 0}
    compose(sim, body, "Iron world")
    compose(sim, body, "n2=5 core=5000 luck=0.5 life_ocean=0")
    iron = sim.object(body)
    assert sim.object(body) == iron


def test_save_and_load(sim, tmp_path):
    ocean = sim.add(0, 0, 0, 0, 30)
    sim.cmd("SET heat 0")
    compose(sim, ocean, "Ocean world")
    compose(sim, ocean, "life_ocean=1.5 core=4000")
    sim.add(500, 0, 0, 0, 1000)
    sim.add(1000, 0, 0, 0, 250)
    sim.flush()
    before = sim.dump()["bodies"]
    path = tmp_path / "save.json"
    sim.cmd(f"DUMP {path.as_posix()}")
    sim.load(path)
    assert sim.dump()["bodies"] == before
    # Near a temperature limit the class depends on what it was.
    save = json.loads(path.read_text())
    save["bodies"][0].update({"temp": 268, "class": "Ocean world"})
    save["bodies"][1].update({"temp": 268, "class": "Ice world", "type": "TERRESTRIAL", "mass": 20,
                              **{k: v for k, v in save["bodies"][0].items() if k.startswith("made_")}})
    path.write_text(json.dumps(save))
    sim.load(path)
    assert [o["class"] for o in sim.objects()][:2] == ["Ocean world", "Ice world"]
    # Written by hand: any total, and only what there is.
    path.write_text('{"bodies": [{"x": 0, "y": 0, "xv": 0, "yv": 0, "mass": 5, "type": "ROCKY", "made_iron": 60, "made_rock": 20}]}')
    sim.load(path)
    [body] = sim.objects()
    assert body["made_of"]["iron"] == pytest.approx(0.75, abs=0.04) and body["class"] == "Iron world"


OLD_FILES = [p for folder in ("scenarios", "trailer/trailer1.4/scenes", "resources/scenarios") for p in sorted((ROOT / folder).glob("*.json"))
             if '"made_' not in p.read_text(encoding="utf8")]


def test_old_files_get_the_same_ordinary_worlds_on_every_load(sim):
    assert len(OLD_FILES) > 30
    for path in OLD_FILES:
        sim.load(path)
        first = sim.objects()
        sim.cmd("SEED 77")
        sim.load(path)
        made = [(o["id"], o["class"], o["made_of"], o.get("air"), o.get("core"), o.get("life"), o.get("luck")) for o in first]
        assert [(o["id"], o["class"], o["made_of"], o.get("air"), o.get("core"), o.get("life"), o.get("luck")) for o in sim.objects()] == made, path.name
        for o in first:
            assert not o["super_rare"], path.name
            world = o["type"] in ("ROCKY", "TERRESTRIAL", "GASGIANT")
            assert bool(o["class"]) == world
            if o["type"] == "TERRESTRIAL" and 270 < o["temp"] < 350 and o["starlight"]:
                assert o["class"] in ("Earth-like", "Super-Earth"), path.name


def test_sol_keeps_its_kinds(sim):
    """Half an hour of play at the scenario's speed. The orbits are watched by tools/make_solar_system.py --check."""
    sim.load("resources/scenarios/sol.json")
    sim.batch(["SET max_particles 0", "SET timestep 30"])
    expected = {"Sun": "", "Mercury": "Iron world", "Venus": "Greenhouse world", "Earth": "Earth-like", "Moon": "Rock world",
                "Mars": "Desert world", "Jupiter": "Jupiter-like", "Saturn": "Jupiter-like", "Uranus": "Neptune-like", "Neptune": "Neptune-like"}

    def bodies():
        found = {o["name"]: o for o in sim.objects()}
        assert {name: o["class"] for name, o in found.items()} == expected
        return found

    earth = bodies()["Earth"]
    assert earth["life_level"] == 1 and earth["life"]["land"] == 0
    sim.step(5 * 3600)
    earth = bodies()["Earth"]
    assert earth["life"]["land"] > 2 and earth["life_level"] >= 4 and 280 < earth["temp"] < 310, earth
    sim.cmd("SET timestep 100")  # the other 25 minutes with longer steps
    for _ in range(3):
        sim.step(9000)
        found = bodies()
        assert found["Earth"]["life"]["land"] > 2 and 280 < found["Earth"]["temp"] < 315, found["Earth"]
        assert found["Mercury"]["atmosphere"] == found["Moon"]["atmosphere"] == 0
        assert found["Venus"]["atmosphere"] > 200 and 0.3 < found["Mars"]["atmosphere"] < 5 and found["Mars"]["temp"] < 200
        assert all(max(o["life"].values()) == 0 for name, o in found.items() if name not in ("Sun", "Earth"))


def test_rare_worlds_are_in_the_history(sim):
    desert, gold = sim.add(0, 0, 0, 0, 30), sim.add(500, 0, 0, 0, 5)
    compose(sim, desert, "Desert world")
    compose(sim, gold, "Gold world")
    sim.step(3)
    [event] = sim.history("RARE_WORLD")
    assert (event["id"], event["type"], event["mass"], event["other"]) == (gold, "Gold world", 5, -1)
    assert not sim.history("RARE_LOST")
    sim.cmd(f"REMOVE {gold}")
    sim.step(2)
    [event] = sim.history("RARE_LOST")
    assert (event["id"], event["type"]) == (gold, "Gold world")
    # Lost by mixing, although the body itself is still there.
    gold = sim.add(0, 200, 0, 0, 20)
    compose(sim, gold, "Gold world")
    sim.flush()
    sim.step(1)
    ice = sim.add(3, 200, 0, 0, 19)
    compose(sim, ice, "Ice world")
    sim.step(3)
    assert sim.history("RARE_LOST")[-1]["id"] == gold and not sim.object(gold)["super_rare"]


# --- chance, and the simulation itself ------------------------------------------

def test_same_seed_same_worlds_with_one_thread(sim):
    def run(game, seed):
        game.reset(seed=seed)
        disk(game)
        game.step(300)
        return state(game)
    with Sim() as fresh, Sim(threads=1) as other:  # dust also depends on how much there was before RESET
        first = run(fresh, 5)
        assert run(other, 5) == first
    assert len({b["class"] for b in first[0]}) > 3
    assert run(sim, 5)[0] == first[0]
    classes = [b["class"] for b in first[0]]
    assert [b["class"] for b in run(sim, 6)[0]] != classes


def test_only_the_size_changes_how_bodies_move(sim):
    """The same scene with other ingredients of the same density: the same orbits, collisions, breakups and masses."""
    def run(made_of):
        sim.reset(seed=9, timestep=10, fuel_burn=25, max_particles=200)
        disk(sim, 20)
        sim.add(620, 0, 0, 0.1, 30)
        sim.add(65, 0, 0, 0.3, 40)
        sim.flush()
        sim.batch([f"COMPOSE {i} {made_of}" for i in sim.cmd("LIST").split()])
        sim.step(600)
        assert {"COLLISION", "BREAKUP"} <= {e["kind"] for e in sim.history()}
        return [tuple(b[k] for k in ("x", "y", "xv", "yv", "mass", "type", "fuel", "age")) for b in sim.dump()["bodies"]]
    first = run("rock=100")
    assert run("gems=100 co2=100") == first
    assert run("Gold world") != first


def test_shares_always_add_up(sim):
    sim.reset(seed=3)
    disk(sim, 100)
    sim.step(1000)
    for o in sim.objects():
        total = sum(o["made_of"].values())
        assert math.isclose(total, 1, rel_tol=1e-9), o
        assert min(o["made_of"].values()) >= 0
