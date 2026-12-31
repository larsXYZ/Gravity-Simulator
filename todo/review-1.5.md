# Code review of everything since 1.4 (2026-12-31)

## Interface, saving, drawing, installer (14 findings; most are in 1.4 too)
To be fixed, clear bugs:
1. Installer leaves out VCOMP140.DLL: on a PC without the Visual C++ Redistributable the game does not start (1.4 too). `CMAKE_INSTALL_OPENMP_LIBRARIES`
2. After resizing or maximising the window the world is drawn enlarged and cut off, clicks do not fit (`getDefaultView` keeps the first size)
3. Fullscreen in a resolution the monitor does not have: picture cut off
4. A `]` or `}` in a name ruins the save (F5, scenarios)
5. A click exactly on the centre with O (or Ctrl-click with A) gives infinite speeds: the scene is ruined
6. The boundary tool works through panels: can remove or make a boundary, objects outside are deleted
7. Version 1.5.0 in CMake, fixed upgrade code for the installer
8. The game does not start from a folder with æ, ø or å in its path
9. Typing a name when the object disappears: the next letters are hotkeys, R clears everything
11. UDP server (only with `--udp-server`) listens to the whole network: only this PC
12. A failed F5 (full disk) destroys the old save
13. The event texts take clicks through windows over them
Ask the user:
10. Loading with F7 changes the player's own options for good with the next change of an option
14. With F1 active, Escape twice quits without the question being seen
Details of each (file:line, fix) are in the brief of the fixing agents.
