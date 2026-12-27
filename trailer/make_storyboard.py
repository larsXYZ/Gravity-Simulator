"""Build the v1.4 trailer storyboard / look-review presentation (PPTX).

Uses the scene stills captured into trailer/captures/storyboard/.
Run: python trailer/make_storyboard.py
Output: trailer/storyboard/Gravity-Simulator-v1.4-storyboard.pptx
"""
from __future__ import annotations

from pathlib import Path
from PIL import Image
from pptx import Presentation
from pptx.util import Inches, Pt, Emu
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

ROOT = Path(__file__).resolve().parent.parent
STILLS = ROOT / "trailer" / "captures" / "storyboard"
OUT_DIR = ROOT / "trailer" / "storyboard"
OUT_DIR.mkdir(parents=True, exist_ok=True)
OUT = OUT_DIR / "Gravity-Simulator-v1.4-storyboard.pptx"

# 16:9 widescreen deck
SW, SH = 13.333, 7.5
BG = RGBColor(10, 10, 14)
PANEL = RGBColor(20, 20, 27)
PANEL2 = RGBColor(28, 28, 38)
WHITE = RGBColor(242, 242, 246)
MUTED = RGBColor(168, 170, 185)
DIM = RGBColor(112, 114, 128)
VIOLET = RGBColor(160, 90, 255)
CYAN = RGBColor(110, 220, 255)
FONT = "Segoe UI"
MONO = "Consolas"

prs = Presentation()
prs.slide_width = Inches(SW)
prs.slide_height = Inches(SH)
BLANK = prs.slide_layouts[6]


def add_slide(bg=BG):
    s = prs.slides.add_slide(BLANK)
    fill = s.background.fill
    fill.solid()
    fill.fore_color.rgb = bg
    return s


def tbox(slide, text, x, y, w, h, size=16, color=WHITE, bold=False, align=PP_ALIGN.LEFT,
         font=FONT, italic=False, spacing=1.05, anchor=MSO_ANCHOR.TOP, margin=0.0):
    box = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = box.text_frame
    tf.word_wrap = True
    tf.vertical_anchor = anchor
    tf.margin_left = tf.margin_right = tf.margin_top = tf.margin_bottom = Inches(margin)
    lines = text.split("\n")
    for i, line in enumerate(lines):
        p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        p.alignment = align
        p.line_spacing = spacing
        r = p.add_run()
        r.text = line
        r.font.name = font
        r.font.size = Pt(size)
        r.font.bold = bold
        r.font.italic = italic
        r.font.color.rgb = color
    return box


def rect(slide, x, y, w, h, fill, line=None, radius=False):
    shp = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE if radius else MSO_SHAPE.RECTANGLE,
                                 Inches(x), Inches(y), Inches(w), Inches(h))
    shp.fill.solid()
    shp.fill.fore_color.rgb = fill
    if line is not None:
        shp.line.color.rgb = line
        shp.line.width = Pt(0.75)
    else:
        shp.line.fill.background()
    if radius:
        shp.adjustments[0] = 0.06
    return shp


def pic_fit(slide, path, x, y, w, h, border=True, caption=None, cap_size=10.5):
    """Fit a 16:9 (or any) image inside the box preserving aspect ratio, centered."""
    path = Path(path)
    im = Image.open(path)
    iw, ih = im.size
    scale = min(w / iw, h / ih)
    dw, dh = iw * scale, ih * scale
    px = x + (w - dw) / 2
    py = y + (h - dh) / 2
    if border:
        rect(slide, px - 0.015, py - 0.015, dw + 0.03, dh + 0.03, RGBColor(0, 0, 0), RGBColor(60, 60, 76))
    slide.shapes.add_picture(str(path), Inches(px), Inches(py), Inches(dw), Inches(dh))
    if caption:
        tbox(slide, caption, px, py + dh + 0.04, dw, 0.25, size=cap_size, color=MUTED, align=PP_ALIGN.CENTER)


def footer(slide, num):
    tbox(slide, "GRAVITY SIMULATOR v1.4  /  Storyboard & Look Review", 0.55, 7.14, 7.5, 0.22,
         size=9.5, color=DIM)
    tbox(slide, f"{num:02d}", SW - 0.95, 7.14, 0.5, 0.22, size=9.5, color=DIM, align=PP_ALIGN.RIGHT)


def header(slide, shot, time, title, subtitle=None):
    tbox(slide, f"{shot}   •   {time}", 0.55, 0.34, 5.0, 0.28, size=11.5, color=VIOLET, bold=True)
    tbox(slide, title.upper(), 0.55, 0.63, 12.2, 0.65, size=30, color=WHITE, bold=True)
    if subtitle:
        tbox(slide, subtitle, 0.55, 1.30, 12.2, 0.34, size=12.5, color=MUTED)


def side_panel(slide, x, y, w, h, blocks, title="LOOK / NOTES"):
    rect(slide, x, y, w, h, PANEL, RGBColor(45, 45, 60), radius=True)
    tbox(slide, title, x + 0.22, y + 0.18, w - 0.44, 0.25, size=10.5, color=VIOLET, bold=True)
    cy = y + 0.55
    for heading, body in blocks:
        tbox(slide, heading, x + 0.22, cy, w - 0.44, 0.22, size=10.5, color=WHITE, bold=True)
        tb = tbox(slide, body, x + 0.22, cy + 0.24, w - 0.44, 0.9, size=11, color=MUTED, spacing=1.14)
        # estimate height from chars per line
        lines = max(1, (len(body) // 34) + body.count("\n") + 1)
        cy += 0.34 + lines * 0.175 + 0.12


def feature_header_bar(slide, text, x, y, w):
    """Small mock of the in-edit simple feature header pill."""
    rect(slide, x, y, w, 0.36, RGBColor(0, 0, 0), RGBColor(70, 70, 88), radius=True)
    tbox(slide, text, x + 0.12, y + 0.045, w - 0.24, 0.27, size=11.5, color=WHITE, bold=False,
         align=PP_ALIGN.CENTER)


# ---------------------------------------------------------------------------
# 1. Title slide
# ---------------------------------------------------------------------------
s = add_slide()
pic_fit(s, STILLS / "s04_life_civ.png", 6.35, 0, 6.983, 7.5, border=False)
rect(s, 6.35, 0, 0.06, 7.5, VIOLET)
tbox(s, "GRAVITY SIMULATOR", 0.7, 1.55, 5.4, 0.55, size=28, color=WHITE, bold=True)
tbox(s, "v1.4", 0.7, 2.10, 2.0, 0.55, size=28, color=VIOLET, bold=True)
rect(s, 0.72, 2.78, 1.6, 0.05, VIOLET)
tbox(s, "TRAILER STORYBOARD", 0.7, 3.05, 5.4, 0.42, size=21, color=WHITE, bold=True)
tbox(s, "Scene look review  •  Shot list  •  Simple feature headers", 0.7, 3.55, 5.4, 0.35,
     size=13, color=MUTED)
tbox(s, "60 s primary cut  +  25 s vertical short  +  README loop\n1920 × 1080 @ 60 fps  •  Release x64 fullscreen capture",
     0.7, 4.35, 5.3, 0.75, size=11.5, color=MUTED, spacing=1.3)
tbox(s, "Simple plain feature headers — no mood/poetic captions.", 0.7, 5.55, 5.3, 0.3,
     size=11, color=CYAN)
tbox(s, "Draft for review before proper footage capture  •  2026-12-27", 0.7, 6.65, 5.3, 0.3,
     size=10, color=DIM)

# ---------------------------------------------------------------------------
# 2. Shot map / timeline
# ---------------------------------------------------------------------------
s = add_slide()
tbox(s, "SHOT MAP  •  60 s PRIMARY CUT", 0.55, 0.34, 8.0, 0.3, size=11.5, color=VIOLET, bold=True)
tbox(s, "Eight feature chapters, hard cuts on beats", 0.55, 0.65, 12.0, 0.55, size=27, color=WHITE, bold=True)
rows = [
    ("S01", "0:00–0:05", "Living Worlds", "Lone habitable world, Temperature layer, life ring"),
    ("S02", "0:05–0:12", "Physics & Stellar Evolution", "Collision/bloom, black hole, magnetar shredding, slow-cooling remnant HZ, ship landing on a moon"),
    ("S03", "0:12–0:20", "Generate System", "Live H drag preview → release → full system → zoom-out"),
    ("S04", "0:20–0:31", "Life & Civilizations", "Life timelapse: rings, cities, stations, civ links, ticker"),
    ("S05", "0:31–0:42", "Colony Ships", "Slow gravity-curved Lambert arc → arrival → colony lights + links"),
    ("S06", "0:42–0:52", "Visualization Layers", "Six layer hard cuts + compact indicator"),
    ("S07", "0:52–0:56", "System Insight & Save States", "Single-row table, sort, connector, double-click Object Info, F5/F7"),
    ("S08", "0:56–1:00", "Gravity Simulator v1.4", "Evolved-system pull-back → end card"),
]
y = 1.48
for i, (sid, tm, title, desc) in enumerate(rows):
    col = i % 2
    row = i // 2
    x = 0.55 + col * 6.25
    yy = 1.48 + row * 1.30
    rect(s, x, yy, 6.0, 1.14, PANEL, RGBColor(45, 45, 60), radius=True)
    rect(s, x, yy, 0.07, 1.14, VIOLET)
    tbox(s, sid, x + 0.22, yy + 0.13, 0.55, 0.25, size=12, color=VIOLET, bold=True)
    tbox(s, tm, x + 0.78, yy + 0.14, 1.1, 0.22, size=10.5, color=MUTED, font=MONO)
    tbox(s, title, x + 1.95, yy + 0.11, 3.8, 0.3, size=13.5, color=WHITE, bold=True)
    tbox(s, desc, x + 0.78, yy + 0.47, 4.95, 0.58, size=10.5, color=MUTED, spacing=1.05)
tbox(s, "Vertical short (25 s, 9:16): Living world + Temperature → Generate System → life timelapse → Colony Ships → layer flashes → magnetar/moon-landing beat → end card.",
     0.55, 6.72, 12.2, 0.28, size=10.5, color=MUTED)
tbox(s, "README loop (≤10 s): slow orbit on evolved system with Life + Trails, title/v1.4 end card at end.",
     0.55, 6.98, 12.2, 0.28, size=10.5, color=MUTED)
footer(s, 2)

# ---------------------------------------------------------------------------
# 3. S01 Living Worlds
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S01", "0:00–0:05", "Living Worlds", "Simple header only — no mood caption")
pic_fit(s, STILLS / "s01_living_world.png", 0.55, 1.78, 8.75, 4.92)
feature_header_bar(s, "Living Worlds", 2.6, 2.02, 2.4)
side_panel(s, 9.52, 1.78, 3.26, 4.92, [
    ("ACTION", "Lone habitable world in black; Temperature layer fades in around it; life ring pulses softly. Slow subtle push-in."),
    ("LOOK", "Clean dark field, no HUD, minimal UI; single world clearly readable with cyan/purple accents from the layer and civ ring."),
    ("SCENE", "scenarios/trailer_cold_open.json (Itaxaxo close-up, Temperature + Life)."),
    ("NOTE", "Field currently fills the whole frame — final can dial opacity/framing tighter for a calmer cold open."),
], title="S01  /  LOOK & NOTES")
footer(s, 3)

# ---------------------------------------------------------------------------
# 4. S02 Physics & Stellar Evolution
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S02", "0:05–0:12", "Physics & Stellar Evolution", "Fast montage cuts — collision, black hole, magnetar, slow-cooling remnant, ship landing on a moon")
tiles = [
    ("Collision / explosion", "s02_collision.png"),
    ("Black hole disc", "s02_blackhole.png"),
    ("Magnetar magnetic Roche field", "s02_magnetar.png"),
    ("Remnant habitable zone", "s02_remnant_habitability.png"),
    ("Ship landing on a moon", "s02_moon_landing.png"),
    ("Ship landing (HUD on alt.)", "s02_moon_landing_hud.png"),
]
tw, th = 2.62, 1.47
for i, (label, fn) in enumerate(tiles):
    col = i % 3
    row = i // 3
    x = 0.55 + col * 2.77
    y = 1.72 + row * 1.78
    pic_fit(s, STILLS / fn, x, y, tw, th)
    tbox(s, label, x, y + th + 0.02, tw, 0.22, size=9.0, color=MUTED, align=PP_ALIGN.CENTER)
side_panel(s, 9.0, 1.72, 3.78, 4.92, [
    ("MONTAGE", "Collision/bloom → black hole → magnetar shredding → slow-cooling remnant habitable zone → ship landing on a moon."),
    ("NEW SHOT", "Added: ship sets down on Luna, moon of gas giant Jove. HUD-off beauty look (HUD-on alt with bottom-center tool text)."),
    ("LOOK NOTES", "Collision frame is very hot/white — tune timing. Black-hole disc is subtle (white ring) — consider stronger glow/particles."),
    ("SCENES", "trailer_collision / blackhole / magnetar / remnant / moon_landing.json"),
], title="S02  /  LOOK & NOTES")
footer(s, 4)

# ---------------------------------------------------------------------------
# 5. S03 Generate System
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S03", "0:12–0:20", "Generate System", "Live H drag → stable star system appears → slow zoom-out")
pic_fit(s, STILLS / "s03_generate_preview.png", 0.55, 1.78, 5.95, 3.35)
pic_fit(s, STILLS / "s03_generate_system.png", 6.85, 1.78, 5.95, 3.35)
tbox(s, "Drag preview: circle, radius and star-mass/planet/habitable labels", 0.55, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "Release: star, habitable world, planets, moons, asteroid belt, dust appear", 6.85, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
side_panel(s, 0.55, 5.62, 12.25, 1.15, [
    ("LOOK / NOTES", "Live H drag keeps the tool panel + preview labels; review seed 42 produced a sparse red-dwarf system (2 planets) — pick a richer seed/larger radius for final. Zoom-out should breathe; keep HUD minimal."),
], title="S03  /  LOOK & NOTES")
footer(s, 5)

# ---------------------------------------------------------------------------
# 6. S04 Life & Civilizations
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S04", "0:20–0:31", "Life & Civilizations", "Life timelapse from early cells to cities, stations, civ links and ticker")
pic_fit(s, STILLS / "s04_life_civ.png", 0.55, 1.78, 8.75, 4.92)
side_panel(s, 9.52, 1.78, 3.26, 4.92, [
    ("ACTION", "Push-in on habitable world; life rings/cities/orbiting stations grow; event ticker rows slide in; interplanetary civ connection line appears."),
    ("LOOK", "Warm orange star, cyan Itaxian link arc, dotted trails and life rings; dark clean background, no HUD for beauty cut."),
    ("SCENE", "trailer_life_early → trailer_life_evolved / hero system; speed-ramped timelapse."),
    ("NOTE", "Ticker rows and planet names add narrative; consider a short close-up of city lights before widening."),
], title="S04  /  LOOK & NOTES")
footer(s, 6)

# ---------------------------------------------------------------------------
# 7. S05 Colony Ships
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S05", "0:31–0:42", "Colony Ships", "Slow gravity-curved Lambert arc around the star to a target world; colony lights up")
pic_fit(s, STILLS / "s05_colony_run.png", 0.55, 1.78, 5.95, 3.35)
pic_fit(s, STILLS / "s05_colony_later.png", 6.85, 1.78, 5.95, 3.35)
tbox(s, "Launch + curved transfer arc (trails/life visible)", 0.55, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "Later: arc wraps around star as world moves; colony links/ticker", 6.85, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
side_panel(s, 0.55, 5.62, 12.25, 1.15, [
    ("LOOK / NOTES", "Trails make the Lambert arcs legible even in wide view; actual ship is tiny at this scale — final could add a subtle zoom/crop or trail emphasis around the ship while keeping the full arc in frame. Ticker reads 'Testians reaches the stars…'."),
], title="S05  /  LOOK & NOTES")
footer(s, 7)

# ---------------------------------------------------------------------------
# 8. S06 Visualization Layers
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S06", "0:42–0:52", "Visualization Layers", "Same fixed system, hard cuts on beats; compact layer indicator updates each cut")
layers = [
    ("Gravity Potential", "s06_layer_gravity.png"),
    ("Temperature", "s06_layer_temperature.png"),
    ("Gravity Vectors", "s06_layer_gravity_vectors.png"),
    ("Habitability", "s06_layer_habitability.png"),
    ("Trails", "s06_layer_trails.png"),
    ("Life", "s06_layer_life.png"),
]
tw, th = 3.55, 2.0
for i, (label, fn) in enumerate(layers):
    col = i % 3
    row = i // 3
    x = 0.55 + col * 3.85
    y = 1.66 + row * 2.20
    pic_fit(s, STILLS / fn, x, y, tw, th)
    tbox(s, label, x, y + th + 0.015, tw, 0.2, size=9.5, color=MUTED, align=PP_ALIGN.CENTER)
rect(s, 0.55, 6.08, 12.23, 0.82, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "LAYER RHYTHM", 0.75, 6.19, 2.0, 0.22, size=10, color=VIOLET, bold=True)
tbox(s, "Gravity Potential → Temperature → Gravity Vectors → Habitability → Trails → Life. Indicator line bottom-right updates each cut; optional density pop 25→100. Habitability is translucent green/orange over black (never HZ rings).",
     0.75, 6.43, 11.85, 0.4, size=9.5, color=MUTED, spacing=1.05)
footer(s, 8)

# ---------------------------------------------------------------------------
# 9. S07 System Insight & Save States
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S07", "0:52–0:56", "System Insight & Save States", "Single-row controls, sort, connector line, double-click → Object Info, F5/F7 flash")
pic_fit(s, STILLS / "s07_insight_select.png", 0.55, 1.78, 5.95, 3.35)
pic_fit(s, STILLS / "s07_object_info.png", 6.85, 1.78, 5.95, 3.35)
tbox(s, "Single-row controls + count, Mass sort, selected row + cyan connector", 0.55, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "Double-click → camera jump + Object Info (aligned rows, description, connector)", 6.85, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
side_panel(s, 0.55, 5.62, 12.25, 1.15, [
    ("LOOK / NOTES", "Clean capture works with the focus guard; Object Info shows the new fixed-width aligned layout, bold name, educational description and corner connector. Final beat adds F5 'State saved' / F7 'State loaded' flash + optional search/filter click."),
], title="S07  /  LOOK & NOTES")
footer(s, 9)

# ---------------------------------------------------------------------------
# 10. S08 Climax + End Card
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S08", "0:56–1:00", "Gravity Simulator v1.4", "Wide pull-back on evolved system → hard cut to end card")
pic_fit(s, STILLS / "s08_climax.png", 0.55, 1.78, 5.95, 3.35)
pic_fit(s, STILLS / "endcard_mockup.png", 6.85, 1.78, 5.95, 3.35)
tbox(s, "Evolved multi-world civilization: Life + Trails + civ links + bloom", 0.55, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "End card mockup: dark #141414, logo, underlined title, violet v1.4, links TBD", 6.85, 5.20, 5.95, 0.3,
     size=10.5, color=MUTED, align=PP_ALIGN.CENTER)
side_panel(s, 0.55, 5.62, 12.25, 1.15, [
    ("LOOK / NOTES", "Climax is intentionally sparse/wide — for final, more evolved worlds/colonies and stronger bloom/trail density will fill the frame; end-card mockup uses resources/logo/logo.png + sansation.ttf. Release links/date/platforms still TBD."),
], title="S08  /  LOOK & NOTES")
footer(s, 10)

# ---------------------------------------------------------------------------
# 11. Headers, vertical short & edit look
# ---------------------------------------------------------------------------
s = add_slide()
tbox(s, "FORMAT  •  HEADERS  •  EXTRAS", 0.55, 0.34, 8.0, 0.3, size=11.5, color=VIOLET, bold=True)
tbox(s, "No mood captions — simple plain feature headers", 0.55, 0.65, 12.2, 0.55, size=27, color=WHITE, bold=True)
# header pills
headers = ["Living Worlds", "Physics & Stellar Evolution", "Generate System", "Life & Civilizations",
           "Colony Ships", "Visualization Layers", "System Insight & Save States", "Gravity Simulator v1.4"]
for i, h in enumerate(headers):
    col = i % 2
    row = i // 2
    feature_header_bar(s, h, 0.65 + col * 6.25, 1.55 + row * 0.55, 3.15)
tbox(s, "Headers appear as subtle white-on-dark pills (sansation.ttf in final); violet #A05AFF is reserved for the v1.4 end card.",
     0.55, 3.92, 12.2, 0.3, size=11, color=MUTED)
# vertical short card
rect(s, 0.65, 4.55, 3.0, 2.03, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "VERTICAL SHORT  •  25 s  •  9:16", 0.85, 4.72, 2.6, 0.25, size=11, color=VIOLET, bold=True)
tbox(s, "Living world + Temperature\n→ Generate System\n→ life timelapse\n→ Colony Ships\n→ layer flashes\n→ magnetar / moon landing beat\n→ end card",
     0.85, 5.04, 2.65, 1.4, size=10.5, color=MUTED, spacing=1.25)
# README loop card
rect(s, 4.0, 4.55, 4.3, 2.03, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "README LOOP  •  ≤10 s", 4.2, 4.72, 3.9, 0.25, size=11, color=VIOLET, bold=True)
tbox(s, "Slow orbit around evolved system\nwith Life + Trails layers\n→ title / v1.4 end card",
     4.2, 5.04, 3.9, 1.1, size=11, color=MUTED, spacing=1.25)
# capture note card
rect(s, 8.65, 4.55, 4.05, 2.03, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "CAPTURE SPEC", 8.85, 4.72, 3.6, 0.25, size=11, color=VIOLET, bold=True)
tbox(s, "1920×1080 @ 60 fps H.264 MP4\nRelease x64 fullscreen, ddagrab, cursor hidden\nRaw per-shot takes + verification stills",
     8.85, 5.04, 3.6, 1.1, size=11, color=MUTED, spacing=1.25)
footer(s, 11)

# ---------------------------------------------------------------------------
# 12. Review points / decisions
# ---------------------------------------------------------------------------
s = add_slide()
tbox(s, "REVIEW  •  DECISIONS BEFORE PROPER CAPTURE", 0.55, 0.34, 9.0, 0.3, size=11.5, color=VIOLET, bold=True)
tbox(s, "What to confirm in this look review", 0.55, 0.65, 12.2, 0.55, size=27, color=WHITE, bold=True)
points = [
    ("S02 — Moon landing", "New dedicated shot agreed: ship landing on Luna (moon of gas giant Jove). Choose HUD-off beauty look (shown) or HUD-on alt with bottom-center tool text. Ship dwarfs the small moon at current scale — consider larger moon/world or accept as game scale."),
    ("S02 — Physics montage", "Keep collision, black-hole disc, magnetar shredding, slow-cooling remnant HZ, moon landing? Collision exposure is very hot/white; black-hole disc currently subtle ring — tune or swap beats."),
    ("S03 — Generate System", "Use a richer seed/radius than sparse review seed-42 system; confirm HUD/tool panel should stay visible."),
    ("S05 — Colony Ships", "Wide system still shows arcs/trails clearly but ship is tiny; want closer framing / denser trails / longer arc take?"),
    ("S06 — Layers", "Six solo layer cuts + compact indicator confirmed? Optional density pop (25→100) and/or combined all-layers closer."),
    ("S08 — End card", "Mockup uses logo + underlined title + violet v1.4; supply exact release links/date/platforms."),
    ("Headers / extras", "Simple feature headers only (no poetic captions). Confirm vertical 25 s short + README loop scope."),
]
y = 1.55
for title, body in points:
    rect(s, 0.55, y, 0.06, 0.68, VIOLET)
    tbox(s, title, 0.78, y - 0.02, 3.0, 0.28, size=13, color=WHITE, bold=True)
    tbox(s, body, 3.7, y - 0.02, 9.05, 0.68, size=10.5, color=MUTED, spacing=1.08)
    y += 0.78
footer(s, 12)

prs.save(OUT)
print("saved", OUT, OUT.stat().st_size)
