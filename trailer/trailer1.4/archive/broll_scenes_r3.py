"""Round-3 b-roll scenes: slower-pace + clean framing (B entire scene in FOV, or A deliberate close-in).

Writes scenarios/trailer_*.json. Run: python trailer/broll_scenes_r3.py
"""
from __future__ import annotations

import copy
import json
import math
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
              "viz_density": 75, "timestep": 10, "max_particles": 15000, "fuel_burn_rate": 1.0, "rng_seed": 42})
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


def civ(civ_id, name, desc, col):
    return {"civ_id": civ_id, "civ_name": name, "civ_desc": desc, "civ_r": col[0], "civ_g": col[1], "civ_b": col[2]}


def write(name, bodies, camera, config=None, particles=None):
    j = {"format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
         "config": config or cfg(), "camera": camera, "bodies": bodies, "particles": particles or []}
    p = SCEN / name
    p.write_text(json.dumps(j, indent=1), encoding="utf-8")
    print("wrote", p.name)


K_ITAX = civ(10, "Itaxians", "Luminous reef-builders of the shallow seas", (110, 220, 255))
K_KLAT = civ(10, "Klatoods", "Glowing reef-builders of the shallow seas", (110, 220, 255))
K_LYRA = civ(70, "Lyrans", "Warm-blooded canyon astronomers", (255, 180, 80))
K_TEST = civ(77, "Testians", "Tall birds on cliffs", (255, 200, 80))

# 1) shield blast: fast incoming world (v=0.7 > landing threshold 0.5); slow-motion in capture (timestep 2)
write("trailer_shield_blast.json", [
    body(0, "Vagrant", "TERRESTRIAL", 60.0, -130.0, 12.0, 0.7, 0.0, temp=600.0, atmo=100.0),
], {"cx": 0, "cy": 0, "w": 640, "h": 360}, cfg(max_particles=18000))

# 2) remnant (clean): white dwarf + Aster (in HZ) + Boreal (outer, inside FOV); no Cryos leaving frame
write("trailer_remnant_broll.json", [
    body(0, "White Dwarf", "WHITEDWARF", 600.0, 0.0, 0.0, 0.0, 0.0, temp=25000.0),
    body(1, "Aster", "TERRESTRIAL", 14.0, *circ(0, 0, 0, 0, 600.0, 118.0, 30.0, 14.0)[:2],
         *circ(0, 0, 0, 0, 600.0, 118.0, 30.0, 14.0)[2:], temp=298.0, atmo=300.0, life=3, biomass=3000.0),
    body(2, "Boreal", "TERRESTRIAL", 16.0, *circ(0, 0, 0, 0, 600.0, 190.0, 195.0, 16.0)[:2],
         *circ(0, 0, 0, 0, 600.0, 190.0, 195.0, 16.0)[2:], temp=180.0, atmo=300.0),
], {"cx": 0, "cy": 0, "w": 780, "h": 438.75}, cfg(max_particles=12000))

# 3) binary stars only (no circumbinary planets leaving frame): entire scene in FOV
m1, m2 = 650.0, 800.0
mt, R = m1 + m2, 190.0
r1, r2 = R * m2 / mt, R * m1 / mt
vrel = math.sqrt(G * mt / R)
write("trailer_binary_broll.json", [
    body(0, "Aster", "STAR", m1, -r1, 0.0, 0.0, -vrel * m2 / mt, temp=4300.0, fuel=120000.0),
    body(1, "Boreal", "STAR", m2, r2, 0.0, 0.0, vrel * m1 / mt, temp=3200.0, fuel=150000.0),
], {"cx": 0, "cy": 0, "w": 720, "h": 405}, cfg())

# 4) resonance trails: camera 1500u so outer 1:2:4 orbit (r=378) fits completely inside FOV
star_m, r_inner = 800.0, 150.0
ratio = 2.0 ** (2.0 / 3.0)
orbits = [r_inner, r_inner * ratio, r_inner * ratio * ratio]
bodies = [body(0, "Resonance Star", "STAR", star_m, 0.0, 0.0, 0.0, 0.0, temp=5200.0, fuel=120000.0)]
for i, (rr, ang, mass) in enumerate(zip(orbits, [20.0, 125.0, 245.0], [7.0, 11.0, 15.0])):
    x, y, vx, vy = circ(0, 0, 0, 0, star_m, rr, ang, mass)
    bt = "TERRESTRIAL" if i < 2 else "ROCKY"
    bodies.append(body(1 + i, ["Pulse", "Echo", "Drift"][i], bt, mass, x, y, vx, vy,
                       temp=298.0 if bt == "TERRESTRIAL" else 160.0, atmo=300.0 if bt == "TERRESTRIAL" else 0.0))
write("trailer_resonance_broll.json", bodies, {"cx": 0, "cy": 0, "w": 1500, "h": 843.75},
      cfg(layer_trails=1, timestep=50))

# 5) compact life timelapse: star + Itaxaxo(+Meraturus) + Aurelia + Lyra, no asteroid belt; whole system in FOV
SM = 600.0
ix, iy, ivx, ivy = circ(0, 0, 0, 0, SM, 185.0, 100.0, 18.0)
mx, my, mvx, mvy = circ(ix, iy, ivx, ivy, 18.0, 15.0, 40.0, 0.8)
ax, ay, avx, avy = circ(0, 0, 0, 0, SM, 295.0, 235.0, 10.0)
lx, ly, lvx, lvy = circ(0, 0, 0, 0, SM, 400.0, 340.0, 10.0)
life_bodies = [
    body(0, "Asordeneq 237", "STAR", SM, 0.0, 0.0, 0.0, 0.0, temp=2800.0, fuel=60000.0),
    body(1, "Itaxaxo", "TERRESTRIAL", 18.0, ix, iy, ivx, ivy, temp=298.0, atmo=300.0, life=1, biomass=20000.0, civ=K_KLAT),
    body(2, "Meraturus", "ROCKY", 0.8, mx, my, mvx, mvy, temp=240.0),
    body(3, "Aurelia", "TERRESTRIAL", 10.0, ax, ay, avx, avy, temp=298.0, atmo=300.0, life=1, biomass=12000.0, civ=K_KLAT),
    body(4, "Lyra", "TERRESTRIAL", 10.0, lx, ly, lvx, lvy, temp=298.0, atmo=300.0, life=1, biomass=8000.0, civ=K_LYRA),
]
write("trailer_life_timelapse.json", life_bodies, {"cx": -10, "cy": -20, "w": 1520, "h": 855},
      cfg(layer_life=1, heat_enabled=0, viz_density=75, timestep=6, rng_seed=42, max_particles=12000))

# 6) life close-up (framing A): Itaxaxo + moon Meraturus only, star outside FOV; high biomass so evolution plays at timestep 1-2
cx_, cy_, cvx_, cvy_ = circ(0, 0, 0, 0, SM, 185.0, 100.0, 18.0)
mx_, my_, mvx_, mvy_ = circ(cx_, cy_, cvx_, cvy_, 18.0, 15.0, 40.0, 0.8)
write("trailer_life_closeup.json", [
    body(0, "Asordeneq 237", "STAR", SM, 0.0, 0.0, 0.0, 0.0, temp=2800.0, fuel=60000.0),
    body(1, "Itaxaxo", "TERRESTRIAL", 18.0, cx_, cy_, cvx_, cvy_, temp=298.0, atmo=300.0, life=1, biomass=22000.0, civ=K_KLAT),
    body(2, "Meraturus", "ROCKY", 0.8, mx_, my_, mvx_, mvy_, temp=240.0),
], {"cx": -62, "cy": 190, "w": 640, "h": 360}, cfg(layer_life=1, heat_enabled=0, viz_density=75, timestep=1, rng_seed=42, max_particles=12000))

# 7/8/9) clean evolved hero system (no asteroid belt / dust): Life layer, climax, settings-UI scenes
hero = json.loads((SCEN / "trailer_hero_system.json").read_text())
keep = {"Asordeneq 237", "Hyperoperoxos 197", "Itaxaxo", "Meraturus", "Aurelia", "Lyra"}
clean = [copy.deepcopy(b) for b in hero["bodies"] if b.get("name") in keep]
print("hero clean bodies:", [b["name"] for b in clean])
write("trailer_life_layer_clean.json", clean, {"cx": 0, "cy": -10, "w": 2220, "h": 1248.75},
      cfg(layer_life=1, viz_density=75, timestep=10, max_particles=12000))
write("trailer_climax_clean.json", clean, {"cx": 0, "cy": -20, "w": 1700, "h": 956.25},
      cfg(layer_life=1, layer_trails=1, viz_density=85, timestep=10, max_particles=15000))
write("trailer_climax_clean_wide.json", clean, {"cx": 0, "cy": -10, "w": 2300, "h": 1293.75},
      cfg(layer_life=1, layer_trails=1, viz_density=85, timestep=10, max_particles=15000))
write("trailer_settings_ui.json", clean, {"cx": 0, "cy": -10, "w": 2220, "h": 1248.75},
      cfg(show_gui=1, layer_life=0, layer_trails=0, viz_density=75, timestep=10, max_particles=12000))

# 10) compact colony scene: the whole 5-world + star system stays in frame (B) while Testians colony ships fly Lambert arcs
col_bodies = [body(0, "Sol", "STAR", 800.0, 0.0, 0.0, 0.0, 0.0, temp=2900.0, fuel=100000000.0, atmo=300.0)]
for oid, name, bt, mass, orbit, ang, temp, atmo, life, bio, cv in [
    (1, "Homeworld", "TERRESTRIAL", 15.0, 220.0, 18.0, 298.0, 300.0, 5, 25000.0, K_TEST),
    (2, "Outpost", "TERRESTRIAL", 8.0, 280.0, 150.0, 298.0, 300.0, 7, 8000.0, K_TEST),
    # targets: cool terrestrial worlds (T=240 K, 300 kPa -> supported biomass ~4000): native life stays unicellular
    # for minutes, while a technological Testians colony survives and grows there (colony lights + civ links persist)
    (3, "New Haven", "TERRESTRIAL", 10.0, 330.0, 252.0, 240.0, 300.0, 0, 0.0, None),
    (4, "Primordia", "TERRESTRIAL", 9.0, 365.0, 96.0, 240.0, 300.0, 0, 0.0, None),
    (5, "Farpoint", "TERRESTRIAL", 12.0, 400.0, 318.0, 240.0, 300.0, 0, 0.0, None),
]:
    x, y, vx, vy = circ(0, 0, 0, 0, 800.0, orbit, ang, mass)
    col_bodies.append(body(oid, name, bt, mass, x, y, vx, vy, temp=temp, atmo=atmo, life=life, biomass=bio, civ=cv))
write("trailer_colony_broll.json", col_bodies, {"cx": 0, "cy": -10, "w": 1500, "h": 843.75},
      cfg(layer_life=1, layer_trails=1, heat_enabled=0, viz_density=75, timestep=10, max_particles=15000))
