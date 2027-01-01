"""The five versions of each shot, to choose from: list, videos and overview. Uses the newest finished take of each.

    python trailer/trailer1.5/choices.py            captures/broll15/choices.json, captures/choices/shot01.mp4 ... and overview.png
    python trailer/trailer1.5/choices.py 5 8        only the videos of these shots (choices.json and overview.png are always made anew)
    python trailer/trailer1.5/choices.py --new      the second round: new_shot03.mp4 ... and overview_new.png
    python trailer/trailer1.5/choices.py --again    filmed again with captures/film_15: new_features.mp4 (shots 16 and 17) and reshoot_overview.png (old and new take of each shot)
    python trailer/trailer1.5/choices.py --list     only choices.json and overview.png
"""
import json, re, subprocess, sys
from multiprocessing import Pool
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent / "edit"))
import cut
from cut import CHOICES, FPS, RAW, REPO, Take, key
from PIL import Image, ImageDraw, ImageFont

OUT = cut.ROOT / "captures" / "choices"
ALL = "ABCDE"
NEW = {"3": "FGHIJ", "4": "EF", "5": "CK", "6": "FGH", "9": "FGHIJ", "13": "FGH", "15": "FGH"}      # the second round, in videos of its own (--new)
CHOSEN = {"1": "C", "2": "D", "3": "F", "4": "F", "5": "K", "6": "F", "7": "E", "8": "A", "9": "G", "10a": "E", "10b": "E", "11": "A", "12": "A", "13": "F", "14": "D", "15": "F"}      # by the user; 3, 4, 6, 13, 15 are still open
FINAL = {"1": "C", "2": "D", "3": "F", "4": "F", "5": "K", "6": "H", "7": "E", "8": "A", "9": "G", "10a": "E", "10b": "E", "11": "A", "12": "A", "13": "G", "14": "D", "15": "H"}      # trailer_1.5_final.mp4; filmed again: C2, D2 ...
THEME = ("3", "4", "5")      # share a header
THE_CUT = {"2": ("2_ice", "2_lava", "2_gold", "2_giant"), "15": ("15_methane", "15_sulphur", "15_gold")}      # clips of A, where takes.py has more

# What is different, in plain words
WHAT = json.loads((Path(__file__).resolve().parent / "choices_text.json").read_text(encoding="utf8"))

# Useful moments that are not in the take, and "start" (second at which the used part begins) where it is not that of A
MOMENTS = {("3", "A"): {"all ice": 9.13}}

MANY = {"1": (.03, .31, .52, .95)}      # several moments of one clip
BEST = {"3": .55, "4": .80, "5": .90, "8": .97, "9": .74, "10": .62, "12": .97, "13": .97, "14": .5}      # most telling moment, as a share of the shot


def clips_of(shot):
    """version -> its clips in order"""
    sys.path.insert(0, str(cut.ROOT)); from versions import JOBS
    found = {}
    for clip, v in JOBS:
        head = {"10_hole": "10a", "10_supernova": "10b"}.get(clip, clip.split("_")[0])
        if head == shot and (v != "A" or clip in THE_CUT.get(shot, (clip,))): found.setdefault(v, []).append(clip)
    from versions import SAME
    for (clip, v) in SAME:
        if clip.split("_")[0] == shot and clip not in found.setdefault(v, []): found[v].append(clip)
    if "A" in found and shot in THE_CUT: found["A"] = list(THE_CUT[shot])
    return found


def newest(clip, v):
    from versions import SAME
    v = SAME.get((clip, v), v)
    names = [p.name[:-len(".frames.json")] for p in RAW.glob("*.frames.json") if key(p.name[:-len(".frames.json")]) == f"{clip}_{v}".lower()]
    return max(names, key=lambda n: int(n.rsplit("_take", 1)[1]), default=None)


def collect():
    from versions import EMPHASIS
    data = {}
    for shot in [str(n) for n in range(1, 10)] + ["10a", "10b"] + [str(n) for n in range(11, 18)]:
        for v, clips in sorted(clips_of(shot).items()):
            stems = [newest(c, v) for c in clips]
            if not all(stems): continue
            es = []
            for n, s in enumerate(stems): t = Take(s, MOMENTS.get((shot, v), {})); es.append(dict(take=s, seconds=round(t.dur, 2), moments=t.marks, **(dict(emphasis=EMPHASIS[clips[n], v]) if (clips[n], v) in EMPHASIS else {})))
            data.setdefault(shot, {})[v] = dict(different=WHAT.get(shot + v, ""), clips=es)
    CHOICES.write_text(json.dumps(data, indent=1), encoding="utf8", newline="\n"); return data


def plans(data, letters=ALL, others=None):
    """The cut with version A of all shots, with B ... (what is not there: A, or the chosen one)."""
    return {v: cut.plan({k: v if v in data[k] and (not others or v in NEW.get(k, "")) else (others or {}).get(k, "A") for k in data}) for v in letters}


def video(shot, data, cuts, pool, letters=ALL, name="shot"):
    """All versions one after the other, exactly as they would be in the cut, with header."""
    keys = ["10a", "10b"] if shot == "10" else [shot]; tmp = OUT / f"_parts{shot}"; tmp.mkdir(parents=True, exist_ok=True); jobs = []; report = []
    for v in letters:
        if any(v not in data.get(k, {}) for k in keys): continue
        segs, notes, total = cuts[v]; mine = [s for s in segs if s["shot"] == int(shot)]; names = {s["take"] for s in mine}
        where, heads = cut.places([s for s in segs if str(s["shot"]) in THEME] if shot in THEME else mine, pool) if shot not in ("10", "14") else ({}, [])
        groups = {g[0] for g in cut.HEAD_GROUPS if any(s["b0"] < h[1] and (s["b1"] or 999) > h[0] for h in cut.HEADERS if h[0] in g for s in mine)}
        report.append((v, [(h["place"], h["covered"]) for h in heads if h["beat"] in groups], [n for n in notes if any(x in n for x in names)]))
        for s in mine:
            s["label"] = f"{shot} {v}"
            for a in range(s["f0"], s["f1"], 180): jobs.append((0, s, a, min(a + 180, s["f1"]), where, total, 720, tmp / f"{len(jobs):03d}.mp4"))
    pool.map(cut.render, jobs, chunksize=1); (tmp / "list.txt").write_text("".join(f"file '{j[-1].name}'\n" for j in jobs)); out = OUT / f"{name}{int(shot):02d}.mp4"
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-i", str(tmp / "list.txt"), "-c", "copy", "-movflags", "+faststart", str(out)], check=True)
    for p in tmp.iterdir(): p.unlink()
    tmp.rmdir(); print(out.name, f"{out.stat().st_size / 1e6:.1f} MB", report, flush=True)


def picture(stem, second):
    r = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", f"{second:.3f}", "-i", str(RAW / f"{stem}.mkv"), "-frames:v", "1", "-s", "960x540", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
    return Image.frombytes("RGB", (960, 540), r)


def cell(shot, v, data, segs, W=480, H=270):
    """One picture that tells the most about a version, or several of its clips."""
    segs = [s for s in segs if s["shot"] == int(re.sub("[ab]", "", shot)) and s["take"] in [e["take"] for e in data[shot][v]["clips"]]]
    def one(s, share): times, src = zip(*s["keys"]); a, b = times[0], times[-1]; return picture(s["take"], cut.source(s, a + (b - a) * share))
    parts = [(s, .5) for s in segs] if len(segs) > 1 else [(segs[0], k) for k in MANY.get(shot, ())]
    if segs[0].get("emphasis"):      # one world, large, with what is emphasised
        g0 = segs[0]; t = (g0["f1"] - g0["f0"]) / FPS * .9; second = cut.source(g0, t); row = json.loads((RAW / f"{g0['take']}.frames.json").read_text())["frames"][round(second * FPS)]
        im = Image.fromarray(cut.emphasise(cut.np.array(picture(g0["take"], second)), row, g0["emphasis"], t, .5)).resize((W, H), Image.Resampling.LANCZOS); parts = ()
    elif not parts: im = one(segs[0], BEST.get(shot, BEST.get(shot[:2], .5)) if shot != "10a" else .7).resize((W, H), Image.Resampling.LANCZOS)
    else:
        im = Image.new("RGB", (W, H))
        for i, (s, share) in enumerate(parts): im.paste(one(s, share).resize((W // 2, H // 2), Image.Resampling.LANCZOS), (i % 2 * W // 2, i // 2 * H // 2))
    if parts: d = ImageDraw.Draw(im); d.line((W // 2, 0, W // 2, H), fill=(70, 70, 76)); d.line((0, H // 2, W, H // 2), fill=(70, 70, 76))
    return im


def overview(data, cuts, new=False):
    """A row for each shot, a picture for each version; for shots of several clips all of them."""
    W, H, L = 480, 270, 90; rows = list(NEW) if new else [str(n) for n in range(1, 10)] + ["10a", "10b"] + [str(n) for n in range(11, 16)]; big = Image.new("RGB", (L + 5 * W, len(rows) * (H + 26)), (18, 18, 22)); g = ImageDraw.Draw(big)
    f = lambda s: ImageFont.truetype(str(REPO / "resources" / "sansation.ttf"), s)
    for y, shot in enumerate(rows):
        g.text((12, y * (H + 26) + 110), shot, font=f(44), fill=(245, 245, 245))
        for x, v in enumerate(NEW[shot] if new else ALL):
            if v not in data.get(shot, {}): continue
            im = cell(shot, v, data, cuts[v][0])
            X, Y = L + x * W, y * (H + 26); big.paste(im, (X, Y)); g.rectangle((X, Y, X + W - 1, Y + H - 1), outline=(70, 70, 76)); g.text((X + 8, Y + 4), f"{shot} {v}", font=f(26), fill=(64, 214, 120)); g.text((X + 6, Y + H + 4), data[shot][v]["different"][:74], font=f(14), fill=(208, 208, 216))
    big.save(OUT / ("overview_new.png" if new else "overview.png"))


def again(data):
    """Old and new take of each shot side by side, two shots in a row."""
    W, H = 480, 270; old, new = (cut.plan({k: v + n for k, v in FINAL.items()})[0] for n in ("", "2")); f = lambda s: ImageFont.truetype(str(REPO / "resources" / "sansation.ttf"), s)
    big = Image.new("RGB", (4 * W + 24, 8 * (H + 8)), (18, 18, 22)); g = ImageDraw.Draw(big)
    for n, (shot, v) in enumerate(FINAL.items()):
        for k, (segs, name) in enumerate(((old, v), (new, v + "2"))):
            X, Y = (n % 2) * (2 * W + 24) + k * W, n // 2 * (H + 8); big.paste(cell(shot, name, data, segs), (X, Y)); g.rectangle((X, Y, X + W - 1, Y + H - 1), outline=(70, 70, 76)); g.text((X + 8, Y + 4), f"{shot} {name}" + (" new" if k else ""), font=f(26), fill=(64, 214, 120), stroke_width=2, stroke_fill=(0, 0, 0))
    big.save(OUT / "reshoot_overview.png")


def features(data, pool):
    cut.use_long(); names = [v for v in "ABCDEFG" if v in data["16"] or v in data["17"]]; cuts = {v: cut.plan({k: v if v in data[k] else "A" for k in ("16", "17")} | {k: v + "2" for k, v in FINAL.items()}) for v in names}; parts = []
    for s in ("16", "17"): video(s, data, cuts, pool, names, "_part"); parts.append(OUT / f"_part{s}.mp4")
    (OUT / "_list.txt").write_text("".join(f"file '{q.name}'\n" for q in parts)); subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-i", str(OUT / "_list.txt"), "-c", "copy", "-movflags", "+faststart", str(OUT / "new_features.mp4")], check=True)
    for q in parts + [OUT / "_list.txt"]: q.unlink()


if __name__ == "__main__":
    if "--again" in sys.argv:
        OUT.mkdir(parents=True, exist_ok=True); data = collect(); again(data)
        with Pool(8) as pool: features(data, pool)
        sys.exit()
    OUT.mkdir(parents=True, exist_ok=True); data = collect(); new = "--new" in sys.argv; cuts = plans(data, "CEFGHIJK", CHOSEN) if new else plans(data); shots = [a for a in sys.argv[1:] if not a.startswith("-")]
    if "--list" not in sys.argv:
        with Pool(8) as pool:
            for s in shots or (NEW if new else [str(n) for n in range(1, 16)]):
                if s in data or s + "a" in data: video(s, data, cuts, pool, *((NEW[s], "new_shot") if new else ()))
    overview(data, cuts, new)
