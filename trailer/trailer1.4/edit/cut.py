"""Trailer edit: every cut sits on a beat of the track (constant 102 BPM).

    python edit/cut.py --preview   960x540, fast
    python edit/cut.py             1920x1080@60 -> captures/trailer/trailer_v3.mp4
Shots are placed in beats from the start of the song (4 beats = 1 bar = 2.353 s).
"""
import subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]; REPO = ROOT.parents[1]
RAW, OUT = ROOT / "captures" / "raw", ROOT / "captures" / "trailer"
PRE = "--preview" in sys.argv
W, H = (960, 540) if PRE else (1920, 1080)
K, FPS = W / 1920, 60
BEAT, ZERO = 0.588260, 0.0635                 # seconds per beat, first downbeat (measured on the drum attacks)
VIOLET = (157, 92, 255)
at = lambda beat: ZERO + beat * BEAT
bar = lambda b: 4 * b

# (start beat, take, retiming, header, options). Retiming: source second at the cut (real time from there),
# or a list of (beat within the shot, source second) keys. Every shot is already moving in its first frame.
# Header: (first line, second line); the longer key phrase is set large.
SAVE, LOADED, PANEL, RELEASE, DEATH = 1.767, 7.667, 8.133, 5.617, 21.683          # moments in the takes (source seconds)
SHOTS = [
    (0,        "triad_vectors", .30, ("You can now", "see the pull of gravity"), dict(fade_in=.5, title=(1, 9), head=(9.5, 16))),
    # highlights
    (bar(4),   "colony", 1.15, ("Civilizations have been reworked", "with colony ships and new visuals"), {}),
    (bar(12),  "insight", [(0, .45), (1, 1.083), (4, 2.95), (8, 5.70), (12, 5.70 + 4 * BEAT)], ("You can now", "inspect every world"), dict(pos=(1290, 760))),
    (bar(15),  "menu", [(0, 1.55), (4, 4.78), (8, 8.03), (12, 11.28), (14, 15.15), (16, 18.97), (20, 21.4)], ("You can now", "visualize gravity, heat and life"), dict(pos=(250, 790))),
    (bar(20),  "predict", RELEASE - 8 * BEAT, ("Trajectory prediction", "has been improved"), dict(pos=(120, 130), crop=(1440, 810, 252, 150))),
    (bar(24),  "ticker", PANEL - 12 * BEAT, ("You can now", "follow events as they happen"), dict(pos=(120, 130), crop=(1380, 776, 0, 304))),
    (bar(28),  "saves", [(0, SAVE - 2 * BEAT), (2, SAVE), (12, LOADED), (16, LOADED + 4 * BEAT)], ("You can now", "save and load your universe"), dict(crop=(1380, 776, 540, 304), keys=[(2, "F5"), (12, "F7")])),
    (bar(32),  "info", 1.60 - BEAT, ("Object Info", "has been improved"), dict(pos=(120, 130), crop=(1244, 700, 0, 308))),
    (bar(35),  "generate_s7", 4.283 - 4 * BEAT, ("System generation", "has been improved"), {}),
    # small tweaks
    (bar(38),  "sunflower", 8.58 - 8 * BEAT, ("Magnetars", "have been improved"), dict(calm=True)),
    (bar(40),  "landing", 2.90 - 2 * BEAT, ("You can now", "land on worlds again"), {}),
    # finale: the star swells and dies on the drop (recorded slowed down: played at 3x, then 2x)
    (bar(42),  "supernova", [(0, DEATH - 36 * BEAT), (12, DEATH)], None, {}),
    (bar(45),  "supernova", [(0, DEATH), (12, DEATH + 24 * BEAT)], None, dict(flash=bar(45))),
    (bar(48),  "v1/collapse", 23.78 - 16 * BEAT, None, {}),
    (bar(52),  "flower", 9.6, None, dict(title=(0, None), fade_out=2.2)),
]
# Bars of the song that are used, in order; the jumps (whole bars) happen just before a downbeat
MUSIC, SEAM = [(0, 38), (34, 48), (56, None)], .07
JOINS = [38, 52]                               # trailer bars where the song jumps
END = at(bar(52)) + 7.2

font = lambda s: ImageFont.truetype(str(REPO / "resources" / "sansation.ttf"), round(s * K))


def layer(draw):
    """RGBA text layer with a soft dark halo -> (premultiplied rgb, alpha)."""
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); draw(ImageDraw.Draw(im))
    a = im.getchannel("A").filter(ImageFilter.GaussianBlur(10 * K)).point(lambda v: min(150, v * 2))
    halo = Image.new("RGBA", (W, H), (0, 0, 0, 255)); halo.putalpha(a)
    arr = np.asarray(Image.alpha_composite(halo, im), np.float32)
    ys, xs = np.nonzero(arr[..., 3]); box = (slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1)); arr = arr[box]
    al = arr[..., 3:] / 255
    return box, arr[..., :3] * al, al


def header(text, pos):
    x, y = pos[0] * K, pos[1] * K
    def d(g):
        sizes = [42, 58] if text[0] == "You can now" else [58, 42]
        yy, x1 = y - 40 * K, x
        for t, z in zip(text, sizes):
            f = font(z); g.text((x, yy), t, font=f, fill=(245, 245, 245, 255) if z == 58 else (205, 205, 215, 255))
            x1 = max(x1, g.textbbox((x, yy), t, font=f)[2]); yy += (z * 1.22 + 4) * K
        g.rectangle((x, yy + 10 * K, x1, yy + 13 * K), fill=VIOLET + (255,))
    return layer(d)


def keycap(text):
    x, y, a = 120 * K, 660 * K, 92 * K
    def d(g):
        g.rounded_rectangle((x, y, x + a, y + a), radius=14 * K, outline=(245, 245, 245, 255), width=max(1, round(3 * K)), fill=(18, 18, 22, 230))
        g.text((x + a / 2, y + a / 2), text, font=font(40), fill=(245, 245, 245, 255), anchor="mm")
    return layer(d)


def title():
    x = 120 * K
    def d(g):
        for i, t in enumerate(("GRAVITY", "SIMULATOR")): g.text((x, (382 + 112 * i) * K), t, font=font(104), fill=(245, 245, 245, 255))
        x1 = g.textbbox((x, 0), "SIMULATOR", font=font(104))[2]
        g.rectangle((x, 628 * K, x1, 632 * K), fill=VIOLET + (255,)); g.text((x, 652 * K), "v1.4", font=font(50), fill=VIOLET + (255,))
    return layer(d)


def put(img, lay, op):
    if op > 0:
        box, rgb, al = lay; img[box] = img[box] * (1 - al * op) + rgb * op


ramp = lambda t, a, b: min(1., max(0., (t - a) / (b - a))) if b != a else float(t >= a)
smooth = lambda v: v * v * (3 - 2 * v)


class Reader:
    """Sequential frame access to a lossless take."""
    def __init__(s, take, t0, crop=None):
        s.i = max(0, round(t0 * FPS)) - 1; s.buf = None
        s.p = subprocess.Popen(["ffmpeg", "-v", "error", "-ss", f"{max(0, s.i + 1 - .5) / FPS:.4f}", "-i", str(RAW / f"{take}.mkv"),
                                "-vf", (f"crop={crop[0]}:{crop[1]}:{crop[2]}:{crop[3]}," if crop else "") + f"scale={W}:{H}:flags={'lanczos' if crop and not PRE else 'area'}", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], stdout=subprocess.PIPE, bufsize=W * H * 3)
    def get(s, i):
        while s.i < i:
            b = s.p.stdout.read(W * H * 3)
            if len(b) < W * H * 3: s.short = i - s.i; break
            s.buf = np.frombuffer(b, np.uint8).reshape(H, W, 3); s.i += 1
        return s.buf


def render(k, write):
    b0, take, rt, head, o = SHOTS[k]
    f0 = 0 if k == 0 else round(at(b0) * FPS); f1 = round((at(SHOTS[k + 1][0]) if k + 1 < len(SHOTS) else END) * FPS)
    keys = rt if isinstance(rt, list) else None
    start = f0 / FPS - at(b0)
    src = (lambda t: float(np.interp(t / BEAT, *zip(*keys)))) if keys else (lambda t: rt + t)
    if k == 0: src = lambda t: rt + t + at(0)
    r = Reader(take, src(start), o.get("crop")); lay = header(head, o.get("pos", (120, 870))) if head else None
    caps = [(b, keycap(t)) for b, t in o.get("keys", ())]
    ttl = title() if "title" in o else None; peak = None; glow = None; short = 0
    fl = round(at(o["flash"]) * FPS) if "flash" in o else None
    for f in range(f0, f1):
        t = f / FPS - at(b0); i = round(src(t) * FPS)
        img = r.get(i).astype(np.float32)
        if "calm" in o and not (fl is not None and fl <= f <= fl + 2):   # explosions light the whole sky for 1-2 frames; smooth that flicker
            level = float(np.median(img[::8, ::8])); glow = level if glow is None else glow + (level - glow) * .06
            glow = min(glow, 12); img = np.clip(img + glow - level, 0, 255)
        if getattr(r, "short", 0): short += 1
        if fl is not None and f >= fl:                     # let the game's 1-2 frame flash ring out instead of blinking
            if f <= fl + 2: peak = img * .92 if peak is None else np.maximum(peak, img * .92)
            g = 1 - (f - fl) / 20
            if g > 0: img = 255 - (255 - (peak if f == fl else img)) * (255 - peak * (g ** 2 if f > fl else 0)) / 255
        T = f / FPS
        if lay:
            a, z = (at(b0 + b) for b in o["head"]) if "head" in o else (at(b0) + .10, f1 / FPS)
            put(img, lay, smooth(ramp(T, a, a + .25) * (1 - ramp(T, z - .35, z - .08))))
        for b, cap in caps: put(img, cap, smooth(ramp(t, b * BEAT - .02, b * BEAT + .06) * (1 - ramp(t, (b + 3) * BEAT, (b + 3.6) * BEAT))))
        if ttl:
            a, z = o["title"]; put(img, ttl, smooth(ramp(T, at(b0 + a), at(b0 + a) + (.4 if k == 0 else .12)) * (1 if z is None else 1 - ramp(T, at(b0 + z) - .4, at(b0 + z)))))
        if "fade_in" in o: img = img * smooth(ramp(T, 0, o["fade_in"]))
        if "fade_out" in o: img = img * (1 - smooth(ramp(T, END - o["fade_out"], END - .1)))
        write(np.clip(img + .5, 0, 255).astype(np.uint8).tobytes())
    r.p.kill()
    print(f"{take:18s} bar {b0/4:5.1f}  {f0/FPS:7.3f}-{f1/FPS:7.3f}s  source {src(start):6.2f}-{src((f1-1)/FPS-at(b0)):6.2f}" + (f"  !! {short} frames past end of take" if short else ""), flush=True)


def part(ks, path):
    enc = subprocess.Popen(["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
        "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv",
        "-c:v", "libx264", "-preset", "veryfast" if PRE else "medium", "-crf", "22" if PRE else "15", "-threads", "5", str(path)], stdin=subprocess.PIPE)
    for k in ks: render(k, enc.stdin.write)
    enc.stdin.close(); assert enc.wait() == 0


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True); tag = "preview" if PRE else "v3"
    groups = [[0, 1, 2, 3], [4, 5, 6, 7, 8, 9], list(range(10, len(SHOTS)))]
    if "--part" in sys.argv:
        g = int(sys.argv[sys.argv.index("--part") + 1]); part(groups[g], OUT / f"_{tag}{g}.mp4"); sys.exit()
    ps = [subprocess.Popen([sys.executable, __file__, "--part", str(g)] + (["--preview"] if PRE else [])) for g in range(3)]
    assert all([p.wait() == 0 for p in ps])
    lst = OUT / "_list.txt"; lst.write_text("".join(f"file '_{tag}{g}.mp4'\n" for g in range(3)))
    x, fc = .012, ""
    for n, (a, b) in enumerate(MUSIC):
        t0 = at(bar(a)) - SEAM if n else 0; t1 = at(bar(b)) - SEAM + x if b else t0 + 12
        fc += f"[1:a]atrim={t0}:{t1},asetpts=PTS-STARTPTS[p{n}];"
    fc += f"[p0][p1]acrossfade=d={x}:c1=qsin:c2=qsin[q];[q][p2]acrossfade=d={x}:c1=qsin:c2=qsin,volume=-2.6dB,afade=t=out:st={END - 1.5}:d=1.5[m]"
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-i", str(lst), "-i", str(ROOT / "bensound-keepitreal.mp3"), "-filter_complex", fc,
        "-map", "0:v", "-map", "[m]", "-c:v", "copy", "-c:a", "aac", "-b:a", "320k", "-t", f"{END:.4f}", "-movflags", "+faststart", str(OUT / f"trailer_{tag}.mp4")], check=True)
    for g in range(3): (OUT / f"_{tag}{g}.mp4").unlink()
    lst.unlink(); print("wrote", OUT / f"trailer_{tag}.mp4")
