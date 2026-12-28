"""Round-2 trailer scenarios: binary stars, black-hole disruption, moving-moon landing, resonance trails."""
from __future__ import annotations
import json, math, copy
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCEN = ROOT / "scenarios"
G = 0.00667

BASE = json.loads((SCEN / "trailer_hero_system.json").read_text())
DEFAULT_CFG = copy.deepcopy(BASE["config"])
for k in ("layer_gravity", "layer_temperature", "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability"):
    DEFAULT_CFG[k] = 0
DEFAULT_CFG.update({"paused": 0, "show_gui": 0, "bloom_enabled": 1, "heat_enabled": 1, "gravity_enabled": 1,
                   "viz_density": 69, "timestep": 10, "max_particles": 15000})


def cfg(**kw):
    c = copy.deepcopy(DEFAULT_CFG)
    c.update(kw)
    return c


def body(oid, name, btype, mass, x, y, xv, yv, temp=0.0, subtype="NONE", fuel=0.0, age=0.0,
         atmo=0.0, life=0, biomass=0.0):
    return {"id": oid, "name": name, "x": x, "y": y, "xv": xv, "yv": yv, "mass": mass,
            "type": btype, "subtype": subtype, "temp": temp, "fuel": fuel, "age": age,
            "atmo_cur": atmo, "atmo_pot": atmo, "life_level": life, "life_biomass": biomass}


def write(name, bodies, camera, config=None):
    j = {"format": "gravity-simulator-save", "version": 1, "curr_time": 0, "iteration": 0,
         "config": config or cfg(), "camera": camera, "bodies": bodies, "particles": []}
    p = SCEN / name
    p.write_text(json.dumps(j, indent=1), encoding="utf-8")
    print("wrote", p.name)


# ---------------------------------------------------------------------------
# Close binary stars for mixed-up layer looks
# ---------------------------------------------------------------------------
m1, m2 = 650.0, 800.0
mt = m1 + m2
R = 190.0
r1 = R * m2 / mt
r2 = R * m1 / mt
vrel = math.sqrt(G * mt / R)
v1 = vrel * m2 / mt
v2 = vrel * m1 / mt
bodies = [
    body(0, "Aster", "STAR", m1, -r1, 0.0, 0.0, -v1, temp=4300.0, fuel=120000.0),
    body(1, "Boreal", "STAR", m2, r2, 0.0, 0.0, v2, temp=3200.0, fuel=150000.0),
]
# a couple of circumbinary planets for context / trails
for i, (rr, ang, mass) in enumerate([(380.0, 35.0, 10.0), (520.0, 215.0, 14.0)]):
    a = math.radians(ang)
    sp = math.sqrt(G * mt / rr)
    bodies.append(body(2 + i, ["Cinder", "Halcyon"][i], "TERRESTRIAL", mass,
                       rr * math.cos(a), rr * math.sin(a), -sp * math.sin(a), sp * math.cos(a),
                       temp=260.0, atmo=100.0))
write("trailer_binary.json", bodies, {"cx": 0, "cy": 0, "w": 720, "h": 405}, cfg())

# ---------------------------------------------------------------------------
# Black hole ripping a star apart + inner debris crossing the Roche zone
# ---------------------------------------------------------------------------
bh_mass = 2500.0
# black hole radius ~ 11.1 world units; compact-remnant Roche zone = 3*(r_bh + r_victim)
star_mass = 600.0
# star starts ~210u out on an eccentric inward orbit (passes well inside the ~160u Roche zone)
sx, sy = 210.0, 0.0
sv = 0.245
bodies = [
    body(0, "Singularity", "BLACKHOLE", bh_mass, 0.0, 0.0, 0.0, 0.0, temp=0.0),
    body(1, "Doomed Star", "STAR", star_mass, sx, sy, 0.0, sv, temp=4200.0, fuel=120000.0),
]
# inner rocky/terrestrial worlds already skimming the disruption zone
for i, (rr, ang, mass, sm) in enumerate([
    (46.0, 35.0, 9.0, 0.95), (58.0, 115.0, 12.0, 0.92), (70.0, 190.0, 8.0, 0.88),
    (82.0, 255.0, 14.0, 0.82), (96.0, 320.0, 10.0, 0.78),
]):
    a = math.radians(ang)
    sp = math.sqrt(G * (bh_mass + mass) / rr) * sm
    bodies.append(body(2 + i, f"Wreck {i+1}", "TERRESTRIAL", mass,
                       rr * math.cos(a), rr * math.sin(a), -sp * math.sin(a), sp * math.cos(a),
                       temp=900.0, atmo=60.0))
write("trailer_blackhole_action.json", bodies, {"cx": 30, "cy": 0, "w": 520, "h": 292.5},
      cfg(show_gui=0, bloom_enabled=1, max_particles=18000, viz_density=69))

# ---------------------------------------------------------------------------
# Ship landing on a moving moon orbiting gas giant Jove
# ---------------------------------------------------------------------------
host_m, moon_m = 350.0, 95.0
sep = 100.0
v_rel = math.sqrt(G * (host_m + moon_m) / sep)
omega = v_rel / sep
x_host = -sep * moon_m / (host_m + moon_m)
x_moon = sep * host_m / (host_m + moon_m)
v_host = omega * x_host       # left of barycentre -> downward
v_moon = omega * x_moon       # right of barycentre -> upward (same ccw orbit)
bodies = [
    body(0, "Jove", "GASGIANT", host_m, x_host, 0.0, 0.0, v_host, temp=520.0),
    body(1, "Luna", "TERRESTRIAL", moon_m, x_moon, 0.0, 0.0, v_moon, temp=260.0),
]
write("trailer_moon_landing.json", bodies, {"cx": 15, "cy": 0, "w": 340, "h": 191.25},
      cfg(show_gui=1, layer_trails=1, viz_density=69, timestep=10))

# ---------------------------------------------------------------------------
# Resonance trails: 1:2:4 resonant planets + timestep-50 timelapse look
# ---------------------------------------------------------------------------
star_m = 800.0
r_inner = 150.0
ratio = 2.0 ** (2.0 / 3.0)
orbits = [r_inner, r_inner * ratio, r_inner * ratio * ratio]
angles = [20.0, 125.0, 245.0]
masses = [7.0, 11.0, 15.0]
bodies = [body(0, "Resonance Star", "STAR", star_m, 0.0, 0.0, 0.0, 0.0, temp=5200.0, fuel=120000.0)]
for i, (rr, ang, mass) in enumerate(zip(orbits, angles, masses)):
    a = math.radians(ang)
    sp = math.sqrt(G * star_m / rr)
    btype = "TERRESTRIAL" if i < 2 else "ROCKY"
    bodies.append(body(1 + i, ["Pulse", "Echo", "Drift"][i], btype, mass,
                       rr * math.cos(a), rr * math.sin(a), -sp * math.sin(a), sp * math.cos(a),
                       temp=298.0 if btype == "TERRESTRIAL" else 160.0,
                       atmo=300.0 if btype == "TERRESTRIAL" else 0.0))
write("trailer_resonance.json", bodies, {"cx": 0, "cy": 0, "w": 1000, "h": 562.5},
      cfg(show_gui=0, layer_trails=1, viz_density=69, timestep=50, bloom_enabled=1))
