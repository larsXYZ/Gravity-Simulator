"""Full round-2 b-roll capture pass for the Gravity Simulator v1.4 release trailer.

Records 1920x1080@60 raw ddagrab takes into trailer/captures/broll/raw/ and encodes
playable H.264 yuv420p MP4s into trailer/captures/broll/mp4/, with contact sheets and
verification stills in trailer/captures/broll/stills/ and manifest.json/md.

Run DETACHED/HIDDEN so no console window steals foreground from the fullscreen game:
    Start-Process python -ArgumentList "trailer/broll_capture.py s01 s02a" -WindowStyle Hidden
Shot keys: s01 bh coll mag rem moon shield s03 s04 s05 s06 s07 s08 all
"""
from __future__ import annotations

import json
import subprocess
import sys
import time
import traceback
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

BROLL = d.ROOT / "trailer" / "captures" / "broll"
RAW = BROLL / "raw"
MP4 = BROLL / "mp4"
STILLS = BROLL / "stills"
SHEETS = STILLS / "sheets"
MANIFEST_JSON = BROLL / "manifest.json"
META_JSON = BROLL / "takes_meta.json"
PID_FILE = d.ROOT / "trailer" / ".backup" / "game.pid"
PORT = d.DEFAULT_PORT
HWND = 0
LAYER_KEYS = ("layer_gravity", "layer_temperature", "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability")
META: dict = {}
MANIFEST: dict = {}


def fg(strict: bool = True) -> bool:
    global HWND
    if not HWND:
        HWND = d.get_game_hwnd(int(PID_FILE.read_text().strip()))
    ok = d.ensure_focus(HWND)
    if strict and not ok:
        raise RuntimeError("game window lost foreground; aborting take")
    return ok


def sfx(**kw):
    for k, v in kw.items():
        r = d.cmd(f"SET {k} {v}", port=PORT)
        if r != "OK":
            print(f"  SET {k} {v} -> {r}", flush=True)


def layers(**on):
    for k in LAYER_KEYS:
        sfx(**{k: int(on.get(k, 0))})


def load(scene: str):
    r = d.load_scenario(scene, port=PORT)
    print(f"  LOAD {scene} -> {r}", flush=True)
    if not r.startswith("OK"):
        raise RuntimeError(f"LOAD failed: {scene}: {r}")
    return r


def grab(path: Path):
    subprocess.run([d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error", "-f", "lavfi",
                    "-i", "ddagrab=framerate=60:draw_mouse=0:output_idx=0", "-vf", "hwdownload,format=bgra",
                    "-frames:v", "1", str(path)], check=True, creationflags=subprocess.CREATE_NO_WINDOW, timeout=20)


def events() -> str:
    try:
        return d.cmd("EVENTS", port=PORT)[:400]
    except Exception:
        return ""


# ---------------------------------------------------------------------------
# take runner: record -> probe -> encode mp4 -> contact sheet + stills -> manifest
# ---------------------------------------------------------------------------
def record_take(name: str, shot: str, header: str, fn, scenario: str, setup: str, what: str,
                times: list[float] | None = None, notes: str = ""):
    """Record a raw take only (fast). MP4 encode + contact sheet + manifest happen in broll_post.py."""
    for p in (RAW, MP4, STILLS, SHEETS):
        p.mkdir(parents=True, exist_ok=True)
    raw = RAW / f"{name}.mkv"
    print(f"=== {name} ({shot}) ===", flush=True)
    rec = d.Recorder(raw)
    extra = fn(rec) or {}
    wall = extra.get("wall") or rec.stop()
    meta = {
        "take": name, "shot": shot, "header": header, "scenario": scenario, "setup_commands": setup,
        "what_happens": what, "notes": notes, "extra": extra.get("info", {}),
        "raw": str(raw.relative_to(d.ROOT)).replace("\\", "/"), "times": times,
        "recorded_at": time.strftime("%Y-%m-%d %H:%M:%S"),
    }
    META[name] = meta
    META_JSON.write_text(json.dumps(META, indent=1))
    print(f"[raw] {name}: wall={wall:.1f}s size={raw.stat().st_size/1e6:.1f}MB", flush=True)
    return meta


# ---------------------------------------------------------------------------
# S01 / S02 — black-hole disruption
# ---------------------------------------------------------------------------
def _bh(rec: d.Recorder, intact: float, action: float, scene: str):
    sfx(paused=1)
    load(scene)
    layers()
    sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
    sfx(paused=1)
    time.sleep(0.35)
    rec.start()
    try:
        time.sleep(intact)                 # intact black hole + doomed star entering
        sfx(paused=0)                      # disruption starts
        time.sleep(action)
    finally:
        wall = rec.stop()
    ev = f"state={d.cmd('STATE', port=PORT)}"
    return {"wall": wall, "info": {"events": ev}}


def s01():
    record_take("S01_title_bh_take1", "S01", "Title card over action", lambda r: _bh(r, 0.8, 8.6, "scenarios/trailer_blackhole_action.json"),
                "trailer_blackhole_action.json", "SET paused 1; LOAD; SET gui 0; layers off; rec; 0.8s; SET paused 0",
                "Black hole tears apart doomed star + inner worlds: intact 0.8s, then star spirals into 10x/Roche zone and shreds into a luminous debris arc; 9.5s total.",
                times=[0.5, 1.0, 1.6, 2.2, 3.0, 4.0, 5.2, 6.4, 7.6, 8.6, 9.2],
                notes="HUD off. Use as title-card background (title overlay added in edit).")
    record_take("S01_title_bh_wide_take2", "S01", "Title card over action (alt wide)", lambda r: _bh(r, 0.8, 7.6, "scenarios/trailer_bh_wide.json"),
                "trailer_bh_wide.json", "SET paused 1; LOAD; SET gui 0; layers off; rec; 0.8s; SET paused 0",
                "Wider 780u camera of the same black-hole stellar disruption: more debris-arc context around the hole; 8.8s.",
                times=[0.5, 1.0, 1.6, 2.4, 3.2, 4.2, 5.4, 6.6, 7.6, 8.4],
                notes="Alternate title background or S02 opener.")


def bh():
    record_take("S02_bh_disruption_take1", "S02", "Physics & Stellar Evolution",
                lambda r: _bh(r, 0.55, 8.0, "scenarios/trailer_blackhole_action.json"),
                "trailer_blackhole_action.json", "SET paused 1; LOAD; SET gui 0; layers off; rec; 0.55s; SET paused 0",
                "Best action stretch of the BH disruption for the physics montage: quick intact beat then star/world shredding + debris swirl; ~8.9s.",
                times=[0.35, 0.8, 1.3, 1.9, 2.6, 3.4, 4.4, 5.4, 6.4, 7.4, 8.3],
                notes="HUD off. Same scene as S01 take1 with shorter lead.")


def coll():
    def _coll(rec, scene, lead=0.65, action=5.3):
        sfx(paused=1)
        load(scene)
        layers()
        sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
        sfx(paused=1)
        time.sleep(0.35)
        rec.start()
        try:
            time.sleep(lead)
            sfx(paused=0)
            time.sleep(action)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"events": events()}}

    record_take("S02_collision_explosion_take1", "S02", "Physics & Stellar Evolution",
                lambda r: _coll(r, "scenarios/trailer_collision_broll.json"),
                "trailer_collision_broll.json", "SET paused 1; LOAD; SET gui 0; layers off; rec; 0.65s; SET paused 0",
                "Proto-star collision (800 star + 220 brown dwarf, wide 1000u camera): bodies approach, brown dwarf heats/tidally crumbles (bright cluster), merge flash + bloom, settles into bright star. ~6.3s.",
                times=[0.4, 0.85, 1.0, 1.1, 1.2, 1.3, 1.45, 1.7, 2.1, 2.7, 3.5, 4.6, 5.8],
                notes="Flash at ~1.2-1.5s is a bright full-frame wash by design; edit can cut on/around the temp; crumble beat at 0.9-1.15s is the cleanest action.")
    record_take("S02_collision_planets_take2", "S02", "Physics & Stellar Evolution",
                lambda r: _coll(r, "scenarios/trailer_collision_planets.json"),
                "trailer_collision_planets.json", "SET paused 1; LOAD; SET gui 0; layers off; rec; 0.65s; SET paused 0",
                "Two terrestrial worlds (46 + 38 mass) collide head-on with a small rocky shard: worlds glow red-hot as they approach, merge with explosion flash + debris (no white star); ~6.3s.",
                times=[0.4, 0.85, 1.05, 1.2, 1.3, 1.4, 1.5, 1.7, 2.0, 2.5, 3.2, 4.2, 5.5],
                notes="Alternate collision take with terrestrial palette instead of white-dwarf-white star.")


def mag():
    def _mag(rec, intact=0.9, action=6.6, scene="scenarios/trailer_magnetar.json"):
        sfx(paused=1)
        load(scene)
        layers()
        sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
        sfx(paused=1)
        time.sleep(0.35)
        rec.start()
        try:
            time.sleep(intact)
            sfx(paused=0)
            time.sleep(action)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"events": events()}}

    record_take("S02_magnetar_roche_take1", "S02", "Physics & Stellar Evolution",
                lambda r: _mag(r, 0.9, 6.6), "trailer_magnetar.json",
                "SET paused 1; LOAD; SET gui 0; layers off; viz_density 75; rec; 0.9s; SET paused 0",
                "Magnetar (purple bloom) with 10 rocky worlds held inside the 10x magnetic Roche zone; unpause -> worlds shred into ~500 debris particles orbiting and blooming; ~7.85s.",
                times=[0.4, 0.85, 1.2, 1.6, 2.1, 2.8, 3.6, 4.5, 5.5, 6.5, 7.4],
                notes="HUD off. Strongest visual; take2 is a redundant second recording.")
    record_take("S02_magnetar_roche_take2", "S02", "Physics & Stellar Evolution",
                lambda r: _mag(r, 0.45, 7.1), "trailer_magnetar.json",
                "SET paused 1; LOAD; SET gui 0; layers off; viz_density 75; rec; 0.45s; SET paused 0",
                "Second magnetar take: shorter intact beat, longer debris/bloom stretch (7.9s).",
                times=[0.3, 0.7, 1.1, 1.5, 2.0, 2.7, 3.5, 4.5, 5.6, 6.7, 7.5],
                notes="HUD off.")


def rem():
    sfx(paused=0)
    load("scenarios/trailer_remnant_broll.json")
    layers(layer_habitability=1)
    sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
    time.sleep(0.35)

    def fn(rec):
        rec.start()
        try:
            time.sleep(7.0)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"events": events()}}

    record_take("S02_remnant_habitability_take1", "S02", "Physics & Stellar Evolution", fn,
                "trailer_remnant_broll.json", "LOAD; SET layer_habitability 1, others 0; SET gui 0; viz_density 75; rec 7s",
                "Slow-cooling white dwarf (white glow, 25,000 K) with translucent green/orange Habitability field persisting around it (no HZ rings); inner terrestrial world orbits through the zone; 7s.",
                times=[0.4, 1.2, 2.1, 3.0, 3.9, 4.8, 5.7, 6.5],
                notes="HUD off. No goldilocks rings - field comes from Habitability layer.")


def moon():
    # seed search for a warm-coloured gas giant (same procedure as round2_fix_shots.py)
    sfx(paused=0)
    tmp = STILLS / "_seed_tmp.png"
    chosen = None
    for seed in [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 42, 99]:
        d.cmd("RESET", port=PORT)
        d.cmd(f"SEED {seed}", port=PORT)
        load("scenarios/trailer_moon_landing.json")
        time.sleep(0.28)
        grab(tmp)
        from PIL import Image
        im = Image.open(tmp).convert("RGB")
        pts = [im.getpixel((x, y)) for x in range(740, 781, 8) for y in range(525, 556, 8)]
        c = max(pts, key=lambda q: q[0] + q[1] + q[2])
        print(f"  seed {seed} host rgb {c}", flush=True)
        if c[0] > c[1] + 15 and c[1] > c[2] + 10:
            chosen = seed
            break
    tmp.unlink(missing_ok=True)
    chosen = chosen or 1
    print("  chosen warm seed:", chosen, flush=True)

    def one(name: str, lead_wait: float = 0.0):
        d.cmd("RESET", port=PORT)
        d.cmd(f"SEED {chosen}", port=PORT)
        sfx(timestep=10, paused=0)
        load("scenarios/trailer_moon_landing.json")
        layers(layer_trails=1)
        sfx(gui=1, bloom=1, heat=1, viz_density=75, timestep=10)
        time.sleep(0.3)
        fg()
        d.key_tap("S")                      # Spawn ship tool
        time.sleep(0.3)
        fg()
        sfx(gui=0)                          # hide HUD; tool stays selected, preview labels in-world only
        time.sleep(0.12)
        if lead_wait > 0:
            time.sleep(lead_wait)           # moon advances at timestep 10 to a new orbital phase
        sfx(timestep=1)                     # slow motion so the spawn click reliably lands on moving Luna
        time.sleep(0.25)
        m = d.get_object(1, port=PORT)
        sx = 960.0 + (m["x"] - 15.0) / 340.0 * 1920.0
        sy = 540.0 + (m["y"] - 0.0) / 191.25 * 1080.0
        print(f"  moon at ({m['x']:.1f},{m['y']:.1f}) screen ({sx:.0f},{sy:.0f})", flush=True)
        raw = RAW / f"{name}.mkv"
        rec = d.Recorder(raw).start()
        try:
            time.sleep(0.45)
            fg()
            d.click(sx - 9, sy)             # spawn ship on/inside Luna -> slow contact -> lands and rides
            time.sleep(0.55)                # landing snap + lock starts (timestep 1)
            sfx(timestep=10)                # resume full speed: Luna carries the landed ship around Jove
            time.sleep(11.8)
        finally:
            wall = rec.stop()
        st = d.cmd("STATE", port=PORT)
        return {"wall": wall, "info": {"seed": chosen, "state": st, "events": events()}}

    record_take("S02_moon_landing_take1", "S02", "Physics & Stellar Evolution",
                lambda r: one("S02_moon_landing_take1"), "trailer_moon_landing.json",
                f"RESET; SEED {chosen}; LOAD; layer_trails 1; key S; SET gui 0; rec; click Luna; 12s",
                "Warm gas giant Jove + moon Luna orbiting; ship spawns at Luna, lands, rides the moon around Jove; Trails layer draws the orbit arc; HUD off. 13.2s.",
                times=[0.5, 1.4, 2.4, 3.4, 4.6, 5.8, 7.0, 8.2, 9.5, 10.8, 12.0, 13.0],
                notes=f"warm Jove seed={chosen}; ship is large vs moon (game scale) as noted in round-2 review.")
    record_take("S02_moon_landing_take2", "S02", "Physics & Stellar Evolution",
                lambda r: one("S02_moon_landing_take2", lead_wait=1.6), "trailer_moon_landing.json",
                f"RESET; SEED {chosen}; LOAD; layer_trails 1; key S; SET gui 0; rec (after 1.6s moon lead); click Luna; 12s",
                "Second moving-moon landing take: starts with Luna at a later orbital phase so the landing/ride occurs on the lower/left side of the orbit. 13.4s.",
                times=[0.5, 1.4, 2.4, 3.5, 4.7, 5.9, 7.1, 8.3, 9.6, 10.9, 12.1, 13.1],
                notes=f"warm Jove seed={chosen}.")


def shield():
    def fn(rec):
        sfx(paused=1)
        load("scenarios/trailer_shield_blast.json")
        layers()
        sfx(gui=1, bloom=1, heat=1, viz_density=69, timestep=10)
        sfx(paused=1)
        time.sleep(0.3)
        fg()
        d.key_tap("S")
        time.sleep(0.3)
        fg()
        sfx(gui=0)
        time.sleep(0.15)
        rec.start()
        try:
            time.sleep(0.65)                   # paused: Vagrant visible at left, no ship yet
            fg()
            d.click(960, 540)                  # spawn stationary ship at world (0,0)
            time.sleep(0.5)                    # ship visible, still paused
            sfx(timestep=2)                    # slow motion: fast world (v=0.7 > 0.5) crosses shield in ~0.7s real
            sfx(paused=0)                      # contact after ~1.15s; shield glow lasts 250/2 = 125 frames
            time.sleep(4.4)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"events": events(), "state": d.cmd("STATE", port=PORT)}}

    record_take("S02_ship_shield_blast_take1", "S02", "Physics & Stellar Evolution", fn, "trailer_shield_blast.json",
                "SET paused 1; LOAD; key S; SET gui 0; rec; click(960,540) spawn ship; SET timestep 2, paused 0; slow-mo impact",
                "Slow-motion shield blast: stationary player ship; a fast terrestrial world (mass 60, v=0.7) sweeps into the 30u shield radius -> world destroyed with explosion + dust particles and a blue shield glow (HUD off). ~6.2s.",
                times=[0.5, 1.2, 1.8, 2.3, 2.7, 2.9, 3.1, 3.4, 3.8, 4.3, 4.9, 5.6],
                notes="Optional ship/shield beat; requires fast relative speed (>0.5) so it is NOT treated as a landing.")


# ---------------------------------------------------------------------------
# S03 — Generate System (H), HUD off, live drag preview -> release -> zoom/pan
# ---------------------------------------------------------------------------
def _gen(name: str, seed: int, radius: int, x1: float, y1: float, zoom_notches: int, pan_px: tuple[float, float] | None,
         post_wait: float = 1.9, final_wait: float = 1.8):
    sfx(paused=0)
    d.cmd("RESET", port=PORT)
    time.sleep(0.5)
    d.cmd(f"SEED {seed}", port=PORT)
    layers()
    sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
    time.sleep(0.3)
    fg()
    d.key_tap("H")                          # Generate system tool (GUI hidden; preview labels are in-world)
    time.sleep(0.4)
    x2 = x1 + radius
    raw = RAW / f"{name}.mkv"
    rec = d.Recorder(raw).start()
    try:
        time.sleep(0.55)
        fg()
        d.move_to(x1, y1, steps=10)
        time.sleep(0.15)
        d.mouse_down("left")
        time.sleep(0.1)
        steps = 34
        for i in range(1, steps + 1):
            t = i / steps
            ax, ay = d._abs(x1 + (x2 - x1) * t, y1)
            d._send(d._mouse_input(ax, ay, 0, d.MOUSEEVENTF_MOVE | d.MOUSEEVENTF_ABSOLUTE))
            time.sleep(1.25 / steps)
        time.sleep(1.45)                    # hold preview: circle + labels (star mass / planets / radius)
        d.mouse_up("left")                  # release -> system generated
        time.sleep(0.3)
        d.move_to(x1, y1, steps=14)         # cursor at star so zoom-out stays anchored on it
        time.sleep(post_wait)
        d.wheel(-zoom_notches, x1, y1, steps=zoom_notches, dt=0.6)
        if pan_px:
            px, py = pan_px
            time.sleep(0.4)
            fg()
            d.pan_right_drag(900, 300, 900 + px, 300 + py, duration=0.8, steps=24)
        time.sleep(final_wait)
    finally:
        wall = rec.stop()
    j = json.loads(d.cmd("DUMP", port=PORT, timeout=10.0))
    kinds = {}
    planets = []
    for b in j["bodies"]:
        kinds[b["type"]] = kinds.get(b["type"], 0) + 1
        if b["mass"] >= 0.2 and b["type"] != "STAR":
            planets.append(f"{b['type']}:{b['mass']:.1f}")
    return {"wall": wall, "info": {"seed": seed, "radius": radius, "bodies": len(j["bodies"]), "types": kinds,
                                   "major_bodies": planets, "events": events()}}


def s03():
    record_take("S03_generate_take1", "S03", "Generate System",
                lambda r: _gen("S03_generate_take1", 7, 900, 700.0, 540.0, 2, None, post_wait=2.0, final_wait=2.0),
                "live H drag (RESET; SEED 7; radius 900; 2 zoom-out notches)",
                "RESET; SEED 7; gui 0; layers off; key H; drag (700,540)->(1600,540); hold 1.45s; release; zoom -2 @star; 10.5s",
                "Live Generate System with HUD off: preview circle + in-world labels (Star mass 600 / Planets 2 / Habitable world, moons, asteroids / Radius 900), release -> star + habitable world + planet + moon + asteroid belt + dust appear; 2-notch zoom-out reveals system; first-life ticker hidden.",
                times=[0.6, 1.3, 2.0, 2.6, 3.2, 3.6, 4.0, 4.8, 5.8, 6.8, 7.8, 8.8, 9.8, 10.6],
                notes="HUD off (show_gui=0); preview labels are drawn in-world by the tool.")
    record_take("S03_generate_take2", "S03", "Generate System",
                lambda r: _gen("S03_generate_take2", 7, 1200, 470.0, 540.0, 4, (220, 0), post_wait=1.7, final_wait=1.7),
                "live H drag (RESET; SEED 7; radius 1200; 4 zoom-out notches + pan)",
                "RESET; SEED 7; gui 0; key H; drag (470,540)->(1670,540); hold 1.45s; release; zoom -4 @star; pan right-drag +220px; ~12.2s",
                "Richer generated system: radius 1200 -> Star mass 663, 3 planets (habitable + 2 outer worlds) + moon + belt + dust; preview labels, release, zoom-out + gentle pan. HUD off.",
                times=[0.6, 1.3, 2.0, 2.7, 3.4, 3.9, 4.4, 5.4, 6.4, 7.4, 8.4, 9.4, 10.4, 11.4, 12.1],
                notes="Richer 3-planet seed; wider preview circle (partially off-frame at top/bottom) is expected.")


# ---------------------------------------------------------------------------
# S04 — Life & Civilizations timelapse (HUD off)
# ---------------------------------------------------------------------------
def s04():
    def _life(name: str, record_s: float):
        sfx(paused=0)
        load("scenarios/trailer_life_timelapse.json")
        layers(layer_life=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=15)   # load keeps session timestep, set explicitly after
        sfx(timestep=15)
        time.sleep(0.35)
        raw = RAW / f"{name}.mkv"
        rec = d.Recorder(raw).start()
        marks = []
        t0 = time.time()
        try:
            for k in range(int(record_s // 6) + 1):
                target = k * 6.0
                while time.time() - t0 < target:
                    time.sleep(0.05)
                j = json.loads(d.cmd("DUMP", port=PORT, timeout=10.0))
                st = " ".join(f"{b['name']}:L{b['life_level']}/{b.get('civ_name','')}" for b in j["bodies"]
                              if b["name"] in ("Itaxaxo", "Aurelia", "Lyra", "Meraturus"))
                marks.append(f"t~{time.time()-t0:.0f}s {st}")
            while time.time() - t0 < record_s:
                time.sleep(0.05)
        finally:
            wall = rec.stop()
        print("  life marks:", " | ".join(marks[-4:]), flush=True)
        return {"wall": wall, "info": {"seed": 42, "timestep": 15, "events": events(), "last_state": marks[-1] if marks else ""}}

    record_take("S04_life_timelapse_take1", "S04", "Life & Civilizations",
                lambda r: _life("S04_life_timelapse_take1", 26.0),
                "trailer_life_timelapse.json (early life, wide 1600u camera)",
                "LOAD; SET layer_life 1; gui 0; viz_density 75; timestep 15; rec 26s",
                "HUD-off life timelapse (timestep 15, seed 42): Itaxaxo/Aurelia/Lyra start single-cellular; life rings grow and turn civ-colored as 'Klatoods' evolve to global civ + reach the stars (~21s), launch colony ship to Meraturus; ticker hidden; 26s.",
                times=[0.5, 2.5, 4.5, 6.5, 8.5, 10.5, 12.5, 14.5, 16.5, 18.5, 20.5, 22.5, 24.5, 25.6],
                notes="No ticker/GUI; organic evolution driven by the game's Life model at timestep 15.")
    record_take("S04_life_timelapse_take2", "S04", "Life & Civilizations",
                lambda r: _life("S04_life_timelapse_take2", 42.0),
                "trailer_life_timelapse.json (early life, wide 1600u camera)",
                "LOAD; SET layer_life 1; gui 0; viz_density 75; timestep 15; rec 42s",
                "Longer HUD-off timelapse: evolves through global civ -> interplanetary Klatoods -> colonies founded on Meraturus (~21s) and Aurelia (~39s) with civ connection line; 42s.",
                times=[1.0, 5.0, 9.0, 13.0, 17.0, 20.0, 22.0, 25.0, 28.0, 32.0, 36.0, 39.5, 41.2],
                notes="Deterministic replay of take1 (same seed) extended through colony founding.")
    record_take("S04_life_closeup_take1", "S04", "Life & Civilizations",
                lambda r: _closeup("S04_life_closeup_take1"), "trailer_life_closeup.json",
                "LOAD; SET layer_life 1; gui 0; viz_density 75; rec 7s; slow +1 notch push-in",
                "Close-up milestone: evolved Itaxaxo (cyan interplanetary civ ring) with moon Meraturus and the cyan civ connection line crossing frame; slow push-in; HUD off; 7s.",
                times=[0.4, 1.2, 2.0, 2.8, 3.6, 4.4, 5.2, 6.0, 6.7],
                notes="Milestone close-up for the push-in beat.")


def _closeup(name: str):
    sfx(paused=0)
    load("scenarios/trailer_life_closeup.json")
    layers(layer_life=1)
    sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
    time.sleep(0.35)
    rec = d.Recorder(RAW / f"{name}.mkv").start()
    try:
        time.sleep(1.3)
        fg()
        d.wheel(1, 960, 540, steps=1, dt=0.1)
        time.sleep(5.2)
    finally:
        wall = rec.stop()
    return {"wall": wall, "info": {"events": events()}}


# ---------------------------------------------------------------------------
# S05 — Colony Ships (HUD off)
# ---------------------------------------------------------------------------
def s05():
    def _col(name: str, record_s: float, ts: float):
        sfx(paused=0)
        load("scenarios/trailer_colony_broll.json")
        layers(layer_life=1, layer_trails=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=ts)
        sfx(timestep=ts)
        time.sleep(0.35)
        raw = RAW / f"{name}.mkv"
        rec = d.Recorder(raw).start()
        t0 = time.time()
        last = ""
        try:
            while time.time() - t0 < record_s:
                time.sleep(0.4)
                ev = d.cmd("EVENTS", port=PORT)[:400]
                if "founded" in ev and ev != last:
                    last = ev
                    print(f"  +{time.time()-t0:.1f}s {ev[:160]}", flush=True)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": ts, "events": events(), "state": d.cmd("STATE", port=PORT)}}

    record_take("S05_colony_arcs_take1", "S05", "Colony Ships",
                lambda r: _col("S05_colony_arcs_take1", 48.0, 10),
                "trailer_colony_broll.json (Sol + Testians Homeworld/Outpost + 3 rocky targets)",
                "LOAD; layer_life 1 + layer_trails 1; gui 0; viz_density 75; timestep 10; rec 48s",
                "Long HUD-off colony take at timestep 10: Testians (amber) launch gravity-curved Lambert colony ships with dust trails; orbital trail arcs build up around Sol; colony founded on Primordia (~35s) and New Haven (~39s) -> colonies light up with amber rings + civ connection lines; 48s.",
                times=[1.0, 5.0, 9.0, 13.0, 17.0, 21.0, 25.0, 29.0, 33.0, 35.5, 37.0, 39.0, 40.5, 43.0, 46.0, 47.5],
                notes="Amber rings = Testians civ; two new colonies founded during take (verified via EVENTS). Ticker/GUI hidden.")
    record_take("S05_colony_arcs_take2", "S05", "Colony Ships",
                lambda r: _col("S05_colony_arcs_take2", 33.0, 15),
                "trailer_colony_broll.json (same system, timestep 15)",
                "LOAD; layer_life 1 + layer_trails 1; gui 0; viz_density 75; timestep 15; rec 33s",
                "Faster 33s take at timestep 15: transfer arcs move quicker; both colony foundings (Primordia ~23-25s, New Haven ~26-28s) + colony rings/links appear; usable as timelapse or alternate cut.",
                times=[0.6, 3.0, 6.0, 9.0, 12.0, 15.0, 18.0, 20.5, 23.0, 25.0, 27.0, 29.0, 31.0, 32.5],
                notes="Faster pacing for a short cut.")


# ---------------------------------------------------------------------------
# S06 — Visualization Layers (HUD off, solo takes on mixed scenes)
# ---------------------------------------------------------------------------
def s06():
    def _binary(name: str, layer: str, rec_s: float):
        sfx(paused=0)
        load("scenarios/trailer_binary.json")
        layers(**{layer: 1})
        sfx(gui=0, bloom=1, heat=1, viz_density=85, timestep=10)
        time.sleep(0.45)
        rec = d.Recorder(RAW / f"{name}.mkv").start()
        try:
            time.sleep(rec_s)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"layer": layer, "viz_density": 85}}

    record_take("S06_gravity_potential_take1", "S06", "Visualization Layers",
                lambda r: _binary("S06_gravity_potential_take1", "layer_gravity", 5.6),
                "trailer_binary.json (binary stars 650 + 800)", "LOAD; layer_gravity 1 only; gui 0; viz_density 85; rec 5.6s",
                "Gravity Potential layer on close binary stars: blue/green/yellow log gravity-potential field around two orbiting suns; HUD off; 5.6s.",
                times=[0.3, 1.1, 1.9, 2.7, 3.5, 4.3, 5.1], notes="Solo layer take, no HUD/indicator (simple layer header added in edit).")
    record_take("S06_temperature_take1", "S06", "Visualization Layers",
                lambda r: _binary("S06_temperature_take1", "layer_temperature", 5.6),
                "trailer_binary.json (binary stars 650 + 800)", "LOAD; layer_temperature 1 only; gui 0; viz_density 85; rec 5.6s",
                "Temperature layer on close binary stars: red/magenta/orange steady-state temperature heatmap around the pair; HUD off; 5.6s.",
                times=[0.3, 1.1, 1.9, 2.7, 3.5, 4.3, 5.1], notes="")
    record_take("S06_gravity_vectors_take1", "S06", "Visualization Layers",
                lambda r: _binary("S06_gravity_vectors_take1", "layer_gravity_vectors", 5.6),
                "trailer_binary.json (binary stars 650 + 800)", "LOAD; layer_gravity_vectors 1 only; gui 0; viz_density 85; rec 5.6s",
                "Gravity Vectors layer on close binary stars: dense acceleration-direction arrow field swirling around both suns; HUD off; 5.6s.",
                times=[0.3, 1.1, 1.9, 2.7, 3.5, 4.3, 5.1], notes="")

    def _rem(name: str, rec_s: float):
        sfx(paused=0)
        load("scenarios/trailer_remnant_broll.json")
        layers(layer_habitability=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
        time.sleep(0.4)
        rec = d.Recorder(RAW / f"{name}.mkv").start()
        try:
            time.sleep(rec_s)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {}}

    record_take("S06_habitability_take1", "S06", "Visualization Layers",
                lambda r: _rem("S06_habitability_take1", 6.6), "trailer_remnant_broll.json",
                "LOAD; layer_habitability 1 only; gui 0; viz_density 75; rec 6.6s",
                "Habitability layer around a slow-cooling white dwarf: translucent green/orange habitable band, terrestrial world and other planets orbiting through it; HUD off; 6.6s.",
                times=[0.3, 1.2, 2.1, 3.0, 3.9, 4.8, 5.7, 6.3], notes="No goldilocks rings.")

    def _res(name: str, rec_s: float):
        sfx(paused=0)
        load("scenarios/trailer_resonance.json")
        layers(layer_trails=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=50)
        sfx(timestep=50)
        time.sleep(0.3)
        rec = d.Recorder(RAW / f"{name}.mkv").start()
        try:
            time.sleep(rec_s)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"timestep": 50}}

    record_take("S06_trails_resonance_take1", "S06", "Visualization Layers",
                lambda r: _res("S06_trails_resonance_take1", 14.0), "trailer_resonance.json",
                "LOAD; layer_trails 1; gui 0; viz_density 75; timestep 50; rec 14s",
                "Trails layer timelapse at timestep 50 on a 1:2:4 resonant planetary chain: inner planet whips around 8+ orbits while outer worlds complete fewer, drawing long overlapping multi-orbit trail arcs around the star; HUD off; 14s.",
                times=[0.4, 1.6, 2.8, 4.0, 5.2, 6.4, 7.6, 8.8, 10.0, 11.2, 12.4, 13.5],
                notes="Timestep 50 timelapse; trails accumulate with real frames.")

    def _life_layer(name: str, rec_s: float):
        sfx(paused=0)
        load("scenarios/trailer_life_layer.json")
        layers(layer_life=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=75, timestep=10)
        time.sleep(0.4)
        rec = d.Recorder(RAW / f"{name}.mkv").start()
        try:
            time.sleep(2.6)
            fg()
            d.wheel(1, 960, 540, steps=1, dt=0.1)
            time.sleep(max(0.5, rec_s - 2.9))
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {}}

    record_take("S06_life_take1", "S06", "Visualization Layers",
                lambda r: _life_layer("S06_life_take1", 7.2), "trailer_life_layer.json",
                "LOAD; layer_life 1 only; gui 0; viz_density 75; rec 7.2s (+1 notch push-in)",
                "Life layer solo on the evolved multi-world civ: cyan Itaxians rings on Itaxaxo + Aurelia joined by cyan connection line, amber Lyrans ring on Lyra; orbital motion + slow push-in; HUD off; 7.2s.",
                times=[0.4, 1.3, 2.2, 3.1, 4.0, 4.9, 5.8, 6.7], notes="No Trails layer here - Life layer only.")


# ---------------------------------------------------------------------------
# S07 — System Insight + Object Info + save/load flash (HUD ON)
# ---------------------------------------------------------------------------
def s07():
    def _setup():
        sfx(paused=0)
        load("scenarios/trailer_hero_system.json")
        layers(layer_life=1, layer_trails=1)
        sfx(gui=1, bloom=1, heat=1, viz_density=75, system_insight=0, timestep=10)
        time.sleep(0.55)
        fg()
        d.key_tap("F9")
        time.sleep(1.3)

    def take1(rec):
        _setup()
        raw = RAW / "S07_insight_take1.mkv"
        rec = d.Recorder(raw).start()
        try:
            time.sleep(0.95)                     # panel open: single-row controls, Showing 30 / 30
            fg(); d.click(1578, 140)             # header click: Sort by Mass ascending
            time.sleep(1.15)
            fg(); d.click(1420, 380)             # single-click Itaxaxo row -> cyan connector line
            time.sleep(1.25)
            fg(); d.double_click(1420, 380)      # double-click -> camera jump + Object Info
            time.sleep(1.75)
            print("  KEY F5 ->", d.cmd("KEY F5", port=PORT), flush=True)
            time.sleep(0.95)                     # "State saved" flash (bottom-right, partly behind icons in-game)
            print("  KEY F7 ->", d.cmd("KEY F7", port=PORT), flush=True)
            time.sleep(0.95)                     # "State loaded" flash
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"note": "row y=380 = Itaxaxo after Mass ascending sort"}}

    def take2(rec):
        # Requires a fresh game process (no leftover Object Info panel from take1).
        sfx(paused=0)
        load("scenarios/trailer_hero_system.json")
        layers(layer_life=1, layer_trails=1)
        sfx(gui=1, bloom=1, heat=1, viz_density=75, system_insight=0, timestep=10)
        time.sleep(0.55)
        fg()
        d.key_tap("F9")
        time.sleep(1.3)
        raw = RAW / "S07_insight_take2.mkv"
        rec = d.Recorder(raw).start()
        try:
            time.sleep(0.95)                     # panel open with default Mass-descending sort (star + worlds on top)
            fg(); d.click(1420, 234)             # single-click Aurelia row (4th row) -> cyan connector
            time.sleep(1.3)
            fg(); d.double_click(1420, 234)      # double-click -> camera jump + Object Info for Aurelia
            time.sleep(2.5)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"note": "default Mass-desc sort; row 4 (y~234) = Aurelia; clean, no F5/F7"}}

    record_take("S07_insight_take1", "S07", "System Insight & Object Info", take1, "trailer_hero_system.json",
                "LOAD; layer_life 1 + layer_trails 1; gui 1; key F9; rec: 0.95s; click Mass header (1578,140); 1.15s; click Itaxaxo row (1420,380); 1.25s; double-click (1420,380); 1.75s; UDP KEY F5; 0.95s; UDP KEY F7; 0.95s",
                "HUD ON: System Insight panel opens (single-row search/type/life + Showing 30/30); header click sorts by Mass ascending; single-click Itaxaxo shows cyan connector line; double-click jumps camera to Itaxaxo, opens Object Info (fixed-width aligned rows, Earth-like description, Itaxians flavour text, corner connector); F5 'State saved' + F7 'State loaded' flash; ~8.7s.",
                times=[0.5, 1.2, 2.0, 2.7, 3.3, 4.0, 4.8, 5.6, 6.3, 7.0, 7.8, 8.3],
                notes="Save/load red flash sits at bottom-right partly behind the layer indicator/icon cluster in-game (visible in stills); take2 omits F5/F7 for a cleaner cut option.")
    record_take("S07_insight_take2", "S07", "System Insight & Object Info", take2, "trailer_hero_system.json",
                "FRESH game process required. LOAD; layer_life 1 + layer_trails 1; gui 1; key F9; rec: 0.95s; click Aurelia row (1420,234); 1.3s; double-click (1420,234); 2.5s",
                "HUD ON alternate (clean, no save flash): Insight opens with default Mass-descending sort (star + 3 living worlds at top); single-click Aurelia highlights row + draws cyan connector; double-click jumps camera to Aurelia (amber colony ring + cyan link) and opens Object Info for Aurelia with aligned rows/description; ~7.2s.",
                times=[0.5, 1.2, 1.8, 2.4, 3.0, 3.6, 4.2, 4.9, 5.6, 6.3, 7.0],
                notes="Cleaner S07 option without the partially occluded save/load flash; must run in a fresh process so no previous Object Info panel is open.")


# ---------------------------------------------------------------------------
# S08 — Climax wide (HUD off, Life + Trails, pull-back / pan)
# ---------------------------------------------------------------------------
def s08():
    def take1(rec):
        sfx(paused=0)
        load("scenarios/trailer_climax_pullback.json")
        layers(layer_life=1, layer_trails=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=85, timestep=10)
        time.sleep(0.4)
        raw = RAW / "S08_climax_wide_take1.mkv"
        rec = d.Recorder(raw).start()
        try:
            time.sleep(1.1)
            fg()
            d.wheel(-3, 960, 540, steps=3, dt=1.25)   # slow pull-back from 1280u to ~1950u wide
            time.sleep(4.0)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"events": events()}}

    def take2(rec):
        sfx(paused=0)
        load("scenarios/trailer_life_evolved.json")
        layers(layer_life=1, layer_trails=1)
        sfx(gui=0, bloom=1, heat=1, viz_density=85, timestep=10)
        time.sleep(0.4)
        raw = RAW / "S08_climax_wide_take2.mkv"
        rec = d.Recorder(raw).start()
        try:
            time.sleep(1.0)
            fg()
            d.pan_right_drag(520, 540, 860, 540, duration=5.0, steps=50)   # slow horizontal pan across system
            time.sleep(3.2)
        finally:
            wall = rec.stop()
        return {"wall": wall, "info": {"events": events()}}

    record_take("S08_climax_wide_take1", "S08", "Gravity Simulator v1.4", take1, "trailer_climax_pullback.json",
                "LOAD; layer_life 1 + layer_trails 1; gui 0; viz_density 85; rec: 1.1s; wheel -3 @center over 3.75s; hold 4s",
                "Wide pull-back on the evolved multi-world civilization: Itaxians on Itaxaxo + Aurelia (cyan rings + connection line) and Lyrans on Lyra (amber) with long orbital trails + bloom; camera pulls back from 1280u to ~1950u; HUD off; ~9.6s.",
                times=[0.5, 1.5, 2.4, 3.2, 4.0, 4.8, 5.6, 6.5, 7.4, 8.3, 9.2],
                notes="Pull-back reveal.")
    record_take("S08_climax_wide_take2", "S08", "Gravity Simulator v1.4", take2, "trailer_life_evolved.json",
                "LOAD; layer_life 1 + layer_trails 1; gui 0; viz_density 85; rec: 1.0s; right-drag pan 340px over 5s; hold 3.2s",
                "Wide 1920u evolved-system shot with slow lateral pan across star, worlds, life rings, civ lines and trails (HUD off); ~9.5s.",
                times=[0.5, 1.5, 2.5, 3.4, 4.2, 5.0, 5.8, 6.7, 7.6, 8.4, 9.2],
                notes="Alternate wide climax take (pan).")


GROUPS = {
    "s01": [s01],
    "bh": [bh],
    "coll": [coll],
    "mag": [mag],
    "rem": [rem],
    "moon": [moon],
    "shield": [shield],
    "s02a": [s01, bh, coll, mag, rem],
    "s02b": [moon, shield],
    "s03": [s03],
    "s04": [s04],
    "s05": [s05],
    "s06": [s06],
    "s07": [s07],
    "s08": [s08],
    "all": [s01, bh, coll, mag, rem, moon, shield, s03, s04, s05, s06, s07, s08],
}


def main(argv):
    for p in (RAW, MP4, STILLS, SHEETS):
        p.mkdir(parents=True, exist_ok=True)
    if META_JSON.exists():
        META.update(json.loads(META_JSON.read_text()))
    if MANIFEST_JSON.exists():
        MANIFEST.update(json.loads(MANIFEST_JSON.read_text()))
    keys = argv[1:] or ["all"]
    print("foreground:", fg(strict=False), "hwnd:", HWND, flush=True)
    for k in keys:
        for fn in GROUPS[k]:
            try:
                fn()
            except Exception as e:
                print(f"!! group {k} fn {fn.__name__} FAILED: {e}", flush=True)
                traceback.print_exc()
    print("DONE", flush=True)


if __name__ == "__main__":
    main(sys.argv)

