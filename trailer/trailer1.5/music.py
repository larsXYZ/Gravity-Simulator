"""Beat grid, bars and loudness of the track -> captures/beats.json + captures/music.png"""
import json, numpy as np, librosa, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
y, sr = librosa.load("bensound-cozycoffeehouse.mp3", sr=44100, mono=True)
hop = 256
on = librosa.onset.onset_strength(y=y, sr=sr, hop_length=hop, aggregate=np.median)
tempo, b = librosa.beat.beat_track(onset_envelope=on, sr=sr, hop_length=hop, tightness=400)
t = librosa.frames_to_time(b, sr=sr, hop_length=hop); k = np.arange(len(t))
# robust straight-line fit: produced tracks have a constant tempo
m = np.ones(len(t), bool)
for _ in range(6):
    p, q = np.polyfit(k[m], t[m], 1); r = t - (p * k + q); m = np.abs(r) < .03
S = np.abs(librosa.stft(y, n_fft=2048, hop_length=hop)); f = librosa.fft_frequencies(sr=sr, n_fft=2048)
low = librosa.onset.onset_strength(S=librosa.amplitude_to_db(S[(f < 150)] + 1e-5), sr=sr); 
def refine(env, per, ph):
    best = max(((np.interp(np.arange(ph0, len(env) * hop / sr, pe), np.arange(len(env)) * hop / sr, env).mean(), pe, ph0) for pe in np.linspace(per - .0008, per + .0008, 33) for ph0 in np.arange(ph - .06, ph + .06, .002)), key=lambda v: v[0]); return best
s, p2, q2 = refine(on, p, q % p); print("bpm fit", 60 / p, "offset", q % p, "inliers", m.mean(), "refined", 60 / p2, q2)
rms = librosa.feature.rms(y=y, frame_length=2048, hop_length=hop)[0]; tt = np.arange(len(rms)) * hop / sr
n = int((len(y) / sr - q2) / p2)
e = lambda env: np.array([env[(tt[:len(env)] >= q2 + i * p2 - .04) & (tt[:len(env)] < q2 + i * p2 + .08)].max() for i in range(n)])
le, oe = e(low), e(on); print("downbeat phase (low, all):", [round(float(le[i::4].mean()), 2) for i in range(4)], [round(float(oe[i::4].mean()), 2) for i in range(4)])
band = lambda a, c: 20 * np.log10(np.sqrt((S[(f >= a) & (f < c)] ** 2).mean(0)) + 1e-4)
L, M, H = band(20, 150), band(150, 2500), band(2500, 12000)
print("bar  time   low  mid  high dB (4 beats)")
for i in range(0, n - 3, 4):
    w = (tt >= q2 + i * p2) & (tt < q2 + (i + 4) * p2); w = w[:len(L)]
    print(f"{i//4:3d} {q2+i*p2:6.2f} {L[w].mean():5.0f} {M[w].mean():5.0f} {H[w].mean():5.0f} {'#'*int(max(0,(20*np.log10(rms[:len(w)][w].mean()+1e-6)+45)))}")
json.dump(dict(period=p2, offset=q2), open("captures/beats.json", "w"))
fig, a = plt.subplots(3, 1, figsize=(19, 9)); a[0].plot(tt, rms); a[0].set_xlim(0, 111)
librosa.display.specshow(librosa.amplitude_to_db(librosa.feature.melspectrogram(y=y, sr=sr, hop_length=1024)), sr=sr, hop_length=1024, x_axis="time", y_axis="mel", ax=a[1])
a[2].plot(tt, on[:len(tt)]); a[2].set_xlim(0, 12); [a[2].axvline(q2 + i * p2, color="r" if i % 4 == 0 else "gray", lw=.6) for i in range(30)]
plt.tight_layout(); plt.savefig("captures/music.png", dpi=80)
