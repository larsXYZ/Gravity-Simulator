""""Golden" b-roll scenes: symmetric, phi-composed set pieces for the v1.4 trailer.

Composition rules
  * camera() puts the focal body on a golden-section line (0.382 / 0.618), leaving open space for headers.
  * Orbits in one scene are spaced by phi, ring populations are Fibonacci numbers, and scattered
    worlds sit at successive golden angles (sunflower phyllotaxis).
  * Rings start with the exact N-body circular speed (star + mutual ring gravity) so they stay regular.

Writes scenarios/*.json. Run: python trailer/trailer1.4/scenes.py
"""
from __future__ import annotations

import json
import math
from pathlib import Path

SCEN = Path(__file__).resolve().parent / "scenes"
G = 0.00667
PHI = (1 + math.sqrt(5)) / 2
LO, HI = 1 / PHI ** 2, 1 / PHI          # 0.382, 0.618
GOLDEN_ANGLE = 2 * math.pi * LO         # 137.5 deg
LAYERS = ("gravity", "temperature", "gravity_vectors", "life", "trails", "habitability")

CYAN = dict(civ_id=1, civ_name="Itaxians", civ_desc="Luminous reef-builders of the shallow seas",
            civ_r=110, civ_g=220, civ_b=255)
AMBER = dict(civ_id=2, civ_name="Lyrans", civ_desc="Warm-blooded canyon astronomers",
             civ_r=255, civ_g=185, civ_b=80)


def body(oid, name, kind, mass, pos, vel, temp, **kw):
    b = dict(id=oid, name=name, x=pos[0], y=pos[1], xv=vel[0], yv=vel[1], mass=mass, type=kind,
             subtype="NONE", temp=temp, fuel=0.0, age=0.0, atmo_cur=0.0, atmo_pot=0.0,
             life_level=0, life_biomass=0.0)
    if kind == "TERRESTRIAL":
        b.update(atmo_cur=300.0, atmo_pot=300.0)
    b.update(kw)
    return b


def polar(r, a):
    return r * math.cos(a), r * math.sin(a)


def camera(w, focus=(0.0, 0.0), fx=HI, fy=0.5):
    """View of world width w with `focus` at screen fraction (fx, fy)."""
    h = w * 9 / 16
    return dict(cx=focus[0] + (0.5 - fx) * w, cy=focus[1] + (0.5 - fy) * h, w=w, h=h)


def ring_speed(central, m, n, r):
    """Circular speed for n equal masses m spaced evenly on radius r around a central mass."""
    s = sum(1 / math.sin(math.pi * k / n) for k in range(1, n)) / 4
    return math.sqrt(G * (central + m * s) / r)


def ring(first_id, names, kind, mass, r, central, phase, temp, boost=1.0, **kw):
    n, out = len(names), []
    v = ring_speed(central, mass, n, r) * boost
    for i, nm in enumerate(names):
        a = phase + 2 * math.pi * i / n
        out.append(body(first_id + i, nm, kind, mass, polar(r, a), (-v * math.sin(a), v * math.cos(a)), temp, **kw))
    return out


def ring_dust(centre, vel, mass, r0, r1, n, temp=500.0):
    """Icy ring particles in golden-angle order (even, seamless coverage)."""
    out = []
    for i in range(n):
        r = math.sqrt(r0 * r0 + (r1 * r1 - r0 * r0) * (i + 0.5) / n)
        a = i * GOLDEN_ANGLE
        v = math.sqrt(G * mass / r)
        x, y = polar(r, a)
        out.append(dict(x=centre[0] + x, y=centre[1] + y, xv=vel[0] - v * math.sin(a), yv=vel[1] + v * math.cos(a),
                        size=1.0, temp=temp, remove_at=2e6, ice=1))
    return out


def write(name, bodies, cam, particles=(), heat=1, gui=0, density=85, layers=()):
    cfg = dict(paused=1, gravity_enabled=1, heat_enabled=heat, show_gui=gui, bloom_enabled=1, autobound=0,
               viz_density=density, timestep=10, fuel_burn_rate=0.0, rng_seed=1618, predictor_max_bodies=30,
               predictor_mass_ratio=0.05, predictor_corridor=3.0, temperature_unit=0, max_particles=15000)
    cfg.update({f"layer_{k}": int(k in layers) for k in LAYERS})
    j = {"format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
         "config": cfg, "camera": cam, "bodies": bodies, "particles": list(particles)}
    (SCEN / f"{name}.json").write_text(json.dumps(j), encoding="utf-8")


# --- set pieces -------------------------------------------------------------

def flower():
    """8 worlds on identical ellipses rotated by 45 deg: the trails draw an eight-petalled flower."""
    M, n, m, a, e = 900.0, 8, 6.0, 172.0, HI
    ra = a * (1 + e)
    s = sum(1 / math.sin(math.pi * k / n) for k in range(1, n)) / 4
    v = math.sqrt(G * (M + m * s) * (1 - e) / ra)
    bs = [body(0, "Corolla", "WHITEDWARF", M, (0, 0), (0, 0), 25000.0)]
    for i in range(n):
        t = 2 * math.pi * i / n
        bs.append(body(1 + i, f"Petal {i + 1}", "ROCKY", m, polar(ra, t), (-v * math.sin(t), v * math.cos(t)), 290.0))
    write("flower", bs, camera(1130, fx=HI), heat=0, layers=("trails",))


def eight(name, L, w, fx, layers):
    """The figure-eight three-body choreography with three equal stars."""
    m, V = 620.0, math.sqrt(G * 620.0 / L)
    p, v3 = (0.97000436, -0.24308753), (-0.93240737, -0.86473146)
    pos = [(p[0] * L, p[1] * L), (-p[0] * L, -p[1] * L), (0.0, 0.0)]
    vel = [(-v3[0] / 2 * V, -v3[1] / 2 * V)] * 2 + [(v3[0] * V, v3[1] * V)]
    bs = [body(i, nm, "STAR", m, pos[i], vel[i], t, fuel=62000.0)
          for i, (nm, t) in enumerate([("Clotho", 3000.0), ("Lachesis", 5200.0), ("Atropos", 9500.0)])]
    write(name, bs, camera(w, fx=fx), heat=0, layers=layers)


def triad(name="triad", layers=("gravity",), w=900, fx=HI):
    """Three equal stars on a Lagrange triangle."""
    bs = [dict(b, fuel=62000.0, temp=t) for b, t in zip(
        ring(0, ["Alba", "Aurea", "Rubra"], "STAR", 620.0, 135.0, 0.0, -math.pi / 2, 5000.0), (8000.0, 8000.0, 8000.0))]
    write(name, bs, camera(w, fx=fx), heat=0, layers=layers, density=100)


HZ = 208.0                                # habitable distance of the 2500-mass, 15.5 kK neutron star


def garden(name, w=1340, fx=HI, fy=0.5, gui=0, layers=("life", "habitability"), start="seed"):
    """Neutron star and a golden-ratio pair of rings (3 + 5 worlds).

    start: "seed"    life begins on one world, the other seven are barren rock
           "launch"  three global civilizations on the inner ring, each sending ships at once
           "evolved" all eight worlds settled
    """
    M, m = 2500.0, 7.0
    bs = [body(0, "Ember", "NEUTRONSTAR", M, (0, 0), (0, 0), 15500.0)]
    inner = ring(1, ["Itaxaxo", "Aurelia", "Lyra"], "ROCKY", m, HZ, M, -math.pi / 2, 298.0)
    outer = ring(4, ["Meraturus", "Boreal", "Farpoint", "Haven", "Primordia"], "ROCKY", m,
                 HZ * PHI, M + 3 * m, math.pi / 2, 200.0)
    alive = inner[:1] if start == "seed" else inner
    for b in alive:
        b.update(type="TERRESTRIAL", atmo_cur=300.0, atmo_pot=300.0, life_level=1 if start == "seed" else 5,
                 life_biomass=30000.0, **CYAN)
    if start == "evolved":
        for b in inner + outer:
            b.update(life_level=6, life_biomass=30000.0, **CYAN)
    write(name, bs + inner + outer, camera(w, fx=fx, fy=fy), gui=gui, layers=layers, density=100)


def sunflower():
    """55 worlds in sunflower order around a magnetar, sinking slowly into its 10x Roche zone."""
    M = 700.0
    bs = [body(0, "Helianthus", "NEUTRONSTAR", M, (0, 0), (0, 0), 500000.0, subtype="MAGNETAR")]
    for i in range(55):
        r = 128.0 + 172.0 * math.sqrt((i + 0.5) / 55) if i else 131.0
        a = i * GOLDEN_ANGLE
        v = math.sqrt(G * (M + 5.0 * i) / r) * HI
        bs.append(body(1 + i, f"Seed {i + 1}", "ROCKY", 5.0, polar(r, a), (-v * math.sin(a), v * math.cos(a)), 260.0))
    write("sunflower", bs, camera(1130, fx=HI), heat=1)


def collapse():
    """Fibonacci rings (5 + 8 + 13 worlds, phi-spaced) around a star that a black hole replaces mid-take."""
    M, bs, used = 900.0, [], 0
    bs.append(body(0, "Sol", "STAR", M, (0, 0), (0, 0), 5600.0, fuel=90000.0))
    r, central = 130.0, M
    for n, m in ((5, 8.0), (8, 6.0), (13, 5.0)):
        bs += ring(1 + used, [f"World {used + i + 1}" for i in range(n)], "TERRESTRIAL", m, r, central,
                   -math.pi / 2 + used * GOLDEN_ANGLE, 290.0, life_level=6, life_biomass=30000.0, **CYAN)
        used, central, r = used + n, central + n * m, r * PHI
    write("collapse", bs, camera(1380, fx=HI), heat=0, layers=("life", "trails"))


def supernova(M=3500.0, ff=0.27, w=2700):
    """A blue supergiant at the end of its fuel: it swells, reddens and dies by itself (burn rate set in capture.py)."""
    bs = [body(0, "Sol", "STAR", M, (0, 0), (0, 0), 21000.0, fuel=M * 100.0 * ff)]
    used = 0
    for n, m, rad in ((8, 6.0, 470.0), (13, 6.0, 470.0 * math.sqrt(PHI))):
        bs += ring(1 + used, [f"World {used + i + 1}" for i in range(n)], "TERRESTRIAL", m, rad, M,
                   -math.pi / 2 + used * GOLDEN_ANGLE, 290.0, life_level=6, life_biomass=30000.0, **CYAN)
        used += n
    write("supernova", bs, camera(w, fx=HI), heat=1, layers=("life", "trails"))


def predict():
    """Neutron star with two giants: room for a looping predicted path (edit crop 1280x720 at (344, 180))."""
    M = 2500.0
    bs = [body(0, "Ember", "NEUTRONSTAR", M, (0, 0), (0, 0), 15500.0)]
    for i, (n, m, r, a, t) in enumerate((("Castor", 12.0, 84.0, 0.6, 300.0), ("Pollux", 20.0, 84.0 * PHI, 3.34, 210.0))):
        v = math.sqrt(G * (M + m) / r); bs.append(body(i + 1, n, "ROCKY", m, polar(r, a), (-v * math.sin(a), v * math.cos(a)), t))
    write("predict", bs, camera(900, fx=1135 / 1920), heat=0, layers=("trails",))


def landing():
    """Ringed gas giant on the lower-left golden point, large moon one wide orbit out."""
    M, m, R = 395.0, 60.0, 112.0
    v = math.sqrt(G * (M + m) / R)
    a = -math.pi * 0.30
    mp = polar(R, a)
    mv = (-v * M / (M + m) * math.sin(a), v * M / (M + m) * math.cos(a))
    gv = (-mv[0] * m / M, -mv[1] * m / M)
    bs = [body(0, "Jove", "GASGIANT", M, (0, 0), gv, 420.0, atmo_cur=0.0),
          body(1, "Luna", "TERRESTRIAL", m, mp, mv, 285.0, life_level=3, life_biomass=60000.0)]
    write("landing", bs, camera(470, (mp[0] * m / (M + m), mp[1] * m / (M + m)), fx=HI), ring_dust((0, 0), gv, M, 34, 34 * PHI, 3400), heat=0, layers=("trails",))


def info():
    """Ringed giant with a living moon and a rocky one, composed for the 1244x700 crop at (0, 308) used in the edit."""
    M = 395.0
    bs = [body(0, "Jove", "GASGIANT", M, (0, 0), (0, 0), 420.0)]
    for i, (n, kind, m, r, a, t, kw) in enumerate((("Luna", "TERRESTRIAL", 12.0, 78.0, -0.9, 290.0, dict(life_level=4, life_biomass=60000.0)),
                                                   ("Cinder", "ROCKY", 8.0, 102.0, 2.2, 640.0, {}))):
        v = math.sqrt(G * (M + m) / r); p = polar(r, a)
        bs.append(body(i + 1, n, kind, m, p, (-v * math.sin(a), v * math.cos(a)), t, **kw))
    w = 620.0
    write("info", bs, camera(w, fx=769 / 1920, fy=658 / 1080), ring_dust((0, 0), (0, 0), M, 34, 34 * PHI, 3400), heat=0, gui=1)


def shield():
    """Six heavy worlds in golden-angle order close in on the ship and break on its shield one after another."""
    bs = []
    for i in range(6):
        a, r, v = -math.pi / 2 + i * GOLDEN_ANGLE, 100.0 + 58.0 * i, 0.66
        d = polar(1.0, a)
        bs.append(body(i, f"Vagrant {i + 1}", "TERRESTRIAL", 88.0, (d[0] * r, d[1] * r), (-d[0] * v, -d[1] * v), 500.0 + 260 * i))
    write("shield", bs, camera(480, fx=HI), heat=0, layers=("trails",))


def triple():
    """Three gas giants on a Lagrange triangle with too little speed: they waltz inward and merge."""
    bs = ring(0, ["Gog", "Magog", "Agog"], "GASGIANT", 390.0, 150.0, 0.0, -math.pi / 2, 700.0, boost=0.5)
    write("triple", bs, camera(620, fx=HI, fy=0.5), heat=1)


def build():
    flower(); sunflower(); collapse(); supernova(); predict(); landing(); info(); shield(); triple(); triad()
    eight("eight_trails", 265.0, 1000, 0.5, ("trails",))
    eight("eight_gravity", 265.0, 1000, 0.5, ("gravity",))
    triad("triad_vectors", ("gravity_vectors",))
    triad("triad_temperature", ("temperature",))
    garden("life")
    garden("colony", layers=("life", "trails"), start="launch")
    # composed for the 1380x776 crops used in the edit: ticker bottom left, "State saved" label bottom right
    garden("ticker", w=1794, fx=853 / 1920, fy=692 / 1080, gui=1, layers=("life",))
    garden("saves", w=1794, fx=1393 / 1920, fy=692 / 1080, gui=1, layers=("life", "trails"), start="evolved")
    garden("menu", w=1350, fx=HI + 0.02, gui=1, layers=(), start="evolved")
    garden("insight", w=1350, fx=0.36, gui=1, layers=("life",), start="evolved")


if __name__ == "__main__":
    build()
    print("wrote", len(list(SCEN.glob("*.json"))), "golden scenes")
