"""What goes on in generated systems (tool H): makes many, runs each for some minutes of play, prints the shares.

    python tools/survey_systems.py                      about a minute with a Release build
    python tools/survey_systems.py --seeds 20 --each    more of them, and one line for each world
    python tools/survey_systems.py --exe OTHER.exe      the same with another build, to compare
    python tools/survey_systems.py --colours --seeds 13 how often each colour of life on land is seen
    ... --limits 3600 5000 7500                         the same with other limits between the colours

The size of the circle decides the star: a brown dwarf below 370, then from a red dwarf to a white star.
"""
import argparse
import math
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tests"))
from sim import Sim  # noqa: E402

RADII = [300, 500, 1000, 1500, 2500, 4500, 7000, 10500]
SMALL_BODY = 0.032  # what is lighter belongs to the belt
WORLD = 5  # lighter bodies are asteroids, also as moons
UPDATES_PER_MINUTE = 3600  # at timestep 10
DEAD = {"dead ice", "dry rock with air", "dead rock"}


def generate(sim, seed, radius):
    """Drag out a system around 0, 0. Returns the centre and its worlds, each with kind: planet or moon."""
    sim.reset(seed=seed)
    sim.cmd(f"CAM TO 0 0 {radius * 1280 / 300} 0")
    sim.ui_set("tools", "Generate system (H)")
    sim.move(640, 360)
    sim.press()
    sim.move(940, 360)
    sim.release()
    sim.flush()
    sim.ui_set("tools", "Info (I)")
    bodies = sorted(sim.objects(), key=lambda o: -o["mass"])
    centre, planets = bodies[0], []
    apart = lambda a, b: math.hypot(a["x"] - b["x"], a["y"] - b["y"])
    for body in bodies[1:]:
        if body["mass"] < SMALL_BODY:
            continue
        body["moon"] = any(apart(body, p) < 0.4 * apart(p, centre) * (p["mass"] / (3 * centre["mass"])) ** (1 / 3) for p in planets)
        if not body["moon"]:
            planets.append(body)
    return centre, [b for b in bodies[1:] if b["mass"] >= SMALL_BODY]


def going_on(o):
    """In a few words, the most interesting first; every world counts once (as in Planet-Lab's mix.js).
    By nature: colonies of other worlds do not count."""
    life, sea = o["life"], o["sea"]
    if o["life_level"] >= 4 and life["land"] >= 1:
        return "people"
    for place, name in (("land", "on land"), ("ocean", "in the ocean"), ("under_ice", "under the ice"),
                        ("atmosphere", "in the atmosphere"), ("ground", "in the ground")):
        if life[place] >= 0.05:
            return "life " + name
    if o["made_of"]["gas"] >= 0.15:
        return "giant without life"
    if o["surface_text"] in ("molten", "melting"):
        return "lava"
    if sea["form"] == "open":
        return "open sea of water" if sea["kind"] == "water" else "other open sea"
    if sea["form"] == "vapour":
        return "steam"
    if o["volcanoes"] > 0.1:
        return "volcanoes"
    if sea["form"] == "frozen":
        return "dead ice"
    return "dry rock with air" if o["atmosphere"] > 1 else "dead rock"


def survey(exe, jobs, minutes):
    """The systems of these (seed, radius): star, worlds at the start and at the end."""
    found = []
    with Sim(exe=exe, threads=1) as sim:
        for seed, radius in jobs:
            centre, start = generate(sim, seed, radius)
            sim.batch(["SET timestep 10", "SET max_particles 0"])
            sim.step(round(minutes * UPDATES_PER_MINUTE))
            now = {o["id"]: o for o in sim.objects()}
            worlds = [dict(now[o["id"]], moon=o["moon"], first=o) for o in start if o["id"] in now]
            asteroids = [o for o in now.values() if o["mass"] < SMALL_BODY]
            found.append(dict(seed=seed, radius=radius, star=centre, worlds=worlds, lost=len(start) - len(worlds), asteroids=asteroids,
                              brought=len(sim.history("LIFE_BROUGHT"))))
    return found


def survey_colours(exe, jobs, minutes):
    """For each system: the temperature of its star, and once a minute the light of every world with green land."""
    found = []
    with Sim(exe=exe, threads=1) as sim:
        for seed, radius in jobs:
            centre, _ = generate(sim, seed, radius)
            sim.batch(["SET timestep 10", "SET max_particles 0"])
            lights = []
            for minute in range(1, round(minutes) + 1):
                sim.step(UPDATES_PER_MINUTE)
                lights += [(minute, o["id"], o["life_light"]) for o in sim.objects() if o["type"] in ("ROCKY", "TERRESTRIAL") and o["life"]["land"] >= 0.5]
            found.append(dict(seed=seed, radius=radius, star=centre, lights=lights))
    return found


def print_colours(systems, limits):
    names = ["pale", "purple", "olive", "green", "red"]  # LAND_COLORS in world_look.cpp
    kind = lambda light: names[sum(light >= limit for limit in [1000, *limits])]
    stars = [s["star"]["temp"] for s in systems if s["star"]["type"] == "STAR"]
    seen = [(s["seed"], id, light) for s in systems for _, id, light in s["lights"]]
    worlds = {(seed, id): light for seed, id, light in seen}  # the last light of each
    shares = [(Counter(map(kind, values)), len(values)) for values in (stars, list(worlds.values()), [light for *_, light in seen])]
    print(f"\n{len(systems)} systems, {len(stars)} with a star; {len(worlds)} worlds with life on land; limits {limits}")
    print("stars   worlds  worlds x minutes")
    for name in names:
        print("  ".join(percent(found[name], total) for found, total in shares), "", name)
    for title, values in ("stars", sorted(stars)), ("light of worlds x minutes", sorted(light for *_, light in seen)):
        if values:
            print(f"{title}, every 5%:", " ".join(f"{values[min(len(values) - 1, i * len(values) // 20)]:.0f}" for i in range(21)))


def percent(count, total):
    return f"{100 * count / max(total, 1):5.1f}%"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--exe")
    parser.add_argument("--seeds", type=int, default=6, help="systems of each size")
    parser.add_argument("--minutes", type=float, default=20)
    parser.add_argument("--games", type=int, default=4, help="games side by side")
    parser.add_argument("--radii", type=int, nargs="*", default=RADII)
    parser.add_argument("--each", action="store_true", help="a line for each world")
    parser.add_argument("--colours", action="store_true", help="the colours of life on land instead")
    parser.add_argument("--limits", type=float, nargs=3, default=[2900, 3400, 6500], help="K, with --colours")
    args = parser.parse_args()

    jobs = [(100 * i + seed, radius) for seed in range(1, args.seeds + 1) for i, radius in enumerate(args.radii)]
    with ThreadPoolExecutor(args.games) as pool:
        parts = pool.map(lambda i: (survey_colours if args.colours else survey)(args.exe, jobs[i::args.games], args.minutes), range(args.games))
        systems = sorted((s for part in parts for s in part), key=lambda s: (s["radius"], s["seed"]))

    if args.colours:
        return print_colours(systems, args.limits)
    if args.each:
        for s in systems:
            print(f"\nradius {s['radius']}, seed {s['seed']}: {s['star']['type']} {s['star']['mass']:.0f}, {s['star']['temp']:.0f} K, lost {s['lost']}")
            for o in sorted(s["worlds"], key=lambda o: -o["warmth"]):
                life = " ".join(f"{k} {v:.1f}" for k, v in o["life"].items() if v >= 0.05)
                print(f"  {'moon  ' if o['moon'] else 'planet'} {o['mass']:5.2f} warmth {o['warmth']:4.0f} {o['temp']:5.0f} K"
                      f" {o['atmosphere']:4.0f} kPa core {o['core']:5.0f} {o['class']:18} {going_on(o):22} {life}{' (colony)' if o['life_level'] >= 4 and o['life']['land'] < 1 else ''}")

    worlds = [o for s in systems for o in s["worlds"]]
    planets, moons = [o for o in worlds if not o["moon"]], [o for o in worlds if o["moon"]]
    print(f"\n{len(systems)} systems after {args.minutes:g} minutes: {len(planets)} planets, {len(moons)} moons, {sum(s['lost'] for s in systems)} lost")
    for title, what in (("what goes on", going_on), ("kind", lambda o: o["class"])):
        a, b = Counter(map(what, planets)), Counter(map(what, moons))
        print(f"\nplanets  moons  {title}")
        for name in sorted(a | b, key=lambda n: -a[n]):
            print(percent(a[name], len(planets)), percent(b[name], len(moons)), "", name)
    active = lambda found: percent(sum(going_on(o) not in DEAD for o in found), len(found))
    print(f"\nsomething goes on: {active(planets)} of the planets, {active(moons)} of the moons, {active(worlds)} of both,"
          f" {active([o for o in worlds if o['mass'] >= WORLD])} of the {sum(o['mass'] >= WORLD for o in worlds)} round ones")
    for name, group in (("stars", [s for s in systems if s["star"]["type"] == "STAR"]), ("brown dwarfs", [s for s in systems if s["star"]["type"] != "STAR"])):
        land = Counter(sum(o["life"]["land"] >= 1 for o in s["worlds"]) for s in group)
        people = sum(any(going_on(o) == "people" for o in s["worlds"]) for s in group)
        giants = sum(any(o["made_of"]["gas"] >= 0.15 for o in s["worlds"]) for s in group)
        print(f"{name}: {len(group)} systems; worlds with green land in one system: "
              + ", ".join(f"{n}: {percent(c, len(group)).strip()}" for n, c in sorted(land.items()))
              + f"; with any {percent(sum(c for n, c in land.items() if n), len(group)).strip()}, with people {percent(people, len(group)).strip()}, with a giant {percent(giants, len(group)).strip()}")
    forms = Counter(o.get("life_form", "carbon") for o in worlds if max(o["life"].values()) >= 0.05)
    print("worlds with life by its form:", ", ".join(f"{n} {name}" for name, n in forms.most_common()))
    belts = [s for s in systems if s["asteroids"]]
    asteroids = [o for s in belts for o in s["asteroids"]]
    icy = [o for o in asteroids if o["class"] in ("Icy asteroid", "Dark asteroid")]
    living = lambda found: sum(o["life"]["ground"] >= 0.05 for o in found)
    print(f"asteroids: {len(asteroids)} in {len(belts)} systems; living {living(asteroids)}, {living(asteroids) / max(len(belts), 1):.1f} for each belt, "
          f"{percent(living(icy), len(icy)).strip()} of the icy and dark ones; brought life to a world {sum(s['brought'] for s in systems)} times")
    temps = sorted(o["temp"] for o in worlds if o["life"]["land"] >= 0.05)
    if temps:
        print("temperature of worlds with life on land:", " ".join(f"{t:.0f}" for t in temps[::max(1, len(temps) // 20)]))


if __name__ == "__main__":
    main()
