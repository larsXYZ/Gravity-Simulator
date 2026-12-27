"""Post-process recorded b-roll takes: probe raw, encode H.264 yuv420p MP4, contact sheets, manifest.

Runs in parallel (one worker per take). Reads trailer/captures/broll/takes_meta.json written by
broll_capture.py, writes trailer/captures/broll/manifest.json + manifest.md.

    python trailer/broll_post.py                # process takes not yet in manifest (or with missing mp4)
    python trailer/broll_post.py --force        # re-encode/re-sheet everything
    python trailer/broll_post.py name1 name2    # specific takes
"""
from __future__ import annotations

import concurrent.futures as cf
import json
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

BROLL = d.ROOT / "trailer" / "captures" / "broll"
RAW = BROLL / "raw"
MP4 = BROLL / "mp4"
STILLS = BROLL / "stills"
SHEETS = STILLS / "sheets"
META = BROLL / "takes_meta.json"
MANIFEST_JSON = BROLL / "manifest.json"
MANIFEST_MD = BROLL / "manifest.md"


def probe(path: Path, mode: str = "frames") -> dict:
    """ffprobe a video. mode: 'frames' (decode+count, accurate), 'packets' (fast), 'none' (header only)."""
    args = [d.FFPROBE, "-v", "error", "-select_streams", "v:0"]
    if mode == "frames":
        args += ["-count_frames", "-show_entries",
                 "stream=codec_name,width,height,r_frame_rate,avg_frame_rate,nb_read_frames,nb_frames,duration,pix_fmt"]
    elif mode == "packets":
        args += ["-count_packets", "-show_entries",
                 "stream=codec_name,width,height,r_frame_rate,avg_frame_rate,nb_read_packets,nb_frames,duration,pix_fmt"]
    else:
        args += ["-show_entries", "stream=codec_name,width,height,r_frame_rate,avg_frame_rate,nb_frames,duration,pix_fmt"]
    args += ["-show_entries", "format=duration,size,bit_rate", "-of", "json", str(path)]
    out = subprocess.run(args, capture_output=True, text=True, creationflags=subprocess.CREATE_NO_WINDOW).stdout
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
    dur = float(fm.get("duration") or st.get("duration") or 0.0)
    frames = int(st.get("nb_read_frames") or st.get("nb_read_packets") or st.get("nb_frames") or 0)
    if not frames and dur and fps:
        frames = int(round(dur * fps))
    return {"file": str(path).replace("\\", "/"), "codec": st.get("codec_name"), "width": int(st.get("width") or 0),
            "height": int(st.get("height") or 0), "fps": round(fps, 3), "frames": frames, "duration": round(dur, 3),
            "size_mb": round(float(fm.get("size") or 0) / 1e6, 2), "pix_fmt": st.get("pix_fmt"),
            "r_frame_rate": st.get("r_frame_rate")}


def encode(raw: Path, mp4: Path, crf: int = 16, preset: str = "medium"):
    mp4.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([d.FFMPEG, "-y", "-hide_banner", "-loglevel", "error", "-i", str(raw),
                    "-vf", "format=yuv420p", "-c:v", "libx264", "-preset", preset, "-crf", str(crf),
                    "-r", "60", "-g", "120", "-movflags", "+faststart", "-an", str(mp4)],
                   check=True, creationflags=subprocess.CREATE_NO_WINDOW)


def post_one(name: str, meta: dict, force: bool = False, resheet: bool = False) -> dict:
    t0 = time.time()
    raw = d.ROOT / meta["raw"]
    mp4 = MP4 / f"{name}.mp4"
    rinfo = probe(raw, "packets")
    if not resheet and (force or not mp4.exists() or mp4.stat().st_mtime < raw.stat().st_mtime):
        encode(raw, mp4)
    minfo = probe(mp4, "frames")
    dur = rinfo.get("duration") or minfo.get("duration") or 0.0
    times = meta.get("times")
    if not times:
        n = 10 if dur < 12 else 12
        times = [round(0.25 + (dur - 0.5) * i / (n - 1), 2) for i in range(n)]
    times = [round(min(max(0.0, t), max(0.0, dur - 0.06)), 2) for t in times]
    sheet = SHEETS / f"{name}_sheet.png"
    d.contact_sheet(mp4, sheet, times, cols=4, cell=(480, 270))
    stills = []
    for t in times[:4]:
        sp = STILLS / f"{name}_t{t:05.2f}.png"
        d.still(mp4, t, sp)
        stills.append(str(sp.relative_to(d.ROOT)).replace("\\", "/"))
    lum = [round(d.mean_luma(mp4, t), 1) for t in times]
    entry = {
        "take": name, "shot": meta.get("shot", ""), "header": meta.get("header", ""), "scenario": meta.get("scenario", ""),
        "setup_commands": meta.get("setup_commands", ""), "what_happens": meta.get("what_happens", ""),
        "notes": meta.get("notes", ""), "extra": meta.get("extra", {}),
        "raw": meta["raw"], "mp4": str(mp4.relative_to(d.ROOT)).replace("\\", "/"),
        "sheet": str(sheet.relative_to(d.ROOT)).replace("\\", "/"), "stills": stills,
        "raw_probe": rinfo, "mp4_probe": minfo, "sheet_times": times, "sheet_lumas": lum,
        "captured_at": meta.get("recorded_at", ""), "status": "ok",
    }
    print(f"[post] {name}: raw {rinfo['duration']}s {rinfo['width']}x{rinfo['height']}@{rinfo['fps']} | "
          f"mp4 {minfo['duration']}s {minfo['frames']}f {minfo['size_mb']}MB | {time.time()-t0:.1f}s", flush=True)
    return entry


def write_md(manifest: dict):
    order = ["S01", "S02", "S03", "S04", "S05", "S06", "S07", "S08"]
    lines = ["# v1.4 Trailer — B-roll capture manifest (round 2, full pass)", "",
             f"Generated: {time.strftime('%Y-%m-%d %H:%M:%S')}  |  takes: **{len(manifest)}**", "",
             "All takes captured at **1920x1080 @ 60 fps** from the fullscreen Release x64 build (b386f06 code) with ffmpeg "
             "`ddagrab` (cursor hidden, lossless yuv444p raw `.mkv`). Playable MP4s are H.264 High, yuv420p, CRF 16 "
             "(`-preset medium`), no audio. **HUD is hidden on every shot except S07** (round-2 look rules). "
             "Recorded clean — no burned-in headers/captions; simple feature headers are added in the edit.", "",
             "Folders: `mp4/` playable takes, `raw/` lossless ddagrab sources, `stills/` verification stills, "
             "`stills/sheets/` contact sheets (4x4 grid per take), `endcard/` minimal end card + title overlay assets.", ""]
    for shot in order:
        takes = [v for v in manifest.values() if v.get("shot") == shot]
        if not takes:
            continue
        takes.sort(key=lambda e: e["take"])
        lines += [f"## {shot} — {takes[0]['header']}", "",
                  "| Take | Duration / frames | Scenario | What happens / notes | Sheet |",
                  "|---|---|---|---|---|"]
        for e in takes:
            p = e["mp4_probe"]
            notes = e["what_happens"].replace("|", "/")
            extra = []
            if e.get("setup_commands"):
                extra.append("cmd: `" + e["setup_commands"].replace("|", "/") + "`")
            if e.get("notes"):
                extra.append("notes: " + e["notes"].replace("|", "/"))
            lines.append(f"| `mp4/{e['take']}.mp4` | {p['duration']:.2f}s / {p['frames']}f | `{e['scenario']}` | "
                         f"{notes} {' '.join(extra)} | `{Path(e['sheet']).name}` |")
        lines.append("")
    MANIFEST_MD.write_text("\n".join(lines), encoding="utf-8")


def main(argv):
    force = "--force" in argv
    resheet = "--resheet" in argv
    names = [a for a in argv[1:] if not a.startswith("--")]
    meta = json.loads(META.read_text()) if META.exists() else {}
    manifest = json.loads(MANIFEST_JSON.read_text()) if MANIFEST_JSON.exists() else {}
    todo = []
    for n, m in meta.items():
        if names and n not in names:
            continue
        if resheet:
            if (MP4 / f"{n}.mp4").exists():
                todo.append((n, m))
        elif force or n not in manifest or not (MP4 / f"{n}.mp4").exists():
            todo.append((n, m))
    if not todo:
        print("nothing to post-process")
    SHEETS.mkdir(parents=True, exist_ok=True)
    with cf.ThreadPoolExecutor(max_workers=6) as ex:
        futs = {ex.submit(post_one, n, m, force, resheet): n for n, m in todo}
        for fut in cf.as_completed(futs):
            n = futs[fut]
            try:
                manifest[n] = fut.result()
            except Exception as e:
                print(f"[post] FAILED {n}: {e}", flush=True)
    MANIFEST_JSON.write_text(json.dumps(manifest, indent=1))
    write_md(manifest)
    print(f"manifest: {len(manifest)} takes -> {MANIFEST_MD.relative_to(d.ROOT)}")


if __name__ == "__main__":
    main(sys.argv)
