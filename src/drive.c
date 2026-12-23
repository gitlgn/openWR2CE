/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - driving, what does not depend on the physics: see drive.h. */
#include <math.h>
#include <string.h>
#include "drive.h"

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void unit(float *a) { float l = sqrtf(dot(a, a)); int k; if (l > 0) for (k = 0; k < 3; k++) a[k] /= l; }

void drive_between(const drive_pose *a, const drive_pose *b, float t, drive_pose *o)
{
    int i, k;
    *o = *b;
    if (a->resets != b->resets) return;
    for (k = 0; k < 3; k++) { for (i = 0; i < 3; i++) o->axis[k][i] = a->axis[k][i] + (b->axis[k][i] - a->axis[k][i]) * t; unit(o->axis[k]), o->pos[k] = a->pos[k] + (b->pos[k] - a->pos[k]) * t; }
    for (i = 0; i < 4; i++) o->spring[i] = a->spring[i] + (b->spring[i] - a->spring[i]) * t, o->turn[i] = a->turn[i] + (b->turn[i] - a->turn[i]) * t;
    o->steer = a->steer + (b->steer - a->steer) * t, o->speed = a->speed + (b->speed - a->speed) * t;
}
void drive_things(const drive_pose *p, const car *c, float at[5][3][4])
{
    int i, k;
    for (k = 0; k < 3; k++) for (at[0][k][3] = p->pos[k], i = 0; i < 3; i++) at[0][k][i] = p->axis[i][k];
    for (i = 0; i < 4; i++) {
        const car_wheel *w = &c->wheel[i]; float s = sinf(p->turn[i]), q = cosf(p->turn[i]), ts = i < 2 ? sinf(p->steer) : 0, tk = i < 2 ? cosf(p->steer) : 1;
        for (k = 0; k < 3; k++) {
            float axle = tk * p->axis[0][k] - ts * p->axis[2][k], roll = ts * p->axis[0][k] + tk * p->axis[2][k], up = p->axis[1][k];
            at[i + 1][k][0] = (w->mirrored ? -1 : 1) * axle, at[i + 1][k][1] = q * up + s * roll, at[i + 1][k][2] = q * roll - s * up;
            at[i + 1][k][3] = p->pos[k] + p->axis[0][k] * w->at[0] + up * p->spring[i] + p->axis[2][k] * w->at[2];
        }
    }
}

/* ---- the pilot: aims at a point ahead and brakes for the bends it sees */
static float across(const wr2_node *a, int k) { return a->pos[k] + a->m[3 * k] * fmaxf(-80, fminf(80, a->ideal)); }     /* the game's own ideal line beside the middle */
void drive_pilot_start(drive_pilot *d, const wr2_node *node, int n, const drive_pose *p)
{
    int i, k; float best = 1e30f;
    memset(d, 0, sizeof *d), d->node = node, d->n = n;
    for (i = 0; i < n; i++) { float a[3]; for (k = 0; k < 3; k++) a[k] = node[i].pos[k] - p->pos[k]; if (dot(a, a) < best) best = dot(a, a), d->at = i; }
}
static float away(const wr2_node *a, const float *p) { float x = a->pos[0] - p[0], z = a->pos[2] - p[2]; return sqrtf(x * x + z * z); }
static float apart(const wr2_node *a, const wr2_node *b) { float x = across(a, 0) - across(b, 0), z = across(a, 2) - across(b, 2); return sqrtf(x * x + z * z); }
void drive_pilot_think(drive_pilot *d, const drive_pose *p, drive_input *in)
{
    float v = fabsf(p->speed), ahead = 60 + v * 5, gone, side, front, a[3], want = 80, most; int i, k, j;
    for (i = 0; i < 40 && away(&d->node[(d->at + 1) % d->n], p->pos) < away(&d->node[d->at], p->pos); i++) d->at = (d->at + 1) % d->n;
    for (gone = 0, j = d->at, i = 0; i < d->n && gone < ahead; i++) k = (j + 1) % d->n, gone += apart(&d->node[k], &d->node[j]), j = k;
    for (k = 0; k < 3; k++) a[k] = across(&d->node[j], k) - p->pos[k];
    side = dot(a, p->axis[0]), front = dot(a, p->axis[2]), a[0] = atan2f(side, front);
    want = v < 1 ? a[0] : a[0] * (1 + v * v / 1200) * 1.6f, want = fmaxf(-1, fminf(1, want)), most = 5.f / DRIVE_RATE;
    d->wheel += fmaxf(-most, fminf(most, want - d->wheel)), in->steer = d->wheel;
    /* how fast through what comes: the bend over 16 m each, and the way left for braking */
    for (want = 80, gone = 0, i = 0, j = d->at; i < d->n && gone < 200 + v * v * .8f;) {
        float q[3][3], s[3] = {0}, u[2], w[2], turn, len, allowed; int m = j, first = j;
        for (q[0][0] = across(&d->node[j], 0), q[0][2] = across(&d->node[j], 2), k = 1; k < 3; k++) { while (s[k] < 80 && i < d->n) { int next = (m + 1) % d->n; s[k] += apart(&d->node[next], &d->node[m]), m = next, i++; } q[k][0] = across(&d->node[m], 0), q[k][2] = across(&d->node[m], 2); if (k == 1) first = m; }
        u[0] = q[1][0] - q[0][0], u[1] = q[1][2] - q[0][2], w[0] = q[2][0] - q[1][0], w[1] = q[2][2] - q[1][2];
        turn = fabsf(atan2f(u[0] * w[1] - u[1] * w[0], u[0] * w[0] + u[1] * w[1])), len = (s[1] + s[2]) / 20;     /* m */
        allowed = sqrtf(9 * len / fmaxf(turn, 1e-3f));                   /* m/s at 9 m/s2 to the side */
        allowed = sqrtf(allowed * allowed + 2 * 5 * gone / 10);          /* braking with 5 m/s2 until there */
        want = fminf(want, allowed), gone += s[1], i -= (m - first + d->n) % d->n, j = first;
    }
    in->pedal = v < want - 1 ? 1 : v > want + 2 ? -1 : .2f, in->handbrake = 0;
    /* stuck: back out, the wheel turned the other way; the pedal must be let go for a moment before the car changes its direction */
    if (!d->backs) { d->stands = v < 1 ? d->stands + 1 : 0; if (d->stands > 2 * DRIVE_RATE) d->backs = 2 * DRIVE_RATE, d->stands = 0, d->hits++; }
    if (d->backs) k = --d->backs, in->pedal = k > 108 || k < 24 ? 0.f : -1.f, in->steer = -in->steer, in->handbrake = k < 24;
    else if (p->gear < 0) in->pedal = p->speed < -.4f ? 1.f : 0.f;
}
