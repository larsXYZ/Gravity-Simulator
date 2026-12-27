"""Checks a rendered trailer: cut frames against the drum attacks in its own sound, the music join, loudness; writes contact sheets."""
import subprocess, sys, cv2, numpy as np, librosa
sys.argv, args = [sys.argv[0]], sys.argv[1:]
from cut import SHOTS, at, BEAT, OUT, JOINS
V = OUT / f"trailer_{args[0]}.mp4"
v = cv2.VideoCapture(str(V)); fr = []
while (r := v.read())[0]: fr.append(cv2.resize(r[1], (480, 270), interpolation=cv2.INTER_AREA))
print("frames", len(fr), "seconds", len(fr) / 60)
g = np.array([cv2.cvtColor(f, cv2.COLOR_BGR2GRAY)[::3, ::3] for f in fr]).astype(np.int16); d = np.abs(np.diff(g, axis=0)).mean((1, 2))
wav = OUT / "_a.wav"; subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", str(V), str(wav)]); y, sr = librosa.load(wav, sr=48000, mono=True)
def attack(t):
    s = y[int((t - .1) * sr):int((t + .1) * sr)]; h = 48; e = np.array([np.abs(s[i:i + 192]).max() for i in range(0, len(s) - 192, h)]); b = e[:75].max()
    j = np.where(e > b + .3 * (e.max() - b))[0]; return (j[0] + 3) - 100 if e.max() > 1.25 * b else None
for s in SHOTS[1:]:
    t = at(s[0]); f = round(t * 60); k = f - 3 + int(d[f - 3:f + 2].argmax()) + 1 if d[f-3:f+2].max() > .3 else None
    print(f"beat {s[0]:6.1f} {s[1]:18s} grid {t:8.3f}  picture changes {None if k is None else round((k/60-t)*1000):>5} ms  drum hit {attack(t)} ms")
big = [i + 1 for i in range(len(d)) if d[i] > 25]; print("full-frame jumps at beats:", [round((i / 60 - at(0)) / BEAT, 2) for i in big])
for m in JOINS:
    e = at(4 * m) - .07; w = y[int((e - .005) * sr):int((e + .02) * sr)]; print(f"music join at {e:.2f}s: max sample step", round(float(np.abs(np.diff(w)).max()), 3), "typical max nearby", round(float(np.abs(np.diff(y[int((e - 2) * sr):int(e * sr)])).max()), 3))
print("motion in the first 0.2 s of each shot / its typical motion (0 = static start):")
G = np.array([cv2.cvtColor(f, cv2.COLOR_BGR2GRAY) for f in fr]).astype(np.int16)
for a, b in zip(SHOTS, SHOTS[1:] + [None]):
    f0, f1 = round(at(a[0]) * 60) if a[0] else 3, round(at(b[0]) * 60) if b else len(fr) - 140
    q = lambda i, j: (np.abs(G[i + 1:j] - G[i:j - 1]) > 12).sum((1, 2)).mean(); print(f"   {a[1]:16s} {q(f0 + 1, f0 + 13):7.0f} / {q(f0 + 13, f1 - 2):7.0f} pixels")
print(subprocess.run(["ffmpeg", "-hide_banner", "-i", str(wav), "-af", "ebur128=peak=true", "-f", "null", "-"], capture_output=True, text=True).stderr[-420:]); wav.unlink()
def sheet(idx, c, name):
    o = []
    for i in idx:
        i = min(max(i, 0), len(fr) - 1); f = fr[i].copy(); cv2.putText(f, f"{i/60:.2f}s", (400, 14), 0, .4, (255, 255, 255), 1); o.append(f)
    while len(o) % c: o.append(o[0] * 0)
    cv2.imwrite(str(OUT / name), np.vstack([np.hstack(o[i:i + c]) for i in range(0, len(o), c)]))
c = [round(at(s[0]) * 60) for s in SHOTS] + [len(fr)]
sheet([x for a, b in zip(c, c[1:]) for x in (a + 1, a + (b - a) // 3, a + 2 * (b - a) // 3, b - 12)], 4, "sheet_shots.png")
# Flash safety (WCAG 2.3.1): opposing changes of >= 10 % relative luminance with the darker side below 0.8, over a quarter of the picture
lin = lambda c: np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
L = lin(g / 255.0).astype(np.float32); ev = []; ref = L[0].copy(); sign = 0
for i in range(1, len(L)):
    up, dn = ((L[i] - ref) >= .1) & (ref < .8), ((ref - L[i]) >= .1) & (L[i] < .8)
    if up.mean() > .25 and sign != 1: ev.append(i); sign = 1; ref = L[i].copy()
    elif dn.mean() > .25 and sign != -1: ev.append(i); sign = -1; ref = L[i].copy()
    elif sign >= 0: ref = np.maximum(ref, L[i]) if sign else ref
    else: ref = np.minimum(ref, L[i])
print("large luminance changes at s:", [round(i / 60, 2) for i in ev], "most in one second:", max((sum(a <= x < a + 60 for x in ev) for a in ev), default=0), "(limit 6 = 3 flashes)")
