# Status

2026-12-25. **All of this was tested by script; nobody has played it by hand.** Every line marked "works" was seen in the
recompiled program's own frames, in a headless run or a window on a Windows VM.

| Stage | State |
|---|---|
| Unpacking the disc | works from a zip with the image, a CUE with its BIN, and a folder with either image in it: the same 178 files each time. A CD drive is untested. No manual or CD check was met |
| Lift of `H.EXE` | 1,385 functions, 0 errors |
| Logo film, title, menu, About, The Story So Far | work |
| New Game | works: the briefing, then level 1 |
| Moving, Ctrl to sidestep, turning round, the map, pause, floors off, `+` and `-` for the music | work |
| Level 1 | played by a script from its start to its exit, and on into level 2: trash picked up for money, both keys, balloons from the machine, two ducks washed with them, a pig hit to get it out of the way, four doors (two of them locked), the exit. That run used the game's own `-g` switch, under which nothing sticks to you; without it a script gets as far as the green key, the balloons and the red key, and is then slobbed on the way to the exit: it was not finished that way |
| Levels 5 and 9 | played by scripts to their exits and on into levels 6 and 10, with `-g`: all the keys, the locked doors, the exits |
| Levels 4, 7, 8 and 10 | scripts walked all they could reach: level 4 from end to end, both keys of level 10, all with `-g`. The rest of 4, 7 and 8 is behind something the script can't find in the maps |
| Levels 2, 3 and 6 | walked in part; the script gets stuck at a corner |
| Levels 2 to 10, each | started with the game's `-l` switch, walked, a balloon thrown, saved, and loaded after a restart at the same place |
| Getting dirty, "You've been slobbed!" | works |
| Saving and loading | work: a game saved in the first slot, with its small picture, loads from the level's menu and from the main menu after a restart, with the player where he was |
| Winning | the ending is shown by the game's own cheat key; not reached by playing: level 10 has no exit, and Bob was not met |
| Pace | 18.2 turns a second, 55 ms each, 58 at most in 20 s of play without a window. In a window on a VM without a graphics card, eight runs of 27 s with the machine to itself, 3,913 turns, had none over 74 ms, and neither had one with all three view settings on. An earlier run had one of 1.8 s, and in it the host wrote that the machine itself had stood still |
| The sharper view, 2 to 4 times | works: seen on levels 1, 5, 8 and 10, with doors, animals, the map and messages |
| The wider view, 16:9 | works, on the same levels. The menus, films and the map of a whole screen keep their 4:3 shape in the middle |
| Smooth motion | works: up to 60 pictures a second. On a VM's software renderer the turns stay on time with everything on; on a monitor nobody has seen it |
| The game with these settings | the same: `tests/level1.route` leaves the same file of places, dirt, money and sums of all memory with none, each and all of them |
| Rest | without a window, on a VM: the title takes no measurable part of a CPU core, the menu 40 %, a level 16 % |
| Music and effects | work, by measurement of the mix, not by ear: 181 timbres load from `FAT.OPL`; the logo's, title's and level's songs play, and the title's menu is silent, as the program asks for no song there; with the music turned down to nothing, the clips stand alone at the moments of throws and hits |
| The window | works on a VM's desktop: scalings, vivid color, F11 fullscreen, F10's menu, settings kept in `hurl.ini`; what is changed under `--classic` is kept apart. That desktop has no graphics card: Direct3D ran in software |
| The mouse | works in the window: turning, walking, the button throws |
| An Xbox pad | works with a stand-in for XInput: menus, walking, throwing, choosing what to throw, the map, the menu |
| `Setup.cmd` | works from a fresh clone on a Windows VM, from the zip, tools already there: it fetched pcrecomp from GitHub (`1ed45b6`), took 45 s in all, and with `-g` the exe it built played level 1 to its exit, the same with the view settings and without. A pcrecomp that is too old is refused and left as it is. `launcher.json` passes the launcher's own manifest code. Installing the tools, and an install from the launcher's window, are untested |
| A real screen, a real pad, a listener | untested |
| `SETD.EXE`, `SETM.EXE` and the disc's sound drivers | not run: the host answers in their place |
| Linux, macOS | no |
