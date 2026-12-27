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
/* ---- the Hellcat's turbine (0x40e24b the key, 0x40ed57 computer drivers, 0x40f757 its force): the nitro booster's key, held. It spools up and drives
 * the car by itself, the engine out of gear; no tank, no heat */
typedef struct { float spool /* 0 .. 8, the display */, timer /* s until it takes hold; 1 at rest */; int held, on; } n1_turbo;
#define N1_TURBO_WAIT .3f                                /* s after the driver's key; a computer driver waits the whole second of rest */
#define N1_TURBO_STEER (.1f / 1.1f)                      /* of the usual steering while it drives */
static inline int n1_turbo_step(n1_turbo *t, int held, int key /* a driver's: pressed anew counts */, float dt)
{
    if (held) {
        if (key && !t->held) t->timer = N1_TURBO_WAIT;
        t->spool += 7 * dt;
        if (t->spool >= 8) t->spool -= 4, t->timer = 0;
        t->timer = fmaxf(0, t->timer - dt), t->on = t->timer <= 0;
    } else t->spool = fmaxf(0, t->spool - 10 * dt), t->timer = 1, t->on = 0;
    t->held = held;
    return t->on;
}
static inline float n1_turbo_push(float v /* m/s forwards */) { return 7000 / 256.f / fmaxf(1, (v * 256 - 28444.4f) * .002f); }     /* m/s^2 */
/* ---- the repair set (0x406710 a driver's key, 0x412516 computer drivers, 0x41e13a each step): a load works for 5 s at most and takes 4 % of damage a
 * second; when the time or the damage is used up it stops, and only then the tyres are whole. One may drive meanwhile. Computer drivers: 20 s between two */
#define N1_REPAIR_TIME 5.f                               /* s: its timer of 20, which sinks as the damage does */
#define N1_REPAIR_RATE 4.f                               /* % a second */
#define N1_REPAIR_FROM 20.f                              /* a driver: from this damage on, or with a flat tyre */
#define N1_REPAIR_AI 50.f                                /* a computer driver: above this */
#define N1_REPAIR_WAIT 20.f
#endif
