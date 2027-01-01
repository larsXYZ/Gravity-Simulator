"""What gets into save files and options.json, and that nothing on disk is lost."""
import json
import msvcrt
import os
import tempfile
from contextlib import contextmanager
from pathlib import Path

import pytest


@pytest.fixture
def folder(game):
    """Of this hidden game: savestate.json, options.json and scenarios/."""
    path = Path(game.cmd("SCENARIO FOLDER")).parent
    assert Path(tempfile.gettempdir()).resolve() in path.resolve().parents, "never the user's own folder"
    yield path
    for file in (path / "scenarios").glob("*"):
        file.unlink()


def masses(save):
    return sorted(body["mass"] for body in save["bodies"])


def read(path):
    return json.loads(path.read_text(encoding="utf8"))


def click(sim, tool, x, y):
    sim.ui_set("tools", tool)
    sim.click(*sim.world_to_window(x, y))
    sim.flush()


def save_all_ways(sim, folder, tmp_path):
    """With DUMP to a reply and to a file, F5 and as a scenario."""
    sim.cmd(f"DUMP {(tmp_path / 'dump.json').as_posix()}")
    sim.press_key("F5")
    sim.cmd("SCENARIO SAVE REPLACE saved")
    return [sim.dump(), *map(read, (tmp_path / "dump.json", folder / "savestate.json", folder / "scenarios" / "saved.json"))]


# --- bodies that are gone -----------------------------------------------------

def test_removed_while_paused_stays_removed(sim, folder, tmp_path):
    sim.add(0, 0, 0, 0, 30)
    sim.add(200, 0, 0, 0, 50)
    sim.flush()
    click(sim, "Remove object (D)", 0, 0)
    for save in save_all_ways(sim, folder, tmp_path):
        assert masses(save) == [50]
    sim.press_key("F7")
    assert [o["mass"] for o in sim.objects()] == [50]


def test_exploded_while_paused_leaves_its_pieces(sim, folder, tmp_path):
    body = sim.add(0, 0, 0, 0, 100)
    sim.flush()
    click(sim, "Explode object (C)", 0, 0)
    for save in save_all_ways(sim, folder, tmp_path):
        assert len(save["bodies"]) == 25 and body not in [b["id"] for b in save["bodies"]]
        assert sum(masses(save)) == pytest.approx(100)


def test_new_bodies_are_saved_at_once(sim):
    """They join the others in the next frame; a save before that has them too."""
    reply = sim.ask("ADD 0 0 0 0 30\nDUMP").split("\n", 1)[1]
    assert masses(json.loads(reply)) == [30]


def test_a_scenario_of_removed_bodies_only_is_empty(sim, folder):
    body = sim.add(0, 0, 0, 0, 30)
    sim.flush()
    assert sim.ask(f"REMOVE {body}\nSCENARIO SAVE nothing").split("\n")[1] == "ERR space is empty"
    assert not (folder / "scenarios" / "nothing.json").exists()


def test_a_scenario_does_not_select_a_removed_body(sim, folder):
    sim.add(200, 0, 0, 0, 50)
    body = sim.add(0, 0, 0, 0, 30)
    sim.flush()
    sim.select(body)
    assert sim.ask(f"SCENARIO SAVE before\nREMOVE {body}\nSCENARIO SAVE after").split("\n") == ["OK"] * 3
    before, after = (read(folder / "scenarios" / f"{name}.json") for name in ("before", "after"))
    assert before["scenario"]["select"] == body
    assert "select" not in after["scenario"] and masses(after) == [50]


# --- names --------------------------------------------------------------------

NAMES = ["Rock [2]", "a}b", "]", "}", "{[", 'say "]}" twice', "back\\", '\\"]', "bodies", "particles", "config", '"particles":[']


def test_any_name_can_be_saved(sim, tmp_path):
    path = tmp_path / "named.json"
    body = dict(y=0, xv=0, yv=0, mass=5, type="TERRESTRIAL", temp=300)
    bodies = [dict(body, x=100 * i, id=i, name=name) for i, name in enumerate(NAMES)]
    bodies.append(dict(body, x=-500, id=99, name="last", life_level=5, civ_name="the ]", civ_desc='sad } "slugs"'))
    dust = [dict(x=9000, y=0, xv=0, yv=0, size=1, temp=300)]
    path.write_text(json.dumps(dict(bodies=bodies, particles=dust)))
    for _ in range(2):  # written by hand, then by the game
        sim.load(path)
        saved = sim.dump()
        assert [(b["id"], b["name"]) for b in saved["bodies"]] == [(b["id"], b["name"]) for b in bodies]
        assert (saved["bodies"][-1]["civ_name"], saved["bodies"][-1]["civ_desc"]) == ("the ]", 'sad } "slugs"')
        assert len(saved["particles"]) == 1
        sim.cmd(f"DUMP {path.as_posix()}")


def test_a_name_from_the_editor_survives_f5(sim, folder):
    body = sim.add(0, 0, 0, 0, 30)
    sim.add(300, 0, 0, 0, 50)
    sim.flush()
    sim.select(body)
    sim.ui_click("edit_button")
    sim.ui_set("edit_name", "Rock [2] }")
    sim.flush()
    assert sim.object(body)["name"] == "Rock [2] }"
    sim.press_key("F5")
    sim.cmd("RESET")
    sim.press_key("F7")
    assert {o["name"]: o["mass"] for o in sim.objects()}.get("Rock [2] }") == 30 and len(sim.objects()) == 2


# --- a save that fails --------------------------------------------------------

@contextmanager
def no_room(path):
    """Writing beyond the first bytes of this file fails, as on a full disk."""
    with open(path, "rb+") as file:
        file.seek(200)
        msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1_000_000)
        try:
            yield
        finally:
            file.seek(200)
            msvcrt.locking(file.fileno(), msvcrt.LK_UNLCK, 1_000_000)


def test_a_failed_f5_keeps_the_old_save(game, folder):
    game.reset()
    game.add(0, 0, 0, 0, 5)
    game.flush()
    game.press_key("F5")
    save = folder / "savestate.json"
    old = save.read_bytes()
    around = set(folder.iterdir())
    game.add(100, 0, 0, 0, 6)
    game.flush()
    with no_room(save):
        game.press_key("F5")
        assert game.ui()["save_message"]["text"] == "Save failed"
    assert save.read_bytes() == old
    assert set(folder.iterdir()) == around, "nothing left behind"
    game.press_key("F5")
    assert game.ui()["save_message"]["text"] == "State saved" and masses(read(save)) == [5, 6]


def test_failed_options_keep_the_old_ones(game, folder):
    game.reset()
    options = folder / "options.json"
    game.cmd("SET max_particles 1234")
    old = options.read_bytes()
    around = set(folder.iterdir())
    with no_room(options):
        game.cmd("SET max_particles 4321")
        assert any("Could not save options" in e for e in game.errors())
    assert options.read_bytes() == old
    assert set(folder.iterdir()) == around
    game.cmd("SET max_particles 4322")
    assert read(options)["max_particles"] == 4322


# --- the ship -----------------------------------------------------------------

@pytest.mark.parametrize("busy", ["landed", "tug", "grapple"])
def test_loading_frees_the_ship_from_the_old_scene(sim, tmp_path, busy):
    """The body with the same id in the new scene is another one."""
    path = tmp_path / "other.json"
    sim.cmd("SET gravity 0")
    body = sim.add(0, 0, 0, 0, 10)
    sim.flush()
    click(sim, "Spawn ship (S)", *((1, 0) if busy == "landed" else (-100, 0)))  # it looks to the right
    sim.move(*sim.world_to_window(0, 300))
    if busy != "landed":
        while "Grapple" not in sim.ui_get("ship_tool"):
            sim.press_key("RCTRL")
        with sim.hold_key("SPACE"):
            sim.step(1)
    sim.step({"landed": 1, "tug": 60, "grapple": 1}[busy])
    # In the way of the hook, or else far to the side
    place = dict(x=-60, y=0) if busy == "grapple" else dict(x=-100, y=350)
    path.write_text(json.dumps(dict(config=dict(gravity_enabled=0), bodies=[dict(place, xv=0, yv=0, mass=10, type="ROCKY", id=body)])))
    sim.cmd("CAM FOLLOW SHIP 0 0")
    before = [float(v) for v in sim.cmd("CAM").split()[:2]]
    sim.load(path)
    sim.step(200)
    sim.cmd("CAM FOLLOW SHIP 0 0")
    after = [float(v) for v in sim.cmd("CAM").split()[:2]]
    assert after == pytest.approx(before, abs=1), "the ship stays where it was"
    [o] = sim.objects()
    assert (o["x"], o["y"]) == pytest.approx((place["x"], place["y"]), abs=0.01), "and does not pull"
