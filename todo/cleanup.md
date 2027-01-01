# Clean up old benchmark and AI tooling

Status: **DONE** (2026-12-28).

User decision: "Clean up and replace. Remove the old tools, add one new benchmark script, keep the scenario files"

- Removed: `.claude/screenshot.py` (use `sim.shot`), `HeatDebug`, `Benchmark`, `run_benchmarks.py`, `compare_benchmarks.py`, `benchmark_config.ini`, and the build folders `build_landing`, `build_layers`, `build_remnant`.
- New: `tests/benchmark.py`, on the real game.
- Moved: `PERFORMANCE_OPTIMIZATIONS.md` to [performance.md](performance.md).
- Kept: `scenarios/`, until the [scenario menu](scenario-menu.md) is built and it is clear which to reuse. Kept: older UDP commands, still used by the trailer scripts.

Older notes in `todo/` still mention the removed tools as history.
