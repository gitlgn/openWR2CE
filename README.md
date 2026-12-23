# openWR2CE (proof of concept)

A new racing game on the sceneries of *World Racing 2 - Champion Edition* (Synetic), with its own engine. Not a copy of the
original's program: only its files are read. **The game itself is not included**; you need your own installation.

Status: a viewer for the sceneries, with the original and a modern look.

| Step | | |
|---|---|---|
| 1 | read and show all six sceneries, free camera | done |
| 2a | Vulkan and SDL3 instead of Direct3D, so that it also runs on Linux | done; on Linux checked with pictures of Mesa's software renderer, not yet on a real card |
| 2b | modern picture, before / after | done for all sceneries; fine tuning later, together with weather effects |
| 3 | drive: one N.I.C.E. car, one WR2 car | open |
| 4 | decide whether it becomes a game (races, opponents, LAN) | open |

## Build and start

Needs a graphics card with Vulkan 1.3.

* Windows: Visual Studio 2022, the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home) and SDL3's package for Visual Studio
  (`SDL3-devel-...-VC.zip` from [its releases](https://github.com/libsdl-org/SDL/releases)) unpacked as `deps\SDL3`; then `build.cmd`
  makes `build\openwr2ce.exe`.
* Linux: gcc, SDL3 and the Vulkan headers (Debian: `libsdl3-dev libvulkan-dev`); then `./build.sh` makes `build-linux/openwr2ce`.

It asks once for the folder of the game.

Fly with W A S D, Q E; look with a mouse button held; wheel = speed, Shift = fast. 1 - 6 scenery, V weather, H sky, G original / modern graphics, T next
track, P picture. Options stand at the top of `src/main.c`; `--shot file.bmp` makes a picture without a window, `--bench 600`
with it measures the graphics card.

The program starts with the original look. `--look modern` or G: light in HDR, real shadows, ambient occlusion, haze with beams of
light, mirroring water and windows, blades of grass where the game has its tufts, relief, bloom, damp instead of black sand on Hawaii's beaches. Each can be had alone, see `src/draw.h`.

GPL-3.0-or-later. World Racing 2 is a trademark of its owners; this project has nothing to do with them.
