"""YouTube thumbnails (1280x720) in the layout of 1.4, from takes without text: python trailer/trailer1.5/edit/thumbnail.py"""
import subprocess
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont
ROOT = Path(__file__).resolve().parents[1]; CAP = ROOT / "captures"; OUT = CAP / "thumbnail"
FONT = str(ROOT.parents[1] / "resources" / "sansation.ttf"); GREEN = (64, 214, 120); S = 2; W, H = 1280 * S, 720 * S


def take(name):
    return max((p for p in CAP.rglob(f"*{name}*") if p.suffix in (".mkv", ".mp4", ".avi") and p.stat().st_size > 1e6 and "quick" not in p.parts), key=lambda p: p.stat().st_mtime)


def grab(name, back):
    """The picture so many seconds before the end of a take."""
    p = subprocess.run(["ffmpeg", "-v", "error", "-sseof", f"-{back}", "-i", str(take(name)), "-frames:v", "1", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], capture_output=True).stdout
    return Image.fromarray(np.frombuffer(p[:1920 * 1080 * 3], np.uint8).reshape(1080, 1920, 3))


def make(name, source, back, crop, glow=.35):
    """crop: left, top, width in the picture of the take; may reach outside (black)."""
    x, y, w = crop; im = grab(source, back).crop((x, y, x + w, y + w * 9 // 16)).resize((W, H), Image.Resampling.LANCZOS)
    im = ImageEnhance.Color(im).enhance(1.25); a = np.asarray(im).astype(np.float32) / 255
    soft = np.asarray(im.filter(ImageFilter.GaussianBlur(28 * S))).astype(np.float32) / 255; a = (1 - (1 - a) * (1 - glow * soft)) ** .9
    im = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).convert("RGBA")
    txt = Image.new("RGBA", (W, H)); g = ImageDraw.Draw(txt); X = 52 * S; stroke = 3 * S; f = lambda s: ImageFont.truetype(FONT, s * S)
    for i, word in enumerate(("GRAVITY", "SIMULATOR")): g.text((X, (170 + 112 * i) * S), word, font=f(108), fill="white", stroke_width=stroke, stroke_fill="white")
    x1 = g.textbbox((X, 0), "SIMULATOR", font=f(108), stroke_width=stroke)[2]; g.rectangle((X, 424 * S, x1, 432 * S), fill=GREEN)
    y = 462 * S; g.rounded_rectangle((X, y, X + 190 * S, y + 92 * S), radius=16 * S, fill=GREEN); g.text((X + 95 * S, y + 46 * S), "v1.5", font=f(66), fill="white", anchor="mm", stroke_width=2 * S, stroke_fill="white")
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0)); sh.putalpha(txt.getchannel("A").filter(ImageFilter.GaussianBlur(14 * S)).point(lambda v: min(215, int(v * 1.7))))
    out = Image.alpha_composite(Image.alpha_composite(im, sh), txt).convert("RGB").resize((1280, 720), Image.Resampling.LANCZOS)
    OUT.mkdir(parents=True, exist_ok=True); out.save(OUT / f"{name}.png"); out.save(OUT / f"{name}.jpg", quality=93, subsampling=0); return out


if __name__ == "__main__":
    shots = [make("A_world", "shot01_F2", 1.0, (-60, 73, 1750)), make("B_spiral", "shot16_P", 1.0, (-560, 40, 1750)), make("C_torn", "shot09_K3", 7.2, (-110, 60, 1650))]
    sheet = Image.new("RGB", (1280, 1080 // 3 * 2)); [sheet.paste(s.resize((640, 360)), ((i % 2) * 640, (i // 2) * 360)) for i, s in enumerate(shots)]; sheet.save(OUT / "all.png")
