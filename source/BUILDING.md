# Building whistle.pack

This folder holds what builds `whistle.pack`, version 7, and nothing else:

| Path | What |
| --- | --- |
| `pack/whistle.cpp` | The pack: the stage, the keys, the tick, the frame, the file, the log and the page's binding |
| `pack/whistle_card.s` | The pack's card, written by `tools/pack_build.py card` from the recipe |
| `pack/recipe.json` | The recipe: name, version 7, the sources, the card (level 6, the sequencer and the stage asks) |
| `core/wh_types.h`, `wh_tables.h`, `wh_track.h`, `wh_notes.h` | The pitch tracker and the note finder |
| `parts/wh_piece.h`, `wh_edit.h`, `wh_play.h`, `wh_take.h`, `wh_page.h` | The piece, the editor and file, the player, the take and its tidying, the page |

`whistle.cpp` includes the four headers of `core/` and the five of `parts/` by relative paths (`../core/`,
`../parts/`), so the three folders must stay side by side. The comments speak of host tests, a simulation and
mutation tests: those are not in this repository.

## The tree

[open-field](https://github.com/LaP0573/open-field) at commit `36d3d96`: release 0.46, base 67. Its profile
`profiles/op1f-1.7.3.json` is used.

## The toolchain

open-field's tools need the Blackfin toolchain and `formats.py` of [open-xy](https://github.com/etcetc000/open-xy), in
`open-xy/` at the tree's root (open-field's `docs/build.md`). open-field documents that toolchain for Windows and
macOS. This pack was built on Linux:

- open-xy at commit `f10f6bd`, its toolchain built with open-xy's own Linux recipe (`tools/gcc/linux.Dockerfile` and
  `tools/gcc/build-linux.sh`) from the Blackfin+ GNU fork
  [deanm1278/blackfin-plus-gnu](https://github.com/deanm1278/blackfin-plus-gnu) at commit `e4408a1`, into
  `open-xy/local/toolchain`. Its files match the hashes open-xy pins for `linux-x86_64` (`profiles/toolchains.json`).
- The build runs in a container: the image of that recipe plus `python3` (Debian bookworm), with no network. A copy of
  the tree is mounted at `/work`; open-xy is mounted read-only at `/opt/open-xy`, and the tree's `open-xy` is a link
  to it.

GCC 8 orders some equal items by the host's own sort, so a build with the Windows or macOS toolchain may give other,
equally valid, bytes.

## The command

In a copy of the tree, put this folder in as `examples/whistle/` (so `examples/whistle/pack/whistle.cpp`,
`examples/whistle/core/`, `examples/whistle/parts/`), then in the container, from the tree's root:

```
python3 -I -B tools/pack_build.py build3 --recipe examples/whistle/pack/recipe.json --profile profiles/op1f-1.7.3.json --out result/pack.pack --build-dir result/build
```

Built this way against open-field 0.46 (commit 36d3d96, base 67), it comes out byte for byte as the file here:
75,208 bytes, SHA-256 `219df02d97a059235131858d0ec58f3ea76733e8ad311d7f78c08c97238bcc89`.

The card, `pack/whistle_card.s`, is here already. After a change to the recipe, make it again with:

```
python3 -I -B tools/pack_build.py card --recipe examples/whistle/pack/recipe.json --out examples/whistle/pack/whistle_card.s
```

Its first comment line names the recipe's path at the time it was made (`examples/whistle/whistle.json`). Made again
from `examples/whistle/pack/recipe.json`, the card differs from the one here only in that line.
