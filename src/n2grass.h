/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - grass on the tracks of N.I.C.E. 1 and 2, which have none of their own: tufts as World Racing 2 has them, on the pictures of
 * meadows, in the colour of the picture where they stand. All ours. Knows no graphics. */
#ifndef N2GRASS_H
#define N2GRASS_H
#include "wr2.h"
int n2grass_grows(const char *tex);                      /* 0 = nothing on this picture, 1 = grass, 2 = mown, 3 = thin, between fallen leaves or on dry land */
int n2grass_make(const wr2_scenery *s, wr2_grass *g);    /* how many tufts; the same ones each time. Free g->tuft, g->cell */
#endif
