"""Quick extra stills for the storyboard review: cold open + moon landing."""
from __future__ import annotations

import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

OUT = d.ROOT / "trailer" / "captures" / "storyboard"
OUT.mkdir(parents=True, exist_ok=True)
PORT = 5701
CREATE_NO_WINDOW = 0x08000000


def grab(name: str):
    out = OUT / f"{name}.png"
    cmd = [
        d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
        "-f", "lavfi", "-i", "ddagrab=framerate=60:draw_mouse=0:output_idx=0",
        "-vf", "hwdownload,format=bgra", "-frames:v", "1", str(out),
    ]
    subprocess.run(cmd, creationflags=CREATE_NO_WINDOW, timeout=20, check=True)
    print("grab", name, out.stat().st_size, flush=True)


def main():
    proc = None
    try:
        proc = d.launch(port=PORT, fullscreen=True, width=1920, height=1080)
        hwnd = d.get_game_hwnd(proc.pid)
        d.ensure_focus(hwnd)
        time.sleep(0.5)

        # Cold open: habitable world centred, Temperature + Life layers, HUD off via scenario config
        d.cmd("SET paused 0", port=PORT)
        d.cmd("SET timestep 10", port=PORT)
        d.load_scenario("scenarios/trailer_cold_open.json", port=PORT)
        time.sleep(0.9)
        grab("s01_living_world")

        # Moon landing: Jove gas giant (right) + moon Luna (left-centre) with larger moon
        d.cmd("SET paused 0", port=PORT)
        d.cmd("SET timestep 1", port=PORT)
        d.load_scenario("scenarios/trailer_moon_landing.json", port=PORT)
        time.sleep(0.4)
        d.ensure_focus(hwnd)
        d.key_tap("S")
        time.sleep(0.35)
        d.ensure_focus(hwnd)
        # camera cx=35,w=360 -> Luna (0,0) at screen x=773; click left side inside radius
        d.click(753, 540)
        time.sleep(0.5)
        d.cmd("SET paused 1", port=PORT)
        time.sleep(0.15)
        grab("s02_moon_landing_hud")
        d.ensure_focus(hwnd)
        d.key_tap("F1")
        time.sleep(0.2)
        grab("s02_moon_landing")
        return 0
    finally:
        if proc is not None:
            d.stop(proc)
        print("done", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
