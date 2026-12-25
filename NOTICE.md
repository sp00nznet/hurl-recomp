# Notice

The MIT license in [LICENSE](LICENSE) covers what is ours in this repository:
the lift drivers (`run_lift.py`), the host (`src/runtime`), the build
scripts, the tools and the documentation. It does not cover the game.

*H.U.R.L.* is © Millennium Media Group, Deep River Publishing and their successors, and none of it is ours to
license. Its program, data, sounds and music are not in this repository and are excluded by `.gitignore`.

- You need your own copy of the game to use any of this.
- Lifted code is a derivative work of the binary it came from. Anything the
  pipeline writes into `work/`, `analysis/`, `data/` or `src/recomp/gen/`
  carries whatever license the original carries, not this one.
- No crack or patch is used. The program lifted is the CD's own,
  pinned by SHA-1 in `run_lift.py`.

## Where the code comes from

| Path | From | License |
|---|---|---|
| `run_lift.py`, `build.cmd`, `src/runtime/main.c`, `tools/disas.py`, `tools/setup.ps1`, `tools/unpack.py` | our [Extreme Pinball](https://github.com/sp00nznet/expinball-recomp) recomp | MIT (ours) |
| the DOS/4GW host, the lifter, the mixer and XMIDI player, the presenter (not vendored; built from a checkout beside this one) | [pcrecomp](https://github.com/sp00nznet/pcrecomp) | MIT (ours) |
| the FM chip, inside pcrecomp | [ymfm](https://github.com/aaronsgiles/ymfm), Aaron Giles | BSD-3-Clause |

There is no third-party code in this repository.
