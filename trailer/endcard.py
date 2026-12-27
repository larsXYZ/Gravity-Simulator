"""Render minimal v1.4 end card + title-card overlay assets into trailer/captures/broll/endcard/.

Round-2 minimal rules: dark #141414, logo, underlined " GRAVITY SIMULATOR ", violet #A05AFF "v1.4" only.
No links, QR codes, dates or extra text.

Outputs:
  endcard_minimal_1920x1080.png      static full-HD end card
  endcard_minimal_1920x1080.mp4      6 s 60 fps H.264 yuv420p with gentle fade in/out
  title_overlay_1920x1080.png        transparent RGBA title overlay (white wordmark + violet underline + violet v1.4)
  titlecard_mockup_1920x1080.png     overlay composited over a clean black-hole disruption frame (edit mockup)
"""
from __future__ import annotations

import subprocess
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "trailer" / "captures" / "broll" / "endcard"
LOGO = ROOT / "resources" / "logo" / "logo.png"
FONT = ROOT / "resources" / "sansation.ttf"
BG = (0x14, 0x14, 0x14)
WHITE = (0xF2, 0xF2, 0xF2)
VIOLET = (0xA0, 0x5A, 0xFF)
W, H = 1920, 1080
FFMPEG = "ffmpeg"
CREATE_NO_WINDOW = 0x08000000


def font(size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONT), size)


def draw_tracked(draw: ImageDraw.ImageDraw, text: str, fnt: ImageFont.FreeTypeFont, center_x: float, y: float,
                 fill, tracking: float = 0.0, anchor_y: str = "la"):
    """Draw text with letter tracking, horizontally centred on center_x. Returns (x0, y0, x1, y1)."""
    widths = [draw.textlength(ch, font=fnt) for ch in text]
    total = sum(widths) + tracking * (len(text) - 1)
    x = center_x - total / 2.0
    boxes = []
    for ch, w in zip(text, widths):
        draw.text((x, y), ch, font=fnt, fill=fill, anchor=anchor_y)
        b = draw.textbbox((x, y), ch, font=fnt, anchor=anchor_y)
        boxes.append(b)
        x += w + tracking
    x0 = min(b[0] for b in boxes)
    y0 = min(b[1] for b in boxes)
    x1 = max(b[2] for b in boxes)
    y1 = max(b[3] for b in boxes)
    return x0, y0, x1, y1


def render_endcard() -> Image.Image:
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    # thin violet accent bar along the very top (matches approved round-2 minimal mockup)
    d.rectangle([0, 0, W, 8], fill=VIOLET)
    # logo
    logo = Image.open(LOGO).convert("RGBA")
    lh = 180
    lw = int(logo.width * lh / logo.height)
    logo = logo.resize((lw, lh), Image.LANCZOS)
    img.paste(logo, ((W - lw) // 2, 190), logo)
    # title + underline
    f_title = font(92)
    tx0, ty0, tx1, ty1 = draw_tracked(d, "GRAVITY SIMULATOR", f_title, W / 2.0, 412, WHITE, tracking=3.0)
    uy = 524
    ux0, ux1 = 605, 1315
    d.rectangle([ux0, uy, ux1, uy + 4], fill=VIOLET)
    # violet version
    draw_tracked(d, "v1.4", font(42), W / 2.0, 552, VIOLET, tracking=1.0)
    return img


def render_overlay() -> Image.Image:
    """Transparent title overlay placed over the action background (centred slightly above middle)."""
    ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    f_title = font(96)
    tx0, ty0, tx1, ty1 = draw_tracked(d, "GRAVITY SIMULATOR", f_title, W / 2.0, 430, WHITE + (255,), tracking=3.0)
    cy = 560
    d.rectangle([W // 2 - 360, cy, W // 2 + 360, cy + 4], fill=VIOLET + (255,))
    draw_tracked(d, "v1.4", font(46), W / 2.0, cy + 30, VIOLET + (255,), tracking=1.0)
    return ov


def stabilization_bg(t: float = 3.0, src: Path | None = None) -> Image.Image:
    """Extract a frame from the clean black-hole disruption raw take, darkened for title legibility."""
    src = src or (ROOT / "trailer" / "captures" / "broll" / "raw" / "S01_title_bh_take1.mkv")
    tmp = OUT / "_bg_tmp.png"
    subprocess.run([FFMPEG, "-y", "-loglevel", "error", "-ss", f"{t:.3f}", "-i", str(src), "-frames:v", "1", str(tmp)],
                   check=True, creationflags=CREATE_NO_WINDOW)
    bg = Image.open(tmp).convert("RGB")
    tmp.unlink(missing_ok=True)
    # darken + slight desaturate so the white/violet title reads cleanly
    px = bg.point(lambda v: int(v * 0.72))
    return px


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    ec = render_endcard()
    p_png = OUT / "endcard_minimal_1920x1080.png"
    ec.save(p_png)
    print("wrote", p_png.relative_to(ROOT))

    # 6 s 60 fps MP4 with gentle fade in/out
    p_mp4 = OUT / "endcard_minimal_1920x1080.mp4"
    subprocess.run([FFMPEG, "-y", "-hide_banner", "-loglevel", "error", "-loop", "1", "-framerate", "60", "-i", str(p_png),
                    "-vf", "format=yuv420p,fade=t=in:st=0:d=0.4,fade=t=out:st=5.5:d=0.5",
                    "-t", "6", "-r", "60", "-c:v", "libx264", "-preset", "medium", "-crf", "14", "-pix_fmt", "yuv420p",
                    "-movflags", "+faststart", "-an", str(p_mp4)], check=True, creationflags=CREATE_NO_WINDOW)
    print("wrote", p_mp4.relative_to(ROOT))

    ov = render_overlay()
    p_ov = OUT / "title_overlay_1920x1080.png"
    ov.save(p_ov)
    print("wrote", p_ov.relative_to(ROOT))

    # mockup over clean BH disruption frame (fallback: plain dark bg)
    try:
        bg = stabilization_bg(2.35)
    except Exception as e:
        print("bg frame unavailable, using dark bg:", e)
        bg = Image.new("RGB", (W, H), BG)
    mock = bg.convert("RGBA")
    mock.alpha_composite(ov)
    p_mock = OUT / "titlecard_mockup_1920x1080.png"
    mock.convert("RGB").save(p_mock)
    print("wrote", p_mock.relative_to(ROOT))


if __name__ == "__main__":
    main()

