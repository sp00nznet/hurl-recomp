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
| Level 1 | played by a script from its start to its exit, and on into level 2: trash picked up for money, both keys, balloons from the machine, two ducks washed with them, a pig hit to get it out of the way, four doors (two of them locked), the exit. That run used the game's own `-g` switch, under which nothing sticks to you; without it the same walk ended in "You've been slobbed!" |
| Levels 2 to 10 | each starts and draws, by the game's own `-l` switch. Nobody has played them |
| Getting dirty, "You've been slobbed!" | works |
| Saving and loading | work: a game saved in the first slot, with its small picture, loads from the level's menu and from the main menu after a restart, with the player where he was |
| Winning | the ending is shown by the game's own cheat key; not reached by playing |
| Pace | 18.2 turns a second, 55 ms each, 58 at most in 20 s of play without a window. In a window on a VM without a graphics card, two runs of 23 s had no turn over 73 ms; a third, on a busy machine, had one of 1.8 s |
| Rest | without a window, on a VM: the title takes no measurable part of a CPU core, the menu 40 %, a level 16 % |
| Music and effects | work, by measurement of the mix, not by ear: 181 timbres load from `FAT.OPL`; the logo's, title's and level's songs play, and the title's menu is silent, as the program asks for no song there; with the music turned down to nothing, the clips stand alone at the moments of throws and hits |
| The window | works on a VM's desktop: scalings, vivid color, F11 fullscreen, F10's menu, settings kept in `hurl.ini`; what is changed under `--classic` is kept apart. That desktop has no graphics card: Direct3D ran in software |
| The mouse | works in the window: turning, walking, the button throws |
| An Xbox pad | works with a stand-in for XInput: menus, walking, throwing, choosing what to throw, the map, the menu |
| `Setup.cmd` | works from a fresh clone on a Windows VM, from the zip, tools already there: it fetched pcrecomp from GitHub, built in 39 s, and the exe it built walked in level 1. Installing the tools, and the launcher, are untested |
| A real screen, a real pad, a listener | untested |
| `SETD.EXE`, `SETM.EXE` and the disc's sound drivers | not run: the host answers in their place |
| Linux, macOS | no |
