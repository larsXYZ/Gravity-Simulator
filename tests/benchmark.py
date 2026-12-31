"""Time the simulation with many bodies and dust particles, in hidden games.

    python tests/benchmark.py                       the Release build in build/
    python tests/benchmark.py --compare OLD.exe     the same, against another build
    python tests/benchmark.py --bodies 100 1000 --particles 0 5000

Use Release builds, and leave the PC alone while it runs. To compare with an
earlier commit, build that commit in its own git worktree first (it needs --test,
so nothing before v1.5). When comparing, the two games take turns, so
that other work on the PC affects both. A change counts only when every run of one
build beats every run of the other.
"""
import argparse
import json
import random
import statistics
import sys
import time
from pathlib import Path

from sim import ROOT, Sim, SimError


def scene(bodies, particles):
    """Bodies on a grid, too far apart to collide, moving slowly through evenly spread dust."""
    rng = random.Random(1)
    side = max(1, round(bodies ** 0.5))
    size = max(side * 150, 1500)
    return json.dumps({
        "bodies": [{"x": i % side * 150 - size / 2, "y": i // side * 150 - size / 2, "xv": rng.uniform(-.01, .01),
                    "yv": rng.uniform(-.01, .01), "mass": 100 + i % 10 * 10, "type": "GASGIANT"} for i in range(bodies)],
        "particles": [{"x": rng.uniform(-size, size) / 2, "y": rng.uniform(-size, size) / 2, "xv": 0, "yv": 0, "size": 2,
                       "temp": 1000, "remove_at": 1e9, "ice": 0} for _ in range(particles)]})


def measure(sim, path, bodies, particles):
    """Milliseconds for one update and for drawing one frame."""
    sim.reset(gui=0, life_rate=None)  # older builds do not have it
    sim.load(path)
    sim.step(3)  # sizes buffers
    metrics = sim.metrics()
    if metrics["bodies"] != bodies or metrics["particles"] < 0.8 * particles:
        raise SimError(f"scene changed: {metrics['bodies']} bodies, {metrics['particles']} particles left")
    # The same number for every build, or they would be compared in different states.
    # The first bodies collide after about 1,000.
    sim.step(20 if bodies * particles > 1e6 else 300)
    update = sim.metrics()["update_ms"]
    draw = statistics.median(sim.metrics()["draw_ms"] for _ in range(9))
    sim.reset(life_rate=None)
    return update, draw


def verdict(new, old):
    change = statistics.median(new) / statistics.median(old) - 1
    clear = max(new) < min(old) or max(old) < min(new)
    if not clear or abs(change) < 0.03:
        return f"{change:+6.0%} (noise)"
    return f"{change:+6.0%} {'faster' if change < 0 else 'SLOWER'}"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--exe", type=Path, default=ROOT / "build/bin/Release/Gravity-Simulator.exe")
    parser.add_argument("--compare", type=Path, metavar="EXE")
    parser.add_argument("--bodies", type=int, nargs="+", default=[10, 50, 100, 500, 1000])
    parser.add_argument("--particles", type=int, nargs="+", default=[0, 5000])
    parser.add_argument("--runs", type=int, default=5)
    args = parser.parse_args()
    if not args.exe.exists():
        sys.exit(f"{args.exe} not found: cmake --build build --config Release --target Gravity-Simulator -- -m")
    if "Debug" in args.exe.parts:
        print("Note: this is a Debug build, its times say little about the released game.")

    games = [Sim(exe=args.exe.resolve())]
    try:
        if args.compare:
            games.append(Sim(exe=args.compare.resolve()))
        print("Median milliseconds" + (", new / old" if args.compare else "") + f", {args.runs} runs")
        print(f"{'bodies':>7} {'particles':>9}   {'update':<36} draw")
        start = time.monotonic()
        for bodies in args.bodies:
            for particles in args.particles:
                path = Path(games[0].folder.name) / "benchmark.json"
                path.write_text(scene(bodies, particles))
                results = [[] for _ in games]
                for run in range(args.runs):
                    order = range(len(games)) if run % 2 == 0 else reversed(range(len(games)))
                    for i in order:
                        results[i].append(measure(games[i], path, bodies, particles))
                columns = []
                for part in (0, 1):
                    times = [[r[part] for r in game] for game in results]
                    text = " / ".join(f"{statistics.median(t):.3f}" for t in times)
                    columns.append(text + ("  " + verdict(*times) if args.compare else ""))
                print(f"{bodies:>7} {particles:>9}   {columns[0]:<36} {columns[1]}", flush=True)
        print(f"Done in {time.monotonic() - start:.0f} s")
    finally:
        for game in games:
            game.close()


if __name__ == "__main__":
    main()
