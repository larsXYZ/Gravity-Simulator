"""Deterministic trailer scene builders for Gravity Simulator v1.4.

Writes replayable scenarios to scenarios/trailer_*.json. These are plain
gravity-simulator-save files built either from a real Generate-System dump
(trailer/hero_base.json) or hand-authored circular orbits (G = 0.00667).

Run:  python trailer/scenes.py            # build every scene
      python trailer/scenes.py hero magnetar
"""
from __future__ import annotations

import copy
import json
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCEN = ROOT / "scenarios"
HERO_BASE = ROOT / "trailer" / "hero_base.json"   # raw H-drag dump (recentred copy of trailer_generated)
G = 0.00667

DEFAULT_CONFIG = {
    "paused": 0, "gravity_enabled": 1, "heat_enabled": 1, "show_gui": 1, "bloom_enabled": 1,
    "autobound": 0, "layer_gravity": 0, "layer_temperature": 0, "layer_gravity_vectors": 0,
    "layer_life": 0, "layer_trails": 0, "layer_habitability": 0, "render_life_always": 0,
    "viz_density": 69, "timestep": 10, "fuel_burn_rate": 1.0, "rng_seed": 42,
    "predictor_max_bodies": 30, "predictor_mass_ratio": 0.05, "predictor_corridor": 3.0,
    "temperature_unit": 0, "max_particles": 11000,
}

LAYER_KEYS = ["layer_gravity", "layer_temperature", "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability"]


# ---------------------------------------------------------------------------
# helpers
# ---------------------------------------------------------------------------

def cfg(**kw) -> dict:
    c = copy.deepcopy(DEFAULT_CONFIG)
    c.update(kw)
    return c


def camera(cx=0.0, cy=0.0, w=1920.0, h=1080.0) -> dict:
    return {"cx": cx, "cy": cy, "w": w, "h": h}


def body(oid, name, btype, mass, x, y, xv, yv, temp=0.0, subtype="NONE", fuel=0.0, age=0.0,
         atmo=0.0, life=0, biomass=0.0, civ_id=None, civ_name="", civ_desc="", civ_col=None) -> dict:
    d = {
        "id": oid, "name": name, "x": x, "y": y, "xv": xv, "yv": yv, "mass": mass,
        "type": btype, "subtype": subtype, "temp": temp, "fuel": fuel, "age": age,
        "atmo_cur": atmo, "atmo_pot": atmo, "life_level": life, "life_biomass": biomass,
    }
    if civ_col is not None:
        d.update({"civ_id": oid if civ_id is None else civ_id, "civ_name": civ_name, "civ_desc": civ_desc,
                  "civ_r": civ_col[0], "civ_g": civ_col[1], "civ_b": civ_col[2]})
    elif civ_id is not None:
        d["civ_id"] = civ_id
    return d


def circular(cx, cy, cvx, cvy, central_mass, orbit, angle_deg, mass, speed_mult=1.0):
    """Position/velocity for a circular (or slightly eccentric) orbit around a moving central body."""
    a = math.radians(angle_deg)
    x = cx + orbit * math.cos(a)
    y = cy + orbit * math.sin(a)
    v = math.sqrt(G * (central_mass + mass) / orbit) * speed_mult
    return x, y, cvx - v * math.sin(a), cvy + v * math.cos(a)


def write_scene(name: str, bodies: list, cam: dict, config: dict | None = None, particles=None, curr_time=0.0,
                iteration=0) -> Path:
    j = {
        "format": "gravity-simulator-save", "version": 1, "curr_time": curr_time, "iteration": iteration,
        "config": config or cfg(), "camera": cam, "bodies": bodies, "particles": particles or [],
    }
    p = SCEN / name
    p.write_text(json.dumps(j, indent=1), encoding="utf-8")
    print(f"wrote {p.relative_to(ROOT)}  ({len(bodies)} bodies)")
    return p


def load_json(path: Path) -> dict:
    return json.loads(Path(path).read_text(encoding="utf-8"))


# ---------------------------------------------------------------------------
# Hero system (from a real Generate System H-drag dump, enriched with life)
# ---------------------------------------------------------------------------

CIV_ITAXIANS = {"civ_name": "Itaxians", "civ_desc": "Luminous reef-builders of the shallow seas", "civ_col": (110, 220, 255)}
CIV_LYRANS = {"civ_name": "Lyrans", "civ_desc": "Warm-blooded canyon astronomers", "civ_col": (255, 180, 80)}


def _uplevel(j):
    """Rename/enrich the generated planets into a living multi-world civilization."""
    j = copy.deepcopy(j)
    st = next(b for b in j["bodies"] if b["type"] == "STAR")
    sx, sy = st["x"], st["y"]
    # recentre the system on the star
    for b in j["bodies"]:
        b["x"] -= sx
        b["y"] -= sy
    st["x"] = 0.0
    st["y"] = 0.0
    st["name"] = st.get("name", "Asordeneq 237") or "Asordeneq 237"

    by_id = {b["id"]: b for b in j["bodies"]}
    home = by_id[10]
    home.update({"name": "Itaxaxo", "temp": 298.0, "atmo_cur": 300.0, "atmo_pot": 300.0,
                 "life_level": 7, "life_biomass": 60000.0, "civ_id": 10,
                 "civ_name": CIV_ITAXIANS["civ_name"], "civ_desc": CIV_ITAXIANS["civ_desc"],
                 "civ_r": CIV_ITAXIANS["civ_col"][0], "civ_g": CIV_ITAXIANS["civ_col"][1],
                 "civ_b": CIV_ITAXIANS["civ_col"][2]})
    next_id = max(b["id"] for b in j["bodies"]) + 1

    # Colony world of the same civilization (link line in Life layer), further out
    x, y, vx, vy = circular(0, 0, st["xv"], st["yv"], 600.0, 520.0, 150.0, 14.0)
    aurelia = body(next_id, "Aurelia", "TERRESTRIAL", 14.0, x, y, vx, vy, temp=298.0, atmo=300.0,
                   life=6, biomass=15000.0, civ_id=10, civ_name=CIV_ITAXIANS["civ_name"],
                   civ_desc=CIV_ITAXIANS["civ_desc"], civ_col=CIV_ITAXIANS["civ_col"])
    j["bodies"].append(aurelia)
    next_id += 1

    # Independent young civilization (Global stage, no interplanetary lines yet)
    x, y, vx, vy = circular(0, 0, st["xv"], st["yv"], 600.0, 610.0, 15.0, 16.0)
    lyra = body(next_id, "Lyra", "TERRESTRIAL", 16.0, x, y, vx, vy, temp=298.0, atmo=300.0,
                life=5, biomass=12000.0, civ_id=next_id, civ_name=CIV_LYRANS["civ_name"],
                civ_desc=CIV_LYRANS["civ_desc"], civ_col=CIV_LYRANS["civ_col"])
    j["bodies"].append(lyra)
    next_id += 1
    return j, home, aurelia, lyra


def build_hero():
    base = load_json(HERO_BASE)
    j, home, aurelia, lyra = _uplevel(base)
    j["config"] = cfg()   # all layers off, HUD on, running
    j["camera"] = camera(20, -25, 1320, 742.5)
    out = SCEN / "trailer_hero_system.json"
    out.write_text(json.dumps(j, indent=1), encoding="utf-8")
    print(f"wrote {out.relative_to(ROOT)}  ({len(j['bodies'])} bodies)")

    # early-life variant for the timelapse shot (same geometry, life barely started)
    early = copy.deepcopy(j)
    for b in early["bodies"]:
        if b["name"] in ("Itaxaxo", "Aurelia", "Lyra"):
            b["life_level"] = 1 if b["name"] == "Itaxaxo" else 0
            b["life_biomass"] = 300.0 if b["name"] == "Itaxaxo" else 0.0
            for k in ("civ_id", "civ_name", "civ_desc", "civ_r", "civ_g", "civ_b"):
                b.pop(k, None)
    early["camera"] = camera(-260, -280, 620, 348.75)   # push-in on the habitable world
    early["config"] = cfg(layer_life=1)
    out = SCEN / "trailer_life_early.json"
    out.write_text(json.dumps(early, indent=1), encoding="utf-8")
    print(f"wrote {out.relative_to(ROOT)}  ({len(early['bodies'])} bodies)")

    # full-system layer stage (wide, fixed camera, HUD on, all layers off)
    lay = copy.deepcopy(j)
    lay["camera"] = camera(0, -10, 1920, 1080)
    lay["config"] = cfg()
    out = SCEN / "trailer_layers.json"
    out.write_text(json.dumps(lay, indent=1), encoding="utf-8")
    print(f"wrote {out.relative_to(ROOT)}  ({len(lay['bodies'])} bodies)")

    # evolved society used for the wide climax shot (Life + Trails on, HUD off)
    wide = copy.deepcopy(j)
    wide["camera"] = camera(0, -10, 1920, 1080)
    wide["config"] = cfg(show_gui=0, layer_life=1, layer_trails=1)
    out = SCEN / "trailer_life_evolved.json"
    out.write_text(json.dumps(wide, indent=1), encoding="utf-8")
    print(f"wrote {out.relative_to(ROOT)}  ({len(wide['bodies'])} bodies)")


# ---------------------------------------------------------------------------
# Magnetar magnetic Roche field shredding a cluster of rocky worlds
# ---------------------------------------------------------------------------

def build_magnetar():
    bodies = []
    mag_mass = 600.0
    bodies.append(body(0, "Magnetar", "NEUTRONSTAR", mag_mass, 0.0, 0.0, 0.0, 0.0, temp=450000.0, subtype="MAGNETAR"))
    # victims inside / falling into the 10 x radiusSum magnetic Roche zone (~118 world units)
    specs = [
        # name, mass, orbit, angle, speed_mult, radial_in
        ("Cinder", 6.0, 112.0, 18.0, 1.00, 0.000),
        ("Vesper", 9.0, 84.0, 96.0, 0.94, 0.000),
        ("Onyx", 12.0, 100.0, 168.0, 0.97, 0.000),
        ("Halcyon", 7.0, 122.0, 232.0, 1.00, -0.040),
        ("Tarn", 10.0, 132.0, 300.0, 1.00, -0.050),
        ("Mica", 5.0, 142.0, 52.0, 1.00, -0.055),
        ("Sable", 8.0, 150.0, 128.0, 1.00, -0.052),
        ("Quill", 6.5, 158.0, 205.0, 1.00, -0.048),
        ("Dusk", 11.0, 165.0, 268.0, 1.00, -0.050),
        ("Ember", 7.5, 172.0, 338.0, 1.00, -0.050),
    ]
    oid = 1
    for name, mass, orbit, ang, sm, vr in specs:
        a = math.radians(ang)
        x, y, vx, vy = circular(0, 0, 0, 0, mag_mass, orbit, ang, mass, sm)
        vx += vr * math.cos(a)
        vy += vr * math.sin(a)
        bodies.append(body(oid, name, "ROCKY", mass, x, y, vx, vy, temp=420.0))
        oid += 1
    # small debris/asteroids as a backdrop field (not massive enough to break up)
    for i in range(22):
        ang = i * (360.0 / 22.0) + 7.0 * ((i * 37) % 5)
        orbit = 190.0 + 28.0 * ((i * 53) % 6)
        mass = 0.6 + 0.35 * ((i * 29) % 5)
        x, y, vx, vy = circular(0, 0, 0, 0, mag_mass, orbit, ang, mass)
        bodies.append(body(oid, f"Debris {i+1}", "ROCKY", mass, x, y, vx, vy, temp=260.0))
        oid += 1
    write_scene("trailer_magnetar.json", bodies, camera(0, 0, 460, 258.75), cfg(show_gui=0))


# ---------------------------------------------------------------------------
# Slow-cooling white dwarf with a habitable terrestrial world (Habitability layer)
# ---------------------------------------------------------------------------

def build_remnant():
    bodies = [body(0, "White Dwarf", "WHITEDWARF", 600.0, 0.0, 0.0, 0.0, 0.0, temp=25000.0)]
    # habitable zone around a 600-mass white dwarf: place a world where T_eq ~ 298 K.
    # T_eq = tempConstTwo * L / (SBconst * d) with L = SBconst * r^2 * T
    # T_eq = tempConstTwo * L / (SBconst * d) ~ 34380 / d  -> 298 K at d ~ 115
    for i, (orbit, ang, mass) in enumerate([(118.0, 30.0, 14.0), (190.0, 195.0, 16.0), (270.0, 285.0, 9.0)]):
        x, y, vx, vy = circular(0, 0, 0, 0, 600.0, orbit, ang, mass)
        bodies.append(body(i + 1, ["Aster", "Boreal", "Cryos"][i], "TERRESTRIAL" if i < 2 else "ROCKY",
                           mass, x, y, vx, vy, temp=298.0 if i == 0 else 180.0,
                           atmo=300.0 if i < 2 else 0.0, life=3 if i == 0 else 0,
                           biomass=3000.0 if i == 0 else 0.0))
    write_scene("trailer_remnant.json", bodies, camera(0, 0, 640, 360), cfg(show_gui=0, viz_density=69))


# ---------------------------------------------------------------------------
# Ship landing: a single terrestrial world at rest + camera close-up
# ---------------------------------------------------------------------------

def build_landing():
    bodies = [body(0, "Verdant", "TERRESTRIAL", 30.0, 0.0, 0.0, 0.0, 0.0, temp=298.0, atmo=300.0)]
    write_scene("trailer_landing.json", bodies, camera(0, 0, 640, 360), cfg(show_gui=1, layer_life=0))


# ---------------------------------------------------------------------------
# Collision / explosion bloom (proto-system style impact)
# ---------------------------------------------------------------------------

def build_collision():
    m1, m2 = 800.0, 220.0
    v = 0.055
    x0, y0 = -55.0, 0.0
    bodies = [
        body(0, "ProtoStar A", "STAR", m1, x0, 0.0, v, 0.0, temp=3200.0, fuel=100000.0),
        body(1, "ProtoStar B", "BROWNDWARF", m2, -x0, 0.0, -v, 0.0, temp=1800.0, fuel=100000.0),
    ]
    write_scene("trailer_collision.json", bodies, camera(0, 0, 620, 348.75), cfg(show_gui=0))


# ---------------------------------------------------------------------------
# Black hole accretion disc close-up
# ---------------------------------------------------------------------------

def build_blackhole():
    bodies = [body(0, "Singularity", "BLACKHOLE", 2500.0, 0.0, 0.0, 0.0, 0.0, temp=0.0)]
    for i, (orbit, ang, mass) in enumerate([(150.0, 20.0, 16.0), (175.0, 140.0, 8.0), (200.0, 250.0, 12.0),
                                            (120.0, 300.0, 5.0), (220.0, 70.0, 9.0)]):
        x, y, vx, vy = circular(0, 0, 0, 0, 2500.0, orbit, ang, mass)
        bodies.append(body(i + 1, f"World {i+1}", "TERRESTRIAL", mass, x, y, vx, vy, temp=298.0, atmo=300.0))
    write_scene("trailer_blackhole.json", bodies, camera(0, 0, 700, 393.75), cfg(show_gui=0, max_particles=15000))


# ---------------------------------------------------------------------------
# Colony ship: Global civilization on Homeworld, target world at 3 o'clock-ish
# ---------------------------------------------------------------------------

def build_colony():
    j = load_json(SCEN / "colonization_test.json")
    # re-time the target's placement slightly so the Lambert arc is a nice long curve;
    # keep the original structure (Sol 800, Homeworld Global, Targetia/Primordia/Outpost/Farpoint)
    j["config"].update({"paused": 0, "show_gui": 1, "timestep": 10, "fuel_burn_rate": 1.0, "rng_seed": 42,
                        "layer_gravity": 0, "layer_temperature": 0, "layer_gravity_vectors": 0,
                        "layer_life": 1, "layer_trails": 1, "layer_habitability": 0, "viz_density": 69,
                        "temperature_unit": 0, "max_particles": 11000})
    j["camera"] = camera(0, -40, 1700, 956.25)
    out = SCEN / "trailer_colony.json"
    out.write_text(json.dumps(j, indent=1), encoding="utf-8")
    print(f"wrote {out.relative_to(ROOT)}  ({len(j['bodies'])} bodies)")


BUILDERS = {
    "hero": build_hero,
    "magnetar": build_magnetar,
    "remnant": build_remnant,
    "landing": build_landing,
    "collision": build_collision,
    "blackhole": build_blackhole,
    "colony": build_colony,
}


def main(argv):
    names = argv[1:] or list(BUILDERS)
    for n in names:
        BUILDERS[n]()


if __name__ == "__main__":
    main(sys.argv)
