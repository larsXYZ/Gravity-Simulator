"""Run the real game from a script, hidden from the user, and drive it over UDP.

    from sim import Sim
    with Sim() as sim:
        star = sim.add(0, 0, 0, 0, 1000, "STAR")
        sim.add_orbiting(star, 300, 5)
        sim.step(5000)
        print(sim.metrics()["energy"], sim.history())
        sim.shot("out.png")

Each Sim starts its own game (--test): no visible window, own settings, a free
port, paused at the start. Several can run side by side. It only ever stops the
game it started. Command reference: CLAUDE.md.
"""
import json
import math
import os
import socket
import subprocess
import tempfile
import time
from contextlib import contextmanager
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
G = 0.00667  # src/CONSTANTS.h


def world_radius(body):
    """How large a rocky or terrestrial body has to be: the volumes of what it is made of add up."""
    density = dict(rock=1, iron=2.7, water=0.65, carbon=0.8, gold=3, gems=1, isotopes=1, methane=0.5, sulphur=0.7)
    earth = dict(rock=64.5, iron=30, water=5, carbon=0.1, isotopes=0.25, sulphur=0.2)
    def volume(made):  # gas is as dense as Earth's mix
        return sum(share / density[part] if part != "gas" else share * volume(earth) for part, share in made.items()) / sum(made.values())
    return 2 * (body["mass"] * volume(body["made_of"]) / volume(earth)) ** (1 / 3)


class SimError(RuntimeError):
    pass


def find_exe():
    """GRAVITY_EXE if set, else the most recently built game."""
    if os.environ.get("GRAVITY_EXE"):
        return Path(os.environ["GRAVITY_EXE"]).resolve()
    built = [p for config in ("Debug", "Release") for p in ROOT.glob(f"build*/bin/{config}/Gravity-Simulator.exe")
             if p.parents[2].name in ("build", "build_x64")]
    if not built:
        raise SimError("game not built: cmake --build build --config Debug --target Gravity-Simulator -- -m")
    return max(built, key=lambda p: p.stat().st_mtime)


class Sim:
    def __init__(self, width=1280, height=720, seed=1, exe=None, threads=None, idle_timeout=600, shaders=True):
        self.exe = Path(exe) if exe else find_exe()
        self.width, self.height = width, height
        self.held = {}  # mouse buttons and keys held down, with the command that releases them
        self.folder = tempfile.TemporaryDirectory(prefix="gravity-sim-", ignore_cleanup_errors=True)
        port_file = Path(self.folder.name) / "port"
        env = dict(os.environ)
        if threads:
            env["OMP_NUM_THREADS"] = str(threads)
        self.log = open(Path(self.folder.name) / "stderr.txt", "w+", encoding="utf8", errors="replace")
        self.process = subprocess.Popen(
            [str(self.exe), "--test", "--port-file", str(port_file), "--idle-timeout", str(idle_timeout),
             "--owner", str(os.getpid()),
             "--width", str(width), "--height", str(height), "--seed", str(seed)]
            + ([] if shaders else ["--no-shaders"]),
            cwd=self.exe.parent, env=env, stdout=self.log, stderr=self.log, creationflags=0x08000000)
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            deadline = time.monotonic() + 30
            while not port_file.exists():
                if self.process.poll() is not None:
                    raise SimError(f"game stopped at startup (code {self.process.returncode}): {self.output()}")
                if time.monotonic() > deadline:
                    raise SimError("game did not start within 30 s")
                time.sleep(0.02)
            while True:
                try:
                    self.port = int(port_file.read_text())
                    break
                except PermissionError:  # Windows can still hold on to a file that was just renamed
                    if time.monotonic() > deadline:
                        raise
                    time.sleep(0.02)
            self.address = ("127.0.0.1", self.port)  # replies come from another port, so do not connect()
        except BaseException:
            self.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def output(self):
        """What the game wrote to its console."""
        self.log.flush()
        return Path(self.log.name).read_text(encoding="utf8", errors="replace")

    def close(self):
        if self.process.poll() is None:
            try:
                self.socket.sendto(b"QUIT", self.address)
                self.process.wait(5)
            except (OSError, AttributeError, subprocess.TimeoutExpired):  # no address: never got a port
                self.process.kill()
                self.process.wait()
        self.socket.close()
        self.log.close()
        self.folder.cleanup()

    # --- commands -------------------------------------------------------------

    def ask(self, command, timeout=60):
        """Send a command and return the reply as it is, also when it is an ERR."""
        self.socket.settimeout(timeout)
        try:
            self.socket.sendto(command.encode(), self.address)
            reply = self.socket.recv(65536).decode(errors="replace")
        except OSError as e:
            code = self.process.poll()
            state = "is still running" if code is None else f"stopped with code {code}: {self.output()}"
            raise SimError(f"no reply to {command[:80]!r}, the game {state}") from e
        if reply.startswith("FILE "):
            _, size, path = reply.split(" ", 2)
            reply = Path(path).read_text(encoding="utf8", errors="replace")
        return reply

    def cmd(self, command, timeout=60):
        """Send a command; an ERR reply raises."""
        reply = self.ask(command, timeout)
        if reply.startswith("ERR"):
            raise SimError(f"{command[:80]}: {reply}")
        return reply

    def batch(self, commands):
        """Send many commands at once; returns one reply per command. Much faster than one at a time."""
        replies = []
        for i in range(0, len(commands), 500):
            part = commands[i:i + 500]
            answer = self.ask("\n".join(part)).split("\n")
            for command, reply in zip(part, answer):
                if reply.startswith("ERR"):
                    raise SimError(f"{command}: {reply}")
            replies += answer
        return replies

    DEFAULTS = dict(seed=1, timestep=1, fuel_burn=0, life_rate=1, gravity=1, heat=1, bloom=1, gui=1, system_insight=0,
                    autobound=0, autobound_size=8000, viz_density=50, max_particles=10000, layer_gravity=0, layer_temperature=0,
                    layer_gravity_vectors=0, layer_life=0, layer_trails=0, layer_habitability=0,
                    layer_orbit=0, layer_roche=0, layer_lagrange=0)

    def reset(self, **settings):
        """Empty, paused space with DEFAULTS, whatever was changed before. None leaves a setting alone."""
        self.release_all()
        settings = {**self.DEFAULTS, **settings}
        self.batch(["PAUSE", "RESET"] + [f"SET {k} {v}" for k, v in settings.items() if v is not None])

    def add(self, x, y, xv, yv, mass, type="", subtype=""):
        return int(self.cmd(f"ADD {x} {y} {xv} {yv} {mass} {type} {subtype}".rstrip()).split()[1])

    def add_orbiting(self, center, distance, mass, type="", angle=0.0):
        """Add a body on a circular orbit around another."""
        self.flush()
        c = self.object(center)
        speed = math.sqrt(G * (c["mass"] + mass) / distance)
        return self.add(c["x"] + distance * math.cos(angle), c["y"] + distance * math.sin(angle),
                        c["xv"] - speed * math.sin(angle), c["yv"] + speed * math.cos(angle), mass, type)

    def flush(self):
        """New bodies join the simulation at the start of the next frame."""
        self.cmd("PING"); self.cmd("PING")

    def step(self, n):
        """Advance n updates (at the timestep set with SET timestep) and return the iteration."""
        iteration = 0
        while n > 0:
            part = min(n, 2000)
            iteration = int(self.cmd(f"STEP {part}", timeout=120).split()[1])
            n -= part
        return iteration

    def step_until(self, condition, limit, chunk=100):
        """Step until condition(sim) is true. Returns the steps used; raises when the limit is reached."""
        for done in range(0, limit + 1, chunk):
            if condition(self):
                return done
            self.step(chunk)
        raise SimError(f"condition not met within {limit} steps")

    def play(self, steps, per_frame=10):
        """Like step(), but draws in between, so trails and explosions appear in pictures."""
        for _ in range(0, steps, per_frame):
            self.cmd(f"STEP {per_frame}")

    # --- measurements ---------------------------------------------------------

    def metrics(self):
        return json.loads(self.cmd("METRICS"))

    def object(self, id):
        return json.loads(self.cmd(f"OBJECT {id}"))

    def objects(self):
        return [json.loads(line) for line in self.batch([f"OBJECT {i}" for i in self.cmd("LIST").split()])] if self.cmd("COUNT") != "0" else []

    def history(self, kind=None, since=0):
        """Collisions, breakups and star deaths since the last reset or load."""
        return [e for e in json.loads(self.cmd(f"HISTORY {since}")) if kind in (None, e["kind"])]

    def errors(self):
        """Warnings and errors the game has reported, newest first."""
        text = self.cmd("ERRORS")
        return [] if text == "NONE" else text.split("\n")

    def lagrange(self):
        """The pair in Object Info and its five points, or None."""
        text = self.cmd("LAGRANGE")
        return None if text == "NONE" else json.loads(text)

    def dump(self):
        return json.loads(self.cmd("DUMP"))

    def load(self, path):
        path = Path(path)
        return self.cmd(f"LOAD {(path if path.is_absolute() else ROOT / path).as_posix()}")

    # --- mouse, keyboard and interface ---------------------------------------
    # Positions are window pixels; world_to_window() gives those of a body.

    def world_to_window(self, x, y):
        cx, cy, w, h = map(float, self.cmd("CAM").split()[:4])
        return round((x - cx) / w * self.width + self.width / 2), round((y - cy) / h * self.height + self.height / 2)

    def resize(self, width, height):
        """Give the window another size, as when the player drags its edge."""
        self.cmd(f"WINDOW {width} {height}")
        self.width, self.height = width, height

    def move(self, x, y):
        self.cmd(f"MOUSE MOVE {round(x)} {round(y)}")

    def press(self, button="LEFT"):
        self.held[button] = f"MOUSE UP {button}"
        self.cmd(f"MOUSE DOWN {button}")

    def release(self, button="LEFT"):
        self.cmd(f"MOUSE UP {button}")
        self.held.pop(button, None)

    def click(self, x, y, button="LEFT"):
        self.batch([f"MOUSE MOVE {round(x)} {round(y)}", f"MOUSE CLICK {button}"])

    def drag(self, x1, y1, x2, y2, button="LEFT", steps=4):
        self.move(x1, y1)
        self.press(button)
        self.batch([f"MOUSE MOVE {round(x1 + (x2 - x1) * i / steps)} {round(y1 + (y2 - y1) * i / steps)}"
                    for i in range(1, steps + 1)])
        self.release(button)

    def wheel(self, delta, x=None, y=None):
        """Positive zooms in."""
        if x is not None:
            self.move(x, y)
        self.cmd(f"MOUSE WHEEL {delta}")

    @contextmanager
    def hold_key(self, *keys):
        """with sim.hold_key("UP"): sim.step(100)"""
        for key in keys:
            self.held[key] = f"KEYUP {key}"
            self.cmd(f"KEYDOWN {key}")
        try:
            yield
        finally:
            for key in keys:
                self.cmd(self.held.pop(key))

    def press_key(self, key):
        """Unlike KEY, also seen by text boxes and checks for held keys."""
        with self.hold_key(key):
            pass

    def tap_key(self, key):
        """Press and let go within one frame, like a quick press in a slow game."""
        self.cmd(f"KEYTAP {key}")

    def release_all(self):
        while self.held:
            self.cmd(self.held.popitem()[1])

    def ui(self):
        """The visible widgets by name: kind, x, y, width, height, enabled, text, value, items, min, max."""
        return {w["name"]: w for w in json.loads(self.cmd("UI LIST"))}

    def ui_get(self, name):
        return self.cmd(f"UI GET {name}")

    def ui_click(self, name, item=""):
        """Click a widget, or one item (text or number) of a list or table."""
        self.cmd(f"UI CLICK {name} {item}".rstrip())

    def ui_set(self, name, value):
        """Check box 0/1, slider number, list item (text or number), or text."""
        self.cmd(f"UI SET {name} {int(value) if isinstance(value, bool) else value}")

    def select(self, body):
        """Click a body with the Info tool. It must be in view, and no panel in front of it."""
        o = self.object(body)
        self.ui_set("tools", "Info (I)")
        self.click(*self.world_to_window(o["x"], o["y"]))
        self.flush()
        if self.ui_get("object_info_name") != o["name"]:
            raise SimError(f"clicked another body than {body}")

    def ui_close(self, name):
        """Click the close button of a panel."""
        self.cmd(f"UI CLOSE {name}")

    # --- pictures -------------------------------------------------------------

    def shot(self, path, labels=False):
        """Save what the game draws. labels writes each body's id beside it."""
        path = Path(path).resolve()
        path.parent.mkdir(parents=True, exist_ok=True)
        self.cmd(f"SHOT {path.as_posix()}")
        if labels:
            from PIL import Image, ImageDraw
            cx, cy, w, h = map(float, self.cmd("CAM").split()[:4])
            image = Image.open(path).convert("RGB")
            draw = ImageDraw.Draw(image)
            scale = image.width / w
            for o in self.objects():
                x = (o["x"] - cx) * scale + image.width / 2
                y = (o["y"] - cy) * scale + image.height / 2
                draw.text((x + o["radius"] * scale + 4, y - 6), f"{o['id']} {o['type']}", fill=(255, 220, 0))
            image.save(path)
        return path

    def sheet(self, path, pictures=9, steps=500, columns=3, per_frame=10, width=640):
        """One image showing the scene over time, with the iteration on each picture."""
        from PIL import Image, ImageDraw
        frames = []
        for i in range(pictures):
            if i:
                self.play(steps, per_frame)
            frame = Image.open(self.shot(Path(self.folder.name) / "frame.png")).convert("RGB")
            frame = frame.resize((width, width * frame.height // frame.width), Image.LANCZOS)
            ImageDraw.Draw(frame).text((8, frame.height - 18), f"iteration {self.cmd('STATE').split()[3]}", fill=(255, 220, 0))
            frames.append(frame)
        w, h = frames[0].size
        sheet = Image.new("RGB", (w * columns, h * math.ceil(len(frames) / columns)))
        for i, frame in enumerate(frames):
            sheet.paste(frame, (i % columns * w, i // columns * h))
        path = Path(path).resolve()
        path.parent.mkdir(parents=True, exist_ok=True)
        sheet.save(path)
        return path
