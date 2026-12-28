/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the painted rivers, canals, lakes and waterfalls of N.I.C.E. 2: water that flows, and in the Alps ice. All ours, for the eye alone: driving knows the painted ground only. Knows no graphics. */
#ifndef N2RIVER_H
#define N2RIVER_H
#include "n2sea.h"
/* Corners of triangles lying on the painted ones, as n2sea.nsea. uv: across the painted strip, way of the water in dm (shorter where it falls faster);
 * blend: 0 lengthwise place in the picture's strip, 1 speed, a quarter of dm/s (0 = a lake, 255 = ice), 2 dm across the middle + 128; light: where it flows, as a normal */
int n2river_make(const wr2_scenery *s, n2sea *o);     /* 0 = none, and nothing to free; else n2sea_free */
#endif
