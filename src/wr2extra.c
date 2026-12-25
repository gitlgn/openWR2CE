/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the things of a track and the moving things of World Racing 2, see wr2extra.h. */
#define _CRT_SECURE_NO_WARNINGS
#include "wr2extra.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int u16(const uint8_t *p) { return p[0] | p[1] << 8; }
static int s16(const uint8_t *p) { return (int16_t)u16(p); }
static unsigned u32(const uint8_t *p) { return (unsigned)u16(p) | (unsigned)u16(p + 2) << 16; }
static float f32(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
static int fine(float f, float most) { return f >= -most && f <= most; }        /* also not NaN */

wr2_track_object *wr2_load_track_objects(const wr2_scenery *s, int weather, int track, int *n)
{
    char path[600]; uint8_t *b; const uint8_t *p; wr2_track_object *r = NULL; int size, i, k, ok; unsigned count;
    *n = 0;
    snprintf(path, sizeof path, "%s/V%d/Tracks/%s_%02d.tob", s->folder, weather, s->name, track);
    if (!(b = wr2_load_file(path, &size))) return NULL;
    /* head: count, 12 bytes 0; then 112 bytes each */
    ok = size >= 16 && (count = u32(b)) > 0 && count <= (unsigned)(size - 16) / 112 && size == 16 + 112 * (int)count && (r = calloc(count, sizeof *r));
    for (i = 0, p = b + 16; ok && i < (int)count; i++, p += 112) {
        wr2_object *o = &r[i].o;
        memcpy(o->name, p, 31), o->kind = s16(p + 32), r[i].own = s16(p + 34);
        for (k = 0; k < 3; k++) o->pos[k] = f32(p + 36 + 4 * k), ok &= fine(o->pos[k], 1e6f);
        for (k = 0; k < 9; k++) o->m[k] = f32(p + 48 + 4 * k), ok &= fine(o->m[k], 1.01f);
        o->angle = f32(p + 84), o->shade = u16(p + 92), r[i].layouts = u16(p + 96), o->size = f32(p + 100);
        if (!(o->size > 1e-4f)) o->size = 1;            /* as the original does */
        ok &= o->kind >= 0 && o->kind < s->nkinds && fine(o->angle, 100) && o->size < 100;
    }
    free(b);
    if (!ok) { free(r); return NULL; }
    *n = (int)count;
    return r;
}

wr2_mover *wr2_load_movers(const wr2_scenery *s, int weather, int *n)
{
    char path[600]; uint8_t *b; const uint8_t *p, *points; wr2_mover *r = NULL; int size, i, j, k, ok, first; unsigned count = 0, total = 0;
    *n = 0;
    snprintf(path, sizeof path, "%s/V%d/%s.sni", s->folder, weather, s->name);
    if (!(b = wr2_load_file(path, &size))) return NULL;
    /* head: movers, points of all of them, 8 bytes unused; 48 bytes a mover; 20 bytes a point */
    if (size >= 16) count = u32(b), total = u32(b + 4);
    ok = size >= 16 && count > 0 && count <= 1000 && total <= 100000 && size == 16 + 48 * (int)count + 20 * (int)total && (r = calloc(count, sizeof *r));
    for (i = 0, p = b + 16, points = ok ? p + 48 * count : NULL; ok && i < (int)count; i++, p += 48) {
        wr2_mover *m = &r[i];
        m->npoints = u16(p), m->kind = u16(p + 2), first = u16(p + 4), m->how = u16(p + 6);
        memcpy(m->sound, p + 8, 31);
        if (strpbrk(m->sound, "/\\:.\"%")) m->sound[0] = 0;            /* it becomes a file name */
        m->loud = u16(p + 40) * .01f, m->pitch = u16(p + 42) * .01f, m->radius = u16(p + 44) * 4.f;
        ok = m->npoints > 0 && first + m->npoints <= (int)total && m->kind < s->nkinds && m->how <= WR2_HOVERS && (m->point = malloc((size_t)m->npoints * sizeof *m->point));
        if (ok) memcpy(m->model, s->kind[m->kind], 31);
        for (j = 0; ok && j < m->npoints; j++) {
            const uint8_t *q = points + 20 * (size_t)(first + j); wr2_path_point *o = &m->point[j];
            for (k = 0; k < 3; k++) o->pos[k] = f32(q + 4 * k), ok &= fine(o->pos[k], 1e6f);
            o->speed = f32(q + 12), o->turn = f32(q + 16), ok &= o->speed >= 0 && o->speed < 1e4f && fine(o->turn, 1e4f);
        }
    }
    free(b);
    if (!ok) { wr2_free_movers(r, r ? (int)count : 0); return NULL; }
    *n = (int)count;
    return r;
}
void wr2_free_movers(wr2_mover *m, int n) { int i; for (i = 0; i < n; i++) free(m[i].point); free(m); }

/* A cubic through the points i and i+1; the tangent at each points from its neighbour before to the one after and is
 * 1.1707 times as long as this piece. */
void wr2_mover_at(const wr2_mover *m, float t, float pos[3], float *speed, float *turn)
{
    const int n = m->npoints; const wr2_path_point *a, *b, *c, *d; int i, k; float u, v[3], w[3], piece = 0, lv = 0, lw = 0;
    t = fmodf(t, (float)n); if (!(t >= 0)) t = t < 0 ? t + n : 0;
    i = (int)t % n, u = t - (int)t;
    a = &m->point[(i + n - 1) % n], b = &m->point[i], c = &m->point[(i + 1) % n], d = &m->point[(i + 2) % n];
    for (k = 0; k < 3; k++) v[k] = c->pos[k] - a->pos[k], w[k] = d->pos[k] - b->pos[k], lv += v[k] * v[k], lw += w[k] * w[k], piece += (c->pos[k] - b->pos[k]) * (c->pos[k] - b->pos[k]);
    piece = sqrtf(piece) * 1.170686f, lv = lv > 0 ? piece / sqrtf(lv) : 0, lw = lw > 0 ? piece / sqrtf(lw) : 0;
    for (k = 0; k < 3; k++) {
        const float m1 = v[k] * lv, m2 = w[k] * lw, q = 2 * (b->pos[k] - c->pos[k]) + m1 + m2, r = 3 * (c->pos[k] - b->pos[k]) - 2 * m1 - m2;
        pos[k] = ((q * u + r) * u + m1) * u + b->pos[k];
    }
    if (speed) *speed = b->speed + (c->speed - b->speed) * u;
    if (turn) *turn = b->turn + (c->turn - b->turn) * u;
}
