"""Checks a rendered trailer and writes a contact sheet (captures/trailer/sheet.png).

    python trailer/trailer1.5/edit/check.py --preview     checks preview.mp4; without --preview: trailer_1.5.mp4
"""
import json, re, subprocess, sys
import cv2, numpy as np, librosa
import cut
from cut import OUT, FPS, BEAT, ZERO, at, frame_of, HEADERS, HEAD_GROUPS, JOINS, TITLE

tag = sys.argv[sys.argv.index("--name") + 1] if "--name" in sys.argv else "preview" if "--preview" in sys.argv else "trailer_1.5"
V = OUT / f"{tag}.mp4"; plan = json.loads((OUT / f"plan_{tag}.json").read_text()); segs = plan["segments"]
cut.use_long(plan.get("long", False)); LAST_NOTE, END_BEAT = cut.LAST_NOTE, cut.END_BEAT
SHEET = f"sheet_{tag}.png" if "--name" in sys.argv else "sheet.png"; bad = []


def check(ok, text):
    print(("ok    " if ok else "FAIL  ") + text)
    if not ok: bad.append(text)


v = cv2.VideoCapture(str(V)); fr = []
while (r := v.read())[0]: fr.append(cv2.resize(r[1], (480, 270), interpolation=cv2.INTER_AREA))
G = np.array([cv2.cvtColor(f, cv2.COLOR_BGR2GRAY) for f in fr]).astype(np.int16); N = len(G)
d = np.r_[0, [np.abs(G[i] - G[i - 1]).mean() for i in range(1, N)]]

print("-- length and cuts")
check(N == plan["frames"] and 88 <= N / FPS <= (112 if cut.LONG >= 2 else 106 if cut.LONG else 96), f"length {N / FPS:.2f} s ({N} frames, plan {plan['frames']})")
off = [s["b0"] for s in segs[1:] if abs(s["f0"] / FPS - at(s["b0"])) > .5 / FPS + 1e-6 or s["b0"] != int(s["b0"])]
check(not off, f"all {len(segs) - 1} cuts on beats" + (f", off: {off}" if off else ""))
# the picture changes in the cut's own frame, and not one or two frames beside it
weak = []
for a, s in zip(segs, segs[1:]):
    f = s["f0"]; around = d[f - 3:f + 4]
    if not (d[f] > .15 and d[f] >= around.max() - .05): weak.append((s["b0"], a["take"], s["take"], round(float(d[f]), 2)))
print(f"note  cuts where the change of picture is small against the movement around: {weak or 'none'}")

print("-- movement")
static = []
for s in segs:
    a = s["f0"] + 1
    step = [np.abs(G[i + 12] - G[i]) for i in (a, a + 12)]
    n = max(int((x > 6).sum()) for x in step); static.append((n, s["b0"], s["take"]))
check(min(static)[0] > 10, "every shot moves at its start; least: " + ", ".join(f"beat {b:g} {t} {n} px" for n, b, t in sorted(static)[:3]))
inner = range(int(.5 * FPS), N - int(1.3 * FPS))
black = [i for i in inner if (G[i] > 30).sum() < 60]
dark = []
for i in black:
    if dark and i == dark[-1][1] + 1: dark[-1][1] = i
    else: dark.append([i, i])
longest = max(((b - a + 1) / FPS for a, b in dark), default=0)
check(longest < .5, f"no black stretches (longest with next to nothing in the picture {longest:.2f} s" + (": " + ", ".join(f"{a / FPS:.2f}-{(b + 1) / FPS:.2f}" for a, b in dark) if dark else "") + ")")
frozen = [i for i in inner if i + 30 < N and np.abs(G[i + 30] - G[i]).max() <= 3]
runs = []
for i in frozen:
    if runs and i == runs[-1][1] + 1: runs[-1][1] = i
    else: runs.append([i, i])
check(not runs, "no frozen stretches (0.5 s without change)" + (": " + ", ".join(f"{a / FPS:.2f}-{(b + 30) / FPS:.2f}" for a, b in runs[:6]) if runs else ""))

print("-- texts")
for group in HEAD_GROUPS:
    hs = [h for h in HEADERS if h[0] in group]; length = (frame_of(hs[-1][1]) - frame_of(hs[0][0])) / FPS
    if length < 2: check(False, f"header at beat {group[0]} stays {length:.2f} s")
check(True, f"headers and title stay at least 2 s (title {(TITLE[1] - TITLE[0]) * BEAT:.2f} s from beat {TITLE[0]})")
for h in plan["headers"]:
    if h["covered"] > .08: check(False, f"header '{h['text']}' ({h['place']}) covers part of the picture: {h['covered']:.0%} of its box")
    elif h["covered"] > .02: print(f"note  header '{h['text']}' ({h['place']}) lies over something not dark: {h['covered']:.0%} of its box at most")

print("-- sound")
wav = OUT / "_a.wav"; subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", str(V), "-ar", "48000", str(wav)], check=True); y, sr = librosa.load(wav, sr=48000, mono=True)
r = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(wav), "-af", "ebur128=peak=true", "-f", "null", "-"], capture_output=True, text=True).stderr
lufs = float(re.findall(r"I:\s+(-?[\d.]+) LUFS", r)[-1]); peak = float(re.findall(r"Peak:\s+(-?[\d.]+) dBFS", r)[-1])
check(-15 <= lufs <= -13, f"loudness {lufs} LUFS"); check(peak < -1, f"true peak {peak} dB")
db = lambda a, b: 20 * np.log10(np.sqrt((y[int(a * sr):int(b * sr)] ** 2).mean()) + 1e-9)
onsets = librosa.onset.onset_detect(y=y, sr=sr, units="time", hop_length=128)
off_grid = np.array([(t - ZERO + BEAT / 8) % (BEAT / 4) - BEAT / 8 for t in onsets if t < at(LAST_NOTE)])
typical = float(np.percentile(np.abs(off_grid), 90))
for b in JOINS:
    j = at(b) - .07
    step = float(np.abs(np.diff(y[int((j - .03) * sr):int((j + .01) * sr)])).max()); near = float(np.abs(np.diff(y[int((j - 2) * sr):int((j + 2) * sr)])).max())
    jump = db(at(b), at(b + 4)) - db(at(b - 4), at(b))
    o = [round(float(t - at(round((t - ZERO) / (BEAT / 4)) / 4)) * 1000) for t in onsets if at(b - 2) < t < at(b + 2)]
    worst = max(map(abs, o), default=0) / 1000
    check(step <= near and abs(jump) < 3 and worst <= max(.06, typical + .02),
          f"join at {j:.2f} s: bar after/before {jump:+.1f} dB, largest sample step {step:.3f} (nearby {near:.3f}), onsets off the grid up to {worst * 1000:.0f} ms (song: {typical * 1000:.0f} ms)")
last = [t for t in onsets if abs(t - at(LAST_NOTE)) < .15]
check(bool(last) and at(LAST_NOTE) > at(END_BEAT), f"last note at {last[0] if last else float('nan'):.2f} s, end card from {at(END_BEAT):.2f} s")
print(f"      ring-out: {db(N / FPS - 1.5, N / FPS - 1):.0f} dB 1.5 s before the end, {db(N / FPS - .25, N / FPS):.0f} dB at the end"); wav.unlink()

# Flash safety (WCAG 2.3.1): opposing changes of >= 10 % relative luminance with the darker side below 0.8, over a quarter of the picture
print("-- flashes")
lin = lambda c: np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
table = lin(np.arange(256) / 255.0).astype(np.float32); ev = []; ref = table[G[0, ::3, ::3]].copy(); sign = 0
for i in range(1, N):
    L = table[G[i, ::3, ::3]]
    up, dn = ((L - ref) >= .1) & (ref < .8), ((ref - L) >= .1) & (L < .8)
    if up.mean() > .25 and sign != 1: ev.append(i); sign = 1; ref = L.copy()
    elif dn.mean() > .25 and sign != -1: ev.append(i); sign = -1; ref = L.copy()
    elif sign > 0: ref = np.maximum(ref, L)
    elif sign < 0: ref = np.minimum(ref, L)
most = max((sum(a <= x < a + FPS for x in ev) for a in ev), default=0)
check(most <= 6, f"flash safety: large luminance changes at {[round(i / FPS, 2) for i in ev]} s, at most {most} in one second (limit 6)")

# Contact sheet: three pictures of every shot
cells = []
for s in segs:
    for k in (.06, .5, .94):
        i = min(N - 1, s["f0"] + int(k * (s["f1"] - s["f0"]))); f = fr[i].copy()
        cv2.putText(f, f"{i / FPS:.2f}s b{s['b0']:g} {s['take']}", (4, 12), 0, .36, (0, 220, 255), 1); cv2.rectangle(f, (0, 0), (479, 269), (70, 70, 70), 1); cells.append(f)
while len(cells) % 6: cells.append(cells[0] * 0)
cv2.imwrite(str(OUT / SHEET), np.vstack([np.hstack(cells[i:i + 6]) for i in range(0, len(cells), 6)]))
for n in plan["notes"]: print("note ", n)
print(f"\n{len(bad)} failed; contact sheet {OUT / SHEET}")
sys.exit(1 if bad else 0)
