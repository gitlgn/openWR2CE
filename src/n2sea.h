/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the sea round the coast tracks of N.I.C.E. 2, whose land ends in the air. All ours, for the eye alone: nothing drives on it. Knows no graphics. */
#ifndef N2SEA_H
#define N2SEA_H
#include "wr2.h"
typedef struct {
    int nrock, nsea;                                     /* corners of triangles: first the rock under the edges of the land, then the water */
    wr2_vertex *vert; int *mat;                          /* mat: of the scenery, one for each triangle of rock */
    int nwood, wood;                                     /* corners behind those: rows of trees, and their material */
    uint8_t *painted;                                    /* one for each triangle of the scenery: 1 = water painted on the ground there, which this replaces */
} n2sea;
int  n2sea_make(const wr2_scenery *s, n2sea *o);         /* 0 = no coast, and nothing to free */
void n2sea_free(n2sea *o);
#endif
