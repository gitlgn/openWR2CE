/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what a scenery of World Racing 2 has beside its map: the things of one track (.tob: banners, beacons, chairs
 * beside and across the course) and what moves (.sni: aircraft, balloons, ships, tractors). Reads files and knows no graphics. */
#ifndef WR2EXTRA_H
#define WR2EXTRA_H
#include "wr2.h"

typedef struct {
    wr2_object o;               /* as a scenery object: name (as in the file, Latin-1), kind (into s->kind: its model, wr2_load_object), pos, angle, size, axes, shade */
    int own;                    /* the layout (0 = track 1) it belongs to alone; -2 = one of the scenery's, shared by several */
    unsigned layouts;           /* bit n: in layout n, that is tracks n+1 and n+17; 0 for some that have an own layout */
} wr2_track_object;
/* V<weather>/Tracks/<scenery>_<track>.tob; track from 1. NULL = not there or damaged; to be freed with free() */
wr2_track_object *wr2_load_track_objects(const wr2_scenery *s, int weather, int track, int *n);

typedef struct { float pos[3], speed /* km/h */, turn /* hundredths of a turn a second, only used by WR2_SPINS */; } wr2_path_point;
enum { WR2_LEVEL = 0 /* keeps level: ships, airships, tractors */, WR2_CLIMBS = 1 /* nose along the path; in no file */, WR2_FLIES = 2 /* as 1 and leans into bends */,
       WR2_SPINS = 3 /* turns about itself: balloons, paragliders */, WR2_HOVERS = 4 /* helicopters: as 2, leaning half as much */ };
typedef struct {
    char model[32];             /* = s->kind[kind] */
    char sound[32];             /* Sounds/<sound>.wav, over and over; "" = silent */
    int kind, how /* WR2_... */;
    float loud, pitch /* 1 = as recorded */, radius /* m: half as loud at 0.41 of it, a quarter at its own distance */;
    int npoints; wr2_path_point *point;     /* a closed way, at its start at point 0 */
} wr2_mover;
/* V<weather>/<scenery>.sni. NULL = not there or damaged */
wr2_mover *wr2_load_movers(const wr2_scenery *s, int weather, int *n);
void wr2_free_movers(wr2_mover *m, int n);
/* where the original's curve is at t (points: 0 .. npoints, then round again) */
void wr2_mover_at(const wr2_mover *m, float t, float pos[3], float *speed, float *turn);
#endif
