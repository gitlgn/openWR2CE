/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the ground and all that stands on it, for driving: where does a line meet something solid?
 * Knows neither graphics nor any physics. */
#ifndef GROUND_H
#define GROUND_H
#include "wr2.h"
enum { GROUND_ROAD, GROUND_DIRT, GROUND_SAND, GROUND_GRASS, GROUND_THING /* wall, object, tree */, GROUND_KINDS };
typedef struct ground ground;
typedef struct { float t /* 0 at a, 1 at b */, normal[3] /* length 1, against the line */; int kind, object /* its number, -1 = the ground itself */, mat, surface /* of the scenery's kinds of ground, -1 = none */, tex /* the picture there, -1 = none */; } ground_hit;

ground *ground_make(const wr2_scenery *s);               /* s must stay, with its vertices */
void    ground_free(ground *g);
void    ground_drop(ground *g, int object);             /* nothing meets this object any more; -1 = all are there again */
const wr2_scenery *ground_scenery(const ground *g);
int     ground_mat(const ground *g, int tri);           /* material of a triangle */
int     ground_ray(const ground *g, const float a[3], const float b[3], ground_hit *h);      /* the first thing from a to b; 0 = nothing */
/* for many lines close together: first all triangles that reach into a box, then each line only against these */
typedef struct { float p[3][3]; int tri, thing; } ground_piece;
int     ground_near(const ground *g, const float lo[3], const float hi[3], ground_piece *q, int most);       /* how many; -1 = more than that */
int     ground_ray_near(const ground *g, const ground_piece *q, int n, const float a[3], const float b[3], ground_hit *h);
#endif
