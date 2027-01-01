"""Records a hidden game picture by picture, so the movement is even however long a picture takes and the PC stays free.

For every picture: the simulation is moved on (paused game, SET timestep + STEP), the camera is worked out here and set with
CAM TO ... 0, the window is saved with SHOT and handed to ffmpeg (lossless H.264, 60 fps). Beside the film a .json is written
with what the edit needs per picture: time, timestep, camera, the bodies asked for, the mouse and the marks set by the take.
"""
import contextlib, datetime, hashlib, json, subprocess, time
from types import SimpleNamespace
import numpy as np
from common import *

CAP = HERE / "captures" / "broll15"
FPS = 60
CODE = {p.replace(".", "_"): hashlib.sha256((HERE / p).read_bytes()).hexdigest()[:16] for p in ("takes.py", "recorder.py", "versions.py")}      # as they are when the take starts
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


@contextlib.contextmanager
def locked(p):
    lock = p.with_suffix(".lock")
    while True:
        try: os.close(os.open(lock, os.O_CREAT | os.O_EXCL)); break
        except (FileExistsError, PermissionError): time.sleep(.05)
    try: yield
    finally: lock.unlink()


def clamp(t): return min(1.0, max(0.0, t))


def ease(t):
    """The soft start and stop of the game's own camera (camera_director.cpp), 0 to 1."""
    t = clamp(t); return t * t * t * (t * (t * 6 - 15) + 10)


def ramp(t, t0, t1, a, b, log=False):
    """From a (until t0) softly to b (from t1); log for sizes, which should grow by the same factor."""
    k = ease((t - t0) / (t1 - t0)); return a * (b / a) ** k if log else a + (b - a) * k


def drift(t, seconds, a, b):
    """An even slow zoom over the whole take (same factor per second), so that no shot starts or ends static."""
    return a * (b / a) ** (t / seconds)


def path(t, points, log=False):
    """Smooth curve through (time, value) points without overshoot: speeds match at the points, and the first and last piece run on outside."""
    f = math.log if log else float; ts = [p[0] for p in points]; v = [f(p[1]) for p in points]; n = len(ts)
    d = [(v[i + 1] - v[i]) / (ts[i + 1] - ts[i]) for i in range(n - 1)]
    m = [d[0]] + [0.0 if d[i - 1] * d[i] <= 0 else 2 * d[i - 1] * d[i] / (d[i - 1] + d[i]) for i in range(1, n - 1)] + [d[-1]]
    if t <= ts[0] or t >= ts[-1]:
        i = 0 if t <= ts[0] else n - 1; y = v[i] + m[i] * (t - ts[i]); return math.exp(y) if log else y
    i = max(k for k in range(n - 1) if ts[k] <= t); h = ts[i + 1] - ts[i]; s = (t - ts[i]) / h
    y = (2 * s ** 3 - 3 * s * s + 1) * v[i] + (s ** 3 - 2 * s * s + s) * h * m[i] + (3 * s * s - 2 * s ** 3) * v[i + 1] + (s ** 3 - s * s) * h * m[i + 1]
    return math.exp(y) if log else y


def clock(points):
    """Time of the simulation as a smooth curve through (seconds of the film, time of the simulation): returns the step of a picture."""
    return lambda t: max(1e-3, path(t + 1 / FPS, points) - path(t, points))


def updates(step):
    """A step of simulated time as (timestep, updates); the game goes up to 50 per update."""
    n = max(1, math.ceil(step / 50)); return step / n, n


class Encoder:
    def __init__(s, out, w, h, full=False):
        out.parent.mkdir(parents=True, exist_ok=True); s.out = out
        s.p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{w}x{h}", "-r", str(FPS), "-i", "-",
                                "-c:v", "libx264", "-preset", "ultrafast", "-qp", "0", "-threads", "4", "-pix_fmt", "yuv444p", "-color_range", "pc", "-colorspace", "bt709",
                                "-vf", ("scale=1920:1080:flags=lanczos," if full and w != 1920 else "") + "scale=out_color_matrix=bt709:out_range=pc", str(out)], stdin=subprocess.PIPE, creationflags=NO_WINDOW)

    def write(s, picture): s.p.stdin.write(np.ascontiguousarray(picture).tobytes())

    def close(s):
        s.p.stdin.close()
        if s.p.wait(): raise RuntimeError(f"ffmpeg failed on {s.out}")


def read_bmp(p):
    b = np.fromfile(p, np.uint8); off, w, h = (int(b[i:i + 4].view(np.int32)[0]) for i in (10, 18, 22)); n = int(b[28:30].view(np.uint16)[0]) // 8
    row = (w * n + 3) // 4 * 4; a = b[off:off + row * abs(h)].reshape(abs(h), row)[:, :w * n].reshape(abs(h), w, n)[:, :, :3]
    return a[::-1] if h > 0 else a


class Studio(Film):
    """A hidden game with a film camera. quick: half the size, to try things out."""
    def __init__(s, quick=False, size=None, **k):
        w, h = size or ((960, 540) if quick else (1920, 1080)); super().__init__(w, h, **k); s.quick = quick; s.pixel = 1 if quick else 1920 / w      # a smaller window is enlarged to 1920x1080
        s.mouse, s.down = None, False; s.dry = False; s.version, s.extra = None, {}      # A to E: written behind the name of the take (versions.py)

    def scene(s, path, *a, **k):
        super().scene(path, *a, **k); s.used = [Path(path)]; s.seed = k.get("seed")

    def note(s, clip, name, frames, marks, per):
        """What is needed to film it again, small enough for git: beside the clip and in takes_log.json."""
        sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()[:16]; exe = Path(os.environ["GRAVITY_EXE"]); commit = exe.parent / "commit.txt"
        e = dict(clip=clip.name, take=name, date=datetime.datetime.now().isoformat(timespec="seconds"), game=commit.read_text().strip() if commit.exists() else "unknown", exe_sha256=sha(exe),
                 scenes={p.name: sha(p) for p in s.used}, **CODE, settings=s.settings | {"life_rate at the end": s.cmd("GET life_rate")}, size=[s.width, s.height], fps=FPS, frames=frames, marks=marks, seconds_per_frame=round(per, 3))
        clip.with_suffix(".json").write_text(json.dumps(e, indent=1)); log = HERE / "takes_log.json"
        with locked(log):      # several takes can be filmed at the same time
            old = json.loads(log.read_text()) if log.exists() else []; log.write_text("[\n" + ",\n".join(json.dumps(x) for x in old + [e]) + "\n]\n", newline="\n")

    def picture(s):
        p = Path(s.folder.name) / "picture.bmp"; s.cmd(f"SHOT {p.as_posix()}"); return read_bmp(p)

    def look(s, cam):
        """cam: (x, y, width) of the middle of the picture in the world."""
        return f"CAM TO {cam[0]:.6f} {cam[1]:.6f} {cam[2]:.6f} 0"

    def at(s, point, w, fx=HI, fy=.5):
        """Camera that shows the point at the screen fraction fx, fy with visible width w."""
        return point[0] + (.5 - fx) * w, point[1] + (.5 - fy) * w * s.height / s.width, w

    def point(s, x, y, warp=True):
        """Mouse, in window pixels."""
        s.mouse = (x, y); s.move(x, y)

    def survey(s, step, id, tests, limit=20000):
        """Runs on without pictures and returns the simulated time at which each test(object) is first true. The scene must be loaded again after it."""
        s.cmd(f"SET timestep {step}"); found = {}; t0 = float(s.metrics()["time"])
        for n in range(limit):
            r = s.ask(f"OBJECT {id}"); o = json.loads(r) if r.startswith("{") else None
            for k, test in tests.items():
                if k not in found and test(o): found[k] = n * step
            if len(found) == len(tests): return found
            s.cmd("STEP 1")
        raise RuntimeError(f"not reached: {set(tests) - set(found)}, {o}")

    def film(s, name, seconds, frame, bodies=(), over=None, dry=False):
        """Records. frame(t, o) is called once per picture with the time and the bodies (id -> OBJECT, None when gone) as they
        are at the last picture (dry: no pictures, only the marks), and returns the timestep for this one (or (timestep, updates); 0 to stand still) and a
        function that gives the camera from the bodies as they are after it. over(picture, t): changes the finished picture."""
        dry = dry or s.dry      # s.dry: of a whole take
        if s.version: name = f"{name}_{s.version}"
        if s.quick: out = CAP / "quick" / f"{name}.mkv"
        else: out = next(p for n in range(1, 1000) if not (p := CAP / "raw" / f"{name}_take{n}.mkv").exists())      # never over an older one
        s.settings = {k: s.cmd(f"GET {k}") for k in ("seed", "gravity", "heat", "bloom", "fuel_burn", "max_particles", "autobound") + tuple("layer_" + l for l in ("trails", "orbit", "roche", "lagrange", "life"))}
        enc = None if dry else Encoder(out, s.width, s.height, not s.quick); rows, marks, seen, start = [], {}, {}, time.time()
        def read(replies):
            for i, r in zip(bodies, replies): seen[i] = json.loads(r) if r.startswith("{") else None
            return seen
        def ask(cmds):
            replies = s.ask("\n".join(cmds)).split("\n"); bad = [r for c, r in zip(cmds, replies) if r.startswith("ERR") and not c.startswith("OBJECT")]
            if bad: raise RuntimeError(bad)
            return replies
        s.marks = marks; s.cmd("PAUSE"); o = read(ask([f"OBJECT {i}" for i in bodies]) if bodies else [])
        try:
            for n in range(round(seconds * FPS)):
                t = s.t = n / FPS; ts, camera = frame(t, o); ts, k = ts if isinstance(ts, tuple) else (ts, 1)
                cmds = ([f"SET timestep {ts:.5f}", f"STEP {k}"] if ts > 0 else []) + [f"OBJECT {i}" for i in bodies]
                s.moved = cmds[:2] if ts > 0 else []    # for a second game that keeps step
                if cmds: replies = ask(cmds); o = read(replies[len(replies) - len(bodies):] if bodies else [])
                cam = camera(o) if callable(camera) else camera
                if dry: continue
                s.cam = cam
                if cam: s.cmd(s.look(cam))
                a = s.picture()
                if over is not None: a = over(a, t)
                enc.write(a)
                rows.append(dict(t=round(t, 4), ts=ts, updates=k, cam=cam, mouse=s.mouse and [c * s.pixel for c in s.mouse], down=s.down, bodies={i: dict(x=b["x"], y=b["y"], temp=round(b["temp"], 1), mass=b["mass"], level=b.get("life_level")) for i, b in o.items() if b}, **s.extra))
        finally:
            if enc: enc.close()
        if dry: return marks
        took = time.time() - start; per = took / max(1, len(rows))
        out.with_suffix(".frames.json").write_text(json.dumps(dict(name=name, seconds=seconds, fps=FPS, size=[s.width, s.height], per_frame=per, marks=marks, frames=rows)))
        if not s.quick: s.note(out, name, len(rows), marks, per)
        print(f"{out.stem}: {len(rows)} pictures, {per:.3f} s each, {took:.0f} s, marks {marks}, errors {s.errors()}", flush=True)
        return out

    def mark(s, what):
        """Notes the time of something that happens in the take, once."""
        s.marks.setdefault(what, round(s.t, 2))


class Panel(Film):
    """A second, small game that runs the same scene in step with the first (same seed, same updates), only for one window of the
    interface. The window is laid over the film larger than in the game, so that its words can be read on a phone."""
    def __init__(s, widget, scale, corner, size=(760, 700)):
        super().__init__(*size); s.widget, s.scale, s.corner = widget, scale, corner

    def picture(s):
        """The window of the interface alone, enlarged."""
        from PIL import Image
        p = Path(s.folder.name) / "panel.bmp"; s.cmd(f"SHOT {p.as_posix()}"); s.seen = s.ui(); u = s.seen[s.widget]; a = read_bmp(p)
        a = a[int(u["y"]):math.ceil(u["y"] + u["height"]), int(u["x"]):math.ceil(u["x"] + u["width"]), ::-1]; im = Image.fromarray(np.ascontiguousarray(a))
        return np.asarray(im.resize((round(im.width * s.k), round(im.height * s.k)), Image.Resampling.LANCZOS))[:, :, ::-1]

    def lay(s, film):
        """over() of a film: keeps step and lays the window over the picture."""
        s.k = s.scale * film.width / 1920; x, y = (round(c * film.width / 1920) for c in s.corner)
        def over(a, t):
            if film.moved: s.batch(film.moved)
            p = s.picture(); a = a.copy(); h, w = min(p.shape[0], a.shape[0] - y), min(p.shape[1], a.shape[1] - x); a[y:y + h, x:x + w] = p[:h, :w]
            if s.widget == "object_info": film.extra = dict(window=s.box(s.widget), rows=s.rows())
            return a
        return over

    def box(s, *names):
        """Widgets of the last picture as x, y, width, height in the finished 1920x1080 picture."""
        v = s.seen[s.widget]; q = [s.seen[n] for n in names]; x, y = min(u["x"] for u in q), min(u["y"] for u in q); X, Y = max(u["x"] + u["width"] for u in q), max(u["y"] + u["height"] for u in q)
        return [round(c, 1) for c in (s.corner[0] + (x - v["x"]) * s.scale, s.corner[1] + (y - v["y"]) * s.scale, (X - x) * s.scale, (Y - y) * s.scale)]

    def rows(s):
        """The rows of the info window: name -> box. For the edit, which emphasises some of them."""
        return {s.seen[k]["text"]: s.box(k, k.replace("label", "value")) for k in s.seen if k.startswith("object_info_label_")}

    def place(s, name):
        """Middle of a widget in the finished 1920x1080 picture."""
        u = s.ui(); w, v = u[name], u[s.widget]; return tuple(c + (w[a] + w[b] / 2 - v[a]) * s.scale for c, a, b in zip(s.corner, "xy", ("width", "height")))


class Drawing(Film):
    """A second, small game in step with the first that shows only what one layer draws: a picture with the layer less one without.
    Enlarged and added to the film, so lines, crosses and words are large and the worlds stay sharp. The lines of the selected body,
    which the game always draws, are in both pictures and so not in the film."""
    def __init__(s, layer, body, size): super().__init__(*size); s.layer, s.body = layer, body

    def picture(s):
        p = Path(s.folder.name) / "layer.bmp"; s.cmd(f"SHOT {p.as_posix()}"); return read_bmp(p).astype(np.int16)

    def over(s, film, other):
        """other: a second body; selecting that and then ours again starts its trail anew, which would lie on its orbit."""
        from PIL import Image
        def lay(a, t):
            if film.moved: s.batch(film.moved)
            x, y, w = film.cam; s.cmd(f"CAM TO {x:.6f} {y:.6f} {w:.6f} 0")
            for i in (other, s.body): o = s.object(i); s.click(*s.world_to_window(o["x"], o["y"]))
            s.cmd(f"SET layer_{s.layer} 0"); without = s.picture(); s.cmd(f"SET layer_{s.layer} 1"); d = np.clip(s.picture() - without, 0, 255).astype(np.uint8)
            if s.layer == "orbit": hidden = d[:, :, 2] > 1.2 * d[:, :, 0].astype(np.int16) + 6; d[hidden] = d[hidden][:, 2:3]      # where the trail lies on the line its blue and green are missing (BGR)
            d = np.asarray(Image.fromarray(np.ascontiguousarray(d)).resize((a.shape[1], a.shape[0]), Image.Resampling.LANCZOS)).astype(np.int16)
            return np.clip(a + d, 0, 255).astype(np.uint8)
        return lay


def tiles(out, times, cols=4, width=480, src=None):
    """Pictures of a film at the given times, side by side, to look at."""
    from PIL import Image, ImageDraw
    src = Path(src); ims = []
    for t in times:
        r = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", f"{t:.4f}", "-i", str(src), "-frames:v", "1", "-f", "image2pipe", "-c:v", "bmp", "-"], capture_output=True, creationflags=NO_WINDOW).stdout
        if not r: continue
        import io; im = Image.open(io.BytesIO(r)).convert("RGB"); im = im.resize((width, width * im.height // im.width), Image.Resampling.LANCZOS); ImageDraw.Draw(im).text((6, 6), f"{t:.2f}", fill=(255, 220, 0)); ims.append(im)
    h = ims[0].height; sheet = Image.new("RGB", (cols * width, -(-len(ims) // cols) * h))
    for i, im in enumerate(ims): sheet.paste(im, (i % cols * width, i // cols * h))
    out = Path(out); out.parent.mkdir(parents=True, exist_ok=True); sheet.save(out); return out
