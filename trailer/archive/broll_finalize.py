"""Finalize the b-roll folder after round 3: move superseded takes out of the main folders, write
manifest.json + manifest.md (recommended take per shot, timestep, framing A/B, notes) and STATUS.md.

Run: python trailer/broll_finalize.py
"""
from __future__ import annotations

import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import director as d  # noqa: E402

ROOT = d.ROOT
BROLL = ROOT / "trailer" / "captures" / "broll"
RAW, MP4, STILLS, SHEETS = BROLL / "raw", BROLL / "mp4", BROLL / "stills", BROLL / "stills" / "sheets"
SUP = BROLL / "superseded"
ORDER = ["S01", "S02", "S03", "S04", "S05", "S06", "S07", "S08"]

# name -> (header, role, framing, timestep, extra note)
FINAL = {
    # ---- S01 title card over action (HUD off)
    "S01_title_bh_slow_take1": ("Gravity Simulator v1.4 (title card over action)", "recommended", "A", "5",
        "Slow-motion black-hole disruption (intact -> inner worlds shred -> star torn into a luminous crescent/debris stream). Trim note: a tiny leftover player-ship triangle from the previous take is visible near the hole at ~0.3-0.9s before falling into it; start cut at ~1.0s if unwanted (main disruption is 2.0-8.8s). Title overlay = endcard/title_overlay_1920x1080.png."),
    "S01_title_bh_take1": ("Gravity Simulator v1.4 (title card over action)", "alternate", "A", "10",
        "Round-2 fast version (timestep 10), clean first frame; 9.9s."),
    # ---- S02 physics & stellar evolution (HUD off)
    "S02_bh_disruption_slow_take1": ("Physics & Stellar Evolution", "recommended", "A", "5",
        "Slow-motion BH disruption; intact 0.55s then worlds/star shredded into debris arc."),
    "S02_collision_explosion_slow_take1": ("Physics & Stellar Evolution", "recommended", "B", "4",
        "Proto-star (800) + brown dwarf (220) collision at timestep 4: crumble beat ~1.4s, bright flash ~2.2s, settled white star after. Both bodies + blast fully inside FOV."),
    "S02_collision_planets_slow_take1": ("Physics & Stellar Evolution", "alternate", "B", "4",
        "Two terrestrial worlds + rocky shard collide head-on at timestep 4: red-hot approach, merge flash, glowing remnant. All bodies + blast inside FOV."),
    "S02_magnetar_roche_slow_take1": ("Physics & Stellar Evolution", "recommended", "A", "5",
        "Magnetar + 10 rocky worlds inside 10x magnetic Roche zone: intact 1.0s, then slow-motion shredding clusters -> orbiting glowing debris. Close-in; debris expands past frame edges late by design."),
    "S02_magnetar_roche_take1": ("Physics & Stellar Evolution", "alternate", "A", "10",
        "Round-2 fast version (timestep 10); reviewed as strongest action clip."),
    "S02_remnant_habitability_slow_take1": ("Physics & Stellar Evolution", "recommended", "B", "3",
        "Slow-cooling white dwarf + Habitability field (green/orange, no goldilocks rings); Aster (in-zone) and Boreal orbit slowly, everything inside FOV."),
    "S02_moon_landing_slow_take1": ("Physics & Stellar Evolution", "recommended", "B", "4 (spawn at 1)",
        "Warm-pink gas giant Jove + moon Luna with Trails orbit. Ship spawns on Luna at timestep 1, lands, rides Luna at timestep 4 through ~60% of its orbit; ship visibly attached to Luna throughout; full orbit + Jove + trail inside FOV."),
    "S02_moon_landing_slow_take2": ("Physics & Stellar Evolution", "alternate", "B", "4 (spawn at 1)",
        "Alternate orbital phase (1.5s lead): ship lands on the opposite side and rides Luna around Jove. Same clean framing."),
    "S02_ship_shield_blast_slow_take1": ("Physics & Stellar Evolution", "recommended", "B", "2",
        "Slow-motion shield blast: fast world Vagrant (v=0.7) sweeps into 30u shield -> destroyed with explosion + dust; blue shield glow ~2s. Trim note: first ~1.1s shows a leftover ship from the previous take at lower-left before the spawn click snaps it to centre; start cut at ~1.1s (blast occurs ~2.7-3.2s, glow until ~5.0s)."),
    # ---- S03 generate system (HUD off)
    "S03_generate_slow_take1": ("Generate System", "recommended", "A (close-in after preview)", "10 -> 3 after release",
        "HUD-off live H drag radius 500 (preview circle + in-world labels fully in frame, held 1.9s) -> release -> star + habitable world + moon + inner rocky world appear -> slow 3-notch push-in to close-in framing (star + inner worlds fill frame; asteroid belt radius > FOV so no stray belt bodies enter)."),
    # ---- S04 life & civilizations (HUD off)
    "S04_life_timelapse_slow_take1": ("Life & Civilizations", "recommended", "B", "6 (heat off)",
        "Slow life timelapse in a compact 3-world system (no belt): thin rings -> complex life -> civs -> interplanetary; rings turn cyan/amber, civ connection lines appear (~8s+), colonies founded on Itaxaxo (~20s) and Meraturus (~24s). Whole system in frame; ticker hidden."),
    "S04_life_timelapse_slow_take2": ("Life & Civilizations", "alternate", "B", "6 (heat off)",
        "Longer 34s alternate of the same evolution (stops before Aurelia destabilises ~38s)."),
    "S04_life_closeup_slow_take1": ("Life & Civilizations", "alternate (weak)", "A", "1 (heat off)",
        "Close-in on Itaxaxo + moon Meraturus only: evolves unicellular -> global civ over 12.4s while drifting slowly; caveat: the star's lower limb is clipped at the top edge and the ring colour/thickness change is subtle at this scale (zoomed close-up look best used as a supplement to the wide timelapse)."),
    # ---- S05 colony ships (HUD off)
    "S05_colony_arcs_slow_take1": ("Colony Ships", "recommended (weak arrival tail)", "B", "5 (heat off)",
        "Compact clean Sol + Testians Homeworld/Outpost + 3 cool terrestrial targets (no belt): Lambert arcs + dust trails + growing orbital trail arcs, amber civ links; colony founded on Farpoint at ~44.9s (new amber colony ring + 3-node link chain, visible last ~3.6s). Whole system in frame. Retake suggestion: record ~58-62s or start with a closer launch phase so arrival + colony get more screen time."),
    "S05_colony_arcs_slow_take2": ("Colony Ships", "alternate (weak arrival tail)", "B", "6 (heat off)",
        "Faster alternate: colony founded on Farpoint at ~36.1s; in-game planet is removed ~3.4s later (EVENTS 'Testians lost with Farpoint') so the colony beat is brief. Whole system in frame."),
    # ---- S06 visualization layers (HUD off, except settings UI)
    "S06_gravity_potential_slow_take1": ("Visualization Layers", "recommended", "B", "3",
        "Gravity Potential on close binary stars only (circumbinary planets removed): blue/green/yellow field, suns orbit slowly, both inside FOV."),
    "S06_temperature_slow_take1": ("Visualization Layers", "recommended", "B", "3",
        "Temperature layer on close binary stars: red/magenta/orange heatmap, slow orbit."),
    "S06_gravity_vectors_slow_take1": ("Visualization Layers", "recommended", "B", "3",
        "Gravity Vectors layer on close binary stars: dense arrow field swirling around both suns, slow orbit."),
    "S06_habitability_slow_take1": ("Visualization Layers", "recommended", "B", "3",
        "Habitability layer around white dwarf (green/orange band, no goldilocks rings); Aster + Boreal orbit slowly, full ring + worlds in FOV."),
    "S06_trails_resonance_clean_take1": ("Visualization Layers", "recommended", "B", "50 (timelapse)",
        "Trails timelapse at timestep 50 on 1:2:4 resonant chain (kept fast on purpose): complete nested trail rosette builds over 16.5s; camera widened to 1500u so star + all 3 planets stay inside FOV."),
    "S06_life_clean_take1": ("Visualization Layers", "recommended", "B", "3",
        "Life layer only on the evolved 6-body system (no belt): cyan Itaxians rings + connection line (Itaxaxo<->Aurelia), amber Lyrans ring on Lyra, slow drift, all bodies inside FOV."),
    "S06_layers_settings_ui_take1": ("Visualization Layers (Options Menu UI)", "recommended (NEW)", "B (HUD ON)", "2",
        "NEW settings-GUI shot: Options Menu open at centre (cog click 1901,1063); layer checkboxes ticked in sequence at x=1005, y=398 Gravity Potential / 423 Temperature / 448 Gravity Vectors / 474 Life / 500 Trails / 526 Habitability with 1.25-1.5s pauses while the heatmap/vector/life visuals and compact bottom-right layer indicator respond; then Layer density slider (y=568; thumb x=970+1.6*v) dragged 75->100->25->60 (coarse 25% resample visible ~10-11s). ~20.1s. All 6 bodies stay inside FOV behind the menu."),
    # ---- S07 system insight (HUD ON)
    "S07_insight_take1": ("System Insight & Object Info", "recommended (with F5/F7 flash)", "UI (HUD ON)", "10",
        "Insight opens (single-row search/type/life + Showing 30/30) -> click Mass header (1578,140) sorts ascending -> single-click Itaxaxo row (1420,380) shows cyan connector -> double-click jumps camera to Itaxaxo + opens Object Info (aligned rows, Earth-like description, Itaxians flavour text, corner connector) -> F5 'State saved' / F7 'State loaded' flash (bottom-right, partly behind layer indicator/icons in-game)."),
    "S07_insight_clean_take2": ("System Insight & Object Info", "recommended (clean, no save flash)", "UI (HUD ON)", "10",
        "Fresh-process clean alternate: Insight opens with default Mass-descending sort -> single-click Aurelia row (1420,234) highlights row + cyan connector -> double-click jumps camera to Aurelia (amber ring, Itaxians colony) + opens Object Info for Aurelia with description/flavour text. No F5/F7; no leftover panels."),
    # ---- S08 climax (HUD off)
    "S08_climax_wide_slow_take1": ("Gravity Simulator v1.4", "recommended", "B", "4",
        "Slow pull-back on the evolved clean 6-body system (no belt): Itaxians cyan rings + connection line, Lyrans amber ring, trails + bloom; camera eases 1700u -> 2248u; all bodies inside FOV throughout."),
    "S08_climax_wide_slow_take2": ("Gravity Simulator v1.4", "alternate", "B", "4",
        "Starts fully wide (2300u) and slowly pushes in two notches to 1739u; gentle orbital drift, rings, civ line, trails; all bodies inside FOV at every zoom step."),
}

SUPERSEDED = [
    "S01_title_bh_wide_take2", "S02_bh_disruption_take1", "S02_collision_explosion_take1", "S02_collision_planets_take2",
    "S02_magnetar_roche_take2", "S02_moon_landing_take1", "S02_moon_landing_take2", "S02_remnant_habitability_take1",
    "S02_ship_shield_blast_take1", "S03_generate_take1", "S03_generate_take2", "S04_life_closeup_take1",
    "S04_life_timelapse_take1", "S04_life_timelapse_take2", "S05_colony_arcs_take1", "S05_colony_arcs_take2",
    "S06_gravity_potential_take1", "S06_temperature_take1", "S06_gravity_vectors_take1", "S06_habitability_take1",
    "S06_trails_resonance_take1", "S06_life_take1", "S07_insight_take2", "S08_climax_wide_take1", "S08_climax_wide_take2",
]


def move_superseded(name: str):
    moved = []
    for src, sub in [(MP4 / f"{name}.mp4", "mp4"), (RAW / f"{name}.mkv", "raw"), (SHEETS / f"{name}_sheet.png", "stills/sheets")]:
        if src.exists():
            dst = SUP / sub / src.name
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.move(str(src), str(dst))
            moved.append(str(dst.relative_to(BROLL)).replace("\\", "/"))
    for st in STILLS.glob(f"{name}_t*.png"):
        dst = SUP / "stills" / st.name
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(st), str(dst))
        moved.append(str(dst.relative_to(BROLL)).replace("\\", "/"))
    return moved


def probe_fast(path: Path) -> dict:
    out = subprocess.run([d.FFPROBE, "-v", "error", "-select_streams", "v:0", "-show_entries",
                          "stream=codec_name,width,height,r_frame_rate,nb_frames,duration,pix_fmt",
                          "-show_entries", "format=duration,size", "-of", "json", str(path)],
                         capture_output=True, text=True, creationflags=subprocess.CREATE_NO_WINDOW).stdout
    j = json.loads(out)
    st = j["streams"][0]
    fm = j["format"]
    dur = round(float(fm.get("duration") or st.get("duration") or 0), 3)
    frames = int(st.get("nb_frames") or 0) or int(round(dur * 60))
    return {"codec": st.get("codec_name"), "width": int(st.get("width", 0)), "height": int(st.get("height", 0)),
            "fps": st.get("r_frame_rate"), "duration": dur, "frames": frames,
            "size_mb": round(float(fm.get("size") or 0) / 1e6, 2), "pix_fmt": st.get("pix_fmt")}


def main():
    manifest = json.loads((BROLL / "manifest.json").read_text())
    meta = json.loads((BROLL / "takes_meta.json").read_text())
    (SUP / "mp4").mkdir(parents=True, exist_ok=True)
    (SUP / "raw").mkdir(parents=True, exist_ok=True)
    (SUP / "stills" / "sheets").mkdir(parents=True, exist_ok=True)

    # 1) move superseded takes out of the main folders (idempotent)
    sup_report = {}
    for n in SUPERSEDED:
        moved = move_superseded(n)
        if moved:
            sup_report[n] = moved

    # 2) build final manifest
    final = {}
    for name, (header, role, framing, ts, extra) in FINAL.items():
        e = dict(manifest.get(name, {}))
        m = meta.get(name, {})
        if not e:
            e = {"take": name, "shot": name[:3], "scenario": m.get("scenario", ""), "setup_commands": m.get("setup_commands", ""),
                 "what_happens": m.get("what_happens", ""), "notes": m.get("notes", ""), "extra": m.get("extra", {})}
        mp4 = MP4 / f"{name}.mp4"
        raw = RAW / f"{name}.mkv"
        if not mp4.exists():
            print("MISSING FINAL MP4:", name)
            continue
        e["shot"] = name[:3]
        e["header"] = header
        e["role"] = role
        e["recommended"] = role.startswith("recommended")
        e["framing"] = framing
        e["timestep"] = ts
        e["mp4"] = f"mp4/{name}.mp4"
        e["raw"] = f"raw/{name}.mkv" if raw.exists() else ""
        e["sheet"] = f"stills/sheets/{name}_sheet.png" if (SHEETS / f"{name}_sheet.png").exists() else ""
        e["mp4_probe"] = probe_fast(mp4)
        if raw.exists():
            e["raw_probe"] = probe_fast(raw)
        e["notes_final"] = extra
        # keep setup/what from meta for round-3 takes
        if m:
            e["scenario"] = m.get("scenario", e.get("scenario", ""))
            e["setup_commands"] = m.get("setup_commands", e.get("setup_commands", ""))
            e["what_happens"] = m.get("what_happens", e.get("what_happens", ""))
            e["extra"] = m.get("extra", e.get("extra", {}))
        final[name] = e
    (BROLL / "manifest.json").write_text(json.dumps(final, indent=1))

    # 3) manifest.md
    now = time.strftime("%Y-%m-%d %H:%M:%S")
    L = ["# v1.4 Trailer — B-roll capture manifest (FINAL, round 3)", "",
         f"Finalized: {now}  |  final takes: **{len(final)}** (recommended + alternates), superseded moves: **{len(sup_report)}**", "",
         "Capture: fullscreen Release x64 build (b386f06 code) on 1920x1080 primary monitor, ffmpeg 8 `ddagrab` 60 fps, cursor hidden, "
         "lossless yuv444p `.mkv` raw. Playable MP4s: H.264 High, yuv420p, CRF 16 (`-preset medium`), 60 fps, no audio. "
         "**HUD is hidden for every take except S07 and the S06 Options-Menu settings take** (round-2 look rules). "
         "No burned-in headers/captions — simple feature headers are added in the edit.", "",
         "**Framing rule applied to every take:** **A** = deliberate close-in (subject fills frame; parts of the simulation are outside the FOV by design, no stray bodies drifting in/out), "
         "**B** = entire simulation scene within the FOV for the whole take. Forward slashes in paths.", "",
         "Folders: `mp4/` final playable takes (recommended + alternates), `raw/` lossless ddagrab sources for every final take, "
         "`stills/` verification stills + `stills/sheets/` 4x4 contact sheet per take, `endcard/` minimal end card + title overlay assets, "
         "`superseded/` round-2 takes replaced by round-3 retakes (kept for reference, not part of the final selection).", ""]
    for shot in ORDER:
        takes = [e for e in final.values() if e["shot"] == shot]
        if not takes:
            continue
        takes.sort(key=lambda e: (not e["recommended"], e["take"]))
        L += [f"## {shot} — {takes[0]['header']}", "",
              "| Role | Take | Dur / frames | Framing | Timestep | Scenario | Notes | Sheet |",
              "|---|---|---|---|---|---|---|---|"]
        for e in takes:
            p = e["mp4_probe"]
            notes = (e.get("what_happens", "") + " " + e.get("notes_final", "")).strip().replace("|", "/").replace("\n", " ")
            cmd = e.get("setup_commands", "").replace("|", "/").replace("\n", " ")
            if cmd:
                notes += f" Cmd: `{cmd}`"
            L.append(f"| {e['role']} | `mp4/{e['take']}.mp4` | {p['duration']:.2f}s / {p.get('frames', '')}f | {e['framing']} | {e['timestep']} | "
                     f"`{e.get('scenario', '')}` | {notes} | `{Path(e['sheet']).name if e['sheet'] else ''}` |")
        L.append("")
    L += ["## End card assets (`endcard/`)", "",
          "- `endcard_minimal_1920x1080.png` — minimal end card: `#141414` bg, thin violet top bar, logo, underlined white `GRAVITY SIMULATOR`, violet `#A05AFF` `v1.4` (no links/QR/date).",
          "- `endcard_minimal_1920x1080.mp4` — 6.0s 60 fps H.264 yuv420p with 0.4s fade-in / 0.5s fade-out.",
          "- `title_overlay_1920x1080.png` — transparent RGBA title overlay (white wordmark + violet underline + violet v1.4) for S01.",
          "- `titlecard_mockup_1920x1080.png` — overlay composited over a darkened black-hole disruption frame (edit mockup).", ""]
    (BROLL / "manifest.md").write_text("\n".join(L), encoding="utf-8")
    print(f"final takes: {len(final)}, superseded moved: {len(sup_report)}")
    by_shot = {}
    for e in final.values():
        by_shot.setdefault(e["shot"], []).append(e["take"])
    for s in ORDER:
        print(" ", s, len(by_shot.get(s, [])), "takes:", ", ".join(sorted(by_shot.get(s, []))))


if __name__ == "__main__":
    main()
