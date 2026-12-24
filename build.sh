#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds build-linux/openwr2ce. Needs gcc, SDL3 and the Vulkan headers (Debian: libsdl3-dev libvulkan-dev; or VULKAN_INCLUDE=<folder>).
# The compiled shaders come with the repository.
cd "$(dirname "$0")" && mkdir -p build-linux && gcc -O2 -Wall -Wno-misleading-indentation -Wno-format-truncation ${VULKAN_INCLUDE:+-I"$VULKAN_INCLUDE"} src/wr2.c src/nice2.c src/wr2car.c src/wr2front.c src/menu.c src/sound.c src/music.c src/noise.c src/drift.c src/effects.c src/weather.c src/race.c src/career.c src/gates.c src/guide.c src/wr2drive/physics.c src/wr2drive/damage.c src/wr2drive/drive_wr2.c src/wr2drive/rival.c src/wr2drive/traffic.c src/wr2streets.c src/finer.c src/dents.c src/drive.c src/ground.c src/loose.c src/nice2drive/drive_nice2.c src/nice2drive/nmath.c src/nice2drive/phys_step.c src/nice2drive/phys_wheel.c src/nice2drive/phys_contact.c src/draw_vulkan.c src/main.c -o build-linux/openwr2ce $(pkg-config --cflags --libs sdl3) -lm
