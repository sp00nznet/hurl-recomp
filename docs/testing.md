# Testing: headless runs, the mailbox, routes

Never run the original program. Runs are headless (no window) and make no sound; screenshots are the
game's own framebuffer.

```
build\hurl.exe --headless --watchdog 60 --shot 11 title.bmp --seconds 12
```

| Flag | |
|---|---|
| `--game DIR` | your copy, as `tools/unpack.py` lays it out (default `game`) |
| `--data DIR` | the folder the game sees as `C:\` (default `data`; `HURL` in it gets a copy of the game's files, and the saves) |
| `--args A` | the game's own switches: `-n` no intro, `-l3` start at level 3, `-g` nothing sticks to you, `-c` cheat keys, `-s` no sound |
| `--headless`, `--seconds S`, `--watchdog S` | no window; end after S seconds of guest time; end S real seconds after the start, whatever happens |
| `--shot S FILE`, `--keys "S:key,..."` | save the picture; press keys at S seconds |
| `--mailbox FILE` | read commands from FILE as they arrive |
| `--route FILE` | walk a level by a list of steps (below) |
| `--watch FILE` | a line per turn of the game's loop: seconds, ticks, the player's x, y and angle, the level, his dirt (at 79 he is slobbed) and his money. With `--fast` every 64th line ends in a sum over all 80 MB of the game's memory, so two runs that did the same leave the same file |
| `--fast` | a clock of its own instead of the PC's, as fast as the machine can: no window, no sound out, and the same options give the same run |
| `--no-pace` | do not hold the game's loop to its own steps |
| `--scale MODE`, `--look natural\|vivid`, `--fullscreen`, `--windowed`, `--gdi`, `--no-pad` | the window (pcrecomp's presenter) |
| `--sharp 1..4`, `--wide`, `--smooth` | the view with 2, 3 or 4 times the pixels each way; 16:9; pictures between the turns. For this run, not saved |
| `--classic` | plain pixels, natural color and the game's own view, whatever the ini says; what is changed then is saved apart |
| `--mute`, `--wav FILE` | no sound device (`PCRECOMP_MUTE=1` too); the mix into a WAV (not with `--fast`) |
| `--log` | log the DOS host's calls (`HURL_SOUND_LOG=1`: the clips and songs asked for) |

`DOS32_EPOCH=800000000` fixes the date the game sees, which seeds its dice: needed for two runs to be the same.

## The mailbox

The file is taken and deleted as it is read, so write it elsewhere and rename it in place. Lines: a key
(`enter`, `esc`, `p`, or a scancode, `0x4A`), `key+S` to hold it S seconds, `+key` and `-key` to hold and let go,
`shot PATH`, `burst N DT PREFIX` (N shots DT s apart), `peek ADDR N` (guest dwords), `poke ADDR V` (one
guest dword, hex), `same` (how much of the engine's view `view.c` repeats pixel for pixel at 320x200), `obj N` (an object of the level), `dump FILE`, `where`, `vga`, `quit`. Keys follow one another
0.4 s apart. `--keys` takes the same lines.

## A level by script

```
set DOS32_EPOCH=800000000
build\hurl.exe --fast --args "-n -g" --seconds 300 --keys 3:enter --route tests\level1.route --watch w.txt
```

A route is a text file, a step to a line: `go X Y` walks straight to a cell of the map, `to X Y` finds its own way there
through the doors, throws at an animal in front of it and turns off to a raincoat, an umbrella or a towel when it is dirty, `look X Y` turns to one, `into X Y`
walks until something other than the level is on the screen, `clean N` follows object N and throws until it is clean,
`key NAME S`, `wait S`, and `cmd LINE` for a line of the mailbox (`cmd shot a.bmp`). When a walk is stuck it tries
Space, for a door, and steps aside. `tests/level1.route` plays the first level from its start to its exit; give it `--args "-n -g"`, as it takes no care to stay clean.
`tests/level4.route`, `level5.route` and `level9.route` go with `-n -g -l4` and so on, 800 s: they start with 99 balloons and soaps, as
a player who came from the levels before would have some.
