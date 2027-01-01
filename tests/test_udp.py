"""The command interface itself, and that test games leave the user alone."""
import ctypes
import json
import os
import shutil
import socket
import subprocess
import sys
import time
from pathlib import Path

import pytest

from sim import ROOT, Sim, find_exe


def test_save_and_load_round_trip(sim, tmp_path):
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.add_orbiting(star, 300, 30)
    sim.step(200)
    path = (tmp_path / "scene.json").as_posix()
    sim.cmd(f"DUMP {path}")
    before = sim.dump()
    sim.cmd("RESET")
    assert sim.metrics()["bodies"] == 0
    sim.load(path)
    assert sim.dump()["bodies"] == before["bodies"]


@pytest.mark.parametrize("text", ["", "{}", '{"bodies":[', '{"bodies":[{"x":1}]}', '{"bodies":[{"x":0,"y":0,"xv":0,"yv":0,"mass":-5,"type":"ROCKY"}]}',
                                  '{"bodies":[{"x":0,"y":0,"xv":0,"yv":0,"mass":5,"type":"CHEESE"}]}'])
def test_broken_save_is_refused_and_keeps_the_scene(game, tmp_path, text):
    game.reset()
    game.add(0, 0, 0, 0, 5)
    game.flush()
    (tmp_path / "bad.json").write_text(text)
    assert game.ask(f"LOAD {(tmp_path / 'bad.json').as_posix()}").startswith("ERR")
    assert game.metrics()["bodies"] == 1


def test_large_replies_arrive(sim):
    sim.batch([f"ADD {i % 25 * 200} {i // 25 * 200} 0 0 1" for i in range(400)])
    assert len(sim.dump()["bodies"]) == 400
    assert len(sim.objects()) == 400


def test_batch_answers_in_order(sim):
    assert sim.ask("PING\nCOUNT\nNONSENSE\nGET timestep").split("\n") == ["PONG", "0", "ERR unknown command", "1"]


def test_wrong_commands_are_errors(sim):
    for command in ("NOPE", "ADD 1 2", "ADD 0 0 0 0 5 CHEESE", "OBJECT 999999", "OBJECT x", "STEP 0", "STEP x",
                    "SET nonsense 1", "SET viz_density 101", "SHOT", "SHOT a.png\nPING"):
        assert "ERR" in sim.ask(command), command


def test_replies_are_quick_while_paused(sim):
    start = time.perf_counter()
    for _ in range(50):
        sim.cmd("PING")
    assert (time.perf_counter() - start) / 50 < 0.05


def test_two_games_side_by_side(sim):
    sim.add(0, 0, 0, 0, 5)
    sim.flush()
    with Sim() as other:
        assert other.port != sim.port
        assert (sim.metrics()["bodies"], other.metrics()["bodies"]) == (1, 0)


def test_user_is_left_alone(sim):
    options = Path(os.environ["APPDATA"]) / "Gravity-Simulator" / "options.json"
    before = options.read_bytes() if options.exists() else None
    sim.cmd("SET layer_trails 1")
    sim.cmd("SET layer_trails 0")
    assert (options.read_bytes() if options.exists() else None) == before

    user32 = ctypes.windll.user32
    pid = ctypes.c_ulong()
    user32.GetWindowThreadProcessId(user32.GetForegroundWindow(), ctypes.byref(pid))
    assert pid.value != sim.process.pid, "the test game took focus"
    visible = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
    def look(window, _):
        owner = ctypes.c_ulong()
        user32.GetWindowThreadProcessId(ctypes.c_void_p(window), ctypes.byref(owner))
        if owner.value == sim.process.pid and user32.IsWindowVisible(ctypes.c_void_p(window)):
            visible.append(window)
        return True
    user32.EnumWindows(look, 0)
    assert not visible, "the test game shows a window"


def test_other_computers_get_no_answer(sim):
    """Reached under the address this PC has in the network, the game must be as silent as to another PC."""
    addresses = {a[4][0] for a in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET)} - {"127.0.0.1"}
    if not addresses:
        pytest.skip("this PC has no network address")
    for address in addresses:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as other:
            other.settimeout(0.5)
            with pytest.raises(OSError):
                other.sendto(b"PING", (address, sim.port))
                other.recv(100)
    assert sim.cmd("PING") == "PONG"


@pytest.mark.parametrize("name", ["Bjørn å", "Bjørn 雪 Ж"])
def test_the_game_runs_from_and_saves_in_a_folder_with_any_letters(tmp_path, monkeypatch, name):
    built, home = find_exe().parent, tmp_path / name
    shutil.copytree(built / "resources", home / "resources")
    for file in built.iterdir():
        if file.suffix in (".exe", ".dll", ".ttf") and file.stem != "UnitTests":
            shutil.copy(file, home)
    settings = home / "temp"
    settings.mkdir()
    monkeypatch.setenv("TEMP", str(settings))
    monkeypatch.setenv("TMP", str(settings))
    with Sim(exe=home / "Gravity-Simulator.exe") as sim:
        assert not sim.errors(), "fonts and shaders are found"
        [folder] = settings.glob("*/Gravity-Simulator")
        assert "Sol" in sim.cmd("SCENARIO LIST")
        sim.cmd("SCENARIO Sol")
        sim.flush()
        bodies = sim.metrics()["bodies"]
        assert bodies > 5
        sim.press_key("F5")
        sim.cmd("SET layer_trails 1")
        sim.cmd("SCENARIO SAVE Blåbær 雪")
        assert (folder / "options.json").exists() and [f.stem for f in (folder / "scenarios").glob("*.json")] == ["Blåbær_雪"]
        for load in (lambda: sim.press_key("F7"), lambda: sim.cmd("SCENARIO Blåbær 雪")):
            sim.cmd("RESET")
            load()
            sim.flush()
            assert sim.metrics()["bodies"] == bodies
        sim.shot(home / "shot.png")
        assert (home / "shot.png").exists()
        assert not sim.errors()


def test_game_closes_when_its_script_is_killed():
    script = "import sys, time; sys.path.insert(0, 'tests'); from sim import Sim; s = Sim(); print(s.process.pid, flush=True); time.sleep(60)"
    owner = subprocess.Popen([sys.executable, "-c", script], cwd=ROOT, stdout=subprocess.PIPE, text=True)
    pid = int(owner.stdout.readline())
    game = ctypes.windll.kernel32.OpenProcess(0x00100000, False, pid)  # SYNCHRONIZE
    assert game
    owner.kill()
    owner.communicate()
    ended = ctypes.windll.kernel32.WaitForSingleObject(ctypes.c_void_p(game), 10000) == 0
    ctypes.windll.kernel32.CloseHandle(ctypes.c_void_p(game))
    assert ended


def test_abandoned_game_closes_itself():
    sim = Sim(idle_timeout=1)
    try:
        assert sim.process.wait(10) == 0
    finally:
        sim.close()


def test_bodies_without_an_id_get_one_each(sim, tmp_path):
    """They all had the same: then a dying star multiplied its pieces for ever."""
    path = tmp_path / "no_ids.json"
    body = dict(y=0, xv=0, yv=0, mass=5, type="ROCKY")
    star = dict(x=0, y=5000, xv=0, yv=0, mass=1000, type="STAR", fuel=0.001)
    path.write_text(json.dumps({"bodies": [dict(body, x=0), dict(body, x=1000, id=1), dict(body, x=2000, id=1), dict(body, x=3000), star]}))
    sim.load(path)
    sim.batch(["SET fuel_burn 1", "SET max_particles 0"])
    ids = sim.cmd("LIST").split()
    assert len(set(ids)) == 5 and "1" in ids and all(int(i) >= 0 for i in ids)
    sim.load(path)
    assert sim.cmd("LIST").split() == ids, "the same on every load"
    sim.batch(["SET fuel_burn 1", "SET max_particles 0"])
    for _ in range(20):
        sim.step(1)
        assert int(sim.cmd("COUNT")) < 1000
    assert len(sim.history("STAR_DEATH")) == 1
