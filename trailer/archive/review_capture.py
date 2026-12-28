"""Record the representative REVIEW test clips (1920x1080@60) into trailer/captures/review/.

Each clip is captured raw via ddagrab (60 fps, cursor hidden) and then transcoded to a
widely playable H.264 yuv420p MP4. Run from a hidden/detached process so no console window
steals foreground from the fullscreen game:

    Start-Process python -ArgumentList "trailer/review_capture.py" -WindowStyle Hidden

Optional args: clip ids, e.g. `python trailer/review_capture.py 03 05`.
"""
from __future__ import annotations

import json
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

RAW = d.RAW_DIR
REVIEW = d.ROOT / "trailer" / "captures" / "review"
SHEETS = d.STILLS_DIR / "sheets"
PID_FILE = d.ROOT / "trailer" / ".backup" / "game.pid"
PORT = d.DEFAULT_PORT

HWND = 0


def fg(strict: bool = True) -> bool:
    """Make sure the fullscreen game owns the foreground before real input."""
    global HWND
    if not HWND:
        pid = int(PID_FILE.read_text().strip())
        HWND = d.get_game_hwnd(pid)
    ok = d.ensure_focus(HWND)
    if strict and not ok:
        raise RuntimeError("game window lost foreground; aborting take")
    return ok


def sfx(**kw):
    for k, v in kw.items():
        r = d.cmd(f"SET {k} {v}", port=PORT)
        if r != "OK":
            print(f"  SET {k} {v} -> {r}", flush=True)


def set_layers(**on):
    """Turn every layer off, then enable the ones given as keyword args (layer_xxx=1)."""
    for k in ("layer_gravity", "layer_temperature", "layer_gravity_vectors", "layer_life", "layer_trails", "layer_habitability"):
        sfx(**{k: int(on.get(k, 0))})


def load(scene: str):
    r = d.load_scenario(scene, port=PORT)
    print(f"  LOAD {scene} -> {r}", flush=True)
    return r


def pick(cid: str) -> str:
    return cid.split("_")[0]


CLIPS: dict[str, dict] = {}


def clip(cid: str, title: str, stills: list[float], notes: str):
    def deco(fn):
        CLIPS[pick(cid)] = {"id": pick(cid), "name": cid, "title": title, "fn": fn, "stills": stills, "notes": notes}
        return fn
    return deco


# ---------------------------------------------------------------------------
# 01 — Living hero system: Life + Trails layers, HUD off, slow pull-back
# ---------------------------------------------------------------------------
@clip("01_hero_living_system", "Living hero system (Life + Trails, HUD off, slow pull-back)", [], "hero")
def clip01():
    d.cmd("SET paused 0", port=PORT)
    load("scenarios/trailer_hero_system.json")
    set_layers(layer_life=1, layer_trails=1)
    sfx(gui=0, bloom=1, heat=1, viz_density=85, timestep=10)
    time.sleep(0.4)
    raw = RAW / "review_01_hero_living_system.mkv"
    rec = d.Recorder(raw).start()
    try:
        time.sleep(0.7)
        fg()
        d.wheel(-3, 960, 540, steps=3, dt=1.15)      # slow pull-back, centre-anchored
        time.sleep(1.5)
        fg()
        d.wheel(-1, 960, 540, steps=1, dt=0.1)
        time.sleep(1.2)
    finally:
        wall = rec.stop()
    return raw, wall, [0.5, 1.6, 2.8, 4.0, 5.2, 6.3]


# ---------------------------------------------------------------------------
# 02 — Layer rhythm: Temperature -> Habitability -> Trails -> Trails + Life
# ---------------------------------------------------------------------------
@clip("02_layer_rhythm", "Layer rhythm: Temperature, Habitability, Trails, Trails+Life (HUD on)", [], "layers")
def clip02():
    d.cmd("SET paused 0", port=PORT)
    load("scenarios/trailer_layers.json")
    set_layers()
    sfx(gui=1, bloom=1, heat=1, viz_density=75, timestep=10)
    time.sleep(0.4)
    raw = RAW / "review_02_layer_rhythm.mkv"
    rec = d.Recorder(raw).start()
    try:
        time.sleep(0.55)
        sfx(layer_temperature=1)
        time.sleep(1.65)
        sfx(layer_temperature=0, layer_habitability=1)
        time.sleep(1.65)
        sfx(layer_habitability=0, layer_trails=1, layer_life=1)
        time.sleep(2.1)
        sfx(layer_gravity_vectors=1)                 # combined: Gravity Vectors + Trails + Life
        time.sleep(1.7)
        set_layers()
    finally:
        wall = rec.stop()
    return raw, wall, [0.8, 1.8, 2.9, 4.0, 5.2, 6.2, 7.0]


# ---------------------------------------------------------------------------
# 03 — Magnetar magnetic Roche field shredding a cluster of rocky worlds
# ---------------------------------------------------------------------------
@clip("03_magnetar_roche", "Magnetar 10x magnetic Roche field shredding rocky worlds (HUD off)", [], "physics")
def clip03():
    d.cmd("SET paused 1", port=PORT)
    load("scenarios/trailer_magnetar.json")
    set_layers()
    sfx(gui=0, bloom=1, heat=1, viz_density=69, timestep=10)
    sfx(paused=1)                                   # hold intact until the recorder is rolling
    time.sleep(0.4)
    raw = RAW / "review_03_magnetar_roche.mkv"
    rec = d.Recorder(raw).start()
    try:
        time.sleep(0.9)                             # magnetar + intact worlds inside the zone
        sfx(paused=0)                               # shredding starts
        time.sleep(5.0)
    finally:
        wall = rec.stop()
    return raw, wall, [0.2, 0.8, 1.5, 2.4, 3.8, 5.4]


# ---------------------------------------------------------------------------
# 04 — Player ship spawns, glides down, lands on a terrestrial world, takes off
# ---------------------------------------------------------------------------
@clip("04_ship_landing", "Player ship lands on terrestrial world, sits, takes off (HUD on)", [], "ship")
def clip04():
    d.cmd("SET paused 0", port=PORT)
    load("scenarios/trailer_landing.json")
    set_layers()
    sfx(gui=1, bloom=1, heat=1, viz_density=69, timestep=10)
    time.sleep(0.4)
    fg()
    d.key_tap("S")                                  # Spawn ship tool
    time.sleep(0.45)
    raw = RAW / "review_04_ship_landing.mkv"
    rec = d.Recorder(raw).start()
    t0 = time.time()
    try:
        time.sleep(0.45)
        fg()
        d.click(1200, 540)                          # 80 world units right of Verdant (camera w=640)
        # fall ~2.9 s, landing lock 1.0 s -> take off at +4.2 s
        while time.time() - t0 < 4.75:
            time.sleep(0.02)
        fg()
        d.key_down("UP")
        time.sleep(0.45)
        d.key_up("UP")
        time.sleep(1.35)
    finally:
        wall = rec.stop()
    return raw, wall, [0.5, 1.2, 2.0, 2.9, 3.6, 4.3, 4.9, 5.3]


# ---------------------------------------------------------------------------
# 05 — Generate System (H): live drag preview -> release -> system -> slow zoom-out
# ---------------------------------------------------------------------------
@clip("05_generate_system_live", "Generate System (H): live drag preview -> release -> system + zoom-out (HUD on)", [], "generate")
def clip05():
    d.cmd("SET paused 0", port=PORT)
    d.cmd("RESET", port=PORT)
    time.sleep(0.6)
    d.cmd("SEED 42", port=PORT)
    set_layers()
    sfx(gui=1, bloom=1, heat=1, viz_density=75, timestep=10)
    time.sleep(0.3)
    fg()
    d.key_tap("H")                                  # Generate system tool
    time.sleep(0.5)
    raw = RAW / "review_05_generate_system_live.mkv"
    rec = d.Recorder(raw).start()
    try:
        time.sleep(0.5)
        fg()
        x1, y1, x2, y2 = 660.0, 560.0, 1260.0, 560.0   # radius 600 world units, star at world (-300, 20)
        d.move_to(x1, y1, steps=10)
        time.sleep(0.15)
        d.mouse_down("left")
        time.sleep(0.1)
        steps = 32
        for i in range(1, steps + 1):
            t = i / steps
            ax, ay = d._abs(x1 + (x2 - x1) * t, y1 + (y2 - y1) * t)
            d._send(d._mouse_input(ax, ay, 0, d.MOUSEEVENTF_MOVE | d.MOUSEEVENTF_ABSOLUTE))
            time.sleep(1.1 / steps)
        time.sleep(1.15)                             # hold preview (star mass / planets / radius labels)
        d.mouse_up("left")                           # release -> system generated
        time.sleep(0.25)
        d.move_to(960, 540, steps=12)                # move cursor to centre for anchored zoom-out
        time.sleep(1.7)
        d.dump_scenario("trailer/.backup/generated_seed42.json", port=PORT)
        d.wheel(-2, 960, 540, steps=2, dt=0.65)      # slow zoom-out (two notches)
        time.sleep(1.1)
    finally:
        wall = rec.stop()
    return raw, wall, [0.5, 1.3, 2.3, 3.0, 3.8, 4.8, 5.8, 6.6]


# ---------------------------------------------------------------------------
# 06 — System Insight + Object Info + save/load beat (HUD on)
#      Panel geometry @1920x1080: panel x 1260..1900, y 70..419; controls row y~108;
#      header row y~140 (Mass header x~1578); data rows start y~165, pitch 21.2px.
#      After clicking "Mass" (ascending sort) row 11 (Itaxaxo) is centred at y~378.
# ---------------------------------------------------------------------------
@clip("06_system_insight", "System Insight: sort, row connector, double-click -> Object Info, F5/F7 (HUD on)", [], "insight")
def clip06():
    d.cmd("SET paused 0", port=PORT)
    load("scenarios/trailer_hero_system.json")
    set_layers(layer_life=1, layer_trails=1)
    sfx(gui=1, bloom=1, heat=1, viz_density=75, timestep=10)
    sfx(paused=0)
    time.sleep(0.4)
    fg()
    d.key_tap("F9")                                  # open System Insight
    time.sleep(1.2)
    raw = RAW / "review_06_system_insight.mkv"
    rec = d.Recorder(raw).start()
    try:
        time.sleep(1.0)                              # panel with single-row controls + count
        fg(); d.click(1578, 140)                     # header click: sort by Mass ascending
        time.sleep(1.1)
        fg(); d.click(1420, 378)                     # single-click Itaxaxo row -> cyan connector
        time.sleep(1.2)
        fg(); d.double_click(1420, 378)              # double-click -> camera jump + Object Info
        time.sleep(1.5)
        fg(); d.key_tap("F5")                        # "State saved"
        time.sleep(0.95)
        fg(); d.key_tap("F7")                        # "State loaded"
        time.sleep(0.95)
    finally:
        wall = rec.stop()
    return raw, wall, [0.6, 1.3, 2.1, 3.0, 4.0, 5.0, 5.9, 6.8]


# ---------------------------------------------------------------------------
# runner
# ---------------------------------------------------------------------------
def run(ids: list[str]):
    REVIEW.mkdir(parents=True, exist_ok=True)
    SHEETS.mkdir(parents=True, exist_ok=True)
    manifest_path = REVIEW / "manifest.json"
    manifest = json.loads(manifest_path.read_text()) if manifest_path.exists() else {}
    ok = fg(strict=False)
    print("foreground:", ok, "hwnd:", HWND, flush=True)
    for cid in ids:
        c = CLIPS[pick(cid)]
        print(f"=== {c['name']} ===", flush=True)
        raw, wall, times = c["fn"]()
        info = d.probe(raw)
        dur = info.get("duration", 0)
        mp4 = REVIEW / f"{c['name']}.mp4"
        d.encode_review(raw, mp4)
        minfo = d.probe(mp4)
        sheet = SHEETS / f"{c['name']}_sheet.png"
        ts = [min(t, max(0.0, dur - 0.05)) for t in times]
        d.contact_sheet(mp4, sheet, ts, cols=3)
        lum = [round(d.mean_luma(mp4, t), 1) for t in ts]
        entry = {
            "name": c["name"], "title": c["title"], "raw": str(raw.relative_to(d.ROOT)).replace("\\", "/"),
            "mp4": str(mp4.relative_to(d.ROOT)).replace("\\", "/"), "sheet": str(sheet.relative_to(d.ROOT)).replace("\\", "/"),
            "raw_probe": info, "mp4_probe": minfo, "sheet_times": ts, "sheet_lumas": lum, "notes": c["notes"],
            "captured_at": time.strftime("%Y-%m-%d %H:%M:%S"),
        }
        manifest[c["name"]] = entry
        manifest_path.write_text(json.dumps(manifest, indent=1))
        print(json.dumps({k: entry[k] for k in ("name", "mp4", "sheet", "sheet_lumas")}, indent=1), flush=True)


if __name__ == "__main__":
    args = sys.argv[1:]
    ids = args or ["01", "02", "03", "04", "05", "06"]
    run(ids)
