from __future__ import annotations
import shutil, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d

OUT = d.ROOT / "trailer" / "captures" / "storyboard"
OUT.mkdir(parents=True, exist_ok=True)
BACKUP = d.ROOT / "trailer" / ".backup" / "storyboard"
BACKUP.mkdir(parents=True, exist_ok=True)
PORT = 5705
CREATE_NO_WINDOW = 0x08000000
APPDATA_DIR = Path.home() / "AppData" / "Roaming" / "Gravity-Simulator"
APPDATA_FILES = ["options.json", "settings.txt", "savestate.json"]


def backup():
    for n in APPDATA_FILES:
        p = APPDATA_DIR / n
        if p.exists(): shutil.copy2(p, BACKUP / (n + ".misc"))


def restore():
    for n in APPDATA_FILES:
        b = BACKUP / (n + ".misc")
        if b.exists(): shutil.copy2(b, APPDATA_DIR / n)


def grab(name):
    out = OUT / f"{name}.png"
    cmd = [d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
           "-f", "lavfi", "-i", "ddagrab=framerate=60:draw_mouse=0:output_idx=0",
           "-vf", "hwdownload,format=bgra", "-frames:v", "1", str(out)]
    subprocess.run(cmd, creationflags=CREATE_NO_WINDOW, timeout=20, check=True)


def main():
    backup()
    proc = None
    try:
        proc = d.launch(port=PORT, fullscreen=True, width=1920, height=1080)
        hwnd = d.get_game_hwnd(proc.pid)
        d.ensure_focus(hwnd)
        time.sleep(0.5)
        d.cmd("SET paused 0", port=PORT)
        d.cmd("SET timestep 10", port=PORT)
        d.load_scenario("scenarios/trailer_hero_clean.json", port=PORT)
        time.sleep(0.8)
        grab("r2_generated_system_wide")
        d.load_scenario("scenarios/trailer_colony_clean.json", port=PORT)
        time.sleep(0.4)
        grab("r2_colony_clean_1")
        time.sleep(2.2)
        grab("r2_colony_clean_2")
        time.sleep(2.5)
        grab("r2_colony_clean_3")
        return 0
    finally:
        if proc is not None:
            d.stop(proc)
        restore()
        print("done", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
