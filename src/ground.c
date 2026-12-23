/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see ground.h. Triangles and objects are listed in cells of 6.4 m, seen from above. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ground.h"
#ifndef _WIN32
#include <strings.h>
#define _strnicmp strncasecmp
#endif
#define CELL 64.f

typedef struct { int first, count; } span;
typedef struct { float (*pos)[3]; int ntri; float lo[3], hi[3]; } solid;        /* 3 corners a triangle; of one kind of object */
struct ground {
    const wr2_scenery *s; int w, h, *tri, *thing; float x0, z0;
    span *at, *at_thing;                                 /* of each cell, into tri and thing */
    uint8_t *flags;                                      /* of each triangle: 128 = solid */
    int *mat, *tex;                                      /* material of each triangle, GROUND_ of each texture */
    solid *solid;                                        /* of each kind of object */
};

/* what a texture stands for, by its name; the names are German */
static int kind_of(const char *name)
{
    static const struct { const char *part; int kind; } word[] = {
        {"asph", GROUND_ROAD}, {"beton", GROUND_ROAD}, {"concr", GROUND_ROAD}, {"platten", GROUND_ROAD}, {"steig", GROUND_ROAD}, {"curb", GROUND_ROAD}, {"bruecke", GROUND_ROAD},
        {"flugdeck", GROUND_ROAD}, {"strs", GROUND_ROAD}, {"start", GROUND_ROAD}, {"tun", GROUND_ROAD},
        {"sand", GROUND_SAND}, {"kies", GROUND_SAND},
        {"gras", GROUND_GRASS}, {"acker", GROUND_GRASS}, {"feld", GROUND_GRASS}, {"gerst", GROUND_GRASS}, {"korn", GROUND_GRASS}, {"stroh", GROUND_GRASS}, {"wald", GROUND_GRASS}, {"2g", GROUND_GRASS}, {"3g", GROUND_GRASS},
        {"erde", GROUND_DIRT}, {"bod", GROUND_DIRT}, {"schmu", GROUND_DIRT}, {"fels", GROUND_DIRT}, {"stein", GROUND_DIRT}, {"rel", GROUND_DIRT}, {"rand", GROUND_DIRT}, {"fuji", GROUND_DIRT}};
    size_t i, k;
    for (i = 0; i < sizeof word / sizeof *word; i++) for (k = 0; k < 32 && name[k]; k++) if (!_strnicmp(name + k, word[i].part, strlen(word[i].part))) return word[i].kind;
    return -1;
}

static int cell(float v) { return (int)floorf(v / CELL); }
static int inside(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }
/* lists in two rounds: count, then fill */
static int lists(ground *g, int n, void (*box)(const ground *, int, float *, float *), span **at, int **list)
{
    int i, x, z, round, total = 0; span *c = calloc((size_t)g->w * g->h, sizeof *c); int *l = NULL;
    if (!c) return 0;
    for (round = 0; round < 2; round++) {
        for (i = 0; i < n; i++) {
            float lo[2], hi[2]; int x1, z1;
            box(g, i, lo, hi);
            if (!(lo[0] <= hi[0]) || !(lo[1] <= hi[1])) continue;
            x1 = inside(cell(hi[0] - g->x0), g->w), z1 = inside(cell(hi[1] - g->z0), g->h);
            for (z = inside(cell(lo[1] - g->z0), g->h); z <= z1; z++) for (x = inside(cell(lo[0] - g->x0), g->w); x <= x1; x++) {
                span *q = &c[z * g->w + x];
                if (round) l[q->first + q->count] = i;
                q->count++;
            }
        }
        if (round) break;
        for (i = 0; i < g->w * g->h; i++) c[i].first = total, total += c[i].count, c[i].count = 0;
        if (!(l = malloc(((size_t)total + 1) * sizeof *l))) { free(c); return 0; }
    }
    *at = c, *list = l;
    return 1;
}
static void box_of_triangle(const ground *g, int i, float *lo, float *hi)
{
    const uint32_t *x = g->s->index + 3 * (size_t)i; int c, k;
    lo[0] = lo[1] = 1, hi[0] = hi[1] = 0;
    if (!(g->flags[i] & 128)) return;
    for (c = 0; c < 3; c++) for (k = 0; k < 2; k++) { float v = g->s->vert[x[c]].pos[2 * k]; if (!c || v < lo[k]) lo[k] = v; if (!c || v > hi[k]) hi[k] = v; }
}
static void box_of_object(const ground *g, int i, float *lo, float *hi)
{
    const wr2_object *o = &g->s->obj[i]; const solid *b; float r = 0; int k;
    lo[0] = lo[1] = 1, hi[0] = hi[1] = 0;
    if (o->kind < 0 || o->kind >= g->s->nkinds || !(b = &g->solid[o->kind])->ntri || !(fabsf(o->size) > 1e-3f)) return;
    for (k = 0; k < 3; k++) { float a = fmaxf(fabsf(b->lo[k]), fabsf(b->hi[k])); r += a * a; }
    r = sqrtf(r) * fabsf(o->size);
    for (k = 0; k < 2; k++) lo[k] = o->pos[2 * k] - r, hi[k] = o->pos[2 * k] + r;
}

/* The solid part of a kind of object. Its first number says how it moves (3 turns to the eye, 6 palm, 16 tree), the second what happens
 * when a car hits it: 4 flies away (signs, boxes),
 * 2 are warning beacons of plastic, 3 can be pushed (containers, bins, parked cars), 0 stands fast. The light ones do not stop a car. */
static void make_solid(const wr2_scenery *s, int kind, solid *b)
{
    wr2_mesh m; int i, k, c, n = 0, move = s->prop[kind][0], tree = move == 6 || move == 16;
    if (move == 3 || move == 5 || s->prop[kind][1] == 4 || s->prop[kind][1] == 2 || !wr2_load_object(s, kind, &m)) return;
    if (tree) {                                          /* a post as thick as the foot of the trunk; what has many corners down there is a bush */
        float r = 0, mid[2] = {0, 0}; int count = 0, round;
        for (round = 0; round < 2; round++) {
            for (i = 0; i < m.nparts; i++) if (!m.part[i].leaves && !m.part[i].cut && m.part[i].lod <= 0) for (k = m.part[i].first; k < m.part[i].first + m.part[i].count; k++) {
                const float *p = m.vert[m.index[k]].pos;
                if (fabsf(p[1]) >= 3) continue;
                if (round) r += hypotf(p[0] - mid[0], p[2] - mid[1]) / count; else mid[0] += p[0], mid[1] += p[2], count++;
            }
            if (!round && count) mid[0] /= count, mid[1] /= count;
        }
        if (count > 80) r = 0;
        if (r > .3f && (b->pos = malloc(24 * 12))) {     /* thinner ones are bushes */
            r *= .8f;                                    /* a square instead of the circle */
            for (i = 0; i < 4; i++) for (c = 0; c < 6; c++) {
                static const int turn[6] = {0, 1, 1, 0, 1, 0}, up[6] = {0, 0, 1, 0, 1, 1}; float *p = b->pos[n++]; int q = (i + turn[c]) & 3;
                p[0] = mid[0] + (q == 1 || q == 2 ? r : -r), p[1] = up[c] ? 60.f : -20.f, p[2] = mid[1] + (q >= 2 ? r : -r);
            }
        }
    } else {
        for (i = 0; i < m.nparts; i++) if (!m.part[i].leaves && m.part[i].lod <= 0) n += m.part[i].count / 3 * 3;
        b->pos = malloc(((size_t)n + 1) * 12), n = 0;
        for (i = 0; b->pos && i < m.nparts; i++) if (!m.part[i].leaves && m.part[i].lod <= 0) for (k = 0; k < m.part[i].count / 3 * 3; k++) memcpy(b->pos[n++], m.vert[m.index[m.part[i].first + k]].pos, 12);
    }
    for (i = 0; i < n; i++) for (k = 0; k < 3; k++) { float v = b->pos[i][k]; if (!i || v < b->lo[k]) b->lo[k] = v; if (!i || v > b->hi[k]) b->hi[k] = v; }
    b->ntri = n / 3, free(m.vert), free(m.index), free(m.part);
}

ground *ground_make(const wr2_scenery *s)
{
    ground *g = calloc(1, sizeof *g); int i, k; float hi[2] = {0, 0}; char *used;
    if (!g) return NULL;
    g->s = s, g->flags = calloc((size_t)s->npolys + 1, 1), g->mat = calloc((size_t)s->npolys + 1, sizeof *g->mat), g->tex = calloc((size_t)s->ntex + 1, sizeof *g->tex), g->solid = calloc((size_t)s->nkinds + 1, sizeof *g->solid), used = calloc((size_t)s->nkinds + 1, 1);
    if (!g->flags || !g->mat || !g->tex || !g->solid || !used || !s->nverts) { free(used), ground_free(g); return NULL; }
    for (i = 0; i < s->nverts; i++) for (k = 0; k < 2; k++) { float v = s->vert[i].pos[2 * k], *lo = k ? &g->z0 : &g->x0; if (!i || v < *lo) *lo = v; if (!i || v > hi[k]) hi[k] = v; }
    g->w = cell(hi[0] - g->x0) + 1, g->h = cell(hi[1] - g->z0) + 1;
    if (g->w < 1 || g->h < 1 || g->w > 8192 || g->h > 8192) { free(used), ground_free(g); return NULL; }
    for (i = 0; i < s->ntex; i++) g->tex[i] = kind_of(s->tex[i]);
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i]; int mode = s->mat[p->mat].mode & 0xf0;
        if (mode == 224 || mode == 240) continue;        /* water: the car drives on the bottom */
        for (k = p->poly; k < p->poly + p->npoly; k++) g->flags[k] = 128, g->mat[k] = p->mat;
    }
    for (i = 0; i < s->nobjs; i++) if (s->obj[i].kind >= 0 && s->obj[i].kind < s->nkinds && !used[s->obj[i].kind]) used[s->obj[i].kind] = 1, make_solid(s, s->obj[i].kind, &g->solid[s->obj[i].kind]);
    free(used);
    if (!lists(g, s->npolys, box_of_triangle, &g->at, &g->tri) || !lists(g, s->nobjs, box_of_object, &g->at_thing, &g->thing)) { ground_free(g); return NULL; }
    return g;
}
void ground_free(ground *g)
{
    int i;
    if (!g) return;
    if (g->solid) for (i = 0; i < g->s->nkinds; i++) free(g->solid[i].pos);
    free(g->flags), free(g->mat), free(g->tex), free(g->solid), free(g->at), free(g->tri), free(g->at_thing), free(g->thing), free(g);
}

/* a + t d meets the triangle before *t: new *t, n (not of length 1), u and v of corners q and r */
static int meets(const float *a, const float *d, const float *p, const float *q, const float *r, float *t, float *n, float *u, float *v)
{
    float e[3], f[3], c[3], w[3], det, at, uu, vv; int k;
    for (k = 0; k < 3; k++) e[k] = q[k] - p[k], f[k] = r[k] - p[k], w[k] = a[k] - p[k];
    n[0] = e[1] * f[2] - e[2] * f[1], n[1] = e[2] * f[0] - e[0] * f[2], n[2] = e[0] * f[1] - e[1] * f[0];
    det = -(d[0] * n[0] + d[1] * n[1] + d[2] * n[2]);
    if (fabsf(det) < 1e-9f) return 0;
    at = (w[0] * n[0] + w[1] * n[1] + w[2] * n[2]) / det;
    if (!(at >= 0 && at < *t)) return 0;
    c[0] = w[1] * d[2] - w[2] * d[1], c[1] = w[2] * d[0] - w[0] * d[2], c[2] = w[0] * d[1] - w[1] * d[0];
    uu = (f[0] * c[0] + f[1] * c[1] + f[2] * c[2]) / det, vv = -(e[0] * c[0] + e[1] * c[1] + e[2] * c[2]) / det;
    if (uu < -1e-4f || vv < -1e-4f || uu + vv > 1.0002f) return 0;
    *t = at, *u = uu, *v = vv;
    return 1;
}
static int material_at(const ground *g, int tri, float u, float v)
{
    const wr2_material *m = &g->s->mat[g->mat[tri]]; const uint32_t *x = g->s->index + 3 * (size_t)tri; int mode = m->mode & 0xf0, layer = 0, i, kind; float w[2];
    if (mode == 208) return GROUND_THING;
    for (i = 0; i < 2; i++) { const wr2_vertex *a = &g->s->vert[x[0]], *b = &g->s->vert[x[1]], *c = &g->s->vert[x[2]]; int q = i ? 0 : 2; w[i] = (a->blend[q] * (1 - u - v) + b->blend[q] * u + c->blend[q] * v) / 255.f; }
    if (mode == 0 && w[0] > .5f) layer = 1;
    if ((mode == 0 || mode == 16) && w[1] > .5f) layer = 2;
    kind = m->tex[layer] < g->s->ntex ? g->tex[m->tex[layer]] : -1;
    return kind >= 0 ? kind : mode == 0 ? GROUND_GRASS : GROUND_ROAD;
}
int ground_ray(const ground *g, const float a[3], const float b[3], ground_hit *h)
{
    float d[3], t = 1, n[3], best[3] = {0, 1, 0}, u, v, bu = 0, bv = 0, l; int k, i, x, z, x0, x1, z0, z1, tri = -1, thing = -1;
    for (k = 0; k < 3; k++) { d[k] = b[k] - a[k]; if (!(fabsf(a[k]) < 1e6f) || !(fabsf(b[k]) < 1e6f)) return 0; }
    x0 = inside(cell(fminf(a[0], b[0]) - g->x0), g->w), x1 = inside(cell(fmaxf(a[0], b[0]) - g->x0), g->w), z0 = inside(cell(fminf(a[2], b[2]) - g->z0), g->h), z1 = inside(cell(fmaxf(a[2], b[2]) - g->z0), g->h);
    for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
        const span *c = &g->at[z * g->w + x];
        for (i = c->first; i < c->first + c->count; i++) {
            const uint32_t *p = g->s->index + 3 * (size_t)g->tri[i]; const wr2_vertex *w = g->s->vert;
            if (meets(a, d, w[p[0]].pos, w[p[1]].pos, w[p[2]].pos, &t, n, &u, &v)) tri = g->tri[i], thing = -1, memcpy(best, n, 12), bu = u, bv = v;
        }
        c = &g->at_thing[z * g->w + x];
        for (i = c->first; i < c->first + c->count; i++) {
            const wr2_object *o = &g->s->obj[g->thing[i]]; const solid *s = &g->solid[o->kind]; float la[3], ld[3], q; int r, out = 0;
            for (r = 0; r < 3; r++) for (la[r] = ld[r] = 0, k = 0; k < 3; k++) q = o->m[3 * r + k] / o->size, la[r] += (a[k] - o->pos[k]) * q, ld[r] += d[k] * q;
            for (r = 0; r < 3; r++) out |= fmaxf(la[r], la[r] + ld[r]) < s->lo[r] || fminf(la[r], la[r] + ld[r]) > s->hi[r];
            if (out) continue;
            for (r = 0; r < s->ntri; r++) if (meets(la, ld, s->pos[3 * r], s->pos[3 * r + 1], s->pos[3 * r + 2], &t, n, &u, &v)) for (thing = g->thing[i], tri = -1, k = 0; k < 3; k++) best[k] = o->m[k] * n[0] + o->m[3 + k] * n[1] + o->m[6 + k] * n[2];
        }
    }
    if (tri < 0 && thing < 0) return 0;
    l = sqrtf(best[0] * best[0] + best[1] * best[1] + best[2] * best[2]);
    if (!(l > 0)) return 0;
    if (best[0] * d[0] + best[1] * d[1] + best[2] * d[2] > 0) l = -l;
    for (h->t = t, k = 0; k < 3; k++) h->normal[k] = best[k] / l;
    h->object = thing, h->mat = tri >= 0 ? g->mat[tri] : -1;
    h->kind = tri >= 0 ? material_at(g, tri, bu, bv) : GROUND_THING;
    return 1;
}
