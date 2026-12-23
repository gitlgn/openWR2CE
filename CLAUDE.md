# openWR2CE: rules for working on it

First read `local/HANDOVER.md` if it exists, then `README.md` and `docs/formats.md`.

* **Work in the background.** Never open a window or dialog without the owner's consent. Run the program only with
  `OPENWR2CE_QUIET=1` set and `--shot`; `local/shots.sh` does both.
* Never commit or publish data of the game, pictures of it, or disassembler output. Only own code and descriptions of formats.
  Kromster80/wr_toolkit has no licence: read for facts only, never copy its code.
* No private data in the repository (names, local paths). Never publish, push or release without the owner's word.
* `src/wr2.c` reads files and knows no graphics; `src/draw_d3d11.c` is the only file that knows the graphics API.
* Files come from outside: check every count and offset against the file's size. `python tools/scene.py <game folder>` must say
  "bytes left 0" for all 18 maps.
* `min` and `max` are macros of windows.h: never put `++` or a call with effects into them.
* Small packages; matters of taste in the picture get example pictures first. Then let the owner choose.
