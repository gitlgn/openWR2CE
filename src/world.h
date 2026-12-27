/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - where a scenery comes from: World Racing 2, or a track of N.I.C.E. 2, whose name then begins with n2_ ("n2_Austria1").
 * Such a track is a scenery of its own; "track" says how it lies: 1, 2 the other way round, 3 and 4 the same as in a mirror.
 * It has no nets of streets, no zones, no boards, nothing loose. Knows no graphics. */
#ifndef WORLD_H
#define WORLD_H
#include "wr2.h"
#define WORLD_WAYS 4
int  world_nice2(const char *scenery);                   /* 1 = one of N.I.C.E. 2 */
int  world_load(const char *game, const char *nice2, const char *scenery, int weather, int track, wr2_scenery *s, char *why, int nwhy);
wr2_node *world_track(const wr2_scenery *s, int weather, int track, int *n);        /* like wr2_load_track, to be freed. Of N.I.C.E. 2 only the one that was loaded */
int world_turbo(const wr2_scenery *s, int n, unsigned char *mask);      /* as world_help: where computer drivers of N.I.C.E. 1's Hellcat use its turbine */
int  world_help(const wr2_scenery *s, int n, signed char *zone, int *land);          /* jumps and loops of the track that was loaded, see n2track_zones; n = its points without the last */
int  world_picture(const wr2_scenery *s, int tex, wr2_picture *p);                  /* of the ground */
int  world_object(const wr2_scenery *s, int kind, wr2_mesh *m);
int  world_line(const char *nice2, const char *scenery, int track, float (*xz)[2], int most, int *metres);          /* the way of a track of N.I.C.E. 2 from above, without loading it for good: points, 0 = none */
int  world_trunk(const wr2_scenery *s, int kind, float (*corner)[3], int most, float *radius);      /* n2track_trunk; 0 = there is none */
int  world_object_picture(const wr2_scenery *s, const wr2_mesh_part *part, wr2_picture *p);
#endif
