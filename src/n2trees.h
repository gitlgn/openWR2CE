/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - fuller trees for the tracks of N.I.C.E. 2, whose own are one flat picture each that turns to the eye. All ours. Knows no graphics. */
#ifndef N2TREES_H
#define N2TREES_H
#include "wr2.h"
/* a tree with a trunk and bunches of leaves in place of the flat plant "kind" of s, as high and as wide and of the same colour; game: folder of World
 * Racing 2, from whose trees it is made. from: where its pictures come from, for world_object_picture. 0 = this one stays flat */
int n2trees_full(const char *game, const wr2_scenery *s, int kind, wr2_mesh *m, wr2_scenery *from);
#endif
