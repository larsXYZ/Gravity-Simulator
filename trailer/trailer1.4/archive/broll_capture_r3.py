"""Round-3 b-roll capture: slower pace + framing rule + new settings-GUI layer shot + weak-take fixes.

Reuses helpers from broll_capture.py (record_take writes raw + takes_meta.json; post via broll_post.py).

Run detached/hidden:
    Start-Process python -ArgumentList "trailer/broll_capture_r3.py a b c d e g" -WindowStyle Hidden
Groups: a (S01/S02 slow), b (moon+shield, focus), c (S03+S04, focus), d (S05), e (S06 clean), g (S08),
        ui (S06 settings GUI, focus), f (S07 clean take2, focus; needs fresh game process)
"""
from __future__ import annotations

import json
import math
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402
import broll_capture as bc  # noqa: E402

RAW = bc.RAW
PORT = bc.PORT


def _bh(rec, scene, ts, intact, action):
    bc.sfx(paused=1)
    bc.load(scene)
    bc.layers()
    bc.sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=ts)
    bc.sfx(paused=1)
    time.sleep(0.35)
    rec.start()
    try:
        time.sleep(intact)
        bc.sfx(paused=0)
        time.sleep(action)
    finally:
        wall = rec.stop()
    return {"wall": wall, "info": {"timestep": ts, "state": d.cmd("STATE", port=PORT)}}


def _coll(rec, scene, ts, lead, action):
    bc.sfx(paused=1)
    bc.load(scene)
    bc.layers()
    bc.sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=ts)
    bc.sfx(paused=1)
    time.sleep(0.35)
    rec.start()
    try:
        time.sleep(lead)
        bc.sfx(paused=0)
        time.sleep(action)
    finally:
        wall = rec.stop()
    return {"wall": wall, "info": {"timestep": ts}}


# ---------------------------------------------------------------------------
# a) S01 + S02 slow takes (UDP only)
# ---------------------------------------------------------------------------
def group_a():
    bc.record_take("S01_title_bh_slow_take1", "S01", "Gravity Simulator v1.4 (title card over action)",
                   lambda r: _bh(r, "scenarios/trailer_blackhole_action.json", 5, 1.0, 10.2),
                   "trailer_blackhole_action.json", "SET paused 1; LOAD; SET gui 0; layers off; timestep 5; rec; 1.0s; SET paused 0; 10.2s",
                   "Slow-motion (timestep 5, 2x slower than round 2) black-hole stellar disruption: intact hole + doomed star + red inner worlds, then worlds cross the 10x Roche zone and shred, star whips around the hole and is torn into a luminous crescent/debris stream; 11.6s. Title overlay added in edit.",
                   times=[0.6, 1.4, 2.2, 3.0, 3.8, 4.6, 5.4, 6.2, 7.0, 7.8, 8.8, 9.8, 10.8, 11.4],
                   notes="Framing A (close-in, subject fills frame; debris naturally crosses edges). Recommended title-card background.")
    bc.record_take("S02_bh_disruption_slow_take1", "S02", "Physics & Stellar Evolution",
                   lambda r: _bh(r, "scenarios/trailer_blackhole_action.json", 5, 0.55, 9.4),
                   "trailer_blackhole_action.json", "SET paused 1; LOAD; SET gui 0; layers off; timestep 5; rec; 0.55s; SET paused 0; 9.4s",
                   "Black-hole disruption for the physics montage at timestep 5: short intact beat, then inner worlds shred and the doomed star spirals in and is ripped into a glowing arc + debris cloud; 10.5s.",
                   times=[0.35, 1.0, 1.7, 2.4, 3.1, 3.8, 4.5, 5.3, 6.1, 7.0, 8.0, 9.0, 9.8, 10.3],
                   notes="Framing A (close-in).")
    bc.record_take("S02_collision_explosion_slow_take1", "S02", "Physics & Stellar Evolution",
                   lambda r: _coll(r, "scenarios/trailer_collision_broll.json", 4, 0.9, 7.4),
                   "trailer_collision_broll.json", "SET paused 1; LOAD; SET gui 0; layers off; timestep 4; rec; 0.9s; SET paused 0; 7.4s",
                   "Proto-star collision at timestep 4 (2.5x slower): 800-mass star + 220-mass brown dwarf approach, dwarf heats and tidally crumbles, merge flash + bloom, settles into bright star; 8.6s.",
                   times=[0.5, 1.4, 2.2, 2.8, 3.2, 3.5, 3.8, 4.1, 4.5, 5.0, 5.7, 6.5, 7.4, 8.3],
                   notes="Framing B (both bodies and blast fully inside FOV, camera 1000u). Flash at ~3.2-3.8s is a bright full-frame wash by design; the crumble beat precedes it.")
    bc.record_take("S02_collision_planets_slow_take1", "S02", "Physics & Stellar Evolution",
                   lambda r: _coll(r, "scenarios/trailer_collision_planets.json", 4, 0.9, 7.2),
                   "trailer_collision_planets.json", "SET paused 1; LOAD; SET gui 0; layers off; timestep 4; rec; 0.9s; SET paused 0; 7.2s",
                   "Two terrestrial worlds (46 + 38 mass) + small rocky shard collide head-on at timestep 4: worlds glow red-hot as they close, merge with explosion flash + debris, settle into a glowing remnant; 8.4s.",
                   times=[0.5, 1.4, 2.2, 2.9, 3.3, 3.6, 3.9, 4.2, 4.6, 5.1, 5.8, 6.6, 7.5, 8.2],
                   notes="Framing B (all three bodies + blast inside FOV, camera 560u). Alternate collision palette (terrestrial, no white star).")
    def mag_fn(rec):
        bc.sfx(paused=1)
        bc.load("scenarios/trailer_magnetar.json")
        bc.layers()
        bc.sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=5)
        bc.sfx(paused=1)
        time.sleep(0.35)
        rec.start()
        try:
            time.sleep(1.0)
            bc.sfx(paused=0)
            time.sleep(8.2)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": 5, "state": d.cmd("STATE", port=PORT)}}

    bc.record_take("S02_magnetar_roche_slow_take1", "S02", "Physics & Stellar Evolution", mag_fn,
                   "trailer_magnetar.json", "SET paused 1; LOAD; SET gui 0; layers off; timestep 5; rec; 1.0s; SET paused 0; 8.2s",
                   "Magnetar (purple bloom) holding 10 rocky worlds inside its 10x magnetic Roche zone, unpaused at timestep 5 (2x slower): worlds burst into glowing shredding clusters that stretch into slowly orbiting debris with heavy bloom; 9.6s.",
                   times=[0.5, 1.0, 1.5, 2.0, 2.6, 3.2, 3.9, 4.6, 5.4, 6.2, 7.1, 8.0, 8.9, 9.4],
                   notes="Framing A (close-in on magnetar + world cluster; debris expands beyond frame edges late as intended). Recommended magnetar take.")
    bc.record_take("S02_remnant_habitability_slow_take1", "S02", "Physics & Stellar Evolution",
                   lambda r: _static_layer(r, "scenarios/trailer_remnant_broll.json", "layer_habitability", 3, 8.2),
                   "trailer_remnant_broll.json", "LOAD; SET layer_habitability 1 only; SET gui 0; viz_density 75; timestep 3; rec 8.2s",
                   "Slow-cooling white dwarf (white glow) with translucent green/orange Habitability field persisting around it (no goldilocks rings); terrestrial Aster (in-zone, life ring) and outer Boreal orbit slowly through the frame at timestep 3; 8.4s.",
                   times=[0.4, 1.2, 2.0, 2.8, 3.6, 4.4, 5.2, 6.0, 6.8, 7.6],
                   notes="Framing B (WD, ring and both worlds fully inside FOV; no extra bodies leaving frame).")


def _static_layer(rec, scene, layer, ts, rec_s):
    bc.sfx(paused=0)
    bc.load(scene)
    bc.layers(**{layer: 1})
    bc.sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=ts)
    bc.sfx(timestep=ts)
    time.sleep(0.4)
    rec.start()
    try:
        time.sleep(rec_s)
    finally:
        wall = rec.stop()
    return {"wall": wall, "info": {"timestep": ts, "layer": layer}}


# ---------------------------------------------------------------------------
# b) moon landing (fixed, slow) + shield blast (fixed, slow-mo) — real input, focus guard
# ---------------------------------------------------------------------------
def _find_warm_seed() -> int:
    tmp = bc.STILLS / "_seed_tmp.png"
    from PIL import Image
    chosen = None
    for seed in [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 42, 99]:
        d.cmd("RESET", port=PORT)
        d.cmd(f"SEED {seed}", port=PORT)
        bc.load("scenarios/trailer_moon_landing.json")
        time.sleep(0.28)
        bc.grab(tmp)
        im = Image.open(tmp).convert("RGB")
        pts = [im.getpixel((x, y)) for x in range(740, 781, 8) for y in range(525, 556, 8)]
        c = max(pts, key=lambda q: q[0] + q[1] + q[2])
        if c[0] > c[1] + 15 and c[1] > c[2] + 10:
            chosen = seed
            break
    tmp.unlink(missing_ok=True)
    return chosen or 1


def _moon_take(name: str, chosen: int, lead_wait: float, ride_ts: int, ride_s: float):
    d.cmd("RESET", port=PORT)
    d.cmd(f"SEED {chosen}", port=PORT)
    bc.sfx(paused=0, timestep=10)
    bc.load("scenarios/trailer_moon_landing.json")
    bc.layers(layer_trails=1)
    bc.sfx(gui=1, bloom=1, heat=1, viz_density=75, timestep=10)
    time.sleep(0.3)
    bc.fg()
    d.key_tap("S")
    time.sleep(0.35)
    bc.fg()
    bc.sfx(gui=0)
    time.sleep(0.15)
    if lead_wait > 0:
        time.sleep(lead_wait)              # moon advances along its orbit at timestep 10
    bc.sfx(timestep=1)                     # slow motion for the spawn click
    time.sleep(0.35)
    m = d.get_object(1, port=PORT)
    sx = 960.0 + (m["x"] - 15.0) / 340.0 * 1920.0
    sy = 540.0 + m["y"] / 191.25 * 1080.0
    print(f"  moon at ({m['x']:.1f},{m['y']:.1f}) screen ({sx:.0f},{sy:.0f})", flush=True)
    rec = d.Recorder(RAW / f"{name}.mkv")
    rec.start()
    try:
        time.sleep(0.5)
        bc.fg()
        d.click(sx - 9, sy)                # spawn ship inside/pressed on slow-moving Luna -> lands immediately
        time.sleep(0.65)
        bc.sfx(timestep=ride_ts)           # slow, readable orbital ride around Jove
        time.sleep(ride_s)
    finally:
        wall = rec.stop()
    return {"wall": wall, "info": {"seed": chosen, "timestep_ride": ride_ts, "lead_wait": lead_wait, "state": d.cmd("STATE", port=PORT),
                                   "events": d.cmd("EVENTS", port=PORT)[:300]}}


def group_b():
    sfx = bc.sfx
    sfx(paused=0)
    chosen = _find_warm_seed()
    print("  warm Jove seed:", chosen, flush=True)
    bc.record_take("S02_moon_landing_slow_take1", "S02", "Physics & Stellar Evolution",
                   lambda r: _moon_take("S02_moon_landing_slow_take1", chosen, 0.0, 4, 12.4),
                   "trailer_moon_landing.json (warm Jove + Luna)", f"RESET; SEED {chosen}; LOAD; layer_trails 1; key S; SET gui 0; timestep 1; rec; click Luna; 0.65s; timestep 4; ride 12.4s",
                   "Moving-moon landing at slow pace: warm gas giant Jove + moon Luna with Trails orbit; ship spawns on Luna at timestep 1, lands, then rides Luna at timestep 4 for ~62% of its orbit around Jove while the trail arc builds; HUD off; ~13.9s.",
                   times=[0.6, 1.3, 2.0, 3.0, 4.2, 5.4, 6.6, 7.8, 9.0, 10.2, 11.4, 12.6, 13.6],
                   notes=f"Framing B: Jove + full Luna orbit + trail stay inside FOV (camera 340u). warm Jove seed={chosen}; ship visibly rides Luna through the take.")
    bc.record_take("S02_moon_landing_slow_take2", "S02", "Physics & Stellar Evolution",
                   lambda r: _moon_take("S02_moon_landing_slow_take2", chosen, 1.5, 4, 12.4),
                   "trailer_moon_landing.json (warm Jove + Luna)", f"RESET; SEED {chosen}; LOAD; layer_trails 1; key S; SET gui 0; 1.5s moon lead; timestep 1; rec; click Luna; 0.65s; timestep 4; ride 12.4s",
                   "Second moving-moon landing take: Luna starts at a later orbital phase (1.5s lead) so the ship lands and rides around the opposite side of Jove; timestep 4; HUD off; ~14.2s.",
                   times=[0.6, 1.3, 2.0, 3.0, 4.2, 5.4, 6.6, 7.8, 9.0, 10.2, 11.4, 12.6, 13.6, 14.1],
                   notes=f"Alternate phase. Framing B. warm Jove seed={chosen}.")
    # shield blast
    def shield_fn(rec):
        bc.sfx(paused=1)
        bc.load("scenarios/trailer_shield_blast.json")
        bc.layers()
        bc.sfx(gui=1, bloom=1, heat=1, viz_density=69, timestep=2)
        bc.sfx(paused=1)
        time.sleep(0.3)
        bc.fg()
        d.key_tap("S")
        time.sleep(0.3)
        bc.fg()
        bc.sfx(gui=0)
        time.sleep(0.2)
        rec.start()
        try:
            time.sleep(0.75)               # paused: Vagrant (pink world) at left, no ship yet
            bc.fg()
            d.click(960, 540)              # spawn stationary ship at world (0,0)
            time.sleep(0.65)               # ship visible, still paused
            bc.sfx(paused=0)               # timestep 2 slow motion: Vagrant (v=0.7 > 0.5) sweeps into 30u shield
            time.sleep(4.9)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": 2, "events": bc.events(), "state": d.cmd("STATE", port=PORT)}}

    bc.record_take("S02_ship_shield_blast_slow_take1", "S02", "Physics & Stellar Evolution", shield_fn,
                   "trailer_shield_blast.json",
                   "SET paused 1; LOAD (Vagrant v=0.7); key S; SET gui 0; rec; click(960,540) spawn ship; 0.65s; timestep 2, SET paused 0; 4.9s",
                   "Slow-motion shield blast: stationary player ship at centre; fast rocky-tinged terrestrial world 'Vagrant' (mass 60, v=0.7) glides in from the left, enters the 30u shield radius at ~1.1s after unpause -> world destroyed with explosion + dust particles and a bright blue shield glow lasting ~2s; HUD off; ~7.2s.",
                   times=[0.5, 1.2, 1.8, 2.3, 2.7, 3.0, 3.2, 3.5, 3.9, 4.4, 5.0, 5.6, 6.2, 6.8],
                   notes="Framing B (ship + incoming world + blast fully inside FOV). Fixed: incoming relative speed must exceed landing threshold 0.5; slow motion via timestep 2.")


# ---------------------------------------------------------------------------
# c) S03 generate (slow preview + push-in, framing A close-in) ; S04 life (slow, clean compact scenes)
# ---------------------------------------------------------------------------
def _gen_slow(name: str, seed: int, radius: int, drag_s: float, hold_s: float, zoom_in: int, anchor: str,
              ts_after: int, final_hold: float):
    sfx = bc.sfx
    sfx(paused=0)
    d.cmd("RESET", port=PORT)
    time.sleep(0.5)
    d.cmd(f"SEED {seed}", port=PORT)
    bc.layers()
    sfx(gui=1, bloom=1, heat=1, viz_density=75, timestep=10)
    time.sleep(0.35)
    bc.fg()
    d.key_tap("H")
    time.sleep(0.4)
    bc.fg()
    sfx(gui=0)                             # hide HUD after tool selection; preview labels are in-world
    time.sleep(0.15)
    x1, y1 = 960.0, 540.0
    x2 = x1 + radius
    rec = d.Recorder(RAW / f"{name}.mkv")
    rec.start()
    try:
        time.sleep(0.7)
        bc.fg()
        d.move_to(x1, y1, steps=12)
        time.sleep(0.2)
        d.mouse_down("left")
        time.sleep(0.15)
        steps = max(30, int(drag_s * 20))
        for i in range(1, steps + 1):
            t = i / steps
            ax, ay = d._abs(x1 + (x2 - x1) * t, y1)
            d._send(d._mouse_input(ax, ay, 0, d.MOUSEEVENTF_MOVE | d.MOUSEEVENTF_ABSOLUTE))
            time.sleep(drag_s / steps)
        time.sleep(hold_s)                 # preview: circle radius `radius` + in-world labels
        d.mouse_up("left")                 # release -> system generated at star world (0,0)
        time.sleep(0.6)
        sfx(timestep=ts_after)             # slow, graceful orbital motion
        j = json.loads(d.cmd("DUMP", port=PORT, timeout=10.0))
        st = next(b for b in j["bodies"] if b["type"] == "STAR")
        hab = max((b for b in j["bodies"] if b["type"] == "TERRESTRIAL"), key=lambda b: b["mass"])
        if anchor == "mid":
            wx, wy = (st["x"] + hab["x"]) / 2.0, (st["y"] + hab["y"]) / 2.0
        else:
            wx, wy = hab["x"], hab["y"]
        px, py = 960.0 + wx, 540.0 + wy          # camera reset by RESET -> (0,0), scale 1
        time.sleep(0.25)
        d.move_to(px, py, steps=16)
        time.sleep(0.25)
        d.wheel(zoom_in, px, py, steps=zoom_in, dt=0.7)
        time.sleep(final_hold)
    finally:
        wall = rec.stop()
    j = json.loads(d.cmd("DUMP", port=PORT, timeout=10.0))
    types = {}
    for b in j["bodies"]:
        types[b["type"]] = types.get(b["type"], 0) + 1
    return {"wall": wall, "info": {"seed": seed, "radius": radius, "timestep_after": ts_after, "bodies": len(j["bodies"]), "types": types}}


def group_c():
    bc.record_take("S03_generate_slow_take1", "S03", "Generate System",
                   lambda r: _gen_slow("S03_generate_slow_take1", 7, 500, 2.4, 1.9, 3, "mid", 3, 3.2),
                   "live H drag (RESET; SEED 7; radius 500; zoom +3 on star/habitable midpoint at timestep 3)",
                   "RESET; SEED 7; key H; SET gui 0; rec; drag (960,540)->(1460,540) over 2.4s; hold preview 1.9s; release; timestep 3; wheel +3 @midpoint; hold 3.2s",
                   "Slow HUD-off Generate System: preview circle (fully in frame) + in-world labels (Star mass 600 / Planets 2 / Habitable world, moons, asteroids / Radius 500) held 1.9s; release -> star + habitable world Jovaxaxatara + moon + inner rocky world appear; slow 3-notch push-in (timestep 3) to a close-in view of star and inner worlds (asteroid belt outside FOV); ~12s.",
                   times=[0.5, 1.3, 2.3, 3.3, 4.3, 5.3, 5.9, 6.5, 7.3, 8.2, 9.1, 10.0, 10.9, 11.6],
                   notes="Preview phase fully in FOV; final framing A (deliberate close-in: star + habitable world + moon + inner rocky world fill frame, asteroid belt radius > FOV so no stray belt bodies enter).")
    # life timelapse x2 (HUD off, heat off so authored 298K/300kPa stays stable, timestep 6)
    def life_fn(name, rec_s):
        sfx = bc.sfx
        sfx(paused=0, heat=1)
        bc.load("scenarios/trailer_life_timelapse.json")
        bc.layers(layer_life=1)
        sfx(gui=0, bloom=1, heat=0, viz_density=75, timestep=6)   # heat off: keep authored climate so life evolves steadily
        sfx(timestep=6)
        time.sleep(0.35)
        rec = d.Recorder(RAW / f"{name}.mkv")
        rec.start()
        t0 = time.time()
        marks = []
        try:
            k = 0
            while time.time() - t0 < rec_s:
                time.sleep(0.25)
                if time.time() - t0 >= k * 5.0:
                    k += 1
                    j = json.loads(d.cmd("DUMP", port=PORT, timeout=10.0))
                    st = " ".join(f"{b['name']}:L{b['life_level']}/{b.get('civ_name', '')}" for b in j["bodies"] if b["name"] in ("Itaxaxo", "Aurelia", "Lyra", "Meraturus"))
                    marks.append(st)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": 6, "seed": 42, "events": bc.events(), "life_marks": marks[-4:]}}

    bc.record_take("S04_life_timelapse_slow_take1", "S04", "Life & Civilizations",
                   lambda r: life_fn("S04_life_timelapse_slow_take1", 30.0),
                   "trailer_life_timelapse.json (compact clean 3-world system, no asteroid belt)",
                   "LOAD; layer_life 1; SET gui 0; heat 0; viz_density 75; timestep 6; rec 30s",
                   "Slow HUD-off life timelapse (timestep 6, seed 42): three worlds start unicellular with thin rings; evolve to complex life, civilizations and interplanetary stage (rings thicken and turn civ colors, Aurelia<->Itaxaxo and Lyra<->Meraturus cyan/amber links appear, colony founded on Itaxaxo ~20s, on Meraturus ~24s); ticker hidden; whole system in frame; 30s.",
                   times=[0.5, 3.0, 5.5, 8.0, 10.5, 13.0, 15.5, 18.0, 20.0, 22.0, 24.0, 26.0, 28.0, 29.6],
                   notes="Framing B (compact system: star + 3 worlds + moon all inside FOV for the entire take, no belt). Slow pace timestep 6.")
    bc.record_take("S04_life_timelapse_slow_take2", "S04", "Life & Civilizations",
                   lambda r: life_fn("S04_life_timelapse_slow_take2", 34.0),
                   "trailer_life_timelapse.json (compact clean 3-world system, no asteroid belt)",
                   "LOAD; layer_life 1; SET gui 0; heat 0; viz_density 75; timestep 6; rec 34s",
                   "Longer alternate life timelapse (timestep 6): extends take1 through both colonies (Itaxaxo ~20s, Meraturus ~24s) and civ link lines, stopping before Aurelia destabilises (~38s); 34s.",
                   times=[0.5, 3.5, 6.5, 9.5, 12.0, 15.0, 18.0, 20.5, 22.5, 24.5, 26.5, 28.5, 30.5, 32.0, 33.6],
                   notes="Framing B. Alternate; recommended short cut is take1 (30s).")
    # life close-up (framing A): Itaxaxo + Meraturus only, timestep 1
    def close_fn(rec):
        sfx = bc.sfx
        sfx(paused=0, heat=1)
        bc.load("scenarios/trailer_life_closeup.json")
        bc.layers(layer_life=1)
        sfx(gui=0, bloom=1, heat=0, viz_density=75, timestep=1)
        sfx(timestep=1)
        time.sleep(0.35)
        rec.start()
        try:
            time.sleep(12.2)
        finally:
            wall = rec.stop()
        j = json.loads(d.cmd("DUMP", port=PORT, timeout=10.0))
        it = next(b for b in j["bodies"] if b["name"] == "Itaxaxo")
        return {"wall": wall, "info": {"timestep": 1, "final_Itaxaxo": f"L{it['life_level']}/{it.get('civ_name', '')}", "events": bc.events()}}

    bc.record_take("S04_life_closeup_slow_take1", "S04", "Life & Civilizations", close_fn,
                   "trailer_life_closeup.json (Itaxaxo + moon Meraturus only; star outside FOV)",
                   "LOAD; layer_life 1; SET gui 0; heat 0; viz_density 75; timestep 1; rec 12.2s",
                   "Slow close-up milestone (timestep 1, framing A): Itaxaxo (thin ring -> thicker neutral ring -> cyan civilization ring) evolves from unicellular to global civilization while its moon Meraturus circles it and the world drifts slowly across the close-in frame; 12.4s.",
                   times=[0.5, 1.5, 2.6, 3.8, 5.0, 6.2, 7.4, 8.6, 9.8, 10.8, 11.6, 12.1],
                   notes="Framing A (deliberate close-in: planet + moon fill frame; star is outside FOV and never enters). Slower timestep 1; high starting biomass so evolution completes within the take.")


# ---------------------------------------------------------------------------
# d) S05 colony (compact clean system, whole scene in FOV, slower)
# ---------------------------------------------------------------------------
def group_d():
    def col_fn(name, rec_s, ts):
        sfx = bc.sfx
        sfx(paused=0, heat=1)
        bc.load("scenarios/trailer_colony_broll.json")
        bc.layers(layer_life=1, layer_trails=1)
        sfx(gui=0, bloom=1, heat=0, viz_density=75, timestep=ts)
        sfx(timestep=ts)
        time.sleep(0.35)
        rec = d.Recorder(RAW / f"{name}.mkv")
        rec.start()
        t0 = time.time()
        foundings = []
        try:
            last = ""
            while time.time() - t0 < rec_s:
                time.sleep(0.3)
                ev = d.cmd("EVENTS", port=PORT)[:400]
                if "founded" in ev and ev != last:
                    last = ev
                    foundings.append(f"+{time.time()-t0:.1f}s {ev.split('|')[0].strip()}")
                    print("  founding:", foundings[-1], flush=True)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": ts, "foundings": foundings, "events": bc.cmd_events() if hasattr(bc, "cmd_events") else bc.events()}}

    bc.record_take("S05_colony_arcs_slow_take1", "S05", "Colony Ships",
                   lambda r: col_fn("S05_colony_arcs_slow_take1", 48.0, 5),
                   "trailer_colony_broll.json (compact Sol + Testians Homeworld/Outpost + 3 rocky targets, no belt)",
                   "LOAD; layer_life 1 + layer_trails 1; SET gui 0; heat 0; viz_density 75; timestep 5; rec 48s",
                   "Slow HUD-off colony take (timestep 5): Testians (amber) launch gravity-curved Lambert colony ships with dust trails; orbital trail arcs build slowly around Sol; colony founded on Farpoint (~41s) -> new amber colony ring + connection lines; whole system stays in frame; 48s.",
                   times=[0.8, 4.0, 8.0, 12.0, 16.0, 20.0, 24.0, 28.0, 32.0, 36.0, 39.0, 41.0, 42.5, 45.0, 47.4],
                   notes="Framing B (star + all 5 worlds + complete trail arcs inside FOV at all times; no asteroid belt). Heat off keeps Testians civ stable on Homeworld/Outpost. Verified 'Colony of Testians founded on Farpoint' in EVENTS.")
    bc.record_take("S05_colony_arcs_slow_take2", "S05", "Colony Ships",
                   lambda r: col_fn("S05_colony_arcs_slow_take2", 42.0, 6),
                   "trailer_colony_broll.json (compact Sol + Testians Homeworld/Outpost + 3 rocky targets, no belt)",
                   "LOAD; layer_life 1 + layer_trails 1; SET gui 0; heat 0; viz_density 75; timestep 6; rec 42s",
                   "Alternate pace (timestep 6, 42s): same compact colony system; arcs build a little faster; colony founded on Farpoint (~34s) + colony ring/links; all bodies in frame.",
                   times=[0.8, 3.5, 7.0, 10.5, 14.0, 17.5, 21.0, 24.5, 28.0, 31.0, 33.5, 35.5, 37.5, 39.5, 41.4],
                   notes="Framing B. Alternate pacing.")


# ---------------------------------------------------------------------------
# e) S06 clean layer takes (HUD off, slower timestep 3, whole subject in FOV)
# ---------------------------------------------------------------------------
def _layer_take(name, scene, layer, ts, rec_s, extra_layers=None):
    sfx = bc.sfx
    sfx(paused=0, heat=1)
    bc.load(scene)
    on = dict(extra_layers or {})
    on[layer] = 1
    bc.layers(**on)
    sfx(gui=0, bloom=1, heat=1, viz_density=85, timestep=ts)
    sfx(timestep=ts)
    time.sleep(0.5)
    rec = d.Recorder(RAW / f"{name}.mkv")
    rec.start()
    try:
        time.sleep(rec_s)
    finally:
        wall = rec.stop()
    return {"wall": wall, "info": {"timestep": ts, "layer": layer}}


def group_e():
    bc.record_take("S06_gravity_potential_slow_take1", "S06", "Visualization Layers",
                   lambda r: _layer_take("S06_gravity_potential_slow_take1", "scenarios/trailer_binary_broll.json", "layer_gravity", 3, 7.2),
                   "trailer_binary_broll.json (close binary stars 650 + 800 only)",
                   "LOAD; layer_gravity 1 only; SET gui 0; viz_density 85; timestep 3; rec 7.2s",
                   "Gravity Potential layer on a close binary pair at timestep 3: blue/green/yellow log gravity-potential field around two suns slowly orbiting each other; both stars and the full field stay in frame; HUD off; 7.2s.",
                   times=[0.4, 1.4, 2.4, 3.4, 4.4, 5.4, 6.4, 7.0],
                   notes="Framing B (2 stars only; circumbinary planets removed so nothing enters/leaves frame). Solo layer, no HUD/indicator.")
    bc.record_take("S06_temperature_slow_take1", "S06", "Visualization Layers",
                   lambda r: _layer_take("S06_temperature_slow_take1", "scenarios/trailer_binary_broll.json", "layer_temperature", 3, 7.2),
                   "trailer_binary_broll.json (close binary stars 650 + 800 only)",
                   "LOAD; layer_temperature 1 only; SET gui 0; viz_density 85; timestep 3; rec 7.2s",
                   "Temperature layer on the close binary pair at timestep 3: red/magenta/orange steady-state temperature heatmap around the slowly orbiting suns; HUD off; 7.2s.",
                   times=[0.4, 1.4, 2.4, 3.4, 4.4, 5.4, 6.4, 7.0], notes="Framing B. Solo layer.")
    bc.record_take("S06_gravity_vectors_slow_take1", "S06", "Visualization Layers",
                   lambda r: _layer_take("S06_gravity_vectors_slow_take1", "scenarios/trailer_binary_broll.json", "layer_gravity_vectors", 3, 7.2),
                   "trailer_binary_broll.json (close binary stars 650 + 800 only)",
                   "LOAD; layer_gravity_vectors 1 only; SET gui 0; viz_density 85; timestep 3; rec 7.2s",
                   "Gravity Vectors layer on the close binary pair at timestep 3: dense acceleration-direction arrow field swirling around both slowly orbiting suns; HUD off; 7.2s.",
                   times=[0.4, 1.4, 2.4, 3.4, 4.4, 5.4, 6.4, 7.0], notes="Framing B. Solo layer.")
    bc.record_take("S06_habitability_slow_take1", "S06", "Visualization Layers",
                   lambda r: _layer_take("S06_habitability_slow_take1", "scenarios/trailer_remnant_broll.json", "layer_habitability", 3, 8.2),
                   "trailer_remnant_broll.json (white dwarf + Aster + Boreal)",
                   "LOAD; layer_habitability 1 only; SET gui 0; viz_density 75; timestep 3; rec 8.2s",
                   "Habitability layer around the slow-cooling white dwarf at timestep 3: translucent green/orange habitable band with Aster (ring) and Boreal orbiting slowly inside the frame; HUD off; 8.3s.",
                   times=[0.4, 1.4, 2.4, 3.4, 4.4, 5.4, 6.4, 7.4, 8.0], notes="Framing B (no goldilocks rings).")
    bc.record_take("S06_trails_resonance_clean_take1", "S06", "Visualization Layers",
                   lambda r: _layer_take("S06_trails_resonance_clean_take1", "scenarios/trailer_resonance_broll.json", "layer_trails", 50, 16.0),
                   "trailer_resonance_broll.json (1:2:4 resonant chain, camera 1500u)",
                   "LOAD; layer_trails 1; SET gui 0; viz_density 75; timestep 50; rec 16s",
                   "Trails layer timelapse at timestep 50 on a 1:2:4 resonant chain (the one deliberate fast timelapse): inner planet completes 9+ orbits, middle 3, outer ~1.2, drawing a complete nested rosette of long trail arcs with star + all three planets inside FOV; HUD off; 16s.",
                   times=[0.5, 1.8, 3.0, 4.2, 5.4, 6.6, 7.8, 9.0, 10.2, 11.4, 12.6, 13.8, 14.8, 15.6],
                   notes="Framing B (camera widened to 1500u so the outer orbit r=378 is fully visible; no planet leaves frame). Kept at timestep 50 because the timelapse is the point.")
    bc.record_take("S06_life_clean_take1", "S06", "Visualization Layers",
                   lambda r: _layer_take("S06_life_clean_take1", "scenarios/trailer_life_layer_clean.json", "layer_life", 3, 8.2),
                   "trailer_life_layer_clean.json (evolved hero system, 6 bodies, no asteroid belt, camera 2220u)",
                   "LOAD; layer_life 1 only; SET gui 0; viz_density 75; timestep 3; rec 8.2s",
                   "Life layer solo on the evolved multi-world system at timestep 3: cyan Itaxians rings on Itaxaxo + Aurelia joined by the cyan connection line, amber Lyrans ring on Lyra, small inner rocky world + moon; all bodies and orbits inside FOV; HUD off; 8.3s.",
                   times=[0.4, 1.4, 2.4, 3.4, 4.4, 5.4, 6.4, 7.4, 8.0],
                   notes="Framing B (no Trails here - Life layer only; belt removed so nothing enters/leaves frame).")


# ---------------------------------------------------------------------------
# ui) S06 settings GUI: Options Menu with layer checkboxes toggled (HUD ON) — real clicks, focus guard
# ---------------------------------------------------------------------------
def group_ui(rec=None):
    sfx = bc.sfx
    sfx(paused=0, heat=1)
    bc.load("scenarios/trailer_settings_ui.json")
    bc.layers()
    sfx(gui=1, bloom=1, heat=1, viz_density=75, timestep=2, system_insight=0)
    sfx(timestep=2)                        # slow graceful orbital motion behind the menu
    time.sleep(0.5)
    bc.fg()
    d.click(1901, 1063)                    # Options cog (bottom-right) -> opens Options Menu
    time.sleep(0.9)
    raw = RAW / "S06_layers_settings_ui_take1.mkv"
    rec = d.Recorder(raw)
    rec.start()
    try:
        time.sleep(1.0)                    # menu open, no layers yet
        boxes = [("Gravity Potential", 398, "layer_gravity"), ("Temperature", 423, "layer_temperature"),
                 ("Gravity Vectors", 448, "layer_gravity_vectors"), ("Life", 474, "layer_life"),
                 ("Trails", 500, "layer_trails"), ("Habitability", 526, "layer_habitability")]
        for i, (label, y, key) in enumerate(boxes):
            bc.fg()
            d.click(1005, y)               # tick checkbox (checkbox box at x~977, label x~992..1090)
            time.sleep(1.25 if i < 4 else 1.5)
        # layer density slider: 75 -> 100 -> 25 -> 60 (smooth slow drags)
        bc.fg()
        d.drag(1090, 568, 1126, 568, duration=0.9, steps=18)
        time.sleep(1.2)
        bc.fg()
        d.drag(1126, 568, 1010, 568, duration=1.2, steps=22)
        time.sleep(1.3)
        bc.fg()
        d.drag(1010, 568, 1066, 568, duration=0.9, steps=18)
        time.sleep(1.4)
    finally:
        wall = rec.stop()
    dens = d.cmd("GET viz_density", port=PORT)
    return {"wall": wall, "info": {"timestep": 2, "density_after": dens,
                                   "checkbox_coords": {"Gravity Potential": [1005, 398], "Temperature": [1005, 423],
                                                       "Gravity Vectors": [1005, 448], "Life": [1005, 474],
                                                       "Trails": [1005, 500], "Habitability": [1005, 526]},
                                   "density_slider_y": 568, "layers_after": {k: d.cmd("GET " + k, port=PORT) for _, _, k in boxes}}}


def _ui_meta():
    return (
        "trailer_settings_ui.json (evolved hero system, 6 bodies, camera 2220u, HUD ON), Options Menu opened via real click on Options cog (1901,1063)",
        "LOAD; layers off; SET gui 1, viz_density 75, timestep 2; click cog (1901,1063); rec: 1.0s; click checkboxes at x=1005, y=398/423/448/474/500/526 (Gravity Potential, Temperature, Gravity Vectors, Life, Trails, Habitability) with 1.25-1.5s pauses; drag Layer density slider (y=568) 75->100->25->60; stop",
        "HUD-ON UI feature shot: Options Menu at screen centre with the six visualization-layer checkboxes ticked one by one in sequence (Gravity Potential, Temperature, Gravity Vectors, Life, Trails, Habitability) while the background visuals and the compact bottom-right layer indicator respond, then the 'Layer density' slider is dragged 75% -> 100% -> 25% -> 60% (field re-samples live); slow timestep 2 keeps the system drifting gently around the menu; ~9s of toggles + ~5s of density drags = ~15.5s.",
        "Checkbox click coordinates @1920x1080: Options Menu window spans x 770..1150, y 362..717; right-column checkboxes at x~1005, y = 398 (Gravity Potential), 423 (Temperature), 448 (Gravity Vectors), 474 (Life), 500 (Trails), 526 (Habitability); 'Layer density' slider track y=568, x 970 (0%) .. 1130 (100%), thumb formula x = 970 + 1.6*v. Menu stays open throughout; layer visuals visible around it (star sits behind menu). Framing B: all 6 bodies stay inside FOV for the whole take.",
    )


# ---------------------------------------------------------------------------
# f) S07 clean take2 — fresh game process (no leftover Object Info panel); real clicks, focus guard
# ---------------------------------------------------------------------------
def group_f():
    sfx = bc.sfx
    sfx(paused=0)
    bc.load("scenarios/trailer_hero_system.json")
    bc.layers(layer_life=1, layer_trails=1)
    sfx(gui=1, bloom=1, heat=1, viz_density=75, system_insight=0, timestep=10)
    time.sleep(0.55)
    bc.fg()
    d.key_tap("F9")
    time.sleep(1.3)
    rec = d.Recorder(RAW / "S07_insight_clean_take2.mkv")
    rec.start()
    try:
        time.sleep(1.0)                    # panel open, default Mass-descending sort: star + Itaxaxo, Lyra, Aurelia on top
        bc.fg()
        d.click(1420, 234)                 # single-click Aurelia row (row 4) -> cyan connector line
        time.sleep(1.35)
        bc.fg()
        d.double_click(1420, 234)          # double-click -> camera jump to Aurelia + Object Info
        time.sleep(2.6)
    finally:
        wall = rec.stop()
    return {"wall": wall, "info": {"note": "default Mass-desc sort; row 4 (y~234) = Aurelia; clean, no F5/F7", "state": d.cmd("STATE", port=PORT)}}


# ---------------------------------------------------------------------------
# g) S08 climax clean (whole scene in FOV, slower timestep 4)
# ---------------------------------------------------------------------------
def group_g():
    def pull(rec):
        sfx = bc.sfx
        sfx(paused=0, heat=1)
        bc.load("scenarios/trailer_climax_clean.json")
        bc.layers(layer_life=1, layer_trails=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=85, timestep=4)
        sfx(timestep=4)
        time.sleep(0.4)
        rec.start()
        try:
            time.sleep(1.2)
            bc.fg()
            d.move_to(960, 540, steps=10)
            time.sleep(0.2)
            d.wheel(-2, 960, 540, steps=2, dt=1.5)     # slow 2-notch pull-back 1700u -> 2248u (whole clean system fits)
            time.sleep(4.6)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": 4, "events": bc.events()}}

    def push(rec):
        sfx = bc.sfx
        sfx(paused=0, heat=1)
        bc.load("scenarios/trailer_climax_clean_wide.json")
        bc.layers(layer_life=1, layer_trails=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=85, timestep=4)
        sfx(timestep=4)
        time.sleep(0.4)
        rec.start()
        try:
            time.sleep(1.2)
            bc.fg()
            d.move_to(960, 540, steps=10)
            time.sleep(0.2)
            d.wheel(2, 960, 540, steps=2, dt=1.6)      # slow 2-notch push-in from full-wide 2300u -> 1739u
            time.sleep(4.4)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": 4, "events": bc.events()}}

    bc.record_take("S08_climax_wide_slow_take1", "S08", "Gravity Simulator v1.4", pull,
                   "trailer_climax_clean.json (evolved 6-body system, no asteroid belt)",
                   "LOAD; layer_life 1 + layer_trails 1; SET gui 0; viz_density 85; timestep 4; rec: 1.2s; wheel -2 @center over 3s; hold 4.6s",
                   "Slow pull-back on the evolved multi-world civilization at timestep 4 (clean 6-body system): Itaxians on Itaxaxo + Aurelia (cyan rings + connection line), Lyrans on Lyra (amber), trails + bloom; camera eases from 1700u to 2248u wide; all bodies stay in frame; HUD off; ~10.6s.",
                   times=[0.5, 1.4, 2.2, 3.0, 3.8, 4.5, 5.2, 6.0, 6.8, 7.6, 8.4, 9.2, 10.0, 10.4],
                   notes="Framing B (no belt; body orbits fully inside FOV at widest and all intermediate zooms).")
    bc.record_take("S08_climax_wide_slow_take2", "S08", "Gravity Simulator v1.4", push,
                   "trailer_climax_clean_wide.json (evolved 6-body system, no asteroid belt, camera 2300u start)",
                   "LOAD; layer_life 1 + layer_trails 1; SET gui 0; viz_density 85; timestep 4; rec: 1.2s; wheel +2 @center over 3.2s; hold 4.4s",
                   "Alternate climax: starts fully wide (2300u, whole evolved system in frame) and slowly pushes in two notches to 1739u with gentle orbital drift, life rings, civ connection line and trails; HUD off; ~10.4s.",
                   times=[0.5, 1.4, 2.2, 3.0, 3.8, 4.6, 5.4, 6.2, 7.0, 7.8, 8.6, 9.4, 10.1],
                   notes="Framing B (all bodies within FOV at every zoom step; slow push-in).")


GROUPS = {"a": group_a, "b": group_b, "c": group_c, "d": group_d, "e": group_e, "g": group_g, "f": group_f, "ui": group_ui}


def main(argv):
    for p in (RAW, bc.MP4, bc.STILLS, bc.SHEETS):
        p.mkdir(parents=True, exist_ok=True)
    if bc.META_JSON.exists():
        bc.META.update(json.loads(bc.META_JSON.read_text()))
    print("foreground:", bc.fg(strict=False), "hwnd:", bc.HWND, flush=True)
    for key in (argv[1:] or ["a", "b", "c", "d", "e", "g", "ui", "f"]):
        try:
            if key == "ui":
                s, st, what, notes = _ui_meta()
                bc.record_take("S06_layers_settings_ui_take1", "S06", "Visualization Layers", group_ui, s, st, what,
                               times=[0.5, 1.4, 2.2, 3.0, 3.9, 4.8, 5.7, 6.6, 7.6, 8.6, 9.6, 10.6, 11.6, 12.6, 13.6, 14.6, 15.4],
                               notes=notes)
            else:
                GROUPS[key]()
        except Exception as e:
            import traceback
            print(f"!! group {key} FAILED: {e}", flush=True)
            traceback.print_exc()
    print("DONE", flush=True)


if __name__ == "__main__":
    main(sys.argv)
