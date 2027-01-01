"""Background preview: runs a scene in a 1280x720 window (own process, own port) and saves frames.

    python trailer/trailer1.4/preview.py <scene> <timestep> <t1,t2,...> [udp-at:t=CMD ...]
Times are seconds after unpausing. PrintWindow is used, so the window may stay behind other windows.
"""
import ctypes, sys, time
from pathlib import Path
from PIL import Image, ImageDraw
sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d

OUT = d.ROOT / "trailer" / "captures" / "preview"
g, u = ctypes.windll.gdi32, ctypes.windll.user32
for f in (u.GetDC, g.CreateCompatibleDC, g.CreateCompatibleBitmap, g.SelectObject):
    f.restype = ctypes.c_void_p


def snap(hwnd):
    r = d.wt.RECT(); u.GetClientRect(hwnd, ctypes.byref(r)); w, h = r.right, r.bottom
    dc = u.GetDC(ctypes.c_void_p(hwnd)); m = g.CreateCompatibleDC(ctypes.c_void_p(dc))
    b = g.CreateCompatibleBitmap(ctypes.c_void_p(dc), w, h); g.SelectObject(ctypes.c_void_p(m), ctypes.c_void_p(b))
    u.PrintWindow(ctypes.c_void_p(hwnd), ctypes.c_void_p(m), 3)
    buf = ctypes.create_string_buffer(w * h * 4)
    hdr = (ctypes.c_uint32 * 10)(40, w, (-h) & 0xFFFFFFFF, 1 | 32 << 16)
    g.GetDIBits(ctypes.c_void_p(m), ctypes.c_void_p(b), 0, h, buf, hdr, 0)
    g.DeleteObject(ctypes.c_void_p(b)); g.DeleteDC(ctypes.c_void_p(m)); u.ReleaseDC(ctypes.c_void_p(hwnd), ctypes.c_void_p(dc))
    return Image.frombuffer("RGB", (w, h), buf, "raw", "BGRX", 0, 1)


def run(port, hwnd, scene, ts, times, at=()):
    c = lambda s: d.cmd(s, port=port)
    c("SET paused 1"); c("RESET"); c("SEED 1618"); time.sleep(.2)
    print(scene, d.load_scenario(f"trailer/trailer1.4/scenes/{scene}.json", port)); c(f"SET timestep {ts}"); time.sleep(.3)
    todo = sorted([(t, None) for t in times] + list(at), key=lambda x: x[0])
    frames, t0 = [], time.time(); c("SET paused 0")
    for t, k in todo:
        time.sleep(max(0, t0 + t - time.time()))
        if k: print(" ", t, k, c(k))
        else:
            im = snap(hwnd); ImageDraw.Draw(im).text((8, 8), f"{t}s", fill=(255, 255, 255)); frames.append(im)
    print(" ", c("STATE"), "|", c("EVENTS")[:300].replace("\n", " / "))
    cols = 3; cw, ch = 640, 360; rows = -(-len(frames) // cols)
    s = Image.new("RGB", (cols * cw, rows * ch))
    for i, f in enumerate(frames): s.paste(f.resize((cw, ch), Image.Resampling.LANCZOS), (i % cols * cw, i // cols * ch))
    OUT.mkdir(parents=True, exist_ok=True); s.save(OUT / f"{scene}.png")


if __name__ == "__main__":
    import os
    port = int(os.environ.get("PREVIEW_PORT", 5733))
    p = d.launch(port, fullscreen=False, extra=["--windowed", "--width", "1280", "--height", "720"])
    try:
        h = d.get_game_hwnd(p.pid)
        for spec in sys.argv[1:]:
            scene, ts, times, *at = spec.split("|")
            run(port, h, scene, float(ts), [float(x) for x in times.split(",")],
                [(float(a.split("=", 1)[0]), a.split("=", 1)[1]) for a in at])
    finally:
        d.stop(p)
