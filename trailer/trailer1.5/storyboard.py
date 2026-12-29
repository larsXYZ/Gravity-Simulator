"""Storyboard of the v1.5 trailer from the pictures of shots15.py: storyboard-1.5.pdf, the overview and one PNG per part.

    python storyboard.py
"""
from common import HERE, RAW
from fpdf import FPDF
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = RAW.parent; FONT = str(HERE.parents[1] / "resources" / "sansation.ttf")
GREEN, WHITE, GREY, BACK = (64, 214, 120), (245, 245, 245), (190, 192, 202), (14, 15, 19)
TOP, LOW = (120, 130), (120, 870)
font = lambda s: ImageFont.truetype(FONT, s)
NEW = "You can now"

# number, time, part, header (first line, second line), place of the header, pictures, seconds of the pictures, picture for the overview, text
SHOTS = [
    (1, "0:00 - 0:14", "Opening", None, None, ["01_a", "01_b", "01_c"], ["0:00", "0:03", "0:04"], 0,
     "A whole star system. The camera falls towards the third world: a desert with two small lakes and a moon. One take, no cuts."),
    (1, "0:00 - 0:14", "Opening", "TITLE", None, ["01_d", "01_f", "01_g"], ["0:06", "0:11", "0:12"], 2,
     "The land turns green, then the first lights of its people come on. The title appears on the dark sky beside the planet, on the beat."),
    (2, "0:14 - 0:19", "Planets", ("Planets", "have been reworked"), LOW, ["02_sea", "02_ice", "02_lava", "02_diamond", "02_giant"], ["0:14", "0:15", "0:16", "0:17", "0:18"], 2,
     "Five worlds in the same place on the screen: sea, ice, lava, diamond, giant. Cut on the beat, slow push in."),
    (3, "0:19 - 0:26", "Planets", ("Worlds", "now change over time"), LOW, ["03_0", "03_2", "03_3"], ["0:19", "0:22", "0:25"], 1,
     "A living sea world drifts away from its star. Ice grows from both poles until only a strip of land is left. The camera stays with it."),
    (4, "0:26 - 0:33", "Planets", ("Worlds", "now change over time"), LOW, ["04_a", "04_b", "04_d"], ["0:26", "0:27", "0:32"], 2,
     "A sea world far too close to a hot star. The sea boils away, then the ground melts and glows. Same framing as the shot before."),
    (5, "0:33 - 0:39", "Planets", (NEW, "read the story of every world"), TOP, ["05_a", "05_b", "05_d"], ["0:33", "0:34", "0:38"], 1,
     "A small icy moon hits a dry world. The info window follows: desert, then boiling seas, then open water. Slow push in."),
    (6, "0:39 - 0:46", "Life", ("Life", "can now start in many places"), TOP, ["06_a_ice", "06_b_sea", "06_c_giant"], ["0:39", "0:41", "0:44"], 1,
     "Life under the ice, in the ocean and in the clouds of a giant. The info window names the place. Three cuts on the beat."),
    (7, "0:46 - 0:49", "Life", ("Life", "takes its colour from its star"), LOW, ["07_purple", "07_olive", "07_green", "07_red"], ["0:46", "0:47", "0:47", "0:48"], 0,
     "The same world at a red, an orange, a yellow and a blue star. One per beat."),
    (8, "0:49 - 0:57", "Life", ("Civilizations", "spread from world to world"), TOP, ["08_a", "08_b", "08_c"], ["0:49", "0:52", "0:56"], 2,
     "Back at the planet of the opening. A ship leaves for the moon, stations circle the planet, and the moon lights up as a colony. The camera pulls back."),
    (9, "0:57 - 1:05", "Destruction", ("Tidal forces", "have been improved"), LOW, ["09_a", "09_b", "09_c", "09_d"], ["0:57", "1:00", "1:02", "1:04"], 2,
     "Slow motion. A living world comes too close to a giant, glows, turns egg-shaped, and is torn into an arc. The camera glides along with it."),
    (10, "1:05 - 1:12", "Destruction", None, None, ["10_a", "10_b", "10_e"], ["1:05", "1:08", "1:10"], 1,
     "A black hole pulls a star apart in slow motion. Then a heavy star explodes on the strongest beat. Slow pull back."),
    (11, "1:12 - 1:18", "Your own systems", ("New layers", "Orbit, Roche limit, Lagrange points"), LOW, ["11_a_orbit", "11_b_roche", "11_c_lagrange"], ["1:12", "1:14", "1:16"], 1,
     "One moon and its giant with three new layers, one per bar: Orbit, Roche limit, Lagrange points. The camera stays on the pair."),
    (12, "1:18 - 1:22", "Your own systems", (NEW, "throw whole systems"), TOP, ["12_a", "12_04", "12_08"], ["1:18", "1:20", "1:21"], 2,
     "A new system is dragged out and thrown at another one. Their stars meet and the orbits scatter. Still camera, trails on."),
    (13, "1:22 - 1:27", "Your own systems", (NEW, "save your own scenarios"), LOW, ["13_a", "13_b", "13_c"], ["1:22", "1:24", "1:26"], 0,
     "The scenario menu with your own scenarios. Sol is chosen, and the camera glides in on Earth."),
    (14, "1:27 - 1:30", "End card", "TITLE", None, ["14_b"], ["1:28"], 0,
     "The title beside the living Earth. The picture fades out with the music."),
]
PARTS = ["Opening", "Planets", "Life", "Destruction", "Your own systems", "End card"]


def text(im, draw):
    """Text with a soft dark halo, as in the trailer of 1.4."""
    lay = Image.new("RGBA", im.size, (0, 0, 0, 0)); draw(ImageDraw.Draw(lay))
    a = lay.getchannel("A").filter(ImageFilter.GaussianBlur(10)).point(lambda v: min(150, v * 2))
    halo = Image.new("RGBA", im.size, (0, 0, 0, 255)); halo.putalpha(a)
    return Image.alpha_composite(Image.alpha_composite(im.convert("RGBA"), halo), lay).convert("RGB")


def header(im, lines, pos):
    def d(g):
        x, y = pos; sizes = [42, 58] if lines[0] == NEW else [58, 42]; yy, x1 = y - 40, x
        for t, z in zip(lines, sizes):
            g.text((x, yy), t, font=font(z), fill=WHITE if z == 58 else (205, 205, 215)); x1 = max(x1, g.textbbox((x, yy), t, font=font(z))[2]); yy += z * 1.22 + 4
        g.rectangle((x, yy + 10, x1, yy + 13), fill=GREEN)
    return text(im, d)


def title(im):
    def d(g):
        for i, t in enumerate(("GRAVITY", "SIMULATOR")): g.text((120, 382 + 112 * i), t, font=font(104), fill=WHITE)
        g.rectangle((120, 628, g.textbbox((120, 0), "SIMULATOR", font=font(104))[2], 632), fill=GREEN); g.text((120, 652), "v1.5", font=font(50), fill=GREEN)
    return text(im, d)


def pictures(shot):
    ims = [Image.open(RAW / f"{n}.png").convert("RGB") for n in shot[5]]
    if shot[3] == "TITLE": ims[-1] = title(ims[-1])
    elif shot[3]: ims = [header(i, shot[3], shot[4]) for i in ims]
    return ims


def boxes(n, x, y, w, h, gap=12):
    """Places of n pictures in reading order; with three the last one is large."""
    if n == 1: k = min(w, h * 16 / 9); return [(x + (w - k) / 2, y, k)]
    if n == 3:
        full = h; h = min(h, (w - gap / 9) * 3 / 8); y += (full - h) / 2; s = (h - gap) / 2 * 16 / 9; big = h * 16 / 9; x += (w - s - gap - big) / 2
        return [(x, y, s), (x, y + (h + gap) / 2, s), (x + s + gap, y, big)]
    cols = 2 if n == 4 else 3; full = h; s = min((h - gap) / 2 * 16 / 9, (w - (cols - 1) * gap) / cols); h = 2 * s * 9 / 16 + gap; y += (full - h) / 2; out = []
    for r in range(0, n, cols):
        k = min(cols, n - r); x0 = x + (w - k * s - (k - 1) * gap) / 2; out += [(x0 + i * (s + gap), y + r // cols * (h + gap) / 2, s) for i in range(k)]
    return out


def shrink(im, w): return im.resize((round(w), round(w * 9 / 16)), Image.Resampling.LANCZOS)


def wrapped(g, xy, s, f, width, fill):
    x, y = xy; line = ""
    for word in s.split():
        if g.textlength(line + word, font=f) > width: g.text((x, y), line, font=f, fill=fill); y += f.size * 1.3; line = ""
        line += word + " "
    g.text((x, y), line, font=f, fill=fill); return y + f.size * 1.3


def overview(done):
    W, H, w, m = 1600, 900, 292, 20; im = Image.new("RGB", (W, H), BACK); g = ImageDraw.Draw(im); h = w * 9 / 16
    g.text((m + 10, 18), "Gravity Simulator v1.5 trailer", font=font(44), fill=WHITE); g.text((W - m - 10, 30), "Storyboard, 90 seconds", font=font(30), fill=GREY, anchor="ra")
    shots = [s for s in SHOTS if not (s[0] == 1 and s[3] is None)]
    rows = [shots[:5], shots[5:10], shots[10:]]
    for r, row in enumerate(rows):
        y = 90 + r * 270; last = None; x0 = (W - 5 * w - 4 * 17) / 2
        for c, s in enumerate(row):
            x = x0 + c * (w + 17)
            if s[2] != last: g.text((x, y), s[2], font=font(28), fill=GREEN); g.rectangle((x, y + 36, x + w, y + 38), fill=GREEN); last = s[2]
            else: g.rectangle((x - 17, y + 36, x + w, y + 38), fill=GREEN)
            im.paste(shrink(done[id(s)][s[7]], w), (round(x), y + 48)); g.text((x, y + 52 + h), str(s[0]), font=font(30), fill=WHITE); g.text((x + w, y + 55 + h), s[1], font=font(25), fill=GREY, anchor="ra")
    return im


def part(name, shots, done):
    """All pictures of a part, one shot per row."""
    W, m, gap = 1600, 30, 12; rows = []
    for s in shots:
        ims = done[id(s)]; n = len(ims); w = (W - 2 * m - (max(n, 3) - 1) * gap) / max(n, 3) if n > 1 else 900; cols = n
        row = Image.new("RGB", (W, round(w * 9 / 16) + 170), BACK); g = ImageDraw.Draw(row)
        g.text((m, 14), f"{s[0]}", font=font(40), fill=GREEN); g.text((m + 65, 20), s[1], font=font(32), fill=GREY)
        for i, a in enumerate(ims): row.paste(shrink(a, w), (round(m + (0 if n > 2 else (W - 2 * m - n * w) / 2) + i * (w + gap)), 68))
        wrapped(g, (m, 78 + w * 9 / 16), s[8], font(29), W - 2 * m, WHITE); rows.append(row)
    im = Image.new("RGB", (W, 80 + sum(r.height for r in rows)), BACK); ImageDraw.Draw(im).text((m, 18), name, font=font(48), fill=WHITE); y = 80
    for r in rows: im.paste(r, (0, y)); y += r.height
    return im


def build():
    done = {id(s): pictures(s) for s in SHOTS}
    pdf = FPDF(unit="pt", format=(900, 1600), orientation="L"); pdf.set_auto_page_break(False); pdf.set_margin(0); pdf.add_font("S", "", FONT); pdf.set_title("Gravity Simulator v1.5 trailer - storyboard")
    pdf.set_image_filter("DCTDecode"); pdf.oversized_images = None
    def page(): pdf.add_page(); pdf.set_fill_color(*BACK); pdf.rect(0, 0, 1600, 900, "F")
    def put(x, y, s, size, color, align="L", w=0): pdf.set_font("S", size=size); pdf.set_text_color(*color); pdf.set_xy(x, y); pdf.cell(w, size * 1.2, s, align=align)
    over = overview(done); over.save(OUT / "overview.png", optimize=True)
    page(); pdf.image(over, 0, 0, 1600, 900)
    for s in SHOTS:
        page(); put(36, 20, str(s[0]), 60, GREEN); put(124, 34, s[1], 40, WHITE); put(1064, 34, s[2], 40, GREEN, "R", 500)
        if s[3]: put(352, 38, (': ' if s[3][0] == 'New layers' else ' ').join(s[3]) if s[3] != "TITLE" else "GRAVITY SIMULATOR v1.5", 34, GREY)
        for im, t, (x, y, w) in zip(done[id(s)], s[6], boxes(len(s[5]), 30, 108, 1540, 632)):
            pdf.image(shrink(im, min(1920, w * 1.45)), x, y, w, w * 9 / 16); pdf.set_draw_color(60, 62, 70); pdf.rect(x, y, w, w * 9 / 16, "D")
            put(x + w - 108, y + 6, t, 24, GREY, "R", 100)
        pdf.set_font("S", size=37); pdf.set_text_color(*WHITE); pdf.set_xy(36, 758); pdf.multi_cell(1528, 46, s[8], align="L")
    pdf.output(str(HERE / "storyboard-1.5.pdf"))
    for i, name in enumerate(PARTS, 1): part(name, [s for s in SHOTS if s[2] == name], done).save(OUT / f"part{i}_{name.lower().replace(' ', '_')}.png", optimize=True)


if __name__ == "__main__": build()
