"""Round-2 b-roll scenarios (additions to round2_scenes.py) for the full capture pass."""
from __future__ import annotations
import copy, json, math, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCEN = ROOT / "scenarios"
G = 0.00667
CFG0 = json.loads((SCEN / "trailer_binary.json").read_text())["config"]


def cfg(**kw):
    c = copy.deepcopy(CFG0)
    for k in ("layer_gravity", "layer_temperature", "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability"):
        c[k] = 0
    c.update({"paused": 0, "show_gui": 0, "bloom_enabled": 1, "heat_enabled": 1, "gravity_enabled": 1,
              "viz_density": 75, "timestep": 10, "max_particles": 18000, "fuel_burn_rate": 1.0, "rng_seed": 42})
    c.update(kw)
    return c


def body(oid, name, btype, mass, x, y, xv, yv, temp=0.0, subtype="NONE", fuel=0.0, age=0.0,
         atmo=0.0, life=0, biomass=0.0, civ=None):
    d = {"id": oid, "name": name, "x": x, "y": y, "xv": xv, "yv": yv, "mass": mass, "type": btype, "subtype": subtype,
         "temp": temp, "fuel": fuel, "age": age, "atmo_cur": atmo, "atmo_pot": atmo, "life_level": life,
         "life_biomass": biomass}
    if civ:
        d.update(civ)
    return d


def circ(cx, cy, cvx, cvy, mass, orbit, angle_deg, m=0.0):
    a = math.radians(angle_deg)
    v = math.sqrt(G * (mass + m) / orbit)
    return cx + orbit * math.cos(a), cy + orbit * math.sin(a), cvx - v * math.sin(a), cvy + v * math.cos(a)


def write(name, bodies, camera, config=None, particles=None):
    j = {"format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
         "config": config or cfg(), "camera": camera, "bodies": bodies, "particles": particles or []}
    p = SCEN / name
    p.write_text(json.dumps(j, indent=1), encoding="utf-8")
    print("wrote", p.name)


def clone(src, name, **over):
    j = copy.deepcopy(json.loads((SCEN / src).read_text()))
    j.update(over)
    p = SCEN / name
    p.write_text(json.dumps(j, indent=1), encoding="utf-8")
    print("wrote", p.name)


# 1) wide black-hole disruption (more context around the debris arc)
j = json.loads((SCEN / "trailer_blackhole_action.json").read_text())
j["camera"] = {"cx": 30, "cy": 0, "w": 780, "h": 438.75}
j["config"]["max_particles"] = 20000
(SCEN / "trailer_bh_wide.json").write_text(json.dumps(j, indent=1), encoding="utf-8")
print("wrote trailer_bh_wide.json")

# 2) collision variants
m1, m2 = 800.0, 220.0
write("trailer_collision_broll.json", [
    body(0, "ProtoStar A", "STAR", m1, -55.0, 0.0, 0.055, 0.0, temp=3200.0, fuel=100000.0),
    body(1, "ProtoStar B", "BROWNDWARF", m2, 55.0, 0.0, -0.055, 0.0, temp=1800.0, fuel=100000.0),
], {"cx": 0, "cy": 0, "w": 1000, "h": 562.5}, cfg(max_particles=18000))

write("trailer_collision_planets.json", [
    body(0, "Vesper", "TERRESTRIAL", 46.0, -36.0, 0.0, 0.085, 0.0, temp=900.0, atmo=200.0, life=3, biomass=4000.0),
    body(1, "Caelum", "TERRESTRIAL", 38.0, 36.0, 0.0, -0.085, 0.0, temp=1100.0, atmo=200.0, life=2, biomass=2000.0),
    body(2, "Shard", "ROCKY", 7.0, 28.0, 58.0, -0.06, -0.05, temp=700.0),
], {"cx": 0, "cy": 0, "w": 560, "h": 315}, cfg(max_particles=18000))

# 3) fast-pass shield blast: player ship at origin, incoming terrestrial world swept into the 30u shield
write("trailer_shield_blast.json", [
    body(0, "Vagrant", "TERRESTRIAL", 60.0, -130.0, 12.0, 0.13, 0.0, temp=600.0, atmo=100.0),
], {"cx": 0, "cy": 0, "w": 640, "h": 360}, cfg(max_particles=18000))

# 4) tuned colony scene: two Testians worlds (amber) + two uninhabitable rock targets so colonies are founded reliably
civ_test = {"civ_id": 77, "civ_name": "Testians", "civ_desc": "Tall birds on cliffs", "civ_r": 255, "civ_g": 200, "civ_b": 80}
bodies = [body(0, "Sol", "STAR", 800.0, 0.0, 0.0, 0.0, 0.0, temp=2900.0, fuel=100000000.0, atmo=300.0)]
for oid, name, btype, mass, orbit, ang, temp, atmo, life, bio, cv in [
    (1, "Homeworld", "TERRESTRIAL", 15.0, 450.0, 18.0, 298.0, 300.0, 5, 25000.0, civ_test),
    (2, "Outpost", "TERRESTRIAL", 8.0, 540.0, 150.0, 298.0, 300.0, 7, 8000.0, civ_test),
    (3, "New Haven", "ROCKY", 10.0, 640.0, 252.0, 200.0, 0.0, 0, 0.0, None),
    (4, "Farpoint", "ROCKY", 12.0, 790.0, 318.0, 180.0, 0.0, 0, 0.0, None),
    (5, "Primordia", "ROCKY", 9.0, 700.0, 96.0, 190.0, 0.0, 0, 0.0, None),
]:
    x, y, vx, vy = circ(0, 0, 0, 0, 800.0, orbit, ang, mass)
    bodies.append(body(oid, name, btype, mass, x, y, vx, vy, temp=temp, atmo=atmo, life=life, biomass=bio, civ=cv))
write("trailer_colony_broll.json", bodies, {"cx": 0, "cy": -70, "w": 1760, "h": 990},
      cfg(show_gui=0, layer_life=1, layer_trails=1, viz_density=75, timestep=10, max_particles=15000))

# 5) remnant habitability, slightly wider so the whole field fits
clone("trailer_remnant.json", "trailer_remnant_broll.json", camera={"cx": 0, "cy": 0, "w": 780, "h": 438.75})
j = json.loads((SCEN / "trailer_remnant_broll.json").read_text())
j["config"].update({"show_gui": 0, "viz_density": 75, "max_particles": 12000})
(SCEN / "trailer_remnant_broll.json").write_text(json.dumps(j, indent=1), encoding="utf-8")

# 6) life timelapse: early-life hero system, wide enough that evolving worlds stay in frame at timestep 15
clone("trailer_life_early.json", "trailer_life_timelapse.json", camera={"cx": -10, "cy": -40, "w": 1600, "h": 900})
j = json.loads((SCEN / "trailer_life_timelapse.json").read_text())
j["config"].update({"show_gui": 0, "layer_life": 1, "layer_trails": 0, "viz_density": 75, "timestep": 15,
                    "rng_seed": 42, "max_particles": 15000})
for b in j["bodies"]:
    if b["name"] == "Itaxaxo":
        b["life_level"] = 1
        b["life_biomass"] = 300.0
    elif b["name"] in ("Aurelia", "Lyra"):
        b["life_level"] = 0
        b["life_biomass"] = 0.0
        for k in ("civ_id", "civ_name", "civ_desc", "civ_r", "civ_g", "civ_b"):
            b.pop(k, None)
(SCEN / "trailer_life_timelapse.json").write_text(json.dumps(j, indent=1), encoding="utf-8")
print("wrote trailer_life_timelapse.json")

# 7) close-up milestone: Itaxaxo + Meraturus with connection line toward Aurelia (Life layer)
clone("trailer_hero_system.json", "trailer_life_closeup.json", camera={"cx": -150, "cy": -280, "w": 640, "h": 360})
j = json.loads((SCEN / "trailer_life_closeup.json").read_text())
j["config"].update({"show_gui": 0, "layer_life": 1, "layer_trails": 0, "viz_density": 75, "max_particles": 12000})
(SCEN / "trailer_life_closeup.json").write_text(json.dumps(j, indent=1), encoding="utf-8")
print("wrote trailer_life_closeup.json")

# 8) wide climax start (zoomed-in variant of the evolved system for a pull-back)
clone("trailer_life_evolved.json", "trailer_climax_pullback.json", camera={"cx": 20, "cy": -30, "w": 1280, "h": 720})
j = json.loads((SCEN / "trailer_climax_pullback.json").read_text())
j["config"].update({"show_gui": 0, "layer_life": 1, "layer_trails": 1, "viz_density": 85, "max_particles": 15000})
(SCEN / "trailer_climax_pullback.json").write_text(json.dumps(j, indent=1), encoding="utf-8")
print("wrote trailer_climax_pullback.json")

# 9) Life layer solo on the evolved hero system (Life only, medium camera)
clone("trailer_hero_system.json", "trailer_life_layer.json", camera={"cx": 20, "cy": -25, "w": 1320, "h": 742.5})
j = json.loads((SCEN / "trailer_life_layer.json").read_text())
j["config"].update({"show_gui": 0, "layer_life": 1, "layer_trails": 0, "viz_density": 75, "max_particles": 12000})
(SCEN / "trailer_life_layer.json").write_text(json.dumps(j, indent=1), encoding="utf-8")
print("wrote trailer_life_layer.json")
