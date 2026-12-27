"""Quick N-body check of how long a scene keeps its ring formation: python stability.py scene.json dt total"""
import json, sys, numpy as np
j = json.load(open(sys.argv[1])); dt, T = float(sys.argv[2]), float(sys.argv[3])
b = j["bodies"]; p = np.array([[x["x"], x["y"]] for x in b], float); v = np.array([[x["xv"], x["yv"]] for x in b], float)
m = np.array([x["mass"] for x in b]) * .00667
def acc(p):
    d = p[None] - p[:, None]; r2 = (d ** 2).sum(-1); np.fill_diagonal(r2, 1); return (d * (m / r2 ** 1.5 * (1 - np.eye(len(m))))[..., None]).sum(1)
r0 = np.hypot(*(p - p[0]).T); a = acc(p); nxt = 0; t = 0
while t < T:
    v += a * dt / 2; p += v * dt; a = acc(p); v += a * dt / 2; t += dt
    if t >= nxt:
        r = np.hypot(*(p - p[0]).T); print(int(t), "max radial drift %.1f%%" % (100 * np.max(np.abs(r[1:] / r0[1:] - 1))), "centre", p[0].round(1)); nxt += T / 8
