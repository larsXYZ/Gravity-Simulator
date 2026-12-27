"""Round-2 storyboard stills: black-hole disruption, moving-moon landing, binary layers, resonance trails, HUD-free generate."""
from __future__ import annotations
import shutil, subprocess, sys, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

OUT = d.ROOT / "trailer" / "captures" / "storyboard"
OUT.mkdir(parents=True, exist_ok=True)
BACKUP = d.ROOT / "trailer" / ".backup" / "storyboard"
BACKUP.mkdir(parents=True, exist_ok=True)
PORT = 5702
CREATE_NO_WINDOW = 0x08000000
APPDATA_DIR = Path.home() / "AppData" / "Roaming" / "Gravity-Simulator"
APPDATA_FILES = ["options.json", "settings.txt", "savestate.json"]


def backup_appdata():
    for name in APPDATA_FILES:
        src = APPDATA_DIR / name
        if src.exists():
            shutil.copy2(src, BACKUP / (name + ".r2"))


def restore_appdata():
    for name in APPDATA_FILES:
        bak = BACKUP / (name + ".r2")
        dst = APPDATA_DIR / name
        if bak.exists():
            shutil.copy2(bak, dst)


def grab(name: str):
    out = OUT / f"{name}.png"
    cmd = [d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
           "-f", "lavfi", "-i", "ddagrab=framerate=60:draw_mouse=0:output_idx=0",
           "-vf", "hwdownload,format=bgra", "-frames:v", "1", str(out)]
    subprocess.run(cmd, creationflags=CREATE_NO_WINDOW, timeout=20, check=True)
    print("grab", name, out.stat().st_size, flush=True)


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


def main():
    backup_appdata()
    proc = None
    try:
        proc = d.launch(port=PORT, fullscreen=True, width=1920, height=1080)
        hwnd = d.get_game_hwnd(proc.pid)
        d.ensure_focus(hwnd)
        time.sleep(0.5)

        # --- Binary stars: Gravity Potential / Temperature / Gravity Vectors ---
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10)
        load("scenarios/trailer_binary.json")
        for key, name in [("layer_gravity", "r2_binary_gravity"),
                          ("layer_temperature", "r2_binary_temperature"),
                          ("layer_gravity_vectors", "r2_binary_gravity_vectors")]:
            set_layers(**{key: 1})
            time.sleep(0.55)
            grab(name)
        set_layers()

        # --- Black hole tearing apart star + inner debris ---
        d.cmd("SET paused 1", port=PORT)
        load("scenarios/trailer_blackhole_action.json")
        set_layers()
        d.cmd("SET paused 0", port=PORT)
        for i, dt in enumerate([0.25, 0.35, 0.35, 0.35, 0.35, 0.4, 0.4, 0.5]):
            time.sleep(dt)
            grab(f"r2_bh_{i+1:02d}")
        d.cmd("SET paused 1", port=PORT)

        # --- Ship landing on moving moon orbiting Jove ---
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10)
        d.cmd("LOAD " + str(d.ROOT / "scenarios" / "trailer_moon_landing.json").replace("\\", "/"), port=PORT)
        time.sleep(0.3)
        d.ensure_focus(hwnd)
        d.key_tap("S")
        time.sleep(0.25)
        d.ensure_focus(hwnd)
        d.key_tap("F1")  # hide GUI (tool stays selected)
        time.sleep(0.12)
        moon = d.get_object(1, port=PORT)
        print("moon before click", moon, flush=True)
        # camera cx=15, cy=0, w=340, h=191.25 at 1920x1080
        sx = 960.0 + (moon["x"] - 15.0) / 340.0 * 1920.0
        sy = 540.0 + (moon["y"] - 0.0) / 191.25 * 1080.0
        print("moon screen", sx, sy, flush=True)
        d.ensure_focus(hwnd)
        d.click(sx - 10, sy)
        time.sleep(0.45)
        grab("r2_moon_orbit_1")
        time.sleep(1.1)
        grab("r2_moon_orbit_2")
        time.sleep(1.1)
        grab("r2_moon_orbit_3")
        time.sleep(1.1)
        grab("r2_moon_orbit_4")

        # --- Resonance trails (timestep 50, long trails) ---
        d.cmd("SET paused 0", port=PORT)
        d.cmd("SET timestep 50", port=PORT)
        load("scenarios/trailer_resonance.json")
        set_layers(layer_trails=1)
        time.sleep(0.4)
        for i, wait in enumerate([2.0, 2.0, 2.0, 2.0, 2.0]):
            time.sleep(wait)
            grab(f"r2_resonance_{i+1:02d}")
        d.cmd("SET timestep 10", port=PORT)

        # --- Collision debris variant ---
        d.cmd("SET paused 1", port=PORT)
        load("scenarios/trailer_collision.json")
        set_layers()
        d.cmd("STEP 100", port=PORT)
        d.cmd("SET paused 0", port=PORT)
        time.sleep(0.35)
        d.cmd("SET paused 1", port=PORT)
        time.sleep(0.1)
        grab("r2_collision_debris")

        # --- Generate System HUD-off preview/release (seed 7, radius 600) ---
        d.cmd("SET paused 0", port=PORT)
        sfx(timestep=10)
        d.cmd("RESET", port=PORT)
        time.sleep(0.4)
        d.cmd("SEED 7", port=PORT)
        set_layers()
        d.ensure_focus(hwnd)
        d.key_tap("H")
        time.sleep(0.3)
        d.ensure_focus(hwnd)
        d.key_tap("F1")  # hide GUI; preview labels still drawn
        time.sleep(0.15)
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
        time.sleep(0.85)
        grab("r2_generate_preview")
        d.mouse_up("left")
        time.sleep(1.0)
        grab("r2_generate_system")
        time.sleep(0.4)
        return 0
    finally:
        if proc is not None:
            d.stop(proc)
        restore_appdata()
        print("done", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
