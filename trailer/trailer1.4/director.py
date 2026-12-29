"""Gravity Simulator v1.4 trailer director / capture helpers.

Reusable toolkit for deterministic 1920x1080@60 raw footage capture:
  * UDP command client (same protocol as CLAUDE.md)
  * Win32 SendInput mouse/keyboard automation for in-game UI (Generate System drag,
    System Insight clicks, ship spawn, camera wheel/pan)
  * ffmpeg ddagrab 60 fps lossless-ish recorder + ffprobe metadata + still extraction
  * launch/stop helpers that only ever touch the process they started

Usage as a script:
    python trailer/trailer1.4/director.py probe <file.mkv>
    python trailer/trailer1.4/director.py still <file.mkv> <time_seconds> <out.png>
    python trailer/trailer1.4/director.py serve            # keep game + UDP event bridge alive (optional)
"""
from __future__ import annotations

import ctypes
import ctypes.wintypes as wt
import json
import os
import socket
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RAW_DIR = ROOT / "trailer" / "trailer1.4" / "captures" / "raw"
STILLS_DIR = ROOT / "trailer" / "trailer1.4" / "captures" / "stills"
SCENARIO_DIR = ROOT / "scenarios"
GAME_DIR = ROOT / "build_x64" / "bin" / "Release"
GAME_EXE = GAME_DIR / "Gravity-Simulator.exe"
DEFAULT_PORT = 5700
FFMPEG = "ffmpeg"
FFPROBE = "ffprobe"

# ---------------------------------------------------------------------------
# UDP client
# ---------------------------------------------------------------------------

def cmd(command: str, port: int = DEFAULT_PORT, host: str = "127.0.0.1", timeout: float = 4.0) -> str:
    """Send one UDP command and return the reply string (or 'TIMEOUT')."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(timeout)
    try:
        s.sendto(command.encode("utf-8"), (host, port))
        r = s.recvfrom(65535)[0].decode("utf-8", errors="replace")
    except socket.timeout:
        r = "TIMEOUT"
    except ConnectionResetError:
        r = "TIMEOUT"
    finally:
        s.close()
    return r


def ping(port: int = DEFAULT_PORT, timeout: float = 0.4) -> bool:
    return cmd("PING", port=port, timeout=timeout) == "PONG"


def wait_for_server(port: int = DEFAULT_PORT, timeout: float = 30.0) -> bool:
    t0 = time.time()
    while time.time() - t0 < timeout:
        if ping(port):
            return True
        time.sleep(0.25)
    return False


def _q(s: str) -> str:
    s = str(s).replace("\\", "/")
    return s if " " not in s else '"' + s + '"'


def load_scenario(rel_or_abs: str, port: int = DEFAULT_PORT) -> str:
    p = Path(rel_or_abs)
    if not p.is_absolute():
        p = ROOT / p
    return cmd(f"LOAD { _q(str(p)) }", port=port)


def dump_scenario(rel_or_abs: str, port: int = DEFAULT_PORT) -> str:
    p = Path(rel_or_abs)
    if not p.is_absolute():
        p = ROOT / p
    p.parent.mkdir(parents=True, exist_ok=True)
    return cmd(f"DUMP { _q(str(p)) }", port=port, timeout=15.0)


def get_state(port: int = DEFAULT_PORT) -> dict:
    r = cmd("STATE", port=port)
    parts = r.split()
    if len(parts) < 4:
        return {"raw": r}
    return {"paused": parts[0] == "paused", "timestep": float(parts[1]), "count": int(parts[2]), "iteration": int(parts[3])}


def get_object(oid: int, port: int = DEFAULT_PORT) -> dict | None:
    r = cmd(f"GET_OBJECT {oid}", port=port)
    p = r.split()
    if len(p) < 9 or p[0] == "ERR":
        return None
    return {"id": int(p[0]), "x": float(p[1]), "y": float(p[2]), "xv": float(p[3]), "yv": float(p[4]),
            "mass": float(p[5]), "radius": float(p[6]), "type": p[7], "temp": float(p[8])}


def list_objects(port: int = DEFAULT_PORT) -> list[int]:
    r = cmd("LIST", port=port)
    return [int(x) for x in r.split()] if r and not r.startswith("ERR") else []


# ---------------------------------------------------------------------------
# Process launch / focus (never touch processes we did not start)
# ---------------------------------------------------------------------------

def launch(port: int = DEFAULT_PORT, fullscreen: bool = True, width: int = 1920, height: int = 1080,
           extra: list[str] | None = None, cwd: str | None = None, timeout: float = 30.0) -> subprocess.Popen:
    args = [str(GAME_EXE), "--skip-launcher"]
    if fullscreen:
        args += ["--fullscreen", "--width", str(width), "--height", str(height)]
    args += ["--udp-server", str(port)]
    if extra:
        args += extra
    proc = subprocess.Popen(args, cwd=cwd or str(GAME_DIR), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not wait_for_server(port, timeout):
        raise RuntimeError(f"game UDP server did not answer on {port} (pid {proc.pid})")
    return proc


def stop(proc: subprocess.Popen | None, timeout: float = 5.0) -> None:
    """Stop only the process handle we spawned."""
    if proc is None or proc.poll() is not None:
        return
    try:
        proc.terminate()
        proc.wait(timeout=timeout)
    except Exception:
        try:
            proc.kill()
        except Exception:
            pass


# --- Win32 window focus ------------------------------------------------------

user32 = ctypes.windll.user32

def find_windows_for_pid(pid: int) -> list[int]:
    hwnds: list[int] = []
    EnumProc = ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)

    def _cb(hwnd, lparam):
        wpid = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(wpid))
        if wpid.value == pid and user32.IsWindowVisible(hwnd):
            hwnds.append(int(hwnd))
        return True

    user32.EnumWindows(EnumProc(_cb), 0)
    return hwnds


def get_game_hwnd(pid: int) -> int:
    wins = find_windows_for_pid(pid)
    # choose the largest visible window
    best, best_area = 0, -1
    for h in wins:
        r = wt.RECT()
        user32.GetWindowRect(h, ctypes.byref(r))
        area = (r.right - r.left) * (r.bottom - r.top)
        if area > best_area:
            best, best_area = h, area
    return best


def focus_window(hwnd: int) -> bool:
    if not hwnd:
        return False
    k32 = ctypes.windll.kernel32
    u32 = user32
    fg = u32.GetForegroundWindow()
    if fg == hwnd:
        return True
    cur_tid = k32.GetCurrentThreadId()
    fg_tid = u32.GetWindowThreadProcessId(fg, None) if fg else 0
    tgt_tid = u32.GetWindowThreadProcessId(hwnd, None)
    u32.ShowWindow(hwnd, 9)  # SW_RESTORE
    attached = []
    for tid in {fg_tid, tgt_tid}:
        if tid and tid != cur_tid:
            if u32.AttachThreadInput(cur_tid, tid, True):
                attached.append(tid)
    try:
        u32.BringWindowToTop(hwnd)
        u32.SetForegroundWindow(hwnd)
        u32.SetActiveWindow(hwnd)
        u32.SetFocus(hwnd)
        # ALT-key nudge is a common fallback for SetForegroundWindow restrictions
        if u32.GetForegroundWindow() != hwnd:
            u32.keybd_event(0x12, 0, 0, 0)
            u32.keybd_event(0x12, 0, 2, 0)
            u32.SetForegroundWindow(hwnd)
    finally:
        for tid in attached:
            u32.AttachThreadInput(cur_tid, tid, False)
    time.sleep(0.15)
    return u32.GetForegroundWindow() == hwnd


# --- Win32 SendInput mouse/keyboard -----------------------------------------

def ensure_focus(hwnd: int, tries: int = 3) -> bool:
    """Re-focus the game window (another window may steal foreground between actions).

    Scripts should call this right before every real mouse/keyboard action and abort if it
    returns False, so stray clicks/keys never land in another application.
    """
    for _ in range(tries):
        if user32.GetForegroundWindow() == hwnd:
            return True
        focus_window(hwnd)
        time.sleep(0.08)
    return user32.GetForegroundWindow() == hwnd


ULONG_PTR = ctypes.c_size_t

class MOUSEINPUT(ctypes.Structure):
    _fields_ = [("dx", wt.LONG), ("dy", wt.LONG), ("mouseData", wt.DWORD), ("dwFlags", wt.DWORD),
                ("time", wt.DWORD), ("dwExtraInfo", ULONG_PTR)]

class KEYBDINPUT(ctypes.Structure):
    _fields_ = [("wVk", wt.WORD), ("wScan", wt.WORD), ("dwFlags", wt.DWORD), ("time", wt.DWORD),
                ("dwExtraInfo", ULONG_PTR)]

class HARDWAREINPUT(ctypes.Structure):
    _fields_ = [("uMsg", wt.DWORD), ("wParamL", wt.WORD), ("wParamH", wt.WORD)]

class _INPUTUNION(ctypes.Union):
    _fields_ = [("mi", MOUSEINPUT), ("ki", KEYBDINPUT), ("hi", HARDWAREINPUT)]

class INPUT(ctypes.Structure):
    _fields_ = [("type", wt.DWORD), ("u", _INPUTUNION)]

INPUT_MOUSE = 0
INPUT_KEYBOARD = 1

MOUSEEVENTF_MOVE = 0x0001
MOUSEEVENTF_LEFTDOWN = 0x0002
MOUSEEVENTF_LEFTUP = 0x0004
MOUSEEVENTF_RIGHTDOWN = 0x0008
MOUSEEVENTF_RIGHTUP = 0x0010
MOUSEEVENTF_MIDDLEDOWN = 0x0020
MOUSEEVENTF_MIDDLEUP = 0x0040
MOUSEEVENTF_WHEEL = 0x0800
MOUSEEVENTF_ABSOLUTE = 0x8000
MOUSEEVENTF_MOVE_NOCOALESCE = 0x2000
KEYEVENTF_KEYUP = 0x0002
KEYEVENTF_SCANCODE = 0x0008

SCREEN_W = user32.GetSystemMetrics(0)
SCREEN_H = user32.GetSystemMetrics(1)


def _send(*inputs: INPUT) -> None:
    n = len(inputs)
    arr = (INPUT * n)(*inputs)
    user32.SendInput(n, arr, ctypes.sizeof(INPUT))


def _mouse_input(dx=0, dy=0, mouse_data=0, flags=0) -> INPUT:
    inp = INPUT()
    inp.type = INPUT_MOUSE
    inp.u.mi = MOUSEINPUT(dx, dy, mouse_data, flags, 0, 0)
    return inp


def _key_input(vk: int, up: bool = False, scan_only: bool = False) -> INPUT:
    inp = INPUT()
    inp.type = INPUT_KEYBOARD
    scan = user32.MapVirtualKeyW(vk, 0)
    flags = (KEYEVENTF_KEYUP if up else 0) | (KEYEVENTF_SCANCODE if scan_only else 0)
    inp.u.ki = KEYBDINPUT(vk if not scan_only else 0, scan, flags, 0, 0)
    return inp


def _abs(x: float, y: float) -> tuple[int, int]:
    ax = int(round(max(0.0, min(1.0, x / max(1, SCREEN_W - 1))) * 65535))
    ay = int(round(max(0.0, min(1.0, y / max(1, SCREEN_H - 1))) * 65535))
    return ax, ay


def cursor_pos() -> tuple[int, int]:
    pt = wt.POINT()
    user32.GetCursorPos(ctypes.byref(pt))
    return pt.x, pt.y


def move_to(x: float, y: float, steps: int = 8, dt: float = 0.012) -> None:
    """Move cursor to absolute primary-screen pixel (x, y) with a short smooth trail."""
    sx, sy = cursor_pos()
    if steps <= 1:
        ax, ay = _abs(x, y)
        _send(_mouse_input(ax, ay, 0, MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE))
        return
    for i in range(1, steps + 1):
        t = i / steps
        # ease-out
        e = 1 - (1 - t) ** 2
        ax, ay = _abs(sx + (x - sx) * e, sy + (y - sy) * e)
        _send(_mouse_input(ax, ay, 0, MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE))
        time.sleep(dt)


def mouse_down(button: str = "left") -> None:
    flag = {"left": MOUSEEVENTF_LEFTDOWN, "right": MOUSEEVENTF_RIGHTDOWN, "middle": MOUSEEVENTF_MIDDLEDOWN}[button]
    _send(_mouse_input(0, 0, 0, flag))


def mouse_up(button: str = "left") -> None:
    flag = {"left": MOUSEEVENTF_LEFTUP, "right": MOUSEEVENTF_RIGHTUP, "middle": MOUSEEVENTF_MIDDLEUP}[button]
    _send(_mouse_input(0, 0, 0, flag))


def click(x: float, y: float, button: str = "left", hold: float = 0.06, settle: float = 0.08) -> None:
    move_to(x, y)
    time.sleep(0.05)
    mouse_down(button)
    time.sleep(hold)
    mouse_up(button)
    time.sleep(settle)


def double_click(x: float, y: float, button: str = "left", gap: float = 0.09) -> None:
    move_to(x, y)
    time.sleep(0.05)
    for _ in range(2):
        mouse_down(button)
        time.sleep(0.035)
        mouse_up(button)
        time.sleep(gap)
    time.sleep(0.1)


def drag(x1: float, y1: float, x2: float, y2: float, duration: float = 1.2, button: str = "left",
         hold_end: float = 0.25, steps: int = 40) -> None:
    """Press at (x1,y1), move smoothly to (x2,y2) over `duration` s, optionally hold, release."""
    move_to(x1, y1)
    time.sleep(0.08)
    mouse_down(button)
    time.sleep(0.08)
    for i in range(1, steps + 1):
        t = i / steps
        ax, ay = _abs(x1 + (x2 - x1) * t, y1 + (y2 - y1) * t)
        _send(_mouse_input(ax, ay, 0, MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE))
        time.sleep(duration / steps)
    time.sleep(hold_end)
    mouse_up(button)
    time.sleep(0.08)


def wheel(delta: int, x: float | None = None, y: float | None = None, steps: int = 5, dt: float = 0.04) -> None:
    """Scroll wheel: positive delta = zoom in (wheel up), negative = zoom out. delta in notches."""
    if x is not None and y is not None:
        move_to(x, y)
        time.sleep(0.05)
    n = max(1, abs(steps))
    sign = 1 if delta > 0 else -1
    for i in range(n):
        amt = int(round(120 * (abs(delta) - (abs(delta) * i / n)) / 1.0)) if False else 0
        rem = delta * 120
        chunk = int(round(rem / n))
        if sign == -1:
            # distribute negatives so no chunk rounds to 0
            chunk = -max(1, int(round(abs(rem) / n)))
        _send(_mouse_input(0, 0, ctypes.c_uint32(chunk & 0xFFFFFFFF).value, MOUSEEVENTF_WHEEL))
        time.sleep(dt)


def pan_right_drag(x1: float, y1: float, x2: float, y2: float, duration: float = 1.0, steps: int = 30) -> None:
    drag(x1, y1, x2, y2, duration=duration, button="right", hold_end=0.1, steps=steps)


VK = {
    "H": 0x48, "S": 0x53, "N": 0x4E, "O": 0x4F, "G": 0x47, "P": 0x50, "R": 0x52,
    "F1": 0x70, "F2": 0x71, "F3": 0x72, "F4": 0x73, "F5": 0x74, "F6": 0x75, "F7": 0x76, "F8": 0x77, "F9": 0x78, "F10": 0x79,
    "UP": 0x26, "DOWN": 0x28, "LEFT": 0x25, "RIGHT": 0x27, "ENTER": 0x0D, "ESC": 0x1B, "BACK": 0x08,
    "CTRL": 0x11, "SHIFT": 0x10, "ALT": 0x12,
}


def key_tap(name: str, hold: float = 0.05, settle: float = 0.08) -> None:
    vk = VK[name.upper()] if name.upper() in VK else ord(name.upper())
    _send(_key_input(vk, False))
    time.sleep(hold)
    _send(_key_input(vk, True))
    time.sleep(settle)


def key_down(name: str) -> None:
    vk = VK[name.upper()] if name.upper() in VK else ord(name.upper())
    _send(_key_input(vk, False))


def key_up(name: str) -> None:
    vk = VK[name.upper()] if name.upper() in VK else ord(name.upper())
    _send(_key_input(vk, True))


def type_text(text: str, delay: float = 0.03) -> None:
    for ch in text:
        vk = user32.VkKeyScanW(ord(ch))
        if vk == -1:
            continue
        vk &= 0xFF
        shift = bool(user32.VkKeyScanW(ord(ch)) & 0x100)
        if shift:
            _send(_key_input(VK["SHIFT"], False))
        _send(_key_input(vk, False))
        time.sleep(delay)
        _send(_key_input(vk, True))
        if shift:
            _send(_key_input(VK["SHIFT"], True))
        time.sleep(delay)


# ---------------------------------------------------------------------------
# ffmpeg recorder (ddagrab, 60 fps, hidden cursor) + verifier
# ---------------------------------------------------------------------------

def probe(path: str | Path) -> dict:
    out = subprocess.run(
        [FFPROBE, "-v", "error", "-select_streams", "v:0", "-count_frames",
         "-show_entries", "stream=codec_name,width,height,r_frame_rate,avg_frame_rate,nb_read_frames,duration,pix_fmt",
         "-show_entries", "format=duration,size,bit_rate", "-of", "json", str(path)],
        capture_output=True, text=True).stdout
    try:
        j = json.loads(out)
    except Exception:
        return {"error": out}
    st = (j.get("streams") or [{}])[0]
    fm = j.get("format") or {}
    fps_s = st.get("avg_frame_rate") or st.get("r_frame_rate") or "0/0"
    try:
        a, b = fps_s.split("/")
        fps = float(a) / float(b) if float(b) else 0.0
    except Exception:
        fps = 0.0
    frames = int(st.get("nb_read_frames") or 0)
    dur = float(fm.get("duration") or st.get("duration") or 0.0)
    return {
        "file": str(path), "codec": st.get("codec_name"), "width": int(st.get("width") or 0),
        "height": int(st.get("height") or 0), "fps": round(fps, 3), "frames": frames,
        "duration": round(dur, 3), "size_mb": round(float(fm.get("size") or 0) / 1e6, 2),
        "pix_fmt": st.get("pix_fmt"), "r_frame_rate": st.get("r_frame_rate"),
    }


def still(video: str | Path, t: float, out_png: str | Path) -> Path:
    out_png = Path(out_png)
    out_png.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([FFMPEG, "-y", "-loglevel", "error", "-ss", f"{t:.3f}", "-i", str(video),
                    "-frames:v", "1", str(out_png)], check=True,
                   creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    return out_png


def contact_sheet(video: str | Path, out_png: str | Path, times: list[float], cols: int = 3, cell=(640, 360)) -> Path:
    """Tile frames from `video` at `times` into one PNG for quick visual verification."""
    import os
    import shutil
    import threading
    from PIL import Image, ImageDraw
    out_png = Path(out_png)
    out_png.parent.mkdir(parents=True, exist_ok=True)
    # unique per-call temp dir so parallel workers never clobber each other's frames
    tmp_dir = STILLS_DIR / "_tmp_sheet" / f"p{os.getpid()}_{threading.get_ident()}_{int(time.time() * 1000)}"
    tmp_dir.mkdir(parents=True, exist_ok=True)
    frames = []
    for i, t in enumerate(times):
        p = tmp_dir / f"f_{i}.png"
        still(video, t, p)
        im = Image.open(p).convert("RGB").resize(cell, Image.LANCZOS)
        d = ImageDraw.Draw(im)
        d.rectangle([0, 0, 74, 20], fill=(0, 0, 0))
        d.text((5, 4), f"t={t:.2f}s", fill=(255, 255, 255))
        frames.append(im)
    rows = (len(frames) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cell[0], rows * cell[1]), (20, 20, 20))
    for i, im in enumerate(frames):
        sheet.paste(im, ((i % cols) * cell[0], (i // cols) * cell[1]))
    sheet.save(out_png)
    shutil.rmtree(tmp_dir, ignore_errors=True)
    return out_png


def encode_review(raw: str | Path, out_mp4: str | Path, crf: int = 16, preset: str = "slow") -> Path:
    """Encode a raw ddagrab .mkv take to a widely playable H.264 yuv420p 1920x1080@60 MP4."""
    out_mp4 = Path(out_mp4)
    out_mp4.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        [FFMPEG, "-y", "-hide_banner", "-loglevel", "error", "-i", str(raw),
         "-vf", "format=yuv420p", "-c:v", "libx264", "-preset", preset, "-crf", str(crf),
         "-r", "60", "-g", "120", "-movflags", "+faststart", "-an", str(out_mp4)],
        check=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    return out_mp4


def mean_luma(video: str | Path, t: float) -> float:
    """Average luma (0..255) of one frame, used for a quick black-frame sanity check."""
    out = subprocess.run([FFMPEG, "-loglevel", "error", "-ss", f"{t:.3f}", "-i", str(video), "-frames:v", "1",
                          "-vf", "scale=64:36,format=gray", "-f", "rawvideo", "-"],
                         capture_output=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)).stdout
    return (sum(out) / len(out)) if out else -1.0


class Recorder:
    """ddagrab desktop-duplication recorder at 60 fps (cursor hidden), raw H.264 yuv444p mkv."""

    def __init__(self, out_path: str | Path, fps: int = 60, offset_x: int = 0, offset_y: int = 0,
                 video_size: str | None = None, extra_vf: str | None = None):
        self.out_path = Path(out_path)
        self.out_path.parent.mkdir(parents=True, exist_ok=True)
        self.fps = fps
        # build ddagrab input (option order: output_idx, framerate, draw_mouse, video_size, offset)
        opts = [f"framerate={fps}", "draw_mouse=0", "output_idx=0"]
        if video_size:
            opts.append(f"video_size={video_size}")
        if offset_x or offset_y:
            opts.append(f"offset_x={offset_x}")
            opts.append(f"offset_y={offset_y}")
        filt = "hwdownload,format=bgra"
        if extra_vf:
            filt += "," + extra_vf
        self.cmd = [
            FFMPEG, "-y", "-hide_banner", "-loglevel", "error", "-nostats",
            "-f", "lavfi", "-i", "ddagrab=" + ":".join(opts),
            "-vf", filt, "-c:v", "libx264", "-preset", "ultrafast", "-qp", "0", "-pix_fmt", "yuv444p",
            "-r", str(fps), str(self.out_path),
        ]
        self.proc: subprocess.Popen | None = None
        self.t0 = 0.0

    def start(self) -> "Recorder":
        self.proc = subprocess.Popen(self.cmd, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
                                     stderr=subprocess.DEVNULL, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        self.t0 = time.time()
        time.sleep(0.35)  # let ddagrab spin up before the action begins
        return self

    def stop(self, timeout: float = 12.0) -> float:
        """Stop cleanly (q on stdin), finalize the mkv. Returns wall-clock recording time."""
        if self.proc is None:
            return 0.0
        wall = time.time() - self.t0
        try:
            if self.proc.poll() is None and self.proc.stdin:
                self.proc.stdin.write(b"q\n")
                self.proc.stdin.flush()
                self.proc.wait(timeout=timeout)
        except Exception:
            try:
                self.proc.terminate()
                self.proc.wait(timeout=5)
            except Exception:
                try:
                    self.proc.kill()
                except Exception:
                    pass
        self.proc = None
        return wall

    def __enter__(self):
        return self.start()

    def __exit__(self, *exc):
        self.stop()


def capture_take(name: str, action, port: int = DEFAULT_PORT, fps: int = 60, lead: float = 0.0,
                 still_times: list[float] | None = None, manifest: list | None = None, notes: str = "") -> dict:
    """Record `name`.mkv while running `action()`; then probe + extract verification stills.

    `action` is a callable receiving the Recorder (so it can read elapsed time). Stills are extracted
    at `still_times` (seconds into the video) or automatically at 10/50/85% of the duration.
    """
    out = RAW_DIR / f"{name}.mkv"
    rec = Recorder(out, fps=fps)
    rec.start()
    rec.lead = lead
    try:
        action(rec)
    finally:
        wall = rec.stop()
    info = probe(out)
    dur = info.get("duration") or wall
    times = still_times or [round(dur * f, 2) for f in (0.1, 0.5, 0.85)]
    stills_out = []
    lumas = []
    for i, t in enumerate(times):
        if t >= dur:
            continue
        sp = STILLS_DIR / f"{name}_t{int(round(t * 100)):05d}.png"
        still(out, t, sp)
        stills_out.append(str(sp.relative_to(ROOT)).replace("\\", "/"))
        lumas.append(round(mean_luma(out, t), 1))
    info.update({"name": name, "stills": stills_out, "lumas": lumas, "notes": notes,
                 "captured_at": time.strftime("%Y-%m-%d %H:%M:%S")})
    if manifest is not None:
        manifest.append(info)
    print(json.dumps(info, indent=1))
    return info


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def _main(argv: list[str]) -> int:
    if len(argv) < 2:
        print(__doc__)
        return 0
    op = argv[1]
    if op == "probe":
        print(json.dumps(probe(argv[2]), indent=1))
    elif op == "still":
        print(still(argv[2], float(argv[3]), argv[4]))
    elif op == "cmd":
        print(cmd(" ".join(argv[2:])))
    elif op == "serve":
        port = int(argv[2]) if len(argv) > 2 else DEFAULT_PORT
        print(f"ping {port}: {ping(port)}")
    else:
        print(__doc__)
    return 0


if __name__ == "__main__":
    sys.exit(_main(sys.argv))
