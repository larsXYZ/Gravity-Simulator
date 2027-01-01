"""Trailer 1.5 edit: every cut sits on a beat of the track (90 BPM, first downbeat at 0.0737 s).

    python trailer/trailer1.5/edit/cut.py --preview    960x540  -> trailer/trailer1.5/captures/trailer/preview.mp4
    python trailer/trailer1.5/edit/cut.py              1920x1080 @ 60 -> .../captures/trailer/trailer_1.5.mp4
    python trailer/trailer1.5/edit/cut.py --pick "1B 2A 10aC" --name preview_mine --preview     with these versions of the shots (all others A)
    python trailer/trailer1.5/edit/cut.py --clip 9 --pick "..." --name shot9     only this shot and a second of the next, 720p with music (--part 66-75: these seconds of the film instead)
    python trailer/trailer1.5/edit/check.py [--preview] [--name preview_mine]        checks and contact sheet

Takes: captures/broll15/best.json names the take of a clip; without an entry the newest finished one is used.
With --pick the takes come from captures/broll15/choices.json instead (five versions A to E of each shot, see choices.py; 10a hole, 10b supernova).
Moments (impact, breakup, flash, click ...) are read from the take itself, so a new take only needs this to be run again.
Places in the song and the film are counted in beats (4 = 1 bar = 2.667 s).
"""
import json, re, subprocess, sys, time
from multiprocessing import Pool
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]; REPO = ROOT.parents[1]
RAW = ROOT / "captures" / "broll15" / "raw"
BEST = RAW.parent / "best.json"
CHOICES = RAW.parent / "choices.json"
OUT = ROOT / "captures" / "trailer"
SONG = ROOT / "bensound-cozycoffeehouse.mp3"
FPS = 60
BEAT, ZERO = 0.666667, 0.0737
GREEN = (64, 214, 120)
at = lambda beat: ZERO + beat * BEAT
frame_of = lambda beat: 0 if beat == 0 else round(at(beat) * FPS)

# Song bars used, in order; a jump happens just before the downbeat
MUSIC, SEAM, XFADE = [(0, 16), (12, 28), (38, None)], .07, .03
JOINS = [64, 128]              # film beats at which the song jumps
LAST_NOTE = 128 + 8            # song bar 40 = film beat 136
LONG = False                   # with the gas clouds (16) and a world of one's own (17): use_long(); 2: also more time for what is torn apart (9G3): use_long(2); 3: that without the black hole (10a-): use_long(3)
END_BEAT, END_MAX = 128, 8.2   # end card: from this beat, at most this long (the ring has died away by then)


# ---------------------------------------------------------------- takes

def key(name):
    """'shot02_ice_take2.mkv', '2_ice' -> '2_ice'"""
    s = re.sub(r"(\.mkv|_take\d+)", "", str(name).lower()); s = re.sub(r"^shot", "", s)
    return re.sub(r"^0+(?=\d)", "", s)


def takes():
    """clip key -> (take stem, dict of moments from best.json)"""
    found = {}
    for p in RAW.glob("*.frames.json"):
        stem = p.name[:-len(".frames.json")]
        if not (RAW / f"{stem}.mkv").exists(): continue
        k, n = key(stem), int(stem.rsplit("_take", 1)[1])
        if k not in found or n > found[k][0]: found[k] = (n, stem)
    chosen = {k: (v[1], {}) for k, v in found.items()}
    if BEST.exists():
        try:
            data = json.loads(BEST.read_text(encoding="utf8"))
            data = data.get("clips", data) if isinstance(data, dict) else {d["clip"]: d for d in data}
            for name, e in data.items():
                k = key(name); e = e if isinstance(e, dict) else {"take": e}
                t = e.get("take", e.get("file"))
                if t is None: continue
                stem = Path(str(t)).name.replace(".mkv", "")
                if stem.isdigit() or re.fullmatch(r"take\d+", stem): stem = (found[k][1].rsplit("_take", 1)[0] if k in found else "shot" + name) + "_take" + stem.replace("take", "")
                if (RAW / f"{stem}.frames.json").exists() and (RAW / f"{stem}.mkv").exists():
                    m = e.get("moments") or {}
                    chosen[k] = (stem, m if isinstance(m, dict) else {})
                else: print(f"best.json: {name} -> {stem} not finished, newest take used")
        except Exception as x: print("best.json not read:", x)
    return chosen


class Take:
    def __init__(s, stem, moments):
        d = json.loads((RAW / f"{stem}.frames.json").read_text()); s.stem = stem; s.rows = d["frames"]
        s.dur = len(s.rows) / FPS; s.marks = dict(d.get("marks", {})); s.marks.update({k: v for k, v in moments.items() if isinstance(v, (int, float))})

    def jump(s, what):
        """Time of the impact (a body suddenly much hotter) or of a star's death (a body gone)."""
        prev = {}
        for i, r in enumerate(s.rows):
            now = r["bodies"]
            for b, v in prev.items():
                if what == "death" and b not in now: return i / FPS
                if what == "impact" and b in now and now[b]["temp"] - v["temp"] > 150: return i / FPS
            prev = now
        return None

    def moment(s, name, default, *also):
        for n in (name,) + also:
            if n in s.marks: return float(s.marks[n])
        if name in ("impact", "death"):
            t = s.jump(name)
            if t is not None: return t
        print(f"!! {s.stem}: moment '{name}' not found, using {default}")
        return default


# ---------------------------------------------------------------- the cut

def parse_picks(text):
    """'1B 2A 10aC 10D' -> {'1': 'B', '2': 'A', '10a': 'D', '10b': 'D'}"""
    picks = {}
    for w in text.split():
        m = re.fullmatch(r"0*(\d+)([ab]?)([A-Z]\d?)|0*(10)(a)(-)", w)
        if not m: raise SystemExit(f"--pick: '{w}' is not a shot and a version such as C or C2")
        m = [None, *(g for g in m.groups() if g is not None)]      # 10a-: without the black hole
        for k in ([m[1] + m[2]] if m[1] != "10" or m[2] else ["10a", "10b"]): picks[k] = m[3]
    return picks


def plan(picks=None):
    """[segment]: beats b0..b1 of the film, take, source keys [(seconds in the segment, source second)], options.
    picks: shot -> version of choices.json (without: best.json, the first cut)."""
    T = {k: Take(*v) for k, v in takes().items()}
    segs, notes, marked = [], [], {}
    choices = json.loads(CHOICES.read_text(encoding="utf8")) if picks is not None else {}
    if set(picks or ()) - set(choices): raise SystemExit(f"no versions of shot {set(picks) - set(choices)} in choices.json")

    def clips(shot, *names):
        """The clips of a shot in their order: of the picked version, else these."""
        if shot not in choices: return names
        found = []
        if picks.get(shot, "A") not in choices[shot]: raise SystemExit(f"shot {shot} has no version {picks.get(shot, 'A')} in choices.json: {' '.join(choices[shot])}")
        for e in choices[shot][picks.get(shot, "A")]["clips"]: k = key(e["take"]); k += "/" + picks.get(shot, "A"); T[k] = Take(e["take"], e.get("moments", {})); found.append(k); marked[k] = e.get("emphasis")
        return found

    def seg(b0, b1, clip, keys, shot, **o):
        t = T[clip]; length = (frame_of(b1) if b1 else 0) / FPS - frame_of(b0) / FPS
        segs.append(dict(b0=b0, b1=b1, take=t.stem, keys=keys, shot=shot, dur=t.dur, emphasis=marked.get(clip), **o))

    def real(b0, b1, clip, start, shot, speed=1.0, **o):
        length = (b1 - b0) * BEAT; t = T[clip]; start = t.marks.get("start", start)      # a version can say itself which part is used
        s0 = max(0.0, min(start, t.dur - length * speed - .02))
        if t.dur < length * speed + .02: speed = (t.dur - .02) / length; notes.append(f"{t.stem} too short: played at {speed:.2f}x")
        seg(b0, b1, clip, [(0, s0), (length, s0 + length * speed)], shot, **o)

    def on_beat(b0, b1, clip, moment, beat, shot, **o):
        """Real speed, with the moment on the beat 'beat' of the shot."""
        t = T[clip]; want = moment - beat * BEAT; s0 = max(0.0, min(want, t.dur - (b1 - b0) * BEAT - .02))
        if abs(s0 - want) > .02: notes.append(f"{t.stem}: moment at {moment:.2f} s lands {want - s0:+.2f} s off its beat")
        real(b0, b1, clip, s0, shot, **o)

    # 1: the opening. Impact on a beat; the flight before it may run up to 1.2x so that the whole system is seen
    c, = clips("1", "1"); t = T[c]; hit = t.moment("impact", 6.7)
    bi = min(range(9, 13), key=lambda b: abs(hit - at(b))) if hit < 7.5 else 10
    # stretches of the flight with next to nothing in the picture run three times as fast as the rest
    step = .1; pics = small_frames(dict(take=t.stem, keys=[(0, 0), (hit, hit)]), step); n = int(round(hit / step))
    w = np.array([.33 if i < len(pics) and (pics[i] > 30).sum() < 60 else 1.0 for i in range(n)]) * (hit / n)
    total_w = np.r_[0, np.cumsum(w)]; src = np.linspace(0, hit, n + 1)
    skip = max(0.0, total_w[-1] - 1.2 * at(bi)); s0 = float(np.interp(skip, total_w, src)); speed = (total_w[-1] - skip) / at(bi)
    flight = [(float((c - skip) / speed), float(q)) for c, q in zip(total_w, src) if c > skip]
    end = frame_of(20) / FPS; rest = hit + (end - at(bi))
    if rest > t.dur - .02: notes.append(f"{t.stem} too short for the opening")
    seg(0, 20, c, [(0, s0)] + flight + [(end, min(rest, t.dur - .02))], 1)
    # 2: four worlds, two beats each
    for i, c in enumerate(clips("2", "2_ice", "2_lava", "2_gold", "2_giant")): real(20 + 2 * i, 22 + 2 * i, c, 1.5, 2)
    # 3, 4: freezing and melting (4 runs a little fast, from the sea to the glow)
    c, = clips("3", "3"); ice = T[c].marks.get("all ice", 9.13)                  # ends just after the sea has closed
    real(28, 36, c, ice + .2 - 8 * BEAT, 3)
    c, = clips("4", "4"); real(36, 44, c, 1.8, 4, speed=1.22)
    # 5: impact with the info window
    c, = clips("5", "5"); on_beat(44, 56, c, T[c].moment("impact", 3.07, "hit"), 4, 5)
    # 6: life in the ice, the sea, the clouds
    for (b0, b1), c in zip(((56, 59), (59, 62), (62, 64)), clips("6", "6_ice", "6_sea", "6_giant")): real(b0, b1, c, 1.2, 6)
    # 7: colours, one beat each
    for i, c in enumerate(clips("7", "7_purple", "7_olive", "7_green", "7_red")): real(64 + i, 65 + i, c, 1.5, 7)
    # 15: forms of life, two beats each
    for i, c in enumerate(clips("15", "15_methane", "15_sulphur", "15_gold")): real(68 + 2 * i, 70 + 2 * i, c, 1.2, 15)
    # 8: colonies; the ship lands on bar 20
    c, = clips("8", "8"); on_beat(74, 84, c, T[c].moment("colony", 6.97), 6, 8)
    # 9: torn apart, on bar 23 (LONG 2: 24, with 9K 23 again and more time for what comes after)
    n = 104 if LONG == 3 else 102 if LONG == 2 else 96
    c, = clips("9", "9"); on_beat(84, n, c, T[c].moment("torn", 7.77, "breakup"), BREAKUP_BEAT.get((picks or {}).get("9"), 12) if LONG >= 2 else 8, 9)
    # 10: star at the black hole (LONG 2: from the moment it is torn open), then the supernova: the burst on bar 25 (27)
    # LONG 3: no black hole; 9 has two beats more, the star four before its burst, which stays on beat 108
    if LONG != 3: c, = clips("10a", "10_hole"); m = 5 if LONG == 2 else 3; real(n, n + m, c, 2.08 if LONG == 2 else 3.8, 10); n += m
    c, = clips("10b", "10_supernova"); m = 4 if LONG == 3 else 1; on_beat(n, n + m + 3, c, T[c].moment("death", 2.98, "flash", "supernova", "burst"), m, 10, flash=1); n += m + 3
    if LONG:      # 16: gas clouds become a star, on bar 27 (29)
        c, = clips("16", "16"); on_beat(n, n + 8, c, T[c].moment("star", 6.0), 5, 16); n += 8
    # 11: one system, one layer after the other, without a jump in the motion
    for i, c in enumerate(clips("11", "11_orbit", "11_roche", "11_lagrange")): real(n + 3 * i, n + 3 + 3 * i, c, 1.0 + 3 * i * BEAT, 11)
    if LONG:      # 17: a world of one's own
        c, = clips("17", "17"); real(n + 9, n + 19, c, 1.0, 17, mouse=True)
    # 12: the throw: let go on the fourth beat
    c, = clips("12", "12"); on_beat(*((n + 19, n + 25) if LONG else (112, 120)), c, T[c].moment("thrown", 2.65), 3, 12, mouse=True)
    # 13: the menu click on the fourth beat
    c, = clips("13", "13"); on_beat(END_BEAT - 8, END_BEAT, c, T[c].moment("click", 3.3), 3, 13, mouse=True)
    # 14: end card
    c, = clips("14", "14"); t = T[c]; length = min(END_MAX, t.dur - .02)
    end_f = round((at(END_BEAT) + length) * FPS)
    segs.append(dict(b0=END_BEAT, b1=None, take=t.stem, keys=[(0, 0), (length, length)], shot=14, dur=t.dur))
    for s in segs: s["long"] = LONG; s["f0"] = frame_of(s["b0"]); s["f1"] = end_f if s["b1"] is None else frame_of(s["b1"])
    return segs, notes, end_f


# Headers: beats from..to, lines (text, size, colour), places to try in this order
BIG, SMALL = 70, 50
WHITE, GREY = (245, 245, 245), (208, 208, 216)
big = lambda t: (t, BIG, WHITE)
small = lambda t: (t, SMALL, GREY)
you = lambda t: [small("You can now"), big(t)]
HEADERS = [
    (20, 28, [big("Planets"), small("have been reworked")], "bl tl br tr"),
    (28, 36, [big("Worlds now change"), big("over time")], "bl tl br br* bl* tr"),      # one theme: freezing, drying or melting, an impact
    (36, 44, [big("Worlds now change"), big("over time")], "bl tl br br* bl* tr"),
    (44, 56, [big("Worlds now change"), big("over time")], "bl tl br br* bl* tr"),
    (56, 64, [big("Life can now start"), big("in many places")], "tl bl tr br"),
    (64, 68, [big("Life takes its colour"), big("from its star")], "bl br tr tl"),
    (68, 74, [big("Life now comes"), big("in different forms")], "bl tl br tr"),
    (77, 84, [big("Civilizations spread"), big("from world to world")], "tl bl tr br"),
    (84, 96, [big("Tidal forces"), small("have been improved")], "bl tr br tl"),
    (103, 106, [big("New layers"), ("Orbit", SMALL, GREEN)], "tl bl tr br"),
    (106, 109, [big("New layers"), ("Roche limit", SMALL, GREEN)], "tl bl tr br"),
    (109, 112, [big("New layers"), ("Lagrange points", SMALL, GREEN)], "tl bl tr br"),
    (112, 120, you("throw whole systems"), "tl bl tr br"),
    (123, 128, you("save your own scenarios"), "tl bl tr br"),
]
HEAD_GROUPS = [(20,), (28, 36, 44), (56,), (64,), (68,), (77,), (84,), (103, 106, 109), (112,), (123,)]   # one place each
FOLLOWS = {36: 28, 44: 36, 106: 103, 109: 106}      # the same header goes on: it does not leave, unless its place changes
TITLE = (16, 20)               # beats


BREAKUP_BEAT = {"G3": 12, "K": 8, "K2": 8, "K3": 8}      # the versions of 9 that are 18 (K2: 20) beats long, and the beat of the shot on which the world bursts


def use_long(on=True):
    """The trailer with the two shots of the new features, the same up to the supernova and 20 beats more; the throw is two beats shorter. The song jumps from its bar 24 to 30 (its chords repeat every 2 bars)."""
    global LONG, MUSIC, LAST_NOTE, END_BEAT
    if on == LONG: return
    assert on and not LONG; LONG = on; MUSIC = [(0, 16), (12, 24), (30, None)]; JOINS[:] = [64, 112]; END_BEAT = 144; LAST_NOTE = 152
    HEADERS[:] = [h for h in HEADERS if h[0] < 103] + [(103, 111, [big("Gas clouds now grow"), big("into giants and stars")], "bl tl br tr")] \
        + [(h[0] + 8, h[1] + 8, *h[2:]) for h in HEADERS if 103 <= h[0] < 112] + [(120, 130, you("make your own worlds"), "bl br br* tl tr"), (130, 136, *HEADERS[-2][2:]), (139, 144, *HEADERS[-1][2:])]
    HEAD_GROUPS[-3:] = [(103,), (111, 114, 117), (120,), (130,), (139,)]
    del FOLLOWS[106], FOLLOWS[109]; FOLLOWS.update({114: 111, 117: 114})
    if on >= 2:      # 9 takes 18 beats instead of 12, the black hole 5 instead of 3. The song goes back two bars more at its first jump, so all from the supernova on has the same music as before
        MUSIC[1] = (10, 24); JOINS[1] += 8; END_BEAT += 8; LAST_NOTE += 8; later = lambda b: b + 8 if b > 84 else b
        HEADERS[:] = [(later(h[0]), h[1] + (8 if on == 3 else 6) if h[0] == 84 else later(h[1]), *h[2:]) for h in HEADERS]; HEAD_GROUPS[:] = [tuple(map(later, g)) for g in HEAD_GROUPS]
        moved = {later(a): later(b) for a, b in FOLLOWS.items()}; FOLLOWS.clear(); FOLLOWS.update(moved)


def how_long(picks): return True if picks.get("9") not in BREAKUP_BEAT else 3 if picks.get("10a") == "-" else 2


PAD, EDGE_X, EDGE_Y = 24, 120, 70


def font(s, K): return ImageFont.truetype(str(REPO / "resources" / "sansation.ttf"), round(s * K))


def layer(draw, W, H, K):
    """RGBA text layer with a soft dark halo -> (box, premultiplied rgb, alpha)."""
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); draw(ImageDraw.Draw(im))
    a = im.getchannel("A").filter(ImageFilter.GaussianBlur(10 * K)).point(lambda v: min(150, v * 2))
    halo = Image.new("RGBA", (W, H), (0, 0, 0, 255)); halo.putalpha(a)
    arr = np.asarray(Image.alpha_composite(halo, im), np.float32)
    ys, xs = np.nonzero(arr[..., 3]); box = (slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1)); arr = arr[box]
    al = arr[..., 3:] / 255
    return box, arr[..., :3] * al, al


def size_of(lines):
    """Width and height of a header block in 1920x1080 pixels."""
    w = max(font(z, 1).getlength(t) for t, z, c in lines)
    return w, sum(z * 1.22 + 4 for t, z, c in lines) + 14


def corner(where, w, h):
    ey = 24 if where.endswith("*") else EDGE_Y              # *: closer to the edge, to get under a window
    return (EDGE_X if where[1] == "l" else 1920 - EDGE_X - w), (ey if where[0] == "t" else 1080 - ey - h)


def header(lines, where, W, H):
    K = W / 1920; w, h = size_of(lines); x, y = corner(where, w, h); right = where[1] == "r"
    def d(g):
        yy = y * K
        for t, z, c in lines:
            f = font(z, K); g.text(((x + w) * K if right else x * K, yy), t, font=f, fill=c + (255,), anchor="ra" if right else "la"); yy += (z * 1.22 + 4) * K
        lw = max(font(z, K).getlength(t) for t, z, c in lines)
        x0 = (x + w) * K - lw if right else x * K
        g.rectangle((x0, yy + 9 * K, x0 + lw, yy + 12 * K), fill=GREEN + (255,))
    return layer(d, W, H, K)


def title(W, H):
    K = W / 1920; x = EDGE_X * K
    def d(g):
        for i, t in enumerate(("GRAVITY", "SIMULATOR")): g.text((x, (340 + 140 * i) * K), t, font=font(118, K), fill=WHITE + (255,))
        x1 = x + font(118, K).getlength("SIMULATOR")
        g.rectangle((x, 640 * K, x1, 645 * K), fill=GREEN + (255,)); g.text((x, 672 * K), "1.5", font=font(72, K), fill=GREEN + (255,))
    return layer(d, W, H, K)


# ---------------------------------------------------------------- reading takes

def source(s, t):
    """Source second at t seconds after the segment's first frame."""
    return float(np.interp(t, *zip(*s["keys"])))


def small_frames(s, step=.25):
    """A few pictures of the segment's source, 480x270 luminance."""
    a, b = s["keys"][0][1], s["keys"][-1][1]; n = max(1, round(step * FPS))
    r = subprocess.run(["ffmpeg", "-v", "error", "-threads", "2", "-ss", f"{max(0, a - .5 / FPS):.4f}", "-t", f"{b - a:.3f}", "-i", str(RAW / f"{s['take']}.mkv"),
                        "-vf", f"select=not(mod(n\\,{n})),scale=480:270:flags=fast_bilinear:in_range=pc:in_color_matrix=bt709", "-fps_mode", "passthrough", "-pix_fmt", "gray", "-f", "rawvideo", "-"], capture_output=True).stdout
    return list(np.frombuffer(r, np.uint8).reshape(-1, 270, 480))


def places(segs, pool):
    """For each header the first of its places where the picture is dark and empty (else the emptiest). Headers of a group share one
    place; if the pictures of the theme at beat 28 leave none free, each of its shots gets its own."""
    frames = dict(zip(range(len(segs)), pool.map(small_frames, segs)))
    result = {}; report = []

    def find(hs):
        w = max(size_of(h[2])[0] for h in hs); hh = max(size_of(h[2])[1] for h in hs)
        span = [i for i, s in enumerate(segs) if any(s["b0"] < h[1] and (s["b1"] or 999) > h[0] for h in hs)]
        if not span: return None                             # only some of the shots are asked for
        scores = {}
        for where in hs[0][3].split():
            x, y = corner(where, w, hh); pad = 8 if where.endswith("*") else PAD
            box = (slice(max(0, int(y - pad) // 4), int(y + hh + pad) // 4), slice(max(0, int(x - pad) // 4), int(x + w + pad) // 4))
            pics = []                                       # only the pictures that are seen while the header is
            for i in span:
                g = segs[i]; times, srcs = zip(*g["keys"])
                for k, f in enumerate(frames[i]):
                    T = g["f0"] / FPS + float(np.interp(g["keys"][0][1] + k * .25, srcs, times))
                    if any(at(h[0]) <= T < at(h[1]) for h in hs): pics.append(f)
            scores[where] = max(float((f[box] > 20).mean()) for f in pics)
            if scores[where] < .004: break
        where = min(scores, key=lambda k: (round(scores[k], 2), hs[0][3].index(k)))
        return where, scores[where]

    for group in HEAD_GROUPS:
        hs = [h for h in HEADERS if h[0] in group]; found = find(hs); parts = [hs]
        if found and found[1] > .03 and group[0] == 28: parts = [[h] for h in hs]
        for part in parts:
            found = find(part)
            if not found: continue
            for h in part: result[h[0]] = found[0]
            report.append(dict(text=" ".join(l[0] for l in part[0][2]), beat=part[0][0], place=found[0], covered=round(found[1], 3)))
    return result, report


class Reader:
    """Sequential frame access to a lossless take."""
    def __init__(s, take, t0, W, H):
        s.i = max(0, round(t0 * FPS)) - 1; s.buf = None; s.W, s.H = W, H; s.short = 0
        s.p = subprocess.Popen(["ffmpeg", "-v", "error", "-threads", "2", "-ss", f"{max(0, s.i + 1 - .5) / FPS:.4f}", "-i", str(RAW / f"{take}.mkv"),
                                "-vf", f"scale={W}:{H}:flags=area:in_range=pc:in_color_matrix=bt709", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], stdout=subprocess.PIPE, bufsize=W * H * 3)

    def get(s, i):
        while s.i < i:
            b = s.p.stdout.read(s.W * s.H * 3)
            if len(b) < s.W * s.H * 3: s.short += 1; break
            s.buf = np.frombuffer(b, np.uint8).reshape(s.H, s.W, 3); s.i += 1
        return s.buf


def put(img, lay, op):
    """Lays a text over the picture; only the part under the text is worked on."""
    if op > 0:
        box, rgb, al = lay; img[box] = (img[box] * (1 - al * op) + rgb * op + .5).clip(0, 255).astype(np.uint8)


ramp = lambda t, a, b: min(1., max(0., (t - a) / (b - a)))
smooth = lambda v: v * v * (3 - 2 * v)


def arrow(K):
    """A mouse pointer, twice as large as on a desktop (as review.py draws it)."""
    k = 8; im = Image.new("RGBA", (13 * k, 20 * k), (0, 0, 0, 0)); p = [(1, 1), (1, 16), (4.6, 12.8), (7, 18.4), (9.4, 17.3), (7, 12), (11.8, 11.6)]
    ImageDraw.Draw(im).polygon([(x * k, y * k) for x, y in p], fill=(255, 255, 255, 255)); ImageDraw.Draw(im).line([(x * k, y * k) for x, y in p + p[:2]], fill=(0, 0, 0, 255), width=k, joint="curve")
    return im.resize((round(26 * K), round(40 * K)), Image.Resampling.LANCZOS)


def emphasise(img, row, e, t, K):
    """Draws attention to some rows of the info window (see EMPHASIS in versions.py); their places come from the game, picture by picture."""
    k = smooth(ramp(t, e["beat"] * BEAT, e["beat"] * BEAT + .3)); q = [row["rows"][n] for n in e["rows"] if n in row["rows"]]
    if k <= 0 or not q: return img
    S = row["window"][2] / 298      # size of the window compared with the game
    x0, y0, x1, y1 = min(r[0] for r in q) - 5 * S, min(r[1] for r in q) - 1.5 * S, max(r[0] + r[2] for r in q) + 5 * S, max(r[1] + r[3] for r in q) + 2 * S
    if e.get("width"): x1 = x0 + e["width"] * S
    at_ = lambda *c: [round(v * K) for v in c]
    if e["kind"] == "dim":
        X, Y, W_, H_ = row["window"]; a, b, c, d = at_(X + 3 * S, Y + 21 * S, X + W_ - 3 * S, Y + H_ - 3 * S); l, u, r, o = at_(x0, y0, x1, y1)
        part = img[b:d, a:c].astype(np.float32); keep = np.zeros(part.shape[:2], bool); keep[max(0, u - b):o - b, max(0, l - a):r - a] = True
        faded = part + (228 - part) * .74 * k; faded[keep] = part[keep]; img[b:d, a:c] = (faded + .5).astype(np.uint8); return img
    im = Image.fromarray(img)
    if e["kind"] == "frame":
        g = (1 - k) * 26; line = max(2, round(6 * K)); over = im.copy()
        ImageDraw.Draw(over).rectangle(at_(x0 - g, y0 - g, x1 + g, y1 + g), outline=GREEN, width=line); return np.asarray(Image.blend(im, over, k)).copy()
    # lift: the rows as they are, on their way from the window to their card
    l, u, r, o = at_(x0, y0, x1, y1); X, Y, Z = e["card"]; w, h = (x1 - x0) * (1 + (Z - 1) * k), (y1 - y0) * (1 + (Z - 1) * k)
    x, y = x0 + (X - x0) * k, y0 + (Y - y0) * k; a, b, c, d = at_(x, y, x + w, y + h); card = im.crop((l, u, r, o)).resize((c - a, d - b), Image.Resampling.LANCZOS)
    im.paste(card, (a, b)); ImageDraw.Draw(im).rectangle((a - 1, b - 1, c, d), outline=GREEN, width=max(2, round(5 * K * k))); return np.asarray(im).copy()


def render(job):
    n, s, f0, f1, where, total, PRE, path = job; use_long(s.get("long", False))
    W, H = (1280, 720) if PRE == 720 else (960, 540) if PRE else (1920, 1080); K = W / 1920
    enc = subprocess.Popen(["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
        "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv",
        "-c:v", "libx264", "-preset", "veryfast" if PRE else "slow", "-crf", "20" if PRE else "15", "-threads", "2" if PRE else "4", str(path)], stdin=subprocess.PIPE)
    start = s["f0"] / FPS
    r = Reader(s["take"], source(s, f0 / FPS - start), W, H)
    lays = []
    for b0, b1, lines, _ in HEADERS:
        a, z = frame_of(b0) / FPS, frame_of(b1) / FPS
        if b0 in where and f0 / FPS < z and f1 / FPS > a:
            # the layer names change without the header leaving
            hard_in = b0 in FOLLOWS and where.get(FOLLOWS[b0]) == where[b0]; hard_out = any(p == b0 and where.get(n) == where[b0] for n, p in FOLLOWS.items())
            lays.append((header(lines, where[b0], W, H), a, z, hard_in, hard_out))
    ta, tz = frame_of(TITLE[0]) / FPS, frame_of(TITLE[1]) / FPS
    ttl = title(W, H) if (f0 / FPS < tz and f1 / FPS > ta) or s["shot"] == 14 else None
    rows = json.loads((RAW / f"{s['take']}.frames.json").read_text())["frames"] if s.get("mouse") or s.get("emphasis") else None
    label = s.get("label") and layer(lambda g: g.text((26 * K, 16 * K), s["label"], font=font(38, K), fill=WHITE + (255,)), W, H, K)      # only in the videos to choose from
    hand = arrow(K) if rows and s.get("mouse") else None; total_s = total / FPS
    for f in range(f0, f1):
        T = f / FPS; src = source(s, T - start); i = min(round(src * FPS), round(s["dur"] * FPS) - 1)
        img = r.get(i)
        if hand and rows[i]["mouse"]:
            im = Image.fromarray(img); im.paste(hand, tuple(round(c * K) - 1 for c in rows[i]["mouse"]), hand); img = np.asarray(im)
        img = img.copy()
        if s.get("emphasis"): img = emphasise(img, rows[i], s["emphasis"], T - start, K)
        for lay, a, z, hard_in, hard_out in lays:
            if a <= T < z:
                op = smooth((1 if hard_in else ramp(T, a + .08, a + .33)) * (1 if hard_out else 1 - ramp(T, z - .3, z - .03)))
                put(img, lay, op)
        if ttl:
            if s["shot"] == 14: put(img, ttl, smooth(ramp(T, start + .05, start + .5)))
            else: put(img, ttl, smooth(ramp(T, ta, ta + .15) * (1 - ramp(T, tz - .3, tz - .02))))
        if label: put(img, label, 1)
        fade = smooth(ramp(T, 0, .5)) * (1 - smooth(ramp(T, total_s - 1.2, total_s - .05)) if s["shot"] == 14 else 1)
        if fade < 1: img = (img * fade + .5).astype(np.uint8)
        enc.stdin.write(img.tobytes())
    r.p.kill(); r.p.wait(); enc.stdin.close(); assert enc.wait() == 0
    return r.short


# ---------------------------------------------------------------- music

def music(end):
    """The song with its two jumps, brought to -14 LUFS with true peaks below -1 dB -> wav."""
    wav = OUT / "_music.wav"; fc = ""
    for n, (a, b) in enumerate(MUSIC):
        t0 = at(4 * a) - SEAM if n else 0; t1 = at(4 * b) - SEAM + XFADE if b else 200
        fc += f"[0:a]atrim={t0:.5f}:{t1:.5f},asetpts=PTS-STARTPTS[p{n}];"
    fc += f"[p0][p1]acrossfade=d={XFADE}:c1=qsin:c2=qsin[q];[q][p2]acrossfade=d={XFADE}:c1=qsin:c2=qsin,aresample=48000,apad,atrim=0:{end:.5f},afade=t=out:st={end - .6:.4f}:d=0.6[m]"
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", str(SONG), "-filter_complex", fc, "-map", "[m]", "-c:a", "pcm_f32le", str(wav)], check=True)
    r = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(wav), "-af", "ebur128", "-f", "null", "-"], capture_output=True, text=True).stderr
    lufs = float(re.findall(r"I:\s+(-?[\d.]+) LUFS", r)[-1])
    return wav, f"volume={-14 - lufs:.2f}dB,alimiter=limit=0.82:attack=2:release=60:level=false"


def main(PRE, picks=None, name=None):
    t0 = time.time(); OUT.mkdir(parents=True, exist_ok=True); tag = name or ("preview" if PRE else "trailer_1.5")
    if picks and {"16", "17"} & set(picks): use_long(how_long(picks))
    segs, notes, total = plan(picks)
    parts = OUT / f"_parts_{tag}"; parts.mkdir(exist_ok=True)
    with Pool(10 if PRE else 4) as pool:
        where, heads = places(segs, pool); print(f"headers placed, {time.time() - t0:.0f} s", flush=True)
        jobs = []                                          # long shots in pieces, so that all processes stay busy
        for k, s in enumerate(segs):
            for a in range(s["f0"], s["f1"], 180):
                jobs.append((k, s, a, min(a + 180, s["f1"]), where, total, PRE, parts / f"{len(jobs):03d}.mp4"))
        shorts = {}
        for job, short in zip(jobs, pool.map(render, jobs, chunksize=1)): shorts[job[0]] = shorts.get(job[0], 0) + short
    lst = parts / "list.txt"; lst.write_text("".join(f"file '{j[-1].name}'\n" for j in jobs))
    wav, af = music(total / FPS); out = OUT / f"{tag}.mp4"
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-i", str(lst), "-i", str(wav), "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-af", af, "-ar", "48000",
                    "-c:a", "aac", "-b:a", "320k", "-t", f"{total / FPS:.4f}", "-movflags", "+faststart", str(out)], check=True)
    for p in parts.iterdir(): p.unlink()
    parts.rmdir(); wav.unlink()
    for n, s in enumerate(segs):
        print(f"shot {s['shot']:2d}  beat {s['b0']:5.1f}  {s['f0'] / FPS:7.3f}-{s['f1'] / FPS:7.3f} s  {s['take']:24s} source {s['keys'][0][1]:5.2f}-{s['keys'][-1][1]:5.2f}" + (f"  !! {shorts[n]} frames past the end" if shorts[n] else ""))
    for h in heads: print(f"header beat {h['beat']:3d}  {h['place']}  covered {h['covered']:.3f}  {h['text']}")
    for n in notes: print("note:", n)
    (OUT / f"plan_{tag}.json").write_text(json.dumps(dict(long=LONG, segments=segs, headers=heads, notes=notes, frames=total), indent=1))
    print(f"wrote {out}  {total / FPS:.2f} s, in {time.time() - t0:.0f} s")


def clip(shot, picks, name, part=None):
    """One shot of the cut and a second of the next (or part: from and to in seconds of the film), 1280x720 with its music, to look at on a phone."""
    if {"16", "17"} & set(picks): use_long(how_long(picks))
    segs, notes, total = plan(picks); mine = [s for s in segs if s["shot"] == shot]; f0, f1 = mine[0]["f0"], min(total, mine[-1]["f1"] + FPS)
    if part: f0, f1 = (round(t * FPS) for t in part)
    parts = OUT / f"_parts_{name}"; parts.mkdir(parents=True, exist_ok=True)
    with Pool(6) as pool:
        where, _ = places(segs, pool); jobs = []
        for s in segs:
            for a in range(max(s["f0"], f0), min(s["f1"], f1), 120): jobs.append((0, s, a, min(a + 120, s["f1"], f1), where, total, 720, parts / f"{len(jobs):03d}.mp4"))
        pool.map(render, jobs, chunksize=1)
    (parts / "list.txt").write_text("".join(f"file '{j[-1].name}'\n" for j in jobs)); wav, af = music(total / FPS); out = OUT / f"{name}.mp4"; length = (f1 - f0) / FPS
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-i", str(parts / "list.txt"), "-ss", f"{f0 / FPS:.4f}", "-i", str(wav), "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-af", af + f",afade=t=out:st={length - .5:.3f}:d=0.5", "-ar", "48000",
                    "-c:a", "aac", "-b:a", "192k", "-t", f"{length:.4f}", "-movflags", "+faststart", str(out)], check=True)
    for p in parts.iterdir(): p.unlink()
    parts.rmdir(); wav.unlink(); print(f"wrote {out}  {length:.2f} s", *notes, sep="\n")


if __name__ == "__main__":
    if "--clip" in sys.argv:
        get = lambda n: sys.argv[sys.argv.index(n) + 1]; clip(int(get("--clip")), parse_picks(get("--pick")), get("--name"), list(map(float, get("--part").split("-"))) if "--part" in sys.argv else None); sys.exit()
    option = lambda n: sys.argv[sys.argv.index(n) + 1] if n in sys.argv else None
    main("--preview" in sys.argv, parse_picks(option("--pick")) if "--pick" in sys.argv else None, option("--name"))
