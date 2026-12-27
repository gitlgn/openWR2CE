/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - rules of N.I.C.E. 1's races as plain reckoning (its program; docs/formats.md, "N.I.C.E. 1's races"; check: tools/n1race.c). Knows no
 * graphics, no driving and no physics. */
#ifndef N1RACE_H
#define N1RACE_H
#include <math.h>
/* ---- pit lane (car step 0x41131a): beside the last five road points before the line. A car in it that stands is mended */
#define N1_PIT_SIDE (1700 / 12.f)                        /* dm from the middle of the road: from there on a car is in it (that game's 1700 units) */
#define N1_PIT_SPEED (100 / 256.f)                       /* m/s: slower than this counts as standing */
#define N1_PIT_RATE 10.f                                 /* damage, % a second */
static inline int n1_pit_in(float ahead /* road points of that game to the far end of the lane */, float side /* dm towards the lane's side */) { return ahead > .5f && ahead < 5.5f && side > N1_PIT_SIDE; }
/* part: motor, gearbox, springs, body, brakes, four tyres, %. Flat tyres (>= 99) are whole at once. Ours: every part of our damage sinks by the rate. 0 = nothing was left to do */
static inline int n1_pit_mend(float part[9], int *burst, float dt)
{
    int i, did = *burst != 0; *burst = 0;
    for (i = 0; i < 9; i++) { if (part[i] > 0) did = 1; part[i] = i >= 5 && part[i] >= 99 ? 0 : fmaxf(0, part[i] - N1_PIT_RATE * dt); }
    return did;
}
#endif
