# H.U.R.L. — Static Recompilation

Static recompilation of **H.U.R.L.** (Millennium Media Group / Deep River Publishing, 1995) for DOS to a native
Windows program. It is a first-person shooter without a gun: you throw water balloons, soap and deodorant at Bob the
Slob's filthy animals until they are clean. The game's own program is lifted to C and built into a host of its own.
No emulator, no DOSBox.

Built on the [pcrecomp](https://github.com/sp00nznet/pcrecomp) toolchain: its LE front end translates the program,
and its DOS/4GW host (`runtime/dos32`) answers DOS, DPMI, the VGA, the timer, the keyboard and the mouse. The host
comes from the [Extreme Pinball](https://github.com/sp00nznet/expinball-recomp) recomp.

![A duck in the trailer park](docs/screenshots/duck.png)

## What it adds

- **A steady pace.** The original reads the keys as often as the PC can draw, so on a fast one you spin like a top.
  Here a picture, a reading of the keys and a step of the game go together, 18 times a second.
- **Sound without a setup program.** The music plays as on an FM card, the effects as on a Sound Blaster; there is
  nothing to choose.
- **A window of its own.** F11 or Alt+Enter is fullscreen, F12 goes through the scalings, F9 is vivid
  color, F10 the settings menu. The picture keeps its 4:3 shape, and what you choose is saved in `hurl.ini`.
- **An Xbox pad.** The left stick or the d-pad walks, the right trigger throws, X opens doors and works machines,
  the bumpers and Y pick what you throw, A chooses in the menus and turns you round, the left trigger sidesteps,
  Start is the menu, Back the map. `controller.ini` beside the program changes the buttons.
- `--classic` starts with plain pixels and natural color, whatever the settings say.

Otherwise the game is untouched: the same levels, rules and look.

## Getting Started

You need **your own copy** of *H.U.R.L.* for DOS: the CD, an image of it (`.iso`, or `.cue` with its `.bin`), or a
`.zip` with the image. Nothing from the game is in this repository or downloaded for you; everything is built on
your machine from your copy.

### The setup script

`Setup.cmd` does all of the steps below. A folder with an image in it will do too.

1. Download this repository and unzip it somewhere with 300 MB free.
2. Windows: double-click **`Setup.cmd`** and give it the CD's drive, the image or the zip. Linux and macOS: not yet.
3. Play with the **`HURL`** shortcut in that folder.

### Building by hand

1. Install Python 3.10+ with `pefile` and `capstone`, Visual Studio 2022 with clang-cl, CMake and
   Ninja.
2. Put [pcrecomp](https://github.com/sp00nznet/pcrecomp) beside this folder (or name it with
   `PCRECOMP`).
3. Lay the game out, lift and build:

   ```
   py -3 tools\unpack.py HURL.iso game
   py -3 run_lift.py
   build.cmd
   ```

4. Play: `build\hurl.exe`. The first run copies the game to `data\` and plays there, so your copy is
   never written to. Saved games are in `data\HURL`.

### Keys

The **arrows** walk and turn, with **Ctrl** they sidestep. **Alt** throws. **Space** opens a door and works a
machine, close to it and facing it. **1**, **2** and **3** pick balloons, soap and deodorant. **Enter** turns you
round, **Tab** shows the map, **D** turns the floors and ceilings on and off, **P** pauses, **-** and **+** change
the music's volume, **Esc** is the menu, with New, Load and Save Game and Quit. A mouse works too: click in the
picture first.

Pick up trash: it is money, and the machines that say *Trade 4 Trash* sell balloons and soap for it.

## Status

**It is playable.** The logo, the menus, all ten levels, saving, the music and the effects work in test runs. A script plays the first
level to its exit and into the second; the others were only started. Nobody has played it on a real screen, or listened, yet.

The full table is [docs/STATUS.md](docs/STATUS.md).

## Screenshots

Real output of the recompiled program, saved from the game's own framebuffer.

| | |
|---|---|
| ![The title](docs/screenshots/title.png) | ![The menu](docs/screenshots/menu.png) |
| ![Level 1](docs/screenshots/level1.png) | ![The machine](docs/screenshots/machine.png) |
| ![Level 5](docs/screenshots/level5.png) | ![Level 6](docs/screenshots/level6.png) |

## Documentation

- [docs/STATUS.md](docs/STATUS.md): what works, and what nobody has tried
- [docs/bringup.md](docs/bringup.md): the disc, the program, and how the sound and the pace were done
- [docs/testing.md](docs/testing.md): headless runs, the mailbox, a level by script
- [ROADMAP.md](ROADMAP.md), [CHANGELOG.md](CHANGELOG.md)

## Contributors

See **[CONTRIBUTORS.md](CONTRIBUTORS.md)** for who did what. Thank you, all of you.

## License

MIT for this repository's own code ([LICENSE](LICENSE)). H.U.R.L. is © Millennium Media Group, Deep River
Publishing and their successors; none of its files, and nothing generated from them, is in this repository
([NOTICE.md](NOTICE.md)).
