"""Prove that a change is invisible: play the same scenes in two builds, compare pictures and save files.

    python tests/same_as.py OLD.exe                 against the Release build of this folder
    python tests/same_as.py OLD.exe --exe NEW.exe --only torn dust --keep FOLDER

Every pixel and every byte of DUMP has to be the same. Run by hand after changes to drawing that
nobody should see. Two games run side by side. Not compared: the box with the frame rate.
"""
import argparse
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy
from PIL import Image

from sim import ROOT, Sim

LAYERS = ("gravity", "temp", "gravity_vectors", "life", "trails", "habitability", "orbit", "roche", "lagrange")
DISC = 5  # seconds: the disc of a black hole follows with the drawn frames, whose number is never the same
ALL_LAYERS = [f"SET layer_{name} 1" for name in LAYERS]


def scenario(sim, snap, name, *commands, views=(0, 1), steps=600):
    """views: widths, 0 for the one of the scenario, 1 for close to its heaviest world."""
    sim.load(f"resources/scenarios/{name}.json")
    sim.batch(["PAUSE", *commands])
    snap("start")
    sim.play(steps)
    snap("later")
    worlds = [o for o in sim.objects() if o["type"] in ("ROCKY", "TERRESTRIAL")]
    big = max(worlds or sim.objects(), key=lambda o: o["mass"])
    for width in (8 * big["radius"], 200, 30000, 1e6):
        sim.cmd(f"CAM TO {big['x']} {big['y']} {width} 0")
        snap(f"width_{width:.0f}")
    sim.cmd(f"CAM FOLLOW {big['id']} {60 * big['radius']} 0")
    sim.play(300)
    snap("followed")


def sol(sim, snap):
    scenario(sim, snap, "sol", "SET gui 1", "SET timestep 5")


def neighbours(sim, snap):
    scenario(sim, snap, "neighbours", "SET timestep 5", *ALL_LAYERS)


def torn_apart(sim, snap):
    scenario(sim, snap, "torn_apart", "SET timestep 2", steps=1500)


def life_arrives(sim, snap):
    scenario(sim, snap, "life_arrives", "SET layer_life 1", "SET timestep 5", steps=2000)


def proto(sim, snap):
    sim.reset(seed=4)
    sim.cmd("CAM TO 0 0 6000 0")
    sim.ui_set("tools", "Proto-system (G)")
    sim.drag(*sim.world_to_window(0, 0), *sim.world_to_window(700, 0))
    sim.batch(["SEED 11", "SET gui 0", "SET layer_trails 1"])
    sim.flush()
    snap("made")
    for i in range(4):
        sim.play(700)
        snap(f"part_{i}")
    sim.cmd("CAM TO 0 0 500 0")
    snap("close")


def torn(sim, snap, **settings):
    """A black hole tears a star; the dust runs into its limit."""
    sim.reset(gui=0, seed=5, max_particles=1500, **settings)
    hole = sim.add(0, 0, 0, 0, 20000, "BLACKHOLE")
    sim.add(1500, 260, -0.25, 0, 1200, "STAR")
    sim.add_orbiting(hole, 1400, 60, angle=2)
    sim.add_orbiting(hole, 330, 100, angle=4)
    sim.flush()
    for i, (x, y, width) in enumerate([(0, 0, 3000), (0, 0, 1200), (300, 100, 400), (-600, 0, 900), (0, 0, 60), (0, 0, 2500)] * 2):
        sim.cmd(f"CAM TO {x} {y} {width} 0")
        sim.play(400)
        snap(f"part_{i}", settle=DISC)


def supernova(sim, snap):
    sim.reset(gui=0, seed=6, max_particles=3000, timestep=1)
    sim.load(write(sim, bodies=[
        dict(x=0, y=0, xv=0, yv=0, mass=5000, type="STAR", temp=15000, fuel=1),
        dict(x=900, y=0, xv=0, yv=0.19, mass=60, type="TERRESTRIAL", temp=300),
        dict(x=-500, y=300, xv=0.1, yv=-0.2, mass=300, type="GASGIANT", temp=200)]))
    sim.batch(["CAM TO 0 0 2500 0", "SET fuel_burn 10", "SET max_particles 3000", "SET gui 0"])
    sim.play(30, 1)
    for i in range(6):
        snap(f"part_{i}", settle=DISC)  # it leaves a black hole
        sim.play(60 * (i + 1), 5)
    sim.cmd("CAM TO 100 0 250 0")
    snap("close", settle=DISC)


def dust(sim, snap):
    """Bodies that burst while old dust is in view, out of view and too small to see."""
    sim.reset(gui=0, seed=8, max_particles=1200)
    sim.add(0, 0, 0, 0, 3000, "STAR")
    for i in range(12):
        sim.add(400 + 150 * i, 100 * (i % 3), -0.4, 0.1, 150, "TERRESTRIAL")
        sim.add(400 + 150 * i, 100 * (i % 3) + 12, 0.8, -0.6, 90, "TERRESTRIAL")
    sim.flush()
    for i, (x, width) in enumerate([(500, 3000), (900, 500), (1500, 200), (0, 60000), (700, 1500), (700, 900)]):
        sim.cmd(f"CAM TO {x} 0 {width} 0")
        sim.play(500)
        snap(f"part_{i}")


def trails(sim, snap):
    sim.reset(gui=0, seed=2, layer_trails=1, timestep=5)
    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planets = [sim.add_orbiting(star, 150 + 90 * i, 5 + i, angle=i) for i in range(12)]
    sim.add_orbiting(planets[8], 12, 1)
    sim.flush()
    sim.play(12000, 10)
    snap("all")
    for x, y, width in (300, 0, 200), (0, 200, 20), (1000, 0, 700), (0, 0, 80000), (5000, 0, 300), (150, 0, 2), (60, 60, 1100):
        sim.cmd(f"CAM TO {x} {y} {width} 0")
        snap(f"{x}_{y}_{width}")
    sim.batch(["CAM TO 0 0 3500 0", "SET gui 1"])
    sim.select(planets[3])
    sim.play(1500)
    snap("selected")
    sim.cmd("CAM TO 300 200 300 0")
    sim.play(200)
    snap("selected_close")
    sim.cmd("SET layer_trails 0")
    snap("only_selected")
    sim.cmd("CAM TO 0 0 5000 0")
    snap("only_selected_far")
    sim.cmd("REMOVE " + str(planets[3]))
    sim.flush()
    snap("removed")


def all_layers(sim, snap):
    sim.reset(seed=3)
    hole = sim.add(0, 0, 0, 0, 5000, "BLACKHOLE")
    star = sim.add_orbiting(hole, 900, 800, "STAR")
    planet = sim.add_orbiting(star, 120, 20)
    sim.add_orbiting(hole, 400, 150, "GASGIANT", angle=2)
    sim.batch(ALL_LAYERS + ["CAM TO 0 0 2600 0", "SET timestep 1"])
    sim.flush()
    sim.play(300)
    sim.select(star)
    sim.play(300)
    snap("star", settle=DISC)
    sim.cmd(f"CAM FOLLOW {planet} 500 0")
    sim.play(100)
    snap("close", settle=DISC)
    sim.cmd("SET viz_density 100")
    snap("dense", settle=DISC)
    sim.cmd("SET bloom 0")
    snap("no_bloom", settle=DISC)


def ship(sim, snap):
    sim.reset(seed=3, layer_life=1, layer_trails=1)
    star = sim.add(0, 0, 0, 0, 1500, "STAR")
    for i, kind in enumerate(("NEUTRONSTAR PULSAR", "NEUTRONSTAR MAGNETAR", "WHITEDWARF", "BROWNDWARF")):
        sim.add(-600 + 400 * i, 500, 0, 0, 100, *kind.split())
    sim.batch(["CAM TO 0 0 1600 0", "KEY B"])
    sim.flush()
    sim.ui_set("tools", "Spawn ship (S)")
    sim.click(*sim.world_to_window(300, -100))
    with sim.hold_key("UP", "SPACE"):
        sim.play(150)
        snap("flying")
    sim.cmd("CAM TO 300 -100 300 0")
    sim.play(50)
    snap("close")
    sim.batch(["CAM TO 0 0 2500 0"])
    sim.ui_set("tools", "New Object (N)")
    sim.move(*sim.world_to_window(200, 300))
    sim.press()
    sim.move(*sim.world_to_window(300, 300))
    snap("placing")
    sim.release()
    sim.ui_set("tools", "Generate system (H)")
    sim.drag(*sim.world_to_window(700, -300), *sim.world_to_window(1000, -300))
    sim.flush()
    sim.play(500)
    snap("system")


def explosions(sim, snap):
    """Drawn every update, from far and near."""
    sim.reset(gui=0, seed=12)
    a = sim.add(0, 0, 0, 0, 400, "GASGIANT")
    sim.add(100, 0, -3, 0, 300, "GASGIANT")
    sim.add(0, 160, 0, -4, 60, "TERRESTRIAL")
    sim.cmd("CAM TO 0 0 500 0")
    sim.flush()
    for i in range(12):
        sim.play(12, 1)
        snap(f"part_{i}")
    for width in 60, 6000:
        sim.cmd(f"CAM TO 20 10 {width} 0")
        snap(f"width_{width}")


def write(sim, **scene):
    import json
    path = Path(sim.folder.name) / "scene.json"
    path.write_text(json.dumps({"particles": [], **scene}))
    return path


# name: (scene, how the game is started, settings)
SCENES = {
    "sol": (sol, {}, {}),
    "neighbours": (neighbours, {}, {}),
    "torn_apart": (torn_apart, {}, {}),
    "life_arrives": (life_arrives, {}, {}),
    "proto": (proto, {}, {}),
    "torn": (torn, {}, {}),
    "torn_no_bloom": (torn, {}, dict(bloom=0)),
    "torn_no_shaders": (torn, dict(shaders=False), {}),
    "supernova": (supernova, {}, {}),
    "dust": (dust, {}, {}),
    "explosions": (explosions, {}, {}),
    "trails": (trails, {}, {}),
    "all_layers": (all_layers, {}, {}),
    "ship": (ship, {}, {}),
    "small_all_layers": (all_layers, dict(width=800, height=600), {}),
    "small_trails": (trails, dict(width=800, height=600), {}),
    "large_torn_apart": (torn_apart, dict(width=1920, height=1080), {}),
    "large_sol": (sol, dict(width=1920, height=1080), {}),
    "no_shaders_ship": (ship, dict(shaders=False), {}),
}


def play(exe, name, folder):
    scene, start, settings = SCENES[name]
    folder.mkdir(parents=True, exist_ok=True)
    count = 0
    with Sim(exe=exe, **start) as sim:
        def snap(label, settle=0.1):
            nonlocal count
            time.sleep(settle)
            stem = f"{count:02}_{label}"
            sim.shot(folder / f"{stem}.png")
            (folder / f"{stem}.json").write_text(sim.cmd("DUMP"), encoding="utf8")
            count += 1
        scene(sim, snap, **settings)
        return sim.errors()


def compare(name, old, new):
    """The differences between two folders, as lines of text, and the number of pictures."""
    files = sorted(p.name for p in old.iterdir())
    found = [] if files == sorted(p.name for p in new.iterdir()) else [f"{name}: not the same pictures"]
    for file in files:
        if file.endswith(".json"):
            if (old / file).read_bytes() != (new / file).read_bytes():
                found.append(f"{name}/{file}: another state")
            continue
        a, b = (numpy.asarray(Image.open(folder / file).convert("RGB")).astype(int) for folder in (old, new))
        if a.shape != b.shape:
            found.append(f"{name}/{file}: another size")
            continue
        difference = numpy.abs(a - b).max(axis=2)
        difference[:70, :150] = 0  # frame rate
        if difference.any():
            y, x = numpy.nonzero(difference)
            found.append(f"{name}/{file}: {len(x)} pixels, at most {difference.max()}, x {x.min()}-{x.max()}, y {y.min()}-{y.max()}")
    return found, sum(file.endswith(".png") for file in files)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("old", type=Path)
    parser.add_argument("--exe", type=Path)
    parser.add_argument("--only", nargs="+", choices=SCENES, default=list(SCENES), metavar="SCENE")
    parser.add_argument("--keep", type=Path, help="keep the pictures in this folder")
    args = parser.parse_args()
    new = args.exe or max(ROOT.glob("build*/bin/Release/Gravity-Simulator.exe"), key=lambda p: p.stat().st_mtime)
    exes = [args.old.resolve(), new.resolve()]
    different = 0
    with tempfile.TemporaryDirectory() as temporary, ThreadPoolExecutor(2) as pool:
        base = args.keep or Path(temporary)
        for name in args.only:
            folders = [base / side / name for side in ("old", "new")]
            errors = list(pool.map(play, exes, [name] * 2, folders))
            found, pictures = compare(name, *folders)
            if errors[0] != errors[1]:
                found.append(f"{name}: other errors {errors}")
            different += bool(found)
            print(f"{name:<18} {pictures:>3} pictures  " + ("same" if not found else "DIFFERENT"), *found, sep="\n    " if found else "", flush=True)
    sys.exit(1 if different else 0)


if __name__ == "__main__":
    main()
