"""Build the ROUND 2 v1.4 trailer storyboard (look review after user feedback)."""
from __future__ import annotations

from pathlib import Path
from PIL import Image
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

ROOT = Path(__file__).resolve().parent.parent
STILLS = ROOT / "trailer" / "captures" / "storyboard"
OUT_DIR = ROOT / "trailer" / "storyboard"
OUT_DIR.mkdir(parents=True, exist_ok=True)
OUT = OUT_DIR / "Gravity-Simulator-v1.4-storyboard-round2.pptx"

SW, SH = 13.333, 7.5
BG = RGBColor(10, 10, 14)
PANEL = RGBColor(20, 20, 27)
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
    for i, line in enumerate(text.split("\n")):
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


def pic_fit(slide, path, x, y, w, h, border=True, caption=None, cap_size=10.0):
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
        tbox(slide, caption, px, py + dh + 0.03, dw, 0.22, size=cap_size, color=MUTED, align=PP_ALIGN.CENTER)


def footer(slide, num):
    tbox(slide, "GRAVITY SIMULATOR v1.4  /  Trailer Storyboard Round 2  /  Look Review", 0.55, 7.14, 8.5, 0.22,
         size=9.5, color=DIM)
    tbox(slide, f"{num:02d}", SW - 0.95, 7.14, 0.5, 0.22, size=9.5, color=DIM, align=PP_ALIGN.RIGHT)


def header(slide, shot, time, title, subtitle=None):
    tbox(slide, f"{shot}   •   {time}", 0.55, 0.34, 5.5, 0.28, size=11.5, color=VIOLET, bold=True)
    tbox(slide, title.upper(), 0.55, 0.63, 12.2, 0.65, size=30, color=WHITE, bold=True)
    if subtitle:
        tbox(slide, subtitle, 0.55, 1.30, 12.2, 0.34, size=12.0, color=MUTED)


def side_panel(slide, x, y, w, h, blocks, title="LOOK / NOTES"):
    rect(slide, x, y, w, h, PANEL, RGBColor(45, 45, 60), radius=True)
    tbox(slide, title, x + 0.22, y + 0.18, w - 0.44, 0.25, size=10.5, color=VIOLET, bold=True)
    cy = y + 0.55
    for heading, body in blocks:
        tbox(slide, heading, x + 0.22, cy, w - 0.44, 0.22, size=10.5, color=WHITE, bold=True)
        tbox(slide, body, x + 0.22, cy + 0.24, w - 0.44, 1.1, size=10.5, color=MUTED, spacing=1.12)
        lines = max(1, (len(body) // 36) + body.count("\n") + 1)
        cy += 0.32 + lines * 0.175 + 0.14


def tile_grid(slide, tiles, x0, y0, cols, tw, th, gap_x, gap_y, cap_size=9.0):
    for i, (label, fn) in enumerate(tiles):
        col = i % cols
        row = i // cols
        x = x0 + col * (tw + gap_x)
        y = y0 + row * (th + gap_y)
        pic_fit(slide, STILLS / fn, x, y, tw, th)
        tbox(slide, label, x, y + th + 0.01, tw, 0.22, size=cap_size, color=MUTED, align=PP_ALIGN.CENTER)


# ---------------------------------------------------------------------------
# 1. Title
# ---------------------------------------------------------------------------
s = add_slide()
tbox(s, "GRAVITY SIMULATOR", 0.7, 1.35, 5.6, 0.55, size=27, color=WHITE, bold=True)
tbox(s, "v1.4", 0.7, 1.88, 2.0, 0.55, size=27, color=VIOLET, bold=True)
rect(s, 0.72, 2.56, 1.6, 0.05, VIOLET)
tbox(s, "TRAILER STORYBOARD", 0.7, 2.86, 5.6, 0.42, size=21, color=WHITE, bold=True)
tbox(s, "ROUND 2  •  LOOK REVIEW", 0.7, 3.30, 5.6, 0.34, size=13.5, color=CYAN, bold=True)
tbox(s, "Feedback applied: action-first intro title card, HUD hidden except UI shots,\nmixed-system layer showcase, timestep-50 resonance trails, moving-moon landing,\nblack-hole stellar disruption, minimal text/end card.", 0.7, 3.85, 5.5, 1.15,
     size=11.2, color=MUTED, spacing=1.25)
tbox(s, "60 s primary cut  •  1920×1080 @ 60 fps  •  Release x64 fullscreen capture", 0.7, 5.35, 5.5, 0.3,
     size=10.8, color=MUTED)
tbox(s, "Simple feature headers only — no mood captions. Release info goes in description.", 0.7, 5.75, 5.5, 0.3,
     size=10.3, color=VIOLET)
tbox(s, "Draft for review before proper capture  •  2026-12-27", 0.7, 6.65, 5.5, 0.3, size=10, color=DIM)
pic_fit(s, STILLS / "r2_titlecard.png", 6.45, 1.55, 6.55, 3.68)
tbox(s, "S01 title card mockup — minimal title over black-hole stellar disruption action", 6.45, 5.35, 6.55, 0.25,
     size=9.5, color=DIM, align=PP_ALIGN.CENTER)

# ---------------------------------------------------------------------------
# 2. Shot map
# ---------------------------------------------------------------------------
s = add_slide()
tbox(s, "SHOT MAP  •  60 s PRIMARY CUT  •  ROUND 2", 0.55, 0.34, 8.0, 0.3, size=11.5, color=VIOLET, bold=True)
tbox(s, "Action-first title card → montage → creation → life → layers → insight", 0.55, 0.65, 12.0, 0.55,
     size=25, color=WHITE, bold=True)
rows = [
    ("S01", "0:00–0:05", "Title Card over Action", "Minimal title/logo + violet v1.4 over black-hole stellar disruption or magnetar Roche (no links/text)"),
    ("S02", "0:05–0:13", "Physics & Stellar Evolution", "Black-hole star ripped apart → collision/bloom → magnetar shredding → slow-cooling remnant HZ → ship landing on moving moon Luna (Jove visible, trails)"),
    ("S03", "0:13–0:20", "Generate System", "HUD-off live H drag preview labels → release → stable system (star, habitable world, moons, belt, dust)"),
    ("S04", "0:20–0:30", "Life & Civilizations", "HUD-off timelapse: life rings → cities/stations → interplanetary civ links; no ticker/GUI clutter"),
    ("S05", "0:30–0:40", "Colony Ships", "HUD-off gravity-curved Lambert arcs/trails around star → arrival colony lights + links"),
    ("S06", "0:40–0:50", "Visualization Layers", "Mixed scenes: binary stars (Gravity Potential/Temperature/Gravity Vectors), white-dwarf Habitability, 1:2:4 resonance Trails timelapse @ timestep 50, evolved Life"),
    ("S07", "0:50–0:54", "System Insight & Object Info", "HUD-on because UI is the feature: single-row controls/count, sort, connector, double-click Object Info (+ optional F5/F7 flash)"),
    ("S08", "0:54–1:00", "Climax + Minimal End Card", "Wide evolved multi-world action/trails/life → minimal logo/title/v1.4 end card only"),
]
for i, (sid, tm, title, desc) in enumerate(rows):
    col = i % 2
    row = i // 2
    x = 0.55 + col * 6.25
    yy = 1.42 + row * 1.30
    rect(s, x, yy, 6.0, 1.14, PANEL, RGBColor(45, 45, 60), radius=True)
    rect(s, x, yy, 0.07, 1.14, VIOLET)
    tbox(s, sid, x + 0.22, yy + 0.13, 0.55, 0.25, size=12, color=VIOLET, bold=True)
    tbox(s, tm, x + 0.78, yy + 0.14, 1.1, 0.22, size=10.2, color=MUTED, font=MONO)
    tbox(s, title, x + 1.92, yy + 0.10, 3.9, 0.3, size=12.8, color=WHITE, bold=True)
    tbox(s, desc, x + 0.78, yy + 0.45, 4.95, 0.62, size=9.8, color=MUTED, spacing=1.04)
tbox(s, "HUD rule: hidden on every shot except S07 (System Insight/Object Info); simple feature headers only; no embedded links/description text.",
     0.55, 6.95, 12.2, 0.26, size=10.0, color=CYAN)
footer(s, 2)

# ---------------------------------------------------------------------------
# 3. S01 Title card over action
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S01", "0:00–0:05", "Title Card over Action", "Trailer opens with title while action happens behind it — no captions, no links")
pic_fit(s, STILLS / "r2_titlecard.png", 0.55, 1.78, 8.75, 4.92)
side_panel(s, 9.52, 1.78, 3.26, 4.92, [
    ("CONCEPT", "Minimal white GRAVITY SIMULATOR wordmark + violet v1.4 over a live action background: black-hole star disruption (shown) or magnetar magnetic Roche shredding."),
    ("LOOK", "Dark overlay band keeps title legible; particles/debris stream move behind; HUD off; no links, QR, release info or extra text."),
    ("SCENES", "r2_bh_03 (black-hole stellar disruption) or trailer_magnetar; title composited in edit."),
    ("NOTE", "Background action should stay full-frame; title fades out around 5 s straight into S02 montage."),
], title="S01  /  LOOK & NOTES")
footer(s, 3)

# ---------------------------------------------------------------------------
# 4. S02 Physics & Stellar Evolution
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S02", "0:05–0:13", "Physics & Stellar Evolution", "Action montage — black-hole disruption, collision, magnetar, remnant HZ, ship landing on moving moon (HUD off)")
tiles = [
    ("Black hole rips star apart", "r2_bh_03.png"),
    ("Collision / star explosion", "s02_collision.png"),
    ("Magnetar magnetic Roche field", "s02_magnetar.png"),
    ("Slow-cooling remnant HZ", "s02_remnant_habitability.png"),
    ("Moon landing — orbit t1", "r2_moon_orbit_2.png"),
    ("Moon landing — orbit t2", "r2_moon_orbit_3.png"),
]
tile_grid(s, tiles, 0.55, 1.72, 3, 2.62, 1.47, 0.15, 0.31, cap_size=9.0)
side_panel(s, 9.0, 1.72, 3.78, 4.92, [
    ("MONTAGE", "BH star torn into glowing debris stream → collision/bloom → magnetar shredding worlds → white-dwarf habitable zone layer → ship landing on Luna as the moon orbits gas giant Jove."),
    ("MOON ORBIT", "Luna orbits warm gas giant Jove; ship rides the surface. Trails arc shows orbital motion between t1/t2. HUD off."),
    ("BLACK HOLE", "Star and inner worlds now actively spiral into the BH Roche zone and are shredded into a bright particle arc (huge upgrade from static ring)."),
    ("HUD / LOOK", "All HUD hidden. Collision is still very bright/white; time cut earlier/later if needed."),
], title="S02  /  LOOK & NOTES")
footer(s, 4)

# ---------------------------------------------------------------------------
# 5. S03 Generate System
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S03", "0:13–0:20", "Generate System", "HUD-off live H drag preview → release → system appears; simple feature header only")
pic_fit(s, STILLS / "r2_generate_preview.png", 0.55, 1.75, 5.95, 3.35)
pic_fit(s, STILLS / "r2_generate_system.png", 6.85, 1.75, 5.95, 3.35)
tbox(s, "HUD-off preview: circle, radius + star-mass/planet/habitable labels in-world", 0.55, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "Released system: star + habitable world + planets/moons/asteroid belt", 6.85, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
rect(s, 0.55, 5.60, 12.25, 1.10, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "LOOK / NOTES", 0.77, 5.72, 3.0, 0.22, size=10.2, color=VIOLET, bold=True)
tbox(s, "Tool list / stats / ticker stay hidden; preview labels are drawn in-world so the shot stays clean. Final pass: smoother drag + gentle zoom/pan to frame the new system as planets and dust appear (seed/radius can be tuned for a richer system).",
     0.77, 5.98, 11.8, 0.55, size=10.2, color=MUTED, spacing=1.08)
footer(s, 5)

# ---------------------------------------------------------------------------
# 6. S04 Life & Civilizations
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S04", "0:20–0:30", "Life & Civilizations", "HUD-off timelapse: rings, cities, stations and civ connections — no ticker or panel clutter")
pic_fit(s, STILLS / "s04_life_civ.png", 0.55, 1.78, 8.75, 4.92)
side_panel(s, 9.52, 1.78, 3.26, 4.92, [
    ("ACTION", "Push-in on habitable world; life rings/cities/stations grow; interplanetary connection line appears; speed-ramped timelapse."),
    ("LOOK", "Clean dark background, no HUD/ticker; cyan Itaxian link and warm star/trails carry the story; header 'Life & Civilizations' only."),
    ("SCENE", "trailer_life_early → trailer_life_evolved / hero system."),
    ("NOTE", "Final can add a brief closer push-in on city lights before pulling out to civ link."),
], title="S04  /  LOOK & NOTES")
footer(s, 6)

# ---------------------------------------------------------------------------
# 7. S05 Colony Ships
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S05", "0:30–0:40", "Colony Ships", "HUD-off curved Lambert transfer arcs around the star → arrival colony lights/links")
pic_fit(s, STILLS / "r2_colony_clean_2.png", 0.55, 1.75, 5.95, 3.35)
pic_fit(s, STILLS / "r2_colony_clean_3.png", 6.85, 1.75, 5.95, 3.35)
tbox(s, "HUD-off transfer arcs/trails over time (t~2 s / t~4.5 s)", 0.55, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "Arcs curve around star; final beat adds colony light-up + civ link", 6.85, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
rect(s, 0.55, 5.60, 12.25, 1.10, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "LOOK / NOTES", 0.77, 5.72, 3.0, 0.22, size=10.2, color=VIOLET, bold=True)
tbox(s, "Ticker/tool panel hidden; Trails layer makes the Lambert arcs readable. Final take should hold until the colony is founded and the new color/civ link lights up (maybe subtle zoom/crop toward the ship for one beat).",
     0.77, 5.98, 11.8, 0.55, size=10.2, color=MUTED, spacing=1.08)
footer(s, 7)

# ---------------------------------------------------------------------------
# 8. S06 Visualization Layers (mixed scenes)
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S06", "0:40–0:50", "Visualization Layers", "Mixed systems instead of one simple system — binary stars, remnant, resonant timelapse trails, evolved life; HUD off")
layers = [
    ("Gravity Potential  •  close binary", "r2_binary_gravity.png"),
    ("Temperature  •  close binary", "r2_binary_temperature.png"),
    ("Gravity Vectors  •  close binary", "r2_binary_gravity_vectors.png"),
    ("Habitability  •  white-dwarf remnant", "s02_remnant_habitability.png"),
    ("Trails  •  1:2:4 resonance, timestep 50", "r2_resonance_05.png"),
    ("Life  •  evolved multi-world civ", "s04_life_civ.png"),
]
tile_grid(s, layers, 0.55, 1.66, 3, 3.55, 2.0, 0.28, 0.20, cap_size=9.5)
rect(s, 0.55, 6.06, 12.23, 0.84, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "LAYER RHYTHM", 0.75, 6.16, 2.2, 0.22, size=10, color=VIOLET, bold=True)
tbox(s, "HUD off; simple layer-name headers in edit. Binary close orbit for Gravity Potential / Temperature / Gravity Vectors; Habitability around a cooling white dwarf; Trails timelapse at timestep 50 showing long 1:2:4 resonant orbits; Life on the evolved multi-world system.",
     0.75, 6.40, 11.8, 0.42, size=9.3, color=MUTED, spacing=1.02)
footer(s, 8)

# ---------------------------------------------------------------------------
# 9. S07 System Insight & Object Info
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S07", "0:50–0:54", "System Insight & Object Info", "HUD ON here only: the UI is the feature — single-row controls/count, sort, connector, double-click Object Info")
pic_fit(s, STILLS / "s07_insight_select.png", 0.55, 1.75, 5.95, 3.35)
pic_fit(s, STILLS / "s07_object_info.png", 6.85, 1.75, 5.95, 3.35)
tbox(s, "Single-row controls + count, sort, selected row + cyan connector", 0.55, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "Double-click → camera jump + Object Info (rows, description, connector)", 6.85, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
rect(s, 0.55, 5.60, 12.25, 1.10, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "LOOK / NOTES", 0.77, 5.72, 3.0, 0.22, size=10.2, color=VIOLET, bold=True)
tbox(s, "Only shot with the HUD visible (except optional quick F5 'State saved' / F7 flash). Header 'System Insight & Object Info'; keep extra UI off; final beat can add search/filter click if needed.",
     0.77, 5.98, 11.8, 0.55, size=10.2, color=MUTED, spacing=1.08)
footer(s, 9)

# ---------------------------------------------------------------------------
# 10. S08 Climax + minimal end card
# ---------------------------------------------------------------------------
s = add_slide()
header(s, "SHOT S08", "0:54–1:00", "Climax + Minimal End Card", "Wide evolved multi-world action → hard cut to minimal logo/title/v1.4 card (no links or extra text)")
pic_fit(s, STILLS / "s08_climax.png", 0.55, 1.75, 5.95, 3.35)
pic_fit(s, STILLS / "r2_endcard_minimal.png", 6.85, 1.75, 5.95, 3.35)
tbox(s, "Wide evolved system with Life + Trails + civ links + bloom (HUD off)", 0.55, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
tbox(s, "Minimal end card: logo + underlined title + violet v1.4 only", 6.85, 5.17, 5.95, 0.28,
     size=10.2, color=MUTED, align=PP_ALIGN.CENTER)
rect(s, 0.55, 5.60, 12.25, 1.10, PANEL, RGBColor(45, 45, 60), radius=True)
tbox(s, "LOOK / NOTES", 0.77, 5.72, 3.0, 0.22, size=10.2, color=VIOLET, bold=True)
tbox(s, "No links/QR/date/platform text in the trailer — release details go in the description. End card is just logo, 'GRAVITY SIMULATOR', violet v1.4. Final climax: denser evolved worlds/trails/bloom over wide pull-back.",
     0.77, 5.98, 11.8, 0.55, size=10.2, color=MUTED, spacing=1.08)
footer(s, 10)

# ---------------------------------------------------------------------------
# 11. Feedback applied / review points
# ---------------------------------------------------------------------------
s = add_slide()
tbox(s, "ROUND 1 FEEDBACK  →  ROUND 2 CHANGES", 0.55, 0.34, 9.0, 0.3, size=11.5, color=VIOLET, bold=True)
tbox(s, "What changed in this storyboard", 0.55, 0.65, 12.2, 0.55, size=27, color=WHITE, bold=True)
changes = [
    ("1  Black hole action", "Star + inner worlds now torn apart in huge luminous debris arc (S02)."),
    ("2  Moon orbits host", "New Jove + Luna orbital scene: moon moves around warm gas giant; ship rides Luna; orbit trail visible across frames (S02)."),
    ("3  Hide GUI", "HUD hidden on S01–S06 & S08; only S07 shows UI because UI is the feature; Generate System still shows in-world preview labels."),
    ("4  Minimal info", "No links/QR/date/extra text; end card reduced to logo + title + violet v1.4; details go in description."),
    ("5  Remove Living Worlds", "Living Worlds cold open removed; trailer opens on an action title card and piles on action shots."),
    ("6  Mix up layers", "Binary stars for Gravity Potential / Temperature / Gravity Vectors; white-dwarf Habitability; resonance Trails; evolved Life."),
    ("7  Resonance trails", "Trails captured at timestep 50 over a 1:2:4 resonant planetary chain — long multi-orbit timelapse arcs (S06)."),
    ("8  Title card over action", "S01 opens with minimal title/v1.4 over black-hole stellar disruption (or magnetar Roche alt.) — no captions."),
]
y = 1.48
for title, body in changes:
    rect(s, 0.55, y, 0.06, 0.54, VIOLET)
    tbox(s, title, 0.78, y - 0.02, 2.45, 0.28, size=11.8, color=WHITE, bold=True)
    tbox(s, body, 3.25, y - 0.02, 9.5, 0.54, size=10.2, color=MUTED, spacing=1.05)
    y += 0.64
tbox(s, "Review: ship-vs-moon scale • moon orbit framing/trails • collision exposure • Generate result density • layer-name headers • keep/drop F5/F7 beat.",
     0.55, 6.72, 12.2, 0.26, size=9.3, color=CYAN)
footer(s, 11)

prs.save(OUT)
print("saved", OUT, OUT.stat().st_size)
