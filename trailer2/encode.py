"""Encode raw takes to H.264 MP4 and draw contact sheets, two at a time: python encode.py [names]"""
import sys
from concurrent.futures import ThreadPoolExecutor
import director as d
CAP = d.RAW_DIR.parent
def one(n):
    raw, mp4 = CAP / "raw" / f"{n}.mkv", CAP / "mp4" / f"{n}.mp4"
    d.encode_review(raw, mp4, crf=14, preset="medium"); i = d.probe(mp4)
    d.contact_sheet(mp4, CAP / "sheets" / f"{n}.png", [i["duration"] * (k + .5) / 12 for k in range(12)], cols=3)
    return f'{n}: {i["width"]}x{i["height"]} {i["fps"]}fps {i["duration"]}s {i["size_mb"]}MB'
with ThreadPoolExecutor(2) as ex:
    for r in ex.map(one, sys.argv[1:] or [p.stem for p in (CAP / "raw").glob("*.mkv")]): print(r, flush=True)
