/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - cows and bystanders on the tracks of N.I.C.E. 2, with what World Racing 2 has. Knows no graphics. */
#ifndef N2FOLK_H
#define N2FOLK_H
#include "wr2.h"
enum { FOLK_NONE, FOLK_COW, FOLK_PEOPLE };
/* what stands in place of the flat picture "kind" of s: a cow with a body, or the same people with one behind them who waves a flag. game: folder of World Racing 2.
 * from: where the pictures of the parts from "own" on come from, for world_object_picture; those before are of s. FOLK_NONE = it stays as it is, nothing to free */
int n2folk(const char *game, const wr2_scenery *s, int kind, wr2_mesh *m, wr2_scenery *from, int *own);
#endif
