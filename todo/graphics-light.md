# Graphics 1: light, lit planets, hot worlds

Status: **DONE** (2026-12-28), for v1.5. Look approved by the user ("I think it looks great!"). Colours of stars, hot worlds and dust are blackbody colours of their temperature (user: keep that).

## Done when

- [x] Edges are smooth, with and without bloom
- [x] Stars of different temperature have clearly different colours, also up close
- [x] Planets have a soft day and night side from the nearest strong light; a world without a star is plain
- [x] Hot worlds go dark red, orange, white-hot; from about 1,500 K they glow evenly, also on the night side; hot gas giants glow
- [x] Without shaders the game still draws: plain discs with glow, in the new colours (`v1.5-graphics.md` no longer asks for the exact v1.4 look)
- [x] `tests/benchmark.py --compare` shows no clear slowdown in drawing
- [x] Before/after pictures of the same scenes, near and far
