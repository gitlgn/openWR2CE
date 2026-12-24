/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see drift.h */
#include <math.h>
#include "drift.h"
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void lost(drift *d) { d->state = DRIFT_NOT, d->points = d->time = 0; }

int drift_step(drift *d, const drift_look *q, float dt)
{
    const float up = dot(q->vel, q->up); float flat[3], pace, slant, worth, along, gain; int k, hit, counts = 0;
    for (k = 0; k < 3; k++) flat[k] = q->vel[k] - up * q->up[k];
    pace = sqrtf(dot(flat, flat)), slant = pace > .1f ? asinf(fmaxf(-1, fminf(1, dot(flat, q->right) / pace))) : 0;
    if (slant * q->sideways >= 0) slant = 0;             /* a drift is pushed against the way it slides */
    worth = fabsf(q->sideways) / (9.81f * fmaxf(q->grip, .001f)) * fabsf(slant), along = dot(flat, q->track), gain = along * dt * worth;
    hit = d->time + 1 > q->calm;
    if (d->state == DRIFT_PAUSE) {
        if ((d->pause += dt) >= 1) {
            const int worthy = d->points / 5 >= 2;       /* fewer than ten are none */
            d->last = (int)d->points, d->state = DRIFT_NOT, d->points = d->time = 0;
            if (worthy) d->total += d->last, d->count++, counts = 1;
        } else if (hit || (d->pause >= .5f && d->back)) { lost(d); return 0; }
        else if (d->pause >= .5f || worth <= .25f || pace <= 7) return 0;
        else d->state = DRIFT_ON;
    }
    if (d->state == DRIFT_NOT) {
        if (worth <= .25f || pace <= 7 || along <= 0 || fabsf(q->off) >= 12) return counts;
        d->state = DRIFT_ON, d->back = 0, d->pause = 0, d->time = 0, d->points = gain;
        return counts;
    }
    d->back = 0;
    if (hit) { lost(d); return 0; }
    if (worth <= .25f || pace <= 7) {
        if (pace <= 7) { lost(d); return 0; }
        d->state = DRIFT_PAUSE, d->back = dot(q->forward, q->track) < 0;
        return 0;
    }
    if (gain < 0 || fabsf(q->off) > 12) { lost(d); return 0; }
    d->time += dt, d->points += gain, d->pause = 0;
    return 0;
}
