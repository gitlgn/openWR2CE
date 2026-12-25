/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the pit lane of a track of N.I.C.E. 2, out of <level>.txt (#TANK), as trigger zones like those of World Racing 2 (wr2.h), and that game's
 * rule for a stop. Read after opennice (engine/world.c load_pits, engine/race_ai.c n2_pit_stop). Knows no graphics and no driving. */
#ifndef N2PITS_H
#define N2PITS_H
#include "wr2.h"
typedef struct {
    float left, lane /* where computer drivers drive when they stop */, right;          /* dm across the road, > 0 to the right */
    float in[2] /* the way in, from .. to */, stop[2] /* where a car is mended */, out[2];        /* dm along the lap (n2road.h: by the file) */
} n2pit_lane;
int n2pits_read(const char *game, const char *level, int track, n2pit_lane *l);         /* level "Austria1", track 1 .. 4 as in world.h; 0 = no pit lane */
/* zones of kind 7 that cover the stretch where a car is mended, to be freed like those of wr2_load_zones; NULL = none. lane, sign may be NULL.
 * sign: the middle of the place, on the road, for the one sign over it (the zones are several where the road bends) */
wr2_zone *n2pits_zones(const char *game, const char *level, int track, int *n, n2pit_lane *lane, float sign[3]);
/* the rule for a stop itself is n2pits_mend in drive.h: every car of that game has it, on any track */
#endif
