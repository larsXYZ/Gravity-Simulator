"""Checks that the game ignores mouse and keyboard while another window is in front (about 20 s, uses the real mouse).

Clicks only ever land on the game or on a small cover window owned by this script. Starts once the PC has been idle.
"""
import ctypes, ctypes.wintypes as wt, math, os, subprocess, sys, tempfile, time, tkinter as tk
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "trailer"))
import director as d

EXE = d.ROOT / (sys.argv[1] if len(sys.argv) > 1 else "build_x64/bin/Release") / "Gravity-Simulator.exe"
PORT, fails, stop = 5795, 0, False
u, k = ctypes.windll.user32, ctypes.windll.kernel32
c = lambda s: d.cmd(s, port=PORT)
class LII(ctypes.Structure): _fields_ = [("s", wt.UINT), ("t", wt.DWORD)]
def idle(): l = LII(8); u.GetLastInputInfo(ctypes.byref(l)); return ((k.GetTickCount() - l.t) & 0xffffffff) / 1000
def check(name, ok, info=""):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", name, info, flush=True)
def count(): time.sleep(.25); return int(c("COUNT"))

t = time.time()
while idle() < 8:
    if time.time() - t > 400: sys.exit("PC in use, test not run")
    time.sleep(.5)
pos0 = d.cursor_pos()
p = subprocess.Popen([str(EXE), "--skip-launcher", "--windowed", "--width", "900", "--height", "600", "--udp-server", str(PORT)], cwd=EXE.parent, env=dict(os.environ, APPDATA=tempfile.mkdtemp()), creationflags=0x08000000)
try:
    d.wait_for_server(PORT); time.sleep(.8); game = d.get_game_hwnd(p.pid)
    u.SetWindowPos(wt.HWND(game), None, 300, 200, 0, 0, 0x15)
    root = tk.Tk(); root.overrideredirect(True); root.attributes("-topmost", True); root.geometry("300x200+700+450"); root.update()
    cover = u.GetAncestor(wt.HWND(root.winfo_id()), 2)
    CX, CY, GX, GY = 850, 550, 620, 560                    # a point on the cover (game right behind it), one on the bare game

    def at(x, y): return u.GetAncestor(wt.HWND(u.WindowFromPoint(wt.POINT(x, y))), 2)
    def button(down): d._send(d._mouse_input(0, 0, 0, 0x2 if down else 0x4))
    def pump(s):
        e = time.time() + s
        while time.time() < e: root.update(); time.sleep(.01)
    def goto(x, y, owner):
        d.move_to(x, y, steps=1); time.sleep(.05)
        if at(x, y) != owner: raise RuntimeError("unexpected window under the cursor, stopping")
    def click(x, y, owner, hold=.12): goto(x, y, owner); button(1); pump(hold); button(0); pump(.1)
    def front_cover(): root.deiconify(); root.focus_force(); u.SetForegroundWindow(wt.HWND(cover)); pump(.2); return u.GetForegroundWindow() == cover
    def key(vk, down): u.keybd_event(vk, u.MapVirtualKeyW(vk, 0), 0 if down else 2, 0)

    c("RESET"); c("PAUSE"); d.ensure_focus(game); pump(.3); n = count()
    click(GX, GY, game); check("focused click places a planet", count() == n + 1); n = count()
    assert front_cover()
    click(CX, CY, cover); a = count(); check("click in a window in front does nothing", a == n, f"+{a-n}"); n = a
    click(GX, GY, game); a = count(); check("click that focuses the game does nothing", a == n and u.GetForegroundWindow() == game, f"+{a-n}"); n = a
    click(GX, GY, game); a = count(); check("next click works", a == n + 1, f"+{a-n}"); n = a
    goto(GX, GY, game); button(1); pump(.2); d.move_to(GX + 40, GY, steps=5); pump(.1); front_cover(); pump(.2); a = count(); button(0); pump(.2); b = count()
    check("drag interrupted by losing focus is cancelled", a == n and b == n, f"+{b-n}"); n = b
    d.ensure_focus(game); pump(.3)
    goto(GX, GY, game); button(1); pump(.15); d.move_to(GX + 50, GY, steps=8); pump(.1); button(0); a = count(); ids = d.list_objects(PORT); o = d.get_object(ids[-1], PORT)
    check("drag afterwards launches a moving planet", a == n + 1 and o["xv"] < -.05, f"xv {o['xv']:.2f}")

    # Ship: arrow keys must only steer it while the game is in front
    c("RESET"); key(0x53, 1); pump(.15); key(0x53, 0); pump(.2); click(GX, GY, game); c("SET timestep 1"); c("UNPAUSE")
    r = c("CAM FOLLOW SHIP 400 0.3"); check("camera follows the ship", r == "OK", r); pump(.6)
    def ship(): return [float(v) for v in c("CAM").split()[:2]]
    def moved(hold):
        s0 = ship(); hold(); s1 = ship(); return math.hypot(s1[0] - s0[0], s1[1] - s0[1])
    def up(): key(0x26, 1); pump(.6); key(0x26, 0)
    assert front_cover(); m = moved(up); check("arrow keys for another program do not steer", m < .01, f"moved {m:.2f}")
    d.ensure_focus(game); pump(.2); m = moved(up); check("arrow keys steer when focused", m > 1 and c("CAM").endswith("following"), f"moved {m:.1f}")
finally:
    button(0) if "button" in globals() else None
    p.terminate(); p.wait(); d.move_to(*pos0, steps=1)
# Launcher: Esc closes it, but only when it is the focused window
q = subprocess.Popen([str(EXE)], cwd=EXE.parent, env=dict(os.environ, APPDATA=tempfile.mkdtemp()), creationflags=0x08000000)
try:
    end = time.time() + 15
    while not (wins := d.find_windows_for_pid(q.pid)) and time.time() < end: time.sleep(.2)
    assert wins, "no launcher window"
    time.sleep(.5)
    d.focus_window(wins[0]); pump(.3); assert front_cover()
    d.move_to(CX, CY, steps=1); key(0x1B, 1); pump(.2); d.move_to(CX + 5, CY, steps=1); pump(.2); key(0x1B, 0); pump(.3)
    check("Esc in another program leaves the launcher open", q.poll() is None)
    if q.poll() is None and d.ensure_focus(wins[0]): key(0x1B, 1); pump(.2); key(0x1B, 0); pump(1.0)
    check("Esc closes the focused launcher", q.poll() is not None)
finally:
    if q.poll() is None: q.terminate()
    d.move_to(*pos0, steps=1)
print("FAILURES:", fails); sys.exit(bool(fails))
