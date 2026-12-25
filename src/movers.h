/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what a race puts beside its track, and what moves on its own: aircraft, balloons, ships, tractors (wr2extra.h).
 * Both become objects of the scenery, so everything that draws or hears them knows them already. Knows no graphics. */
#ifndef MOVERS_H
#define MOVERS_H
#include "ground.h"
#include "wr2.h"
int  movers_add(wr2_scenery *s, int weather, int track /* 0 = without its things */, int moving /* 0 = without what moves */);       /* once, before anything else looks at the objects, but after night_load; how many things and movers */
void movers_start(ground *g);                            /* all where they begin; nothing meets them */
void movers_step(float dt);
void movers_show(float t);                               /* between the last two steps, 0 .. 1 */
#endif
