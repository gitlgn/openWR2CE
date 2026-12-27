/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a track of N.I.C.E. 2 as a scenery of ours (wr2.h) with the nodes of its road. Formats: opennice, docs/formats.md.
 * Knows nothing of the graphics API. 1 unit = 1 dm in both games: nothing is scaled. */
#ifndef N2TRACK_H
#define N2TRACK_H
#include <stddef.h>
#include "wr2.h"

typedef struct { char level[24] /* "Austria1" */, folder[24] /* "Austria" */, title[64] /* UTF-8, out of the player's file */; } n2track_entry;
typedef struct { int left /* bytes of the .LVL nothing reads */, faces, skipped /* faces without sound corners */, no_mesh /* placements whose mesh is not there */, no_width /* nodes without ground under them or on both sides */, bad_dist /* road points whose distance in the file does not fit their places */; float file_lap /* dm, by the file */; } n2track_info;

/* Every byte of a track comes through here: path like "Austria/Textures/GRAS.TGA" in the game folder. The result is unpacked, to be freed,
 * with a 0 behind it; NULL = not there. Replaceable (N.I.C.E. 1 makes its levels in memory); n2track_read_game reads the game folder. */
extern uint8_t *(*n2track_read)(const char *game, const char *path, size_t *size);
uint8_t *n2track_read_game(const char *game, const char *path, size_t *size);
/* N.I.C.E. 1's jumps and loops: for each road point of a level ("N1Egypt", "R1Egypt1") what is there (HELP_ in drive.h) and where a car goes that
 * fell there; 0 = nothing of the kind. NULL = no such tracks (nice1.c sets it) */
extern int (*n2track_zones)(const char *folder, const char *level, int n, signed char *zone, int *land);
int n2track_line(const char *game, const char *level, int reversed, int mirrored, float (**xyz)[3]);     /* only where the road goes (free it); 0 = failed */
extern int (*n2track_way)(const char *folder, const char *level, float (**xyz)[3]);     /* the same of N.I.C.E. 1, not mirrored; -1 = none of its tracks; set by nice1.c */
extern int (*n2track_turbo)(const char *folder, const char *level, int n, unsigned char *mask);     /* N.I.C.E. 1's turbine stretches, per road point; set by nice1.c */
void n2track_forget(void);                               /* the containers kept open by n2track_read_game */

int n2track_list(const char *game, n2track_entry *e, int most);          /* from Strecken.txt: how many */
/* level: as in the list (the forward one). node: the last is the first again, as in a .trk. info may be NULL. 0 = failed, why says so */
int n2track_load(const char *game, const char *level, int reversed, int mirrored, wr2_scenery *s, wr2_node **node, int *nnodes, n2track_info *info, char *why, int nwhy);
void n2track_free(wr2_scenery *s, wr2_node *node);
/* for a scenery made by n2track_load, in place of the loaders of wr2.h */
int n2track_picture(const wr2_scenery *s, int tex, wr2_picture *p);      /* texture number tex of s->tex */
int n2track_object(const wr2_scenery *s, int kind, wr2_mesh *m);         /* wr2_free_mesh; a part without tex has its colour in diffuse */
int n2track_trunk(const wr2_scenery *s, int kind, float (*corner)[3], int most, float *radius);        /* what stands for a plant when something hits it: corners of triangles, and how far the plant reaches */
int n2track_object_picture(const wr2_scenery *s, const char *tex, int cut, wr2_picture *p);       /* tex, cut: of a mesh part */
#endif
