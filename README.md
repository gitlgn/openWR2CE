# openWR2CE (proof of concept)

A new racing game on the sceneries of *World Racing 2 - Champion Edition* (Synetic), with its own engine. Not a copy of the
original's program: only its files are read. **The game itself is not included**; you need your own installation.

Status: step 1, a viewer for the sceneries.

| Step | | |
|---|---|---|
| 1 | read and show all six sceneries, free camera | done |
| 2 | modern picture for a piece of Italy, before / after | open |
| 3 | drive: one N.I.C.E. car, one WR2 car | open |
| 4 | decide whether it becomes a game (races, opponents, LAN) | open |

## Build and start

`build.cmd` (Visual Studio 2022 with the Windows SDK), then `build\openwr2ce.exe`. It asks once for the folder of the game.

Fly with W A S D, Q E; look with a mouse button held; wheel = speed, Shift = fast. 1 - 6 scenery, V weather, H sky, T next
track, P picture. Options stand at the top of `src/main.c`; `--shot file.bmp` makes a picture without a window.

GPL-3.0-or-later. World Racing 2 is a trademark of its owners; this project has nothing to do with them.
