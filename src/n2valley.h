/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the valley below the dam of N.I.C.E. 2's first Austrian track, where the land just ends in the air. All ours, for the eye alone. Knows no graphics. */
#ifndef N2VALLEY_H
#define N2VALLEY_H
#include "n2sea.h"
int n2valley_add(const wr2_scenery *s, n2sea *o);        /* puts its triangles before those of the water in o, as n2sea.nrock, and its woods behind them; 0 = none there, o stays */
#endif
