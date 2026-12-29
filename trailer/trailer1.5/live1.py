"""Shot 1 in real time, one take: python live1.py [life rate] [seed]. Prints what happens when and saves a picture each second."""
from common import *
import scenes15, sys, time
scenes15.build(); rate, seed = float(sys.argv[1]), int(sys.argv[2])
FALL = 4.5         # seconds the camera falls, at timestep 15; then 50; 6 once there are people
with Film() as f:
    f.scene(HERE / "scenes/opening.json", 15, rate, seed=seed)
    f.cmd(f"CAM TO {(.5-.36)*4900} 0 4900 0"); f.cmd(f"CAM ANCHOR {HI} 0.5"); f.play(60, 1)
    f.cmd(f"CAM FOLLOW {scenes15.DUNE} 54 {FALL} SMOOTH"); f.cmd("UNPAUSE"); t0 = time.time(); seen = {}; n = []; stage = 0; it0 = int(f.cmd("STATE").split()[3])
    while (t := time.time() - t0) < 15:
        o = f.object(scenes15.DUNE)
        if o["life_level"] not in seen: seen[o["life_level"]] = round(t, 1)
        if o["life"]["land"] > .25: seen.setdefault("half green", round(t, 1))
        if stage == 0 and t > FALL - .7: f.cmd("SET timestep 50"); stage = 1
        if o["life_level"] >= 4 and stage == 1: f.cmd("SET timestep 6"); stage = 2
        if t > len(n): n.append(f"live_{len(n):02d}"); f.shot(RAW / f"{n[-1]}.png")
        time.sleep(.02)
    print(rate, seed, seen, "updates/s", (int(f.cmd("STATE").split()[3]) - it0) / t, f.errors())
sheet(n, RAW / "_live.png", 4)
