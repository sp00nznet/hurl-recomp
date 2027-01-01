# Changelog

## [Unreleased]

### Fixed
- `build.cmd`, which Setup runs, takes a pcrecomp path with a space in it.

## [0.1.0] - 2026-12-26

- `tools/unpack.py` lays out the CD, from the disc, an image of it or a zip with the image.
- `H.EXE` lifted with 0 errors.
- The host: the installed folder as `C:\HURL`, pcrecomp's window and pad keys, headless runs with a mailbox.
- `sound.c` answers the game's sound drivers, DIGPAK and MIDPAK, itself: effects and music with no driver to install.
- One turn of the game's loop to a step of the game, so turning no longer depends on the PC.
- `--route` walks a level by script; `tests/level1.route` plays the first one to its exit, with the game's own `-g` switch
  (nothing sticks to you); without it no script has finished it.
- `Setup.cmd` and the launcher's files.
- A sharper view (2, 3 or 4 times the pixels each way), a wider one (16:9) and smooth motion between the game's steps:
  settings, off by default; `--classic` leaves them out. The game itself runs the same with them, and a test shows it.
- `--route` has `to X Y`, which finds its own way through a level.
