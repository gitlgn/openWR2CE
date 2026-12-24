/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see dents.h. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "dents.h"

static const wr2_mesh_vertex *g_sort;
static int by_place(const void *a, const void *b) { return memcmp(g_sort[*(const int *)a].pos, g_sort[*(const int *)b].pos, 12); }
static int root(int *up, int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }
static void panes(dents *d, const car *c)                /* glass that hangs together is one window */
{
    const car_mesh *m = &c->mesh[0]; int *up, *at, i, k, n = 0, j;
    for (i = 0; i < d->n; i++) d->pane[i] = -1;
    if (!(up = malloc((size_t)(d->n + 1) * 2 * sizeof *up))) return;
    for (at = up + d->n, i = 0; i < d->n; i++) up[i] = i - i % 3;                  /* three corners a triangle, and every part begins with one */
    for (k = 0; k < m->nparts; k++) if (m->part[k].clear > 0) for (i = m->part[k].first; i < m->part[k].first + m->part[k].count; i++) up[i] = m->part[k].first + (i - m->part[k].first) / 3 * 3, at[n++] = i;
    for (g_sort = d->was, qsort(at, n, sizeof *at, by_place), i = 1; i < n; i++) if (!memcmp(d->was[at[i]].pos, d->was[at[i - 1]].pos, 12) && d->joint[at[i]] == d->joint[at[i - 1]]) up[root(up, at[i])] = root(up, at[i - 1]);
    for (i = 0; i < n; i++) {
        const int r = root(up, at[i]); const float *p = d->was[at[i]].pos; dents_glass *g;
        if (d->pane[r] < 0) {
            if (d->nglass == 64) continue;
            g = &d->glass[d->nglass], d->pane[r] = (int16_t)d->nglass++, g->joint = d->joint[at[i]] - 1, memcpy(g->at, p, 12), memcpy(g->half, p, 12);
        }
        for (g = &d->glass[d->pane[r]], j = 0; j < 3; j++) g->at[j] = fminf(g->at[j], p[j]), g->half[j] = fmaxf(g->half[j], p[j]);
    }
    for (i = 0; i < n; i++) d->pane[at[i]] = d->pane[root(up, at[i])];
    for (i = 0; i < d->nglass; i++) for (j = 0; j < 3; j++) { const float lo = d->glass[i].at[j], hi = d->glass[i].half[j]; d->glass[i].at[j] = (lo + hi) / 2, d->glass[i].half[j] = (hi - lo) / 2; }
    free(up);
}
/* every edge that is too long is halved, whatever triangle it belongs to: so neighbours still fit */
static void halve(const wr2_mesh_vertex *a, const wr2_mesh_vertex *b, wr2_mesh_vertex *o)
{
    const float *p = (const float *)a, *q = (const float *)b; float *r = (float *)o, l; int k;
    for (k = 0; k < (int)(sizeof *a / sizeof *p); k++) r[k] = (p[k] + q[k]) * .5f;
    if ((l = sqrtf(o->normal[0] * o->normal[0] + o->normal[1] * o->normal[1] + o->normal[2] * o->normal[2])) > 1e-6f) for (k = 0; k < 3; k++) o->normal[k] /= l;
}
void dents_split(car *c, float most)
{
    static const signed char way[8][13] = {{0, 1, 2, -1}, {0, 3, 2, 3, 1, 2, -1}, {0, 1, 4, 0, 4, 2, -1}, {0, 3, 2, 3, 4, 2, 3, 1, 4, -1}, {0, 1, 5, 1, 2, 5, -1}, {0, 3, 5, 3, 1, 2, 3, 2, 5, -1}, {0, 1, 4, 0, 4, 5, 4, 2, 5, -1}, {0, 3, 5, 3, 1, 4, 5, 4, 2, 3, 4, 5, -1}};
    car_mesh *m = &c->mesh[0]; int pass, i, j, k, n, cut = 1;
    for (pass = 0; pass < 6 && cut && m->nverts < 40000; pass++) {
        wr2_mesh_vertex *o = malloc((size_t)m->nverts * 4 * sizeof *o + 1);
        if (!o) return;
        for (cut = n = k = 0; k < m->nparts; k++) {
            car_part *p = &m->part[k]; const int first = n;
            for (i = p->first; i + 2 < p->first + p->count; i += 3) {
                wr2_mesh_vertex v[6]; int long_ = 0;
                for (memcpy(v, &m->vert[i], 3 * sizeof *v), j = 0; j < 3; j++) {
                    const float *a = v[j].pos, *b = v[(j + 1) % 3].pos, x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
                    if (p->clear <= 0 && x * x + y * y + z * z > most * most) long_ |= 1 << j, cut = 1, halve(&v[j], &v[(j + 1) % 3], &v[3 + j]);
                }
                for (j = 0; way[long_][j] >= 0; j++) o[n++] = v[way[long_][j]];
            }
            p->first = first, p->count = n - first;
        }
        free(m->vert), m->vert = o, m->nverts = n;
    }
}
int dents_make(dents *d, const car *c)
{
    const car_mesh *body = &c->mesh[0]; const size_t size = (size_t)body->nverts * sizeof *d->was; int i, k;
    memset(d, 0, sizeof *d);
    if (!(d->was = malloc(size + 1)) || !(d->now = malloc(size + 1)) || !(d->joint = calloc(body->nverts + 1, 1)) || !(d->pane = malloc((size_t)(body->nverts + 1) * sizeof *d->pane))) { dents_free(d); return 0; }
    for (memcpy(d->was, body->vert, size), i = 0; i < body->nverts; i++) memset(d->was[i].colour, 0, sizeof d->was->colour);
    for (k = 0; k < body->nparts; k++) for (i = body->part[k].first; i < body->part[k].first + body->part[k].count; i++) d->joint[i] = (uint8_t)body->part[k].joint;
    d->n = body->nverts, d->of = c, memcpy(d->now, d->was, size), panes(d, c);
    return 1;
}
void dents_free(dents *d) { free(d->was), free(d->now), free(d->joint), free(d->pane), memset(d, 0, sizeof *d); }

static float dice(const float *p, int k)                 /* -1 .. 1; the original throws dice for each corner. Here the place decides, so that corners in the same place stay together */
{
    uint32_t x = (uint32_t)(int)floorf(p[0] * 50 + .5f) * 73856093u ^ (uint32_t)(int)floorf(p[1] * 50 + .5f) * 19349663u ^ (uint32_t)(int)floorf(p[2] * 50 + .5f) * 83492791u ^ (uint32_t)k * 2654435761u;
    x ^= x >> 16, x *= 0x7feb352du, x ^= x >> 15, x *= 0x846ca68bu, x ^= x >> 16;
    return (float)(x >> 8) / 8388608 - 1;
}
static void dent(dents *d, const wr2_blow *b, float high, float front, float rear, uint64_t gone, int strong)
{
    const float slide = sqrtf(b->along[0] * b->along[0] + b->along[1] * b->along[1] + b->along[2] * b->along[2]), rub = (b->hard + .5f) * .2f * slide;
    const float reach = strong ? fminf(15, fmaxf(6, b->hard / 28)) : fminf(10, fmaxf(4, b->hard / 120)), rubbed = fminf(10, fmaxf(4, rub / 100)), over = b->hard - 40; int i, k;
    for (i = 0; i < d->n; i++) {
        wr2_mesh_vertex *v = &d->now[i]; const wr2_mesh_vertex *o = &d->was[i]; float r[3], to[3], l, far, x, y, moved, most; const int j = d->joint[i]; const int stiff = j && d->of->joint[j - 1].stiff;
        if ((j && gone >> (j - 1) & 1) || (d->pane[i] >= 0 && d->broken >> d->pane[i] & 1)) continue;
        r[0] = v->pos[0] - b->at[0], r[1] = v->pos[1] - high - b->at[1], r[2] = v->pos[2] - b->at[2], far = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
        if (far < rubbed && rub > 5) v->colour[0] = fminf(1, v->colour[0] + (rubbed - far) / rubbed * (rub - 5) * .002f);
        if (far >= reach) continue;
        x = (strong ? (reach - far) * 5 / reach : reach - far) * over / 50, x = ((cosf(3.5f * far) + cosf(far)) * .25f + 1) * x * .1f;
        for (l = 0, k = 0; k < 3; k++) to[k] = r[k] / (fmaxf(far, .01f) * 5) + b->dir[k], l += to[k] * to[k];
        if (!(l > 1e-6f)) continue;
        if (strong) for (x *= 1 + .55f * dice(o->pos, 91), k = 0; k < 3; k++) to[k] += .28f * dice(o->pos, 92 + k) * sqrtf(l);       /* ours: creased, not pushed in evenly */
        for (l = 0, k = 0; k < 3; k++) l += to[k] * to[k];
        if (j) for (l = sqrtf(l), moved = 0, k = 0; k < 3; k++) { const float p = v->pos[k] + to[k] / l * x - o->pos[k]; moved += p * p; if (k == 2) d->moved[j - 1] = fmaxf(d->moved[j - 1], sqrtf(moved)), l *= l; }
        if (stiff) continue;
        for (l = sqrtf(l), moved = 0, k = 0; k < 3; k++) v->pos[k] += to[k] / l * x, moved += (v->pos[k] - o->pos[k]) * (v->pos[k] - o->pos[k]);
        moved = sqrtf(moved), most = o->pos[2] >= rear && o->pos[2] <= front ? strong ? 1.6f : 1.1f : strong ? 2.6f : 1.5f;
        if (strong) most *= 1 + .45f * dice(o->pos, 95);
        if (moved > most) for (k = 0; k < 3; k++) v->pos[k] = o->pos[k] + (v->pos[k] - o->pos[k]) * most / moved;
        /* crumpled sheet: the normals lean against the blow and are shaken */
        x = (reach - far) / reach * over / 20, y = fminf(10, (cosf(3.5f * far) + cosf(far) + 2) * x * .3f + x) * .05f;
        for (l = 0, k = 0; k < 3; k++) v->normal[k] += -b->dir[k] * y * .2f + dice(o->pos, d->seen * 3 + k) * y * .5f, l += v->normal[k] * v->normal[k];
        if (l > 1e-6f) for (l = sqrtf(l), k = 0; k < 3; k++) v->normal[k] /= l;
    }
}
float dents_deep(const wr2_blow *b, float high, const float at[3])
{
    const float x = at[0] - b->at[0], y = at[1] - high - b->at[1], z = at[2] - b->at[2], far = sqrtf(x * x + y * y + z * z), reach = fminf(10, fmaxf(4, b->hard / 120));
    return far >= reach || b->hard <= 40 ? 0 : ((cosf(3.5f * far) + cosf(far)) * .25f + 1) * (reach - far) * (b->hard - 40) / 500;
}
static void shatter(dents *d, const wr2_blow *b, float high, uint64_t gone)      /* our own: the original's windows never break */
{
    const float reach = 2 + b->hard / 28; int i, k; uint64_t new_ = 0;
    if (b->hard < 90) return;
    for (i = 0; i < d->nglass; i++) {
        const dents_glass *g = &d->glass[i]; float far = 0;
        if (d->broken >> i & 1 || (g->joint >= 0 && gone >> g->joint & 1)) continue;
        for (k = 0; k < 3; k++) { const float x = fmaxf(0, fabsf(b->at[k] + (k == 1) * high - g->at[k]) - g->half[k]); far += x * x; }
        if (sqrtf(far) < reach) new_ |= 1ull << i;
    }
    if (new_) for (i = 0; i < d->n; i++) if (d->pane[i] >= 0 && new_ >> d->pane[i] & 1) memcpy(d->now[i].pos, d->glass[d->pane[i]].at, 12);
    d->broken |= new_;
}
int dents_follow(dents *d, const wr2_damage *h, float front, float rear, uint64_t gone, int strong)
{
    const int n = h && h->on ? h->blows : 0; int changed = 0;
    if (!d->n) return 0;
    if (n < d->seen) memcpy(d->now, d->was, (size_t)d->n * sizeof *d->now), d->seen = 0, d->broken = 0, changed = 1;
    if (n - d->seen > WR2_BLOWS) d->seen = n - WR2_BLOWS;
    for (; d->seen < n; d->seen++) { const wr2_blow *b = &h->blow[d->seen % WR2_BLOWS]; dent(d, b, h->high, front, rear, gone, strong), changed = 1; if (strong) shatter(d, b, h->high, gone); }
    return changed;
}
