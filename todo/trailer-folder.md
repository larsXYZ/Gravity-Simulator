# One trailer folder

Status: **DONE** (2026-12-28). The first round of trailer work is whole in `trailer/archive/`, nothing was deleted.

User request: "i also want in the repository, one top level trailer folder instead of multiple trailer folders"

## Scope

- One top-level `trailer/`, holding today's `trailer2/`. Decide per file what to keep from the old `trailer/`.
- Update paths in scripts, `.gitignore`, `CLAUDE.md` and `todo/`.
- Ask the user before deleting anything that is not in git (raw captures, settings backups).

## Done when

- [x] `trailer2/` is gone and nothing refers to it
- [x] `tests/manual/camera.py` passes from its new place
