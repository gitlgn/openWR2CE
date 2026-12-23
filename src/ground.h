/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the ground and all that stands on it, for driving: where does a line meet something solid?
 * Knows neither graphics nor any physics. */
#ifndef GROUND_H
#define GROUND_H
#include "wr2.h"
enum { GROUND_ROAD, GROUND_DIRT, GROUND_SAND, GROUND_GRASS, GROUND_THING /* wall, object, tree */, GROUND_KINDS };
typedef struct ground ground;
typedef struct { float t /* 0 at a, 1 at b */, normal[3] /* length 1, against the line */; int kind, object /* its number, -1 = the ground itself */, mat; } ground_hit;

ground *ground_make(const wr2_scenery *s);               /* s must stay, with its vertices */
void    ground_free(ground *g);
int     ground_ray(const ground *g, const float a[3], const float b[3], ground_hit *h);      /* the first thing from a to b; 0 = nothing */
#endif
