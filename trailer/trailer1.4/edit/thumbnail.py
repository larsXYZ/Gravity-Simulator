"""YouTube thumbnail (1280x720) from the opening shot: python edit/thumbnail.py [source second]"""
import subprocess, sys
from pathlib import Path
import cv2, numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
ROOT = Path(__file__).resolve().parents[1]; RAW = ROOT / "captures" / "raw" / "triad_vectors.mkv"; OUT = ROOT / "captures" / "thumbnail"
FONT = str(ROOT.parents[1] / "resources" / "sansation.ttf"); VIOLET = (157, 92, 255); S = 2; W, H = 1280 * S, 720 * S


def grab(t):
    p = subprocess.run(["ffmpeg", "-v", "error", "-ss", f"{t}", "-i", str(RAW), "-frames:v", "1", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], capture_output=True).stdout
    return np.frombuffer(p, np.uint8).reshape(1080, 1920, 3)


def best_time():
    """Moment when the leftmost star is furthest right, leaving the most room for the title."""
    p = subprocess.run(["ffmpeg", "-v", "error", "-i", str(RAW), "-vf", "fps=20,scale=480:270", "-pix_fmt", "gray", "-f", "rawvideo", "-"], capture_output=True).stdout
    f = np.frombuffer(p, np.uint8).reshape(-1, 270, 480)
    left = [np.nonzero((x > 250).sum(0) > 4)[0].min() for x in f[10:]]
    return (10 + int(np.argmax(left))) / 20


def make(t, name):
    im = Image.fromarray(grab(t)).crop((0, 36, 1790, 1043)).resize((W, H), Image.Resampling.LANCZOS)
    a = np.asarray(im).astype(np.float32) / 255
    stars = np.clip((a.min(2, keepdims=True) - .80) / .17, 0, 1)
    grey = a.mean(2, keepdims=True); a = np.clip(grey + (a - grey) * 1.5, 0, 1) ** .78
    # soft wash of the field's own colours, so they survive at small sizes where the arrows blur away
    small = cv2.resize(a, (64, 36), interpolation=cv2.INTER_AREA); g = small.mean(2, keepdims=True); wash = np.clip(g + (small - g) * 3.0, 0, 1)
    wash = cv2.GaussianBlur(cv2.resize(wash.astype(np.float32), (W, H), interpolation=cv2.INTER_CUBIC), (0, 0), 40 * S); a = 1 - (1 - a) * (1 - np.clip(wash, 0, 1) * .42)
    x = np.linspace(0, 1, W)[None, :, None]; a = a * (1 - .5 * np.clip((.46 - x) / .46, 0, 1) ** .8)  # calmer behind the title
    a = a * (1 - stars) + stars                                                                      # stars stay pure white
    im = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).convert("RGBA")
    txt = Image.new("RGBA", (W, H)); g = ImageDraw.Draw(txt); X = 52 * S; stroke = 3 * S
    f = lambda s: ImageFont.truetype(FONT, s * S)
    for i, w in enumerate(("GRAVITY", "SIMULATOR")): g.text((X, (170 + 112 * i) * S), w, font=f(108), fill="white", stroke_width=stroke, stroke_fill="white")
    x1 = g.textbbox((X, 0), "SIMULATOR", font=f(108), stroke_width=stroke)[2]
    g.rectangle((X, 424 * S, x1, 432 * S), fill=VIOLET)
    y = 462 * S; g.rounded_rectangle((X, y, X + 190 * S, y + 92 * S), radius=16 * S, fill=VIOLET); g.text((X + 95 * S, y + 46 * S), "v1.4", font=f(66), fill="white", anchor="mm", stroke_width=2 * S, stroke_fill="white")
    al = txt.getchannel("A"); sh = Image.new("RGBA", (W, H), (0, 0, 0, 0)); sh.putalpha(al.filter(ImageFilter.GaussianBlur(14 * S)).point(lambda v: min(215, int(v * 1.7))))
    out = Image.alpha_composite(Image.alpha_composite(im, sh), txt).convert("RGB").resize((1280, 720), Image.Resampling.LANCZOS)
    out.save(OUT / f"{name}.png"); out.save(OUT / f"{name}.jpg", quality=93, subsampling=0); return out


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True); t = float(sys.argv[1]) if len(sys.argv) > 1 else best_time(); print("source second", t)
    make(t, "thumbnail"); print({p.name: f"{p.stat().st_size / 1e6:.2f} MB" for p in OUT.glob("thumbnail.*")})
