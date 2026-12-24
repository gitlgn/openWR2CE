# openWR2CE: rules for working on it

First read `local/HANDOVER.md` if it exists, then `README.md` and `docs/formats.md`.

* **Work in the background.** Never open a window or dialog without the owner's consent. Run the program only with
  `OPENWR2CE_QUIET=1` set and `--shot`; `local/shots.sh` does both.
* **First look up how the original does it, then build it.** Something of our own only where the original has nothing or the owner wants it different; say so in `docs/formats.md`.
* Never commit or publish data of the game, pictures of it, or disassembler output. Only own code and descriptions of formats.
  Kromster80/wr_toolkit has no licence: read for facts only, never copy its code.
* No private data in the repository (names, local paths). Never publish, push or release without the owner's word.
* `src/wr2.c` (World Racing 2) and `src/nice2.c` (cars of N.I.C.E. 2, formats: opennice, `docs/formats.md`) read files and know no graphics; `src/wr2car.c` = WR2's own cars and their driving values (check: `tools/wr2cars.c`);
  `src/wr2drive/physics.c` = how they drive, equal to the original (keep it so, body collisions included; what is ours goes into `drive_wr2.c`), `damage.c` beside it = what breaks (the original's numbers), `rival.c` = the computer drivers and the track, `traffic.c` (`src/traffic.h`) = the street traffic on the net that `src/wr2streets.c` reads (check: `tools/traffic.c`); `src/dents.c` = dents and scratches of the body; `src/crash.c` = parts that swing and fall off, `src/lamps.c` = which car lamps light what (both know no graphics); `src/night.c` = lamps of a scenery, windows, sun, moon and stars (check: `tools/night.c`), knows no graphics; `src/ground.c` is the solid ground of a scenery, `src/loose.c` what a car can knock over (the original's rules, deviations in `docs/formats.md`), `src/fell.c` = trees and posts that break (ours; check: `tools/fell.c`), `src/water.c` = where water is, floating and sinking (the original's rule; check: `tools/water.c`), `src/clip.h` cuts a body's faces for both, `src/drive.h` the driving for any physics;
  `src/nice2drive/` = that of N.I.C.E. 2: `drive_nice2.c` is own, the rest comes from opennice (`engine/`), change both. `src/wr2front.c` = texts, tracks and cars for the menu, `src/menu.c` = its pages (knows no graphics API and no driving; positions and text numbers only, never the game's words or pictures). `src/guide.c` = what shows the way (arrows, light arrows, map, ideal line; check: `tools/guide.c`), knows no graphics. `src/race.c` = countdown, laps, places, gates; `src/gates.c` reads the gates; `src/drift.c` = points for drifts, `src/career.c` = the career's rules (check: `tools/career.c`), all without graphics; `src/effects.c` = smoke, dust, sparks, marks, flames, spray, `src/weather.c` = wind, rain, puddles, drops on the glass (its `puddle` is in `modern.hlsl` too: change both), both know no graphics; `src/sound.c` = the mixer, `src/music.c` = the music (check: `tools/music.c`), `src/noise.c` = what driving sounds like (the original's rules). `src/car.h` is
  the car for both games; `src/finer.c` comes from opennice (`game/refine.c`), change both. `src/draw_vulkan.c` is the only file that knows the graphics API; window, input and
  dialogs only through SDL3. Nothing of Windows alone outside `#ifdef _WIN32`: the program must build and run on Linux as well.
* The original look (`src/shader.hlsl`) is the yardstick and stays as it is; everything new goes into the modern look (`src/modern.hlsl`),
  each effect with its own switch in `draw.h`. `src/scene.hlsli` serves both. `src/fine.hlsl` = makes the scenery's pictures finer while loading. `src/rays.hlsl` = what needs ray tracing (built with 6_5, takes `modern.hlsl` in with `RAYS` set); a card without it must still draw everything else (check: `OPENWR2CE_NO_RAYS=1`).
* `src/shader_spv.h` is made by `build.cmd` from `src/*.hlsl` and committed with it. A new shader needs an entry in `build.cmd` and in `tools/spv.ps1`.
* After a change in the drawing: run once with the validation layer (`VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation`); it must stay silent.
* Files come from outside: check every count and offset against the file's size. `python tools/scene.py <game folder>` must say
  "bytes left 0" for all 18 maps.
* `SDL_min`, `SDL_max`, `SDL_clamp` are macros: never put `++` or a call with effects into them.
* Small packages; matters of taste in the picture get example pictures first. Then let the owner choose.
