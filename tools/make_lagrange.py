"""Computes the scenarios about Lagrange points: trojans.json, l1_and_l2.json and shared_orbit.json.

    python tools/make_lagrange.py

All bodies move on circles around the common centre of mass. Fuel burn is 0, so masses stay the same.
"""
import json
import math
import random
from pathlib import Path

from make_solar_system import G, body, polar

# Test scenes, not shipped with the game.
OUT = Path(__file__).resolve().parent.parent / "scenarios"


def circle(r, angle, speed):
    """Position and velocity at this distance and angle from the centre of mass."""
    (x, y), (yv, xv) = polar(r, angle), polar(speed, angle)
    return (x, y), (-xv, yv)


def write(file, bodies, camera, heat=1, **scenario):
    for i, b in enumerate(bodies):
        b["id"] = i
    # Left of the middle there is room for the Object Info panel.
    width, height, centre = camera
    save = {
        "scenario": scenario,
        "format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
        "config": dict(gravity_enabled=1, heat_enabled=heat, fuel_burn_rate=0, autobound=0, rng_seed=1),
        "camera": dict(cx=centre, cy=0, w=width, h=height),
        "bodies": bodies, "particles": [],
    }
    (OUT / f"{file}.json").write_text(json.dumps(save, separators=(",", ":")), encoding="utf8")
    print(f"wrote {file}: {len(bodies)} bodies")


def pair(star, planet, distance):
    """Turning speed, and the distances of both from their centre of mass."""
    total = star["mass"] + planet["mass"]
    return math.sqrt(G * total / distance ** 3), distance * planet["mass"] / total, distance * star["mass"] / total


def place(b, r, angle, turning):
    (b["x"], b["y"]), (b["xv"], b["yv"]) = circle(r, angle, turning * r)


def trojans():
    """L4 and L5 hold light bodies when the star is over 25 times as heavy as the planet. Up to about 80 times,
    resonances still throw some out. The swarms weigh nearly nothing, or they would scatter each other."""
    distance, chance = 300.0, random.Random(4)
    star = body("Sun", "STAR", 950.0, (0, 0), (0, 0), 3070, fuel=95000)
    planet = body("Jupiter", "GASGIANT", 9.0, (0, 0), (0, 0), 500, colour=(185, 140, 105))
    turning, r_star, r_planet = pair(star, planet, distance)
    place(star, r_star, math.pi, turning)
    place(planet, r_planet, 0, turning)
    bodies = [star, planet]
    for camp, side in (("Greek", 1), ("Trojan", -1)):
        for i in range(20):
            # A swarm along the orbit, around the point 60 degrees ahead or behind.
            angle = side * math.pi / 3 + chance.gauss(0, 0.10)
            b = body(f"{camp} {i + 1}", "ROCKY", 0.000001, (0, 0), (0, 0), 500)
            (x, y), _ = circle(distance * (1 + chance.gauss(0, 0.004)), angle, 0)
            x += star["x"]
            place(b, math.hypot(x, y), math.atan2(y, x), turning)
            bodies.append(b)
    write("trojans", bodies, (850, 720, -40), title="Trojans", order=6, timestep=10, layers="lagrange orbit roche",
          select="Jupiter",
          description="Two swarms share Jupiter's orbit, one ahead of it, one behind.")


def l1_and_l2():
    """Stations next to L1 and L2. The farther from the point, the sooner a station falls away.
    Heavier than this, they would circle each other instead."""
    distance = 320.0
    star = body("Sun", "STAR", 950.0, (0, 0), (0, 0), 3070, fuel=95000)
    planet = body("Earth", "TERRESTRIAL", 60.0, (0, 0), (0, 0), 500, 0, (90, 160, 255))
    turning, r_star, r_planet = pair(star, planet, distance)
    place(star, r_star, math.pi, turning)
    place(planet, r_planet, 0, turning)

    def pull(x):  # along the line through both, in the turning frame
        return turning ** 2 * x + sum(G * b["mass"] * (b["x"] - x) / abs(b["x"] - x) ** 3 for b in (star, planet))

    def balance(low, high):
        for _ in range(80):
            middle = (low + high) / 2
            low, high = (low, middle) if pull(low) * pull(middle) <= 0 else (middle, high)
        return low

    x = planet["x"]
    bodies = [star, planet]
    for name, point in (("Dawn", balance(x - 200, x - 20)), ("Dusk", balance(x + 20, x + 200))):
        for i, offset in enumerate((2.0, -0.3, 0.04)):
            b = body(f"{name} {i + 1}", "ROCKY", 0.0000001, (0, 0), (0, 0), 400)
            place(b, point + offset, 0, turning)
            bodies.append(b)
    write("l1_and_l2", bodies, (1050, 900, -60), title="L1 and L2", order=7, timestep=4, layers="lagrange orbit roche trails",
          select="Earth", description="Stations balance on L1 and L2 until they fall, one by one.")


def shared_orbit():
    """Horseshoe orbits, like Saturn's moons Janus and Epimetheus. Heavier moons would pass each other sooner or later."""
    planet = body("Saturn", "GASGIANT", 390.0, (0, 0), (0, 0), 150, colour=(150, 128, 85))
    janus = body("Janus", "ROCKY", 0.15, (0, 0), (0, 0), 200)
    epimetheus = body("Epimetheus", "ROCKY", 0.06, (0, 0), (0, 0), 200)
    distance, gap = 120.0, 0.028
    light = janus["mass"] + epimetheus["mass"]
    for moon, r, angle in ((janus, distance * (1 - gap * epimetheus["mass"] / light), 0),
                           (epimetheus, distance * (1 + gap * janus["mass"] / light), math.radians(120))):
        place(moon, r, angle, math.sqrt(G * planet["mass"] / r ** 3))
    for v in ("xv", "yv"):  # the centre of mass rests
        planet[v] = -sum(m["mass"] * m[v] for m in (janus, epimetheus)) / planet["mass"]
    write("shared_orbit", [planet, janus, epimetheus], (340, 290, -20), heat=0, title="Shared orbit", order=8, timestep=25,
          layers="lagrange orbit roche", select="Janus",
          description="Two moons on one orbit swap lanes whenever one catches up.")


if __name__ == "__main__":
    trojans()
    l1_and_l2()
    shared_orbit()
