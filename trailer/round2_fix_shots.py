"""Retake moon-orbit with a warm-coloured host gas giant, and HUD-free Generate System stills."""
from __future__ import annotations
import shutil, subprocess, sys, time
from pathlib import Path
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

OUT = d.ROOT / "trailer" / "captures" / "storyboard"
OUT.mkdir(parents=True, exist_ok=True)
TMP = OUT / "_tmp_grab.png"
BACKUP = d.ROOT / "trailer" / ".backup" / "storyboard"
BACKUP.mkdir(parents=True, exist_ok=True)
PORT = 5703
CREATE_NO_WINDOW = 0x08000000
APPDATA_DIR = Path.home() / "AppData" / "Roaming" / "Gravity-Simulator"
APPDATA_FILES = ["options.json", "settings.txt", "savestate.json"]


def backup_appdata():
    for name in APPDATA_FILES:
        src = APPDATA_DIR / name
        if src.exists():
            shutil.copy2(src, BACKUP / (name + ".r2fix"))


def restore_appdata():
    for name in APPDATA_FILES:
        bak = BACKUP / (name + ".r2fix")
        dst = APPDATA_DIR / name
        if bak.exists():
            shutil.copy2(bak, dst)


def grab(name: str):
    out = OUT / f"{name}.png"
    cmd = [d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
           "-f", "lavfi", "-i", "ddagrab=framerate=60:draw_mouse=0:output_idx=0",
           "-vf", "hwdownload,format=bgra", "-frames:v", "1", str(out)]
    subprocess.run(cmd, creationflags=CREATE_NO_WINDOW, timeout=20, check=True)
    return out


def grab_color():
    cmd = [d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
           "-f", "lavfi", "-i", "ddagrab=framerate=60:draw_mouse=0:output_idx=0",
           "-vf", "hwdownload,format=bgra", "-frames:v", "1", str(TMP)]
    subprocess.run(cmd, creationflags=CREATE_NO_WINDOW, timeout=20, check=True)
    im = Image.open(TMP).convert("RGB")
    # sample around Jove centre on screen (camera cx=15,w=340 -> x~755, y=540)
    pts = [im.getpixel((x, y)) for x in range(740, 780, 8) for y in range(525, 555, 8)]
    # pick brightest sample (host disc is bright, background black)
    return max(pts, key=lambda c: c[0] + c[1] + c[2])


def sfx(**kw):
    for k, v in kw.items():
        d.cmd(f"SET {k} {v}", port=PORT)


def set_layers(**on):
    for k in ("layer_gravity", "layer_temperature", "layer_gravity_vectors",
              "layer_life", "layer_trails", "layer_habitability"):
        sfx(**{k: int(on.get(k, 0))})


def main():
    backup_appdata()
    proc = None
    try:
        proc = d.launch(port=PORT, fullscreen=True, width=1920, height=1080)
        hwnd = d.get_game_hwnd(proc.pid)
        d.ensure_focus(hwnd)
        time.sleep(0.5)
        d.cmd("SET paused 0", port=PORT)
        d.cmd("SET timestep 10", port=PORT)

        # Find a seed giving a warm-coloured gas giant (random atmoColor at load)
        chosen = None
        for seed in [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 42, 99]:
            d.cmd("RESET", port=PORT)
            d.cmd(f"SEED {seed}", port=PORT)
            d.load_scenario("scenarios/trailer_moon_landing.json", port=PORT)
            time.sleep(0.28)
            c = grab_color()
            print("seed", seed, "host rgb", c, flush=True)
            if c[0] > c[1] + 15 and c[1] > c[2] + 10:
                chosen = seed
                break
        if chosen is None:
            chosen = 1
        print("chosen seed", chosen, flush=True)
        d.cmd("RESET", port=PORT)
        d.cmd(f"SEED {chosen}", port=PORT)
        d.load_scenario("scenarios/trailer_moon_landing.json", port=PORT)
        time.sleep(0.25)
        d.ensure_focus(hwnd)
        d.key_tap("S")
        time.sleep(0.22)
        d.ensure_focus(hwnd)
        d.key_tap("F1")  # hide GUI
        time.sleep(0.1)
        moon = d.get_object(1, port=PORT)
        sx = 960.0 + (moon["x"] - 15.0) / 340.0 * 1920.0
        sy = 540.0 + moon["y"] / 191.25 * 1080.0
        print("moon", moon, "screen", round(sx, 1), round(sy, 1), flush=True)
        d.ensure_focus(hwnd)
        d.click(sx - 9, sy)
        time.sleep(0.35)
        for i, wait in enumerate([0.35, 1.1, 1.1, 1.1]):
            time.sleep(wait)
            grab(f"r2_moon_orbit_{i+1}")

        # Generate System, HUD stays hidden (show_gui currently 0 from F1)
        d.cmd("RESET", port=PORT)
        time.sleep(0.35)
        d.cmd("SEED 7", port=PORT)
        d.cmd("SET timestep 10", port=PORT)
        set_layers()
        d.ensure_focus(hwnd)
        d.key_tap("H")
        time.sleep(0.25)
        # make sure HUD is hidden without toggling it on
        # (config.show_gui is already 0 after F1 above; verify by taking preview)
        x1, y1, x2, y2 = 660.0, 560.0, 1260.0, 560.0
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
        time.sleep(1.0)
        d.ensure_focus(hwnd)
        d.wheel(-2, 660, 560, steps=2, dt=0.5)
        time.sleep(0.5)
        grab("r2_generate_system")
        return 0
    finally:
        if TMP.exists():
            try:
                TMP.unlink()
            except Exception:
                pass
        if proc is not None:
            d.stop(proc)
        restore_appdata()
        print("done", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
