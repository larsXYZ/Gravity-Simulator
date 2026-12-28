from __future__ import annotations
import shutil, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d

OUT = d.ROOT / "trailer" / "captures" / "storyboard"
OUT.mkdir(parents=True, exist_ok=True)
BACKUP = d.ROOT / "trailer" / ".backup" / "storyboard"
BACKUP.mkdir(parents=True, exist_ok=True)
PORT = 5704
CREATE_NO_WINDOW = 0x08000000
APPDATA_DIR = Path.home() / "AppData" / "Roaming" / "Gravity-Simulator"
APPDATA_FILES = ["options.json", "settings.txt", "savestate.json"]


def backup():
    for n in APPDATA_FILES:
        p = APPDATA_DIR / n
        if p.exists(): shutil.copy2(p, BACKUP / (n + ".genfix"))


def restore():
    for n in APPDATA_FILES:
        b = BACKUP / (n + ".genfix")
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
        d.cmd("LOAD " + str(d.ROOT / "scenarios" / "trailer_binary.json").replace("\\", "/"), port=PORT)
        time.sleep(0.2)
        d.cmd("RESET", port=PORT)
        time.sleep(0.3)
        d.cmd("SEED 7", port=PORT)
        d.cmd("SET timestep 10", port=PORT)
        d.ensure_focus(hwnd)
        d.key_tap("H")
        time.sleep(0.25)
        x1, y1, x2, y2 = 960.0, 540.0, 1460.0, 540.0
        d.ensure_focus(hwnd)
        d.move_to(x1, y1, steps=8)
        time.sleep(0.1)
        d.mouse_down("left")
        steps = 28
        for i in range(1, steps + 1):
            t = i / steps
            ax, ay = d._abs(x1 + (x2 - x1) * t, y1 + (y2 - y1) * t)
            d._send(d._mouse_input(ax, ay, 0, d.MOUSEEVENTF_MOVE | d.MOUSEEVENTF_ABSOLUTE))
            time.sleep(0.9 / steps)
        time.sleep(0.8)
        grab("r2_generate_preview")
        d.mouse_up("left")
        time.sleep(0.7)
        time.sleep(0.6)
        grab("r2_generate_system")
        return 0
    finally:
        if proc is not None:
            d.stop(proc)
        restore()
        print("done", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
