# Status

2026-12-25. Every line marked "works" was seen in the recompiled program's own frames, in a headless
run or a window on a Windows VM.

| Stage | State |
|---|---|
| Unpacking the disc | works from a zip with the image, an ISO and a folder: the same 178 files. A CUE with its BIN and a drive are read by the same code as Extreme Pinball's and are untested here. No manual or CD check was met |
| Lift of `H.EXE` | 1,385 functions, 0 errors |
| Logo film, title, menu, About, The Story So Far | work |
| New Game | works: the briefing, then level 1 |
| Moving, Ctrl to sidestep, turning round, the map, pause, floors off, `+` and `-` for the music | work |
| Level 1 | played by a script: it picks up trash and the green key, buys balloons, washes a duck in five of them and opens a door. Its exit has not been reached yet |
| Levels 2 to 10 | each starts and draws, by the game's own `-l` switch. Nobody has played them |
| Getting dirty, "You've been slobbed!" | works |
| Saving and loading | work: a game saved in the first slot, with its small picture, loads from the level's menu and from the main menu after a restart, with the player where he was |
| Winning | the ending is shown by the game's own cheat key; not reached by playing |
| Pace | 18.2 turns a second, 55 ms each, 58 at most in 20 s of play without a window. In a window on a VM without a graphics card, 7 of 421 took over 70 ms |
| Music and effects | work, by measurement of the mix, not by ear: 181 timbres load from `FAT.OPL`; the logo's, title's and level's songs play, and the title's menu is silent, as the program asks for no song there; with the music turned down to nothing, the clips stand alone at the moments of throws and hits |
| The window | works on a VM's desktop: scalings, vivid color, F11 fullscreen, F10's menu, settings kept in `hurl.ini`; what is changed under `--classic` is kept apart. That desktop has no graphics card: Direct3D ran in software |
| The mouse | works in the window: turning, walking, the button throws |
| An Xbox pad | works with a stand-in for XInput: menus, walking, throwing, choosing what to throw, the map, the menu |
| `Setup.cmd` | not yet tried on a machine of its own |
| A real screen, a real pad, a listener | untested |
| `SETD.EXE`, `SETM.EXE` and the disc's sound drivers | not run: the host answers in their place |
| Linux, macOS | no |
