"""Capture still frames for the v1.4 storyboard look-review presentation.

Run hidden so no console window steals focus from the fullscreen game:
    Start-Process python -ArgumentList "trailer/storyboard_shots.py" -WindowStyle Hidden -Wait

Writes 1920x1080 PNGs into trailer/captures/storyboard/ (gitignored captures folder).
Restores %APPDATA%/Gravity-Simulator files and stops only its own game process.
"""
from __future__ import annotations

import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

OUT = d.ROOT / "trailer" / "captures" / "storyboard"
OUT.mkdir(parents=True, exist_ok=True)
BACKUP = d.ROOT / "trailer" / ".backup" / "storyboard"
BACKUP.mkdir(parents=True, exist_ok=True)
PORT = 5701
CREATE_NO_WINDOW = 0x08000000
APPDATA_DIR = Path.home() / "AppData" / "Roaming" / "Gravity-Simulator"
APPDATA_FILES = ["options.json", "settings.txt", "savestate.json"]


def backup_appdata():
    for name in APPDATA_FILES:
        src = APPDATA_DIR / name
        if src.exists():
            shutil.copy2(src, BACKUP / name)


def restore_appdata():
    for name in APPDATA_FILES:
        bak = BACKUP / name
        dst = APPDATA_DIR / name
        if bak.exists():
            shutil.copy2(bak, dst)
        elif dst.exists():
            try:
                dst.unlink()
            except Exception:
                pass


def grab(name: str) -> Path:
    out = OUT / f"{name}.png"
    cmd = [
        d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
        "-f", "lavfi", "-i", "ddagrab=framerate=60:draw_mouse=0:output_idx=0",
        "-vf", "hwdownload,format=bgra", "-frames:v", "1", str(out),
    ]
    subprocess.run(cmd, creationflags=CREATE_NO_WINDOW, timeout=20, check=True)
    print("grab", name, out.stat().st_size, flush=True)
    return out


def sfx(**kw):
    for k, v in kw.items():
        r = d.cmd(f"SET {k} {v}", port=PORT)
        if r != "OK":
            print(f"  SET {k} {v} -> {r}", flush=True)


def set_layers(**on):
    for k in ("layer_gravity", "layer_temperature", "layer_gravity_vectors",
              "layer_life", "layer_trails", "layer_habitability"):
        sfx(**{k: int(on.get(k, 0))})


def load(scene: str):
    r = d.load_scenario(scene, port=PORT)
    print("LOAD", scene, "->", r, flush=True)
    return r


def main() -> int:
    backup_appdata()
    proc = None
    try:
        proc = d.launch(port=PORT, fullscreen=True, width=1920, height=1080)
        hwnd = d.get_game_hwnd(proc.pid)
        d.ensure_focus(hwnd)
        time.sleep(0.5)

        # 1) Living worlds cold open look: early life close-up + Temperature + Life
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, viz_density=75, show_gui=0)
        load("scenarios/trailer_life_early.json")
        set_layers(layer_temperature=1, layer_life=1)
        time.sleep(0.8)
        grab("s01_living_world")

        # 2) Collision / explosion bloom
        d.cmd("SET paused 1", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, show_gui=0)
        load("scenarios/trailer_collision.json")
        set_layers()
        d.cmd("STEP 100", port=PORT)
        time.sleep(0.15)
        d.cmd("SET paused 0", port=PORT)
        time.sleep(0.16)
        d.cmd("SET paused 1", port=PORT)
        time.sleep(0.1)
        grab("s02_collision")

        # 3) Black hole accretion disc
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, show_gui=0, paused=0)
        load("scenarios/trailer_blackhole.json")
        set_layers()
        time.sleep(0.5)
        grab("s02_blackhole")

        # 4) Slow-cooling white dwarf with Habitability layer
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, show_gui=0, paused=0)
        load("scenarios/trailer_remnant.json")
        set_layers(layer_habitability=1)
        time.sleep(0.7)
        grab("s02_remnant_habitability")
        set_layers(layer_temperature=1)
        time.sleep(0.5)
        grab("s02_remnant_temperature")

        # 5) Ship landing on a moon (gas giant Jove + moon Luna)
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=1, bloom=1, heat=1, show_gui=1, paused=0)
        load("scenarios/trailer_moon_landing.json")
        set_layers()
        d.cmd("SET timestep 1", port=PORT)
        time.sleep(0.35)
        d.ensure_focus(hwnd)
        d.key_tap("S")
        time.sleep(0.35)
        d.ensure_focus(hwnd)
        # camera: cx=-18, w=360 -> world 0,0 at screen x=1056; click slightly left of Luna's centre
        d.click(1044, 540)
        time.sleep(0.45)
        d.cmd("SET paused 1", port=PORT)
        time.sleep(0.15)
        grab("s02_moon_landing_hud")
        d.ensure_focus(hwnd)
        d.key_tap("F1")
        time.sleep(0.15)
        grab("s02_moon_landing")

        # 6) Layer rhythm: six solo layers on fixed system (HUD on)
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, viz_density=75, show_gui=1, paused=0)
        load("scenarios/trailer_layers.json")
        set_layers()
        time.sleep(0.4)
        for key, fname in [
            ("layer_gravity", "s06_layer_gravity"),
            ("layer_temperature", "s06_layer_temperature"),
            ("layer_gravity_vectors", "s06_layer_gravity_vectors"),
            ("layer_habitability", "s06_layer_habitability"),
            ("layer_trails", "s06_layer_trails"),
            ("layer_life", "s06_layer_life"),
        ]:
            set_layers(**{key: 1})
            time.sleep(0.45)
            grab(fname)
        set_layers()

        # 7) System Insight + Object Info (clean, no focus theft)
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, viz_density=75, show_gui=1, paused=0)
        load("scenarios/trailer_hero_system.json")
        set_layers(layer_life=1, layer_trails=1)
        time.sleep(0.45)
        d.ensure_focus(hwnd)
        d.key_tap("F9")
        time.sleep(1.0)
        d.ensure_focus(hwnd)
        d.click(1578, 140)  # sort Mass ascending
        time.sleep(0.8)
        d.ensure_focus(hwnd)
        d.click(1420, 378)  # select Itaxaxo row -> connector
        time.sleep(0.5)
        grab("s07_insight_select")
        d.ensure_focus(hwnd)
        d.double_click(1420, 378)  # camera jump + Object Info
        time.sleep(1.2)
        grab("s07_object_info")
        d.ensure_focus(hwnd)
        d.key_tap("F9")
        time.sleep(0.3)

        # 8) Colony ship scene (let it launch/run a few seconds)
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, viz_density=69, show_gui=1, paused=0)
        load("scenarios/trailer_colony.json")
        set_layers(layer_life=1, layer_trails=1)
        time.sleep(0.4)
        grab("s05_colony_start")
        time.sleep(2.6)
        grab("s05_colony_run")
        time.sleep(2.5)
        grab("s05_colony_later")

        # 9) Climax wide (Life + Trails, HUD off)
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10, bloom=1, heat=1, viz_density=85, show_gui=0, paused=0)
        load("scenarios/trailer_life_evolved.json")
        set_layers(layer_life=1, layer_trails=1)
        time.sleep(1.0)
        grab("s08_climax")

        return 0
    finally:
        if proc is not None:
            d.stop(proc)
        restore_appdata()
        print("done", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
