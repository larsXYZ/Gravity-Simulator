"""End-to-end check of the UDP CAM commands against the real game (about 40 s, windowed, own settings folder)."""
import math, os, socket, subprocess, sys, tempfile, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / (sys.argv[1] if len(sys.argv) > 1 else "build_x64/bin/Release") / "Gravity-Simulator.exe"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 5790
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); sock.settimeout(5)
fails = 0

def c(line):
    sock.sendto(line.encode(), ("127.0.0.1", PORT)); return sock.recvfrom(65536)[0].decode()

def cam():
    x, y, w, h, st = c("CAM").split(); return time.perf_counter(), float(x), float(y), float(w), float(h), st

def track(line, limit=6.0):
    """Send a move and sample the camera until it is no longer 'moving'."""
    assert c(line) == "OK", line
    out = [cam()]
    while out[-1][5] == "moving" and out[-1][0] - out[0][0] < limit: out.append(cam())
    return out

def check(name, ok, info=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", name, info, flush=True)

def body(i): return [float(v) for v in c(f"GET_OBJECT {i}").split()[1:3]]
def near(a, b, tol): return abs(a - b) <= tol

env = dict(os.environ, APPDATA=tempfile.mkdtemp())
p = subprocess.Popen([str(EXE), "--skip-launcher", "--windowed", "--width", "1280", "--height", "720", "--udp-server", str(PORT)], cwd=EXE.parent, env=env, creationflags=0x08000000)
try:
    sock.settimeout(1)
    for _ in range(30):
        try: c("PING"); break
        except OSError: time.sleep(.5)
    sock.settimeout(5); c("RESET"); c("PAUSE")
    aspect = 720 / 1280

    s = track("CAM TO 1000 -500 320 2")
    dur = s[-1][0] - s[0][0]; w = [q[3] for q in s]
    check("TO lands exactly, on time, idle", near(s[-1][1], 1000, .01) and near(s[-1][2], -500, .01) and near(w[-1], 320, .01) and near(dur, 2, .15) and s[-1][5] == "idle", f"{dur:.2f}s {len(s)} samples")
    check("aspect kept", all(near(q[4] / q[3], aspect, 1e-4) for q in s))
    check("zoom monotonic", all(b <= a + 1e-3 for a, b in zip(w, w[1:])))
    step = max(abs(math.log(b / a)) for a, b in zip(w, w[1:]))
    check("no visible zoom jumps", step < .12, f"max {100*step:.1f}% per sample (wheel notch is 15%)")
    scr = [abs((1000 - q[1]) / q[3]) for q in s]
    check("target glides straight in", all(b <= a + 1e-3 for a, b in zip(scr, scr[1:])))

    s = track("CAM PAN 0 0 1 LINEAR"); mid = min(s, key=lambda q: abs(q[0] - s[0][0] - .5))
    check("PAN linear, width kept", near(mid[1], 500, 60) and near(s[-1][1], 0, .01) and near(s[-1][3], 320, .01), f"midpoint x={mid[1]:.0f}")
    s = track("CAM ZOOM 1280 1"); check("ZOOM keeps centre", all(near(q[1], 0, .01) and near(q[2], 0, .01) for q in s) and near(s[-1][3], 1280, .01))
    s = track("CAM TO 50 60 640 0"); check("0 seconds cuts", near(s[-1][1], 50, .01) and near(s[-1][3], 640, .01) and len(s) <= 2)

    c("RESET"); c("SET timestep 1"); star = int(c("ADD 0 0 0 0 1000 STAR").split()[1]); v = float(1.0)
    pid = int(c("ADD 300 0 0 0.5 1 ROCKY").split()[1]); c("UNPAUSE")
    s = track(f"CAM FOLLOW {pid} 400 2"); check("FOLLOW moving -> following", s[-1][5] == "following" and near(s[-1][3], 400, .01))
    err = []
    for _ in range(30): _, x, y, *_r = cam(); b = body(pid); err.append(math.hypot(x - b[0], y - b[1]))
    check("follow stays locked while body moves", max(err) < 3, f"max offset {max(err):.2f} (body moves between the two queries)")
    c("PAUSE"); time.sleep(.1); _, x, y, *_r = cam(); b = body(pid); check("exact when paused", math.hypot(x - b[0], y - b[1]) < .01)
    # Leaving a followed body starts with its motion: shortly after, the camera still moves along with it
    c("UNPAUSE"); time.sleep(.2); c("SET timestep 6"); time.sleep(.1); b0 = body(pid); q0 = cam(); c("CAM PAN 0 0 4"); time.sleep(.35); b = body(pid); q = cam()
    moved = math.hypot(b[0] - b0[0], b[1] - b0[1]); lag = math.hypot(q[1] - b[0], q[2] - b[1])
    check("no jolt when leaving a followed body", moved > 20 and lag < .25 * moved, f"body moved {moved:.0f}, camera within {lag:.0f}")
    c("SET timestep 1"); track(f"CAM FOLLOW {pid} 400 1"); s = track("CAM ZOOM 200 1"); check("ZOOM during follow keeps following", s[-1][5] == "following" and near(s[-1][3], 200, .01))
    c("CAM ANCHOR 0.618 0.5"); s = track(f"CAM FOLLOW {pid} 0 1"); c("PAUSE"); time.sleep(.1); q = cam(); b = body(pid)
    check("ANCHOR places body at 0.618", near((b[0] - q[1]) / q[3] + .5, .618, .001) and near((b[1] - q[2]) / q[4] + .5, .5, .001))
    c("UNPAUSE"); c("CAM ANCHOR 0.382 0.5"); track("CAM ZOOM 300 1"); c("PAUSE"); time.sleep(.1); q = cam(); b = body(pid)
    check("new anchor applied by ZOOM", near((b[0] - q[1]) / q[3] + .5, .382, .001) and q[5] == "following")
    c("UNPAUSE"); c(f"REMOVE {pid}"); time.sleep(.3); q = cam(); check("removed body: camera stays", q[5] == "idle" and near(q[3], 300, .01))

    # Window messages stand in for the mouse; the window is moved under the cursor, which itself never moves.
    import ctypes, ctypes.wintypes as wt
    u = ctypes.windll.user32; u.SetProcessDPIAware(); hw = []
    def each(h, _):
        o = wt.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(o)); b = ctypes.create_unicode_buffer(99); u.GetWindowTextW(h, b, 99)
        if o.value == p.pid and b.value == "Gravity Simulator" and u.IsWindowVisible(h): hw.append(wt.HWND(h))
        return True
    u.EnumWindows(ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)(each), 0); h = hw[0]
    pos = lambda x, y: wt.LPARAM(y << 16 | x)
    post = lambda m, w, x, y: u.PostMessageW(h, m, wt.WPARAM(w), pos(x, y))
    c("RESET"); c("PAUSE"); c("CAM TO 5000 0 300 5"); time.sleep(.5)
    post(0x204, 2, 600, 400); post(0x200, 2, 640, 400); post(0x205, 0, 640, 400); time.sleep(.2)
    a = cam(); time.sleep(.2); check("mouse drag takes over", a[5] == "idle" and cam()[1:] == a[1:], f"stopped at x={a[1]:.0f}")
    c("RESET"); pt = wt.POINT(); u.GetCursorPos(ctypes.byref(pt)); u.SetWindowPos(h, None, pt.x - 700, pt.y - 420, 0, 0, 0x15); time.sleep(.3)
    c("KEY S"); time.sleep(.2); post(0x201, 1, 690, 390); time.sleep(.1); post(0x202, 0, 690, 390); time.sleep(.3)
    r = c("CAM FOLLOW SHIP 200 1")
    if r == "OK":
        s = track("CAM FOLLOW SHIP 200 1"); check("FOLLOW SHIP", s[-1][5] == "following" and near(s[-1][3], 200, .01) and abs(s[-1][1]) + abs(s[-1][2]) > 1, f"at {s[-1][1]:.0f},{s[-1][2]:.0f}")
    else: print("skip FOLLOW SHIP: could not spawn a ship without the real mouse:", r)
    # Frame rate (one simulation update per frame) with the heaviest layers, still versus moving
    c("RESET"); c("UNPAUSE")
    for i in range(12): c(f"ADD {i*90+100} 0 0 1 {1000 if i == 0 else 5} {'STAR' if i == 0 else 'ROCKY'}")
    for l in ("viz_density 100", "layer_gravity 1", "layer_habitability 1", "layer_trails 1"): c("SET " + l)
    def fps(sec=2.5):
        a, t = int(c("STATE").split()[3]), time.perf_counter(); time.sleep(sec); return (int(c("STATE").split()[3]) - a) / (time.perf_counter() - t)
    time.sleep(1); still = fps(); c("CAM TO 400 100 700 4"); moving = fps(); print(f"info frame rate with heavy layers: still {still:.0f}, moving {moving:.0f}")
    for l in ("viz_density 50", "layer_gravity 0", "layer_habitability 0", "layer_trails 0"): c("SET " + l)

    c("CAM TO 5000 0 300 5"); time.sleep(.5); c("RESET"); time.sleep(.1); a = cam(); time.sleep(.2); b2 = cam()
    check("RESET cancels move and anchor", a[1:] == b2[1:] and a[5] == "idle" and a[1] == 0 and near(a[3], 1280, .01))
    d = Path(env["APPDATA"]) / "t.json"; c(f"DUMP {d.as_posix()}"); c("CAM TO 5000 0 300 5"); time.sleep(.3); r = c(f"LOAD {d.as_posix()}"); time.sleep(.2); q = cam()
    check("LOAD cancels move", r.startswith("OK") and q[5] == "idle" and q[1] == 0, r)
    c("CAM TO 5000 0 300 5"); time.sleep(.5); c("CAM STOP"); a = cam(); time.sleep(.2); check("STOP freezes", cam()[1:] == a[1:] and a[1] > 0)
    # Repeated in/out moves return exactly to the start
    c("RESET")
    for _ in range(4): track("CAM TO 200 100 160 .3"); track("CAM TO 0 0 1280 .3")
    q = cam(); check("no drift after 8 moves", near(q[1], 0, .001) and near(q[3], 1280, .001))
    bad = ["CAM NOPE", "CAM PAN 1", "CAM PAN nan 0", "CAM TO 0 0 0", "CAM TO 0 0 -5 1", "CAM ZOOM", "CAM ZOOM 100 -1", "CAM ZOOM 100 1 BOUNCE", "CAM ZOOM 100 1x", "CAM FOLLOW 999999", "CAM FOLLOW SHIP", "CAM FOLLOW x", "CAM ANCHOR 2 0", "CAM PAN 1 2 1 LINEAR junk"]
    r = [c(b) for b in bad]; check("bad input rejected, camera untouched", all(v.startswith("ERR") for v in r) and cam()[1:] == q[1:], str([b for b, v in zip(bad, r) if not v.startswith("ERR")]))
finally:
    p.terminate(); p.wait()
print("FAILURES:", fails); sys.exit(bool(fails))
