"""Run the tests:  python tests/run.py [--build] [--release] [name ...]

    python tests/run.py                 everything, against the latest build
    python tests/run.py --build         build the Debug game and unit tests first
    python tests/run.py --release       use (and with --build, make) the Release build
    python tests/run.py physics udp     only these files

Test files run side by side, each with its own hidden game. The user's own game,
settings, mouse and screen are not touched.
"""
import argparse
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

TESTS = Path(__file__).resolve().parent
ROOT = TESTS.parent
SLOWEST = ["pictures", "scenario_menu", "lagrange", "orbit_layer", "roche", "repeatable", "roche_layer", "saved_scenes"]


def run(name, command, env):
    start = time.monotonic()
    result = subprocess.run(command, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, encoding="utf8", errors="replace")
    return name, result.returncode, time.monotonic() - start, result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*", help="unit, or a test file without test_ and .py")
    parser.add_argument("--build", action="store_true")
    parser.add_argument("--release", action="store_true")
    parser.add_argument("--build-dir", default="build")
    parser.add_argument("--jobs", type=int, default=min(4, max(1, (os.cpu_count() or 2) // 3)))
    args = parser.parse_args()

    config = "Release" if args.release else "Debug"
    folder = ROOT / args.build_dir
    if args.build:
        if not (folder / "CMakeCache.txt").exists():
            subprocess.run(["cmake", "-S", str(ROOT), "-B", str(folder)], check=True)
        # UnitTests depends on the game, so this builds both.
        if subprocess.run(["cmake", "--build", str(folder), "--config", config, "--target", "UnitTests",
                           "--", "-m", "-v:minimal", "-nologo", "-clp:ErrorsOnly"]).returncode:
            sys.exit("build failed")

    binaries = folder / "bin" / config
    game = binaries / "Gravity-Simulator.exe"
    if not game.exists():
        sys.exit(f"{game} not found, run with --build")
    env = dict(os.environ, GRAVITY_EXE=str(game))
    env.setdefault("OMP_NUM_THREADS", str(max(2, (os.cpu_count() or 2) // args.jobs)))

    files = {p.stem.removeprefix("test_"): p for p in sorted(TESTS.glob("test_*.py"))}
    # Slowest first, so nothing long is left running alone at the end.
    names = args.names or sorted(["unit", *files], key=lambda n: SLOWEST.index(n) if n in SLOWEST else len(SLOWEST))
    unknown = [n for n in names if n != "unit" and n not in files]
    if unknown:
        sys.exit(f"unknown: {', '.join(unknown)}. Choose from: unit, {', '.join(files)}")
    jobs = {n: [str(binaries / "UnitTests.exe")] if n == "unit"
            else [sys.executable, "-m", "pytest", "-q", "--no-header", "--tb=short", "--durations=3", str(files[n])] for n in names}
    if "unit" in jobs and not Path(jobs["unit"][0]).exists():
        sys.exit("UnitTests.exe not found, run with --build")

    print(f"Testing {game.relative_to(ROOT)}, built {time.strftime('%Y-%m-%d %H:%M', time.localtime(game.stat().st_mtime))}")
    start = time.monotonic()
    failed = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for name, code, seconds, output in pool.map(lambda n: run(n, jobs[n], env), names):
            lines = output.strip().splitlines()
            print(f"{'ok  ' if code == 0 else 'FAIL'} {name:12} {seconds:5.1f} s  {lines[-1].strip('= ') if lines else ''}")
            if code:
                failed.append(name)
                print(f"exit code {code}" + ("" if code in (1, 2) else ", the test program was stopped or crashed"))
                print(output)
    print(f"{'FAILED: ' + ', '.join(failed) if failed else 'All passed'} in {time.monotonic() - start:.0f} s")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
