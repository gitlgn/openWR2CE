/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see feel.h */
#include <math.h>
#include <string.h>
#include "controls.h"
#include "feel.h"
static struct { float blow, kick, slide, spin, rough, limit, pull, was[3]; int gear, resets; uint32_t chance; } g;
static float some(void) { g.chance = g.chance * 1664525 + 1013904223; return (float)(g.chance >> 8) / 8388608.f - 1; }          /* -1 .. 1 */
static float at_most(float x, float most) { return x < most ? x : most; }

void feel_step(const drive_pose *p)
{
    drive_wheel w[4]; drive_scrape s[4]; drive_noise q; int i, k, n; float v[3], jolt[3], hard = 0, side = 0, pull = 0, slide = 0, spin = 0, rough = 0;
    if ((n = drive_wheels(0, w, s)) < 0 || !drive_sounds(0, &q)) { feel_nothing(); return; }
    if (p->resets != g.resets) g.resets = p->resets, memcpy(g.was, q.vel, 12);
    memcpy(v, q.vel, 12);
    for (k = 0; k < 3; k++) jolt[k] = v[k] - g.was[k], g.was[k] = v[k], hard += jolt[k] * jolt[k], side += jolt[k] * p->axis[0][k];
    hard = sqrtf(hard);
    if (hard > .8f) g.blow = fmaxf(g.blow, at_most((hard - .5f) / 7, 1)), g.kick = fmaxf(-1, fminf(1, side / 5));      /* driving alone changes less in a step */
    for (i = 0; i < 4; i++) {
        const float ahead = fabsf(w[i].slip[1]) < 1e3f ? q.pace : 0;
        if (!w[i].touches) continue;
        slide += .25f * w[i].slide, spin += w[i].spins ? .5f : 0, rough += .25f * (w[i].soft ? .5f : w[i].stones ? .35f : w[i].hard ? 0 : .25f) * at_most(q.pace / 25, 1);
        if (w[i].burst) rough += .3f * at_most(q.pace / 12, 1);
        /* a front wheel turns back to where it goes; most at 5 degrees, less when it slides: then the steering gets light, the sign that the grip is gone */
        if (i < 2) { const float x = atan2f(w[i].slip[0], fmaxf(ahead, 1)) / .09f; pull += 2 * x / (1 + x * x) * at_most(q.weight[i] * 2, 1.4f) * at_most(q.pace / 9, 1); }
    }
    pull = pull * .5f - p->steer * .5f * at_most(q.pace / 12, 1);                         /* and the axle's slant centres it */
    g.pull += (pull - g.pull) * .35f, g.slide += (at_most(slide, 1) - g.slide) * .2f, g.spin += (at_most(spin, 1) - g.spin) * .2f, g.rough = rough;
    g.limit = q.runs && q.top > 0 && q.revs > q.top * .97f && q.gas > .5f ? 1.f : 0;
    if (p->gear != g.gear) g.gear = p->gear, g.blow = fmaxf(g.blow, .16f);
    if (p->boost) g.rough += .3f;
}
void feel_hands(float dt)
{
    const float fade = expf(-dt * 9), shiver = g.rough * (.6f + .4f * some());
    controls_shake(at_most(g.blow + shiver * .8f, 1), at_most(g.blow * .6f + g.slide * .45f + shiver * .5f + g.limit * .25f, 1), at_most(g.slide * .6f, 1) * (controls_value(DO_BRAKE) > .1f), at_most(g.spin * .5f + g.limit * .3f, 1) * (controls_value(DO_GAS) > .1f));
    controls_pull(g.pull * .75f + g.kick * g.blow + shiver * .25f * some());
    g.blow *= fade; if (g.blow < .02f) g.blow = 0;
}
void feel_nothing(void) { const int r = g.resets; memset(&g, 0, sizeof g), g.resets = r - 1, g.chance = 1, controls_rest(); }
