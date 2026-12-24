/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see dents.h. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "dents.h"

int dents_make(dents *d, const car_mesh *body)
{
    const size_t size = (size_t)body->nverts * sizeof *d->was; int i;
    memset(d, 0, sizeof *d);
    if (!(d->was = malloc(size + 1)) || !(d->now = malloc(size + 1))) { dents_free(d); return 0; }
    for (memcpy(d->was, body->vert, size), i = 0; i < body->nverts; i++) memset(d->was[i].colour, 0, sizeof d->was->colour);
    d->n = body->nverts, memcpy(d->now, d->was, size);
    return 1;
}
void dents_free(dents *d) { free(d->was), free(d->now), memset(d, 0, sizeof *d); }

static float dice(const float *p, int k)                 /* -1 .. 1; the original throws dice for each corner. Here the place decides, so that corners in the same place stay together */
{
    uint32_t x = (uint32_t)(int)floorf(p[0] * 50 + .5f) * 73856093u ^ (uint32_t)(int)floorf(p[1] * 50 + .5f) * 19349663u ^ (uint32_t)(int)floorf(p[2] * 50 + .5f) * 83492791u ^ (uint32_t)k * 2654435761u;
    x ^= x >> 16, x *= 0x7feb352du, x ^= x >> 15, x *= 0x846ca68bu, x ^= x >> 16;
    return (float)(x >> 8) / 8388608 - 1;
}
static void dent(dents *d, const wr2_blow *b, float high, float front, float rear)
{
    const float slide = sqrtf(b->along[0] * b->along[0] + b->along[1] * b->along[1] + b->along[2] * b->along[2]), rub = (b->hard + .5f) * .2f * slide;
    const float reach = fminf(10, fmaxf(4, b->hard / 120)), rubbed = fminf(10, fmaxf(4, rub / 100)), over = b->hard - 40; int i, k;
    for (i = 0; i < d->n; i++) {
        wr2_mesh_vertex *v = &d->now[i]; const wr2_mesh_vertex *o = &d->was[i]; float r[3], to[3], l, far, x, y, moved, most;
        r[0] = v->pos[0] - b->at[0], r[1] = v->pos[1] - high - b->at[1], r[2] = v->pos[2] - b->at[2], far = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
        if (far < rubbed && rub > 5) v->colour[0] = fminf(1, v->colour[0] + (rubbed - far) / rubbed * (rub - 5) * .002f);
        if (far >= reach) continue;
        x = (reach - far) * over / 50, x = ((cosf(3.5f * far) + cosf(far)) * .25f + 1) * x * .1f;
        for (l = 0, k = 0; k < 3; k++) to[k] = r[k] / (fmaxf(far, .01f) * 5) + b->dir[k], l += to[k] * to[k];
        if (!(l > 1e-6f)) continue;
        for (l = sqrtf(l), moved = 0, k = 0; k < 3; k++) v->pos[k] += to[k] / l * x, moved += (v->pos[k] - o->pos[k]) * (v->pos[k] - o->pos[k]);
        moved = sqrtf(moved), most = o->pos[2] >= rear && o->pos[2] <= front ? 1.1f : 1.5f;
        if (moved > most) for (k = 0; k < 3; k++) v->pos[k] = o->pos[k] + (v->pos[k] - o->pos[k]) * most / moved;
        /* crumpled sheet: the normals lean against the blow and are shaken */
        x = (reach - far) / reach * over / 20, y = fminf(10, (cosf(3.5f * far) + cosf(far) + 2) * x * .3f + x) * .05f;
        for (l = 0, k = 0; k < 3; k++) v->normal[k] += -b->dir[k] * y * .2f + dice(o->pos, d->seen * 3 + k) * y * .5f, l += v->normal[k] * v->normal[k];
        if (l > 1e-6f) for (l = sqrtf(l), k = 0; k < 3; k++) v->normal[k] /= l;
    }
}
int dents_follow(dents *d, const wr2_damage *h, float front, float rear)
{
    const int n = h && h->on ? h->blows : 0; int changed = 0;
    if (!d->n) return 0;
    if (n < d->seen) memcpy(d->now, d->was, (size_t)d->n * sizeof *d->now), d->seen = 0, changed = 1;
    if (n - d->seen > WR2_BLOWS) d->seen = n - WR2_BLOWS;
    for (; d->seen < n; d->seen++) dent(d, &h->blow[d->seen % WR2_BLOWS], h->high, front, rear), changed = 1;
    return changed;
}
