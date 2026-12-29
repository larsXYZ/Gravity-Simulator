import glob, json, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d

out = {"review_mp4": [], "raw_mkv": []}
for f in sorted(glob.glob(str(d.ROOT / "trailer" / "captures" / "review" / "*.mp4"))):
    p = d.probe(f)
    out["review_mp4"].append(p)
    print("MP4", Path(f).name, p["codec"], f"{p['width']}x{p['height']}", "fps", p["fps"], "frames", p["frames"],
          "dur", p["duration"], p["pix_fmt"], f"{p['size_mb']}MB")
for f in sorted(glob.glob(str(d.ROOT / "trailer" / "captures" / "raw" / "review_*.mkv"))):
    p = d.probe(f)
    out["raw_mkv"].append(p)
    print("RAW", Path(f).name, f"{p['width']}x{p['height']}", "fps", p["fps"], "frames", p["frames"],
          "dur", p["duration"], p["pix_fmt"], f"{p['size_mb']}MB")
(d.ROOT / "trailer" / "captures" / "review" / "verification.json").write_text(json.dumps(out, indent=1))
