# Crash 0xC000041D in hidden test games

Status: OPEN, not reproduced (2026-12-30). Seen twice, only in hidden games while about 10 ran at once: `test_sol_keeps_its_kinds` in a full test
run (Debug), and a survey of generated systems (Release). The code means: an exception inside a function that Windows calls.

Tried without a crash: AddressSanitizer on 313 tests; 106 games watched by a debugger under load; 589 starts and stops; the failing test 12 times.
Ruled out: races in the OpenMP loops of that test, the UDP thread (by reading), the game's own window procedure.
Suspects, none proven: Nahimic (audio software that loads a dll into every game), DirectInput when a game controller disconnects, memory running out
(300 to 450 MB per game; 1.2 GB free with 15 games).
If it comes back: `python tests/manual/catch_crash.py <pid> <folder>` writes a dump with the stack of a running hidden game. Run fewer games at once.

Found on the way and fixed on `v15/planets`:
- Hidden games received real window events (focus, mouse, game controller): lost clicks and hotkey tests that failed now and then.
- Holding `.` or `,` and moving the mouse changed the timestep several times (also in the real game).
- Dust was never freed when a scene with dust was loaded (missing virtual destructor).

For the user: one press of `.` or `,` changes the timestep by 2 instead of 1. A quick click with Info or New Object can be missed in a very slow frame (read, not measured).
