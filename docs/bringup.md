# Bring-up

## The disc

The US CD of 1995: one data track, no CD audio. This copy is the image in a zip, 19,048,448 bytes. The root's 178
files are the game and its sound setup; `DIGGERS` is another game, which `tools/unpack.py` leaves on the disc.

| File | |
|---|---|
| `H.EXE` | the game: 32-bit, Watcom C, on DOS/4GW (`DOS4GW.EXE` is a file of its own), built on the ACK-3D engine |
| `LEV1.DTF` to `LEV10.DTF` | the levels: a text that says where everything is, the map, the wall and object pictures |
| `GRAPH`, `INTRO`, `CUT`, `END`, `BOB1` to `BOB10` (`.RES` with `.TAB`) | the menus, the story and the pictures between levels |
| `KIT.OVL` | palettes and tables |
| `.XMI`, `.SND` | songs (XMIDI) and effects (8-bit, 11 kHz) |
| `*.COM`, `*.ADV`, `FAT.OPL` | the sound drivers, one set for each card, and the timbres of the FM ones |
| `INSTALL.EXE`, `INSTALL.DAT`, `SETD.EXE`, `SETM.EXE` | the installer: it copies the drivers you pick to `C:\HURL` and writes `HURL.BAT` |

**The edition is the shipped one and nothing in it is patched.** `H.EXE` carries no crack's marks, asks for nothing
from the manual, and does not look for the CD: `HURL.BAT` goes to the disc's drive and runs `h -d C:\HURL\`, so the
game reads its files from the folder it is started in and takes the drivers and the saves from the one after `-d`.
Here both are `C:\HURL`, a folder in `data` that gets a copy of the disc's files on the first run.

## The lift

`run_lift.py` lays the LE out at 0x400000 (code, 2 objects, 4,273 fixups), finds the functions with pcrecomp's
disasm32 and lifts 1,385 of them, 0 errors. No address had to be given by hand. Two are wrapped by the host
(`OVERRIDES`): the program's entry, for the sound, and the one the game's loop calls once a turn, for its pace.

## The sound: no driver runs

H.U.R.L. talks to John W. Ratcliff's real-mode drivers, DIGPAK for the effects and MIDPAK for the songs, on int 66h.
It loads them itself, but first it looks whether they are resident: it takes the real-mode vector of int 66h from
low memory and wants the letters `MIDI` six bytes before the handler. So `src/runtime/sound.c` puts them there before
the program's first instruction, with a handler that is a host function, and the game goes on without opening a
driver file. The functions' meanings were read from `SMIDPAK.COM`'s own table. The effects go to pcrecomp's mixer;
the songs to its XMIDI player and OPL3 (`mss_xmidi.c`) with `FAT.OPL`, the timbres the installer gives an FM card.

## The pace

A 54.6 Hz timer counts, and the game moves its creatures on every third tick, 18.2 times a second. But it reads the
arrows at every turn of its loop, and draws as often as the machine can: how fast you turn and walk depends
on the PC. On a PC of today that is unplayable. The host waits at the end of each turn until three ticks have passed, so
there is one picture and one reading of the keys to a step. `--no-pace` leaves the wait out.

The menus and films wait by the timer and draw straight to the screen; the host takes their picture 70 times a
second. A level's is taken when the game has copied it whole, so it never tears.

## Addresses

For whoever goes on. Words unless said.

| | |
|---|---|
| 0x401620, 0x40182D | the main function, the top of a level's loop |
| 0x403448 | called once a turn: picks up what lies in the player's map cell |
| 0x40F44C, 0x40CD90 | draw the view; copy it to the screen |
| 0x402584 | the main menu |
| 0x4053E0 | the load and save screens: `N.gam`, and `N.pic` with a small picture |
| 0x4045DC | what Space does with the wall ahead: the machine, the exit, a shower, a phone |
| 0x411AE4 | opens the door ahead |
| 0x404674, 0x40809C | throw |
| 0x4075F0 | something thrown hits a creature |
| 0x421BB0 + scancode (byte) | 1 while the key is down |
| 0x421CD0 (dword) | the tick count |
| 0x421D10, 0x421D12 | the level; what you throw |
| 0x421D28 | the money, in cents |
| 0x4235D0, 0x4235D1 (bytes) | balloons, soap |
| 0x421F9F + 5 * N | object N's dirt, 0 when it is clean |
| [0x421CFC] + 0xD43C, + 0xD43E, + 0xD440 | the player's x and y (64 to a cell) and angle (1,800 to a circle) |
| [0x421CFC] + 0xE464 + 4 * N (dword) | object N: +0 in use, +5 x, +7 y, +0Bh its kind |

A level's map is 64 by 64 cells, in words: the walls on the cells' top edges, the objects, the walls on the cells' left
edges. The high bits of a wall's word say it is a door (0x1000) or locked (0x4000).

## The pigs

A pig takes any number of balloons: a hit scores and turns it away, but the program never lowers its dirt. That is
the original's rule. Ducks and the others can be washed clean.
