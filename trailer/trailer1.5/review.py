"""Looks at finished takes.

    python trailer/trailer1.5/review.py                    small H.264 versions (under 8 MB, with the mouse drawn) of all newest takes
    python trailer/trailer1.5/review.py shot01_take1 ...   of these
    python trailer/trailer1.5/review.py --same A B         whether two takes are the same, picture for picture
Also prints jumps (a picture that differs from the last far more than its neighbours do) and stills (no change at all).
"""
import sys
from recorder import *
from PIL import Image, ImageDraw

RAW15, OUT = CAP / "raw", CAP / "review"


def pictures(clip, w, h, fmt):
    p = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-i", str(clip), "-vf", f"scale={w}:{h}", "-f", "rawvideo", "-pix_fmt", fmt, "-"], stdout=subprocess.PIPE, creationflags=NO_WINDOW); n = w * h * (1 if fmt == "gray" else 3)
    while len(b := p.stdout.read(n)) == n: yield np.frombuffer(b, np.uint8).reshape((h, w) if fmt == "gray" else (h, w, 3))
    p.stdout.close(); p.wait()


def check(clip):
    last, d = None, []
    for a in pictures(clip, 960, 540, "gray"):
        a = a.astype(np.int16)
        if last is not None: d.append(float(np.abs(a - last).mean()))
        last = a
    jumps = [(round((i + 1) / FPS, 2), round(d[i], 2)) for i in range(1, len(d) - 1) if d[i] > .25 and d[i] > 3 * max(d[i - 1], d[i + 1], .02)]
    return f"jumps {jumps}, stills {sum(x == 0 for x in d)}, change per picture {min(d):.3f} to {max(d):.2f}"


def arrow(size=4):
    """A mouse pointer, twice as large as on a desktop."""
    k = 8; im = Image.new("RGBA", (13 * k, 20 * k), (0, 0, 0, 0)); p = [(1, 1), (1, 16), (4.6, 12.8), (7, 18.4), (9.4, 17.3), (7, 12), (11.8, 11.6)]
    ImageDraw.Draw(im).polygon([(x * k, y * k) for x, y in p], fill=(255, 255, 255, 255)); ImageDraw.Draw(im).line([(x * k, y * k) for x, y in p + p[:2]], fill=(0, 0, 0, 255), width=k, joint="curve"); return im.resize((13 * 2, 20 * 2), Image.Resampling.LANCZOS)


def small_version(clip):
    out = OUT / f"{clip.stem}.mp4"; out.parent.mkdir(parents=True, exist_ok=True); rows = json.loads(clip.with_suffix(".frames.json").read_text())["frames"]; mouse = any(r["mouse"] for r in rows); hand = arrow()
    def run(rate):
        cmd = ["ffmpeg", "-y", "-loglevel", "error"] + (["-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "1920x1080", "-r", str(FPS), "-i", "-"] if mouse else ["-i", str(clip)])
        cmd += ["-c:v", "libx264", "-preset", "medium", "-threads", "6"] + rate + ["-vf", "scale=out_color_matrix=bt709:out_range=tv", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_range", "tv", "-movflags", "+faststart", str(out)]
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE, creationflags=NO_WINDOW)
        if mouse:
            for a, r in zip(pictures(clip, 1920, 1080, "rgb24"), rows):
                if r["mouse"]: im = Image.fromarray(a); im.paste(hand, tuple(round(c) - 2 for c in r["mouse"]), hand); a = np.asarray(im)
                p.stdin.write(a.tobytes())
        p.stdin.close()
        if p.wait(): raise RuntimeError(out)
    run(["-crf", "18"])
    if out.stat().st_size > 7.8e6: b = 6e6 * 8 / (len(rows) / FPS); run(["-b:v", f"{b:.0f}", "-maxrate", f"{1.1 * b:.0f}", "-bufsize", f"{b:.0f}"])
    return out


def same(a, b):
    n = worst = 0; differing = 0
    for p, q in zip(pictures(a, 1920, 1080, "rgb24"), pictures(b, 1920, 1080, "rgb24")):
        d = int(np.abs(p.astype(np.int16) - q).max()); n += 1; differing += d > 0; worst = max(worst, d)
    return f"{a.stem} / {b.stem}: {n} pictures, {differing} differ, largest difference {worst} of 255"


if __name__ == "__main__":
    names = [a for a in sys.argv[1:] if not a.startswith("--")]
    if "--same" in sys.argv: print(same(*(RAW15 / f"{n}.mkv" for n in names)))
    else:
        if not names:
            newest = {}
            for p in RAW15.glob("*.mkv"): s, n = p.stem.rsplit("_take", 1); newest[s] = max(newest.get(s, 0), int(n))
            names = [f"{s}_take{n}" for s, n in sorted(newest.items())]
        for n in names:
            o = small_version(RAW15 / f"{n}.mkv"); print(f"{n}: {o.stat().st_size / 1e6:.1f} MB, {check(RAW15 / f'{n}.mkv')}", flush=True)
