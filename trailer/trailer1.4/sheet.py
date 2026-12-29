"""Contact sheets straight from raw takes: python sheet.py name [name ...]"""
import subprocess, sys
import director as d
CAP = d.RAW_DIR.parent; (CAP / "sheets").mkdir(exist_ok=True)
procs = []
for n in sys.argv[1:]:
    raw = CAP / "raw" / f"{n}.mkv"
    dur = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(raw)], capture_output=True, text=True).stdout)
    procs.append(subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-threads", "2", "-i", str(raw), "-vf",
        f"fps=12/{dur:.3f}:round=down,scale=640:-1,tile=3x4", "-frames:v", "1", str(CAP / "sheets" / f"{n}.png")]))
for p in procs: p.wait()
