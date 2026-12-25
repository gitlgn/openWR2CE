/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see ground.h. Triangles and objects are listed in cells of 6.4 m, seen from above. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "loose.h"
#ifndef _WIN32
#include <strings.h>
#define _strnicmp strncasecmp
#endif
#define CELL 64.f

typedef struct { int first, count; } span;
typedef struct { float least /* objects smaller than this let one through */; float (*pos)[3]; int ntri; float lo[3], hi[3]; } solid;        /* 3 corners a triangle; of one kind of object */
struct ground {
    const wr2_scenery *s; int w, h, *tri, *thing; float x0, z0;
    span *at, *at_thing;                                 /* of each cell, into tri and thing */
    uint8_t *flags;                                      /* of each triangle: 128 = solid */
    uint8_t *gone;                                       /* a bit per object: felled, nothing meets it */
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
    if (o->kind < 0 || o->kind >= g->s->nkinds || !(b = &g->solid[o->kind])->ntri || !(fabsf(o->size) > 1e-3f) || fabsf(o->size) <= b->least) return;
    for (k = 0; k < 3; k++) { float a = fmaxf(fabsf(b->lo[k]), fabsf(b->hi[k])); r += a * a; }
    r = sqrtf(r) * fabsf(o->size);
    for (k = 0; k < 2; k++) lo[k] = o->pos[2 * k] - r, hi[k] = o->pos[2 * k] + r;
}

/* The solid part of a kind of object, as in the original: of a tree the coarsest of the three trunks in its file (branches included), of anything
 * else all but what one can see through. The game leaves out models of more than 120 triangles; here they are solid: a few boats, a DC-3, scaffolds.
 * The kind's first number says how it moves (3 and 5 turn to the eye, 16 tree), the second what happens when a car hits it: 0 stands fast, the others are in loose.c. */
static void make_solid(const wr2_scenery *s, int kind, solid *b)
{
    wr2_mesh m; int i, k, n = 0, pass, move = s->prop[kind][0];
    if (s->game == 2 && move == 3) {                     /* a plant: solid from 5 m on, see n2track.c */
        float far_ = 0;
        if (!(b->pos = malloc(96 * 12))) return;
        n = world_trunk(s, kind, b->pos, 96, &far_), b->least = far_ > 0 ? 50 / far_ : 0;
        for (i = 0; i < n; i++) for (k = 0; k < 3; k++) { float v = b->pos[i][k]; if (!i || v < b->lo[k]) b->lo[k] = v; if (!i || v > b->hi[k]) b->hi[k] = v; }
        b->ntri = n / 3;
        return;
    }
    if (move == 3 || move == 5 || loose_kind(s, kind) || !world_object(s, kind, &m)) return;
    for (pass = 0; pass < 2 && (!pass || b->pos); pass++) {
        for (n = 0, i = 0; i < m.nparts; i++) if (!m.part[i].leaves && (!m.part[i].cut || s->game == 2 /* fences */) && (move == 16 ? m.part[i].lod == 2 : m.part[i].lod <= 0)) for (k = 0; k < m.part[i].count / 3 * 3; k++, n++) if (pass) memcpy(b->pos[n], m.vert[m.index[m.part[i].first + k]].pos, 12);
        if (!pass) b->pos = malloc(((size_t)n + 1) * 12);
    }
    if (!b->pos) n = 0;
    for (i = 0; i < n; i++) for (k = 0; k < 3; k++) { float v = b->pos[i][k]; if (!i || v < b->lo[k]) b->lo[k] = v; if (!i || v > b->hi[k]) b->hi[k] = v; }
    b->ntri = n / 3, free(m.vert), free(m.index), free(m.part);
}

ground *ground_make(const wr2_scenery *s)
{
    ground *g = calloc(1, sizeof *g); int i, k; float hi[2] = {0, 0}; char *used;
    if (!g) return NULL;
    g->s = s, g->flags = calloc((size_t)s->npolys + 1, 1), g->mat = calloc((size_t)s->npolys + 1, sizeof *g->mat), g->tex = calloc((size_t)s->ntex + 1, sizeof *g->tex), g->solid = calloc((size_t)s->nkinds + 1, sizeof *g->solid), g->gone = calloc((size_t)s->nobjs / 8 + 1, 1), used = calloc((size_t)s->nkinds + 1, 1);
    if (!g->flags || !g->mat || !g->tex || !g->solid || !g->gone || !used || !s->nverts) { free(used), ground_free(g); return NULL; }
    for (i = 0; i < s->nverts; i++) for (k = 0; k < 2; k++) { float v = s->vert[i].pos[2 * k], *lo = k ? &g->z0 : &g->x0; if (!i || v < *lo) *lo = v; if (!i || v > hi[k]) hi[k] = v; }
    g->w = cell(hi[0] - g->x0) + 1, g->h = cell(hi[1] - g->z0) + 1;
    if (g->w < 1 || g->h < 1 || g->w > 8192 || g->h > 8192) { free(used), ground_free(g); return NULL; }
    for (i = 0; i < s->ntex; i++) g->tex[i] = kind_of(s->tex[i]);
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i]; int mode = s->mat[p->mat].mode & 0xf0;
        if (mode == 224 || mode == 240) continue;        /* water: the car drives on the bottom */
        k = s->mat[p->mat].tex[0];
        if (k < 256 && s->surface_of[k] < s->nsurfaces && s->surface[s->surface_of[k]].air) continue;
        for (k = p->poly; k < p->poly + p->npoly; k++) g->flags[k] = 128, g->mat[k] = p->mat;
    }
    for (i = 0; i < s->nobjs; i++) if (s->obj[i].kind >= 0 && s->obj[i].kind < s->nkinds && !used[s->obj[i].kind]) used[s->obj[i].kind] = 1, make_solid(s, s->obj[i].kind, &g->solid[s->obj[i].kind]);
    free(used);
    if (!lists(g, s->npolys, box_of_triangle, &g->at, &g->tri) || !lists(g, s->nobjs, box_of_object, &g->at_thing, &g->thing)) { ground_free(g); return NULL; }
    return g;
}
const wr2_scenery *ground_scenery(const ground *g) { return g->s; }
int ground_mat(const ground *g, int tri) { return g->mat[tri]; }
void ground_drop(ground *g, int object)
{
    if (object < 0) memset(g->gone, 0, (size_t)g->s->nobjs / 8 + 1);
    else if (object < g->s->nobjs) g->gone[object / 8] |= (uint8_t)(1 << object % 8);
}
static int gone(const ground *g, int object) { return g->gone[object / 8] >> object % 8 & 1; }
void ground_free(ground *g)
{
    int i;
    if (!g) return;
    if (g->solid) for (i = 0; i < g->s->nkinds; i++) free(g->solid[i].pos);
    free(g->flags), free(g->gone), free(g->mat), free(g->tex), free(g->solid), free(g->at), free(g->tri), free(g->at_thing), free(g->thing), free(g);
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
static int material_at(const ground *g, int tri, float u, float v, int *surface, int *tex)
{
    const wr2_material *m = &g->s->mat[g->mat[tri]]; const uint32_t *x = g->s->index + 3 * (size_t)tri; int mode = m->mode & 0xf0, layer = 0, i, kind; float w[2];
    *surface = *tex = -1;
    if (mode == 208) return GROUND_THING;
    for (i = 0; i < 2; i++) { const wr2_vertex *a = &g->s->vert[x[0]], *b = &g->s->vert[x[1]], *c = &g->s->vert[x[2]]; int q = i ? 0 : 2; w[i] = (a->blend[q] * (1 - u - v) + b->blend[q] * u + c->blend[q] * v) / 255.f; }
    if (mode == 0 && w[0] > .5f) layer = 1;
    if ((mode == 0 || mode == 16) && w[1] > .5f) layer = 2;
    if (m->tex[layer] < 256 && g->s->surface_of[m->tex[layer]] < g->s->nsurfaces) *surface = g->s->surface_of[m->tex[layer]];
    *tex = m->tex[layer], kind = m->tex[layer] < g->s->ntex ? g->tex[m->tex[layer]] : -1;
    return kind >= 0 ? kind : mode == 0 ? GROUND_GRASS : GROUND_ROAD;
}
static int found(const ground *g, const float *d, float t, const float *best, int tri, int thing, float bu, float bv, ground_hit *h)
{
    float l; int k;
    if (tri < 0 && thing < 0) return 0;
    l = sqrtf(best[0] * best[0] + best[1] * best[1] + best[2] * best[2]);
    if (!(l > 0)) return 0;
    if (best[0] * d[0] + best[1] * d[1] + best[2] * d[2] > 0) l = -l;
    for (h->t = t, k = 0; k < 3; k++) h->normal[k] = best[k] / l;
    h->object = thing, h->mat = tri >= 0 ? g->mat[tri] : -1, h->surface = h->tex = -1;
    h->kind = tri >= 0 ? material_at(g, tri, bu, bv, &h->surface, &h->tex) : GROUND_THING;
    return 1;
}
int ground_ray(const ground *g, const float a[3], const float b[3], ground_hit *h)
{
    float d[3], t = 1, n[3], best[3] = {0, 1, 0}, u, v, bu = 0, bv = 0; int k, i, x, z, x0, x1, z0, z1, tri = -1, thing = -1;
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
            if (gone(g, g->thing[i])) continue;
            for (r = 0; r < 3; r++) for (la[r] = ld[r] = 0, k = 0; k < 3; k++) q = o->m[3 * r + k] / o->size, la[r] += (a[k] - o->pos[k]) * q, ld[r] += d[k] * q;
            for (r = 0; r < 3; r++) out |= fmaxf(la[r], la[r] + ld[r]) < s->lo[r] || fminf(la[r], la[r] + ld[r]) > s->hi[r];
            if (out) continue;
            for (r = 0; r < s->ntri; r++) if (meets(la, ld, s->pos[3 * r], s->pos[3 * r + 1], s->pos[3 * r + 2], &t, n, &u, &v)) for (thing = g->thing[i], tri = -1, k = 0; k < 3; k++) best[k] = o->m[k] * n[0] + o->m[3 + k] * n[1] + o->m[6 + k] * n[2];
        }
    }
    return found(g, d, t, best, tri, thing, bu, bv, h);
}

static int apart(const float (*p)[3], const float *lo, const float *hi)
{
    int k;
    for (k = 0; k < 3; k++) if ((p[0][k] < lo[k] && p[1][k] < lo[k] && p[2][k] < lo[k]) || (p[0][k] > hi[k] && p[1][k] > hi[k] && p[2][k] > hi[k])) return 1;
    return 0;
}
int ground_near(const ground *g, const float lo[3], const float hi[3], ground_piece *q, int most)
{
    int n = 0, x, z, x0, x1, z0, z1, i, k, c, r;
    for (k = 0; k < 3; k++) if (!(fabsf(lo[k]) < 1e6f) || !(fabsf(hi[k]) < 1e6f)) return 0;
    x0 = inside(cell(lo[0] - g->x0), g->w), x1 = inside(cell(hi[0] - g->x0), g->w), z0 = inside(cell(lo[2] - g->z0), g->h), z1 = inside(cell(hi[2] - g->z0), g->h);
    for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
        const span *s = &g->at[z * g->w + x]; float p[3][3], from[2], to[2];
        for (i = s->first; i < s->first + s->count; i++) {
            const uint32_t *v = g->s->index + 3 * (size_t)g->tri[i];
            for (c = 0; c < 3; c++) memcpy(p[c], g->s->vert[v[c]].pos, 12);
            if (apart((const float (*)[3])p, lo, hi)) continue;
            box_of_triangle(g, g->tri[i], from, to);     /* listed in several cells: only in the first one here */
            if (x != x0 && inside(cell(from[0] - g->x0), g->w) < x) continue;
            if (z != z0 && inside(cell(from[1] - g->z0), g->h) < z) continue;
            if (n >= most) return -1;
            memcpy(q[n].p, p, sizeof p), q[n].tri = g->tri[i], q[n++].thing = -1;
        }
        s = &g->at_thing[z * g->w + x];
        for (i = s->first; i < s->first + s->count; i++) {
            const wr2_object *o = &g->s->obj[g->thing[i]]; const solid *b = &g->solid[o->kind]; float l[3], h[3];
            if (gone(g, g->thing[i])) continue;
            box_of_object(g, g->thing[i], from, to);
            if (x != x0 && inside(cell(from[0] - g->x0), g->w) < x) continue;
            if (z != z0 && inside(cell(from[1] - g->z0), g->h) < z) continue;
            for (r = 0; r < 3; r++) {                    /* the box as the object sees it */
                float mid = 0, wide = 0;
                for (k = 0; k < 3; k++) mid += ((lo[k] + hi[k]) / 2 - o->pos[k]) * o->m[3 * r + k] / o->size, wide += fabsf((hi[k] - lo[k]) / 2 * o->m[3 * r + k] / o->size);
                l[r] = mid - wide, h[r] = mid + wide;
            }
            if (l[0] > b->hi[0] || l[1] > b->hi[1] || l[2] > b->hi[2] || h[0] < b->lo[0] || h[1] < b->lo[1] || h[2] < b->lo[2]) continue;
            for (r = 0; r < b->ntri; r++) {
                if (apart((const float (*)[3])&b->pos[3 * r], l, h)) continue;
                if (n >= most) return -1;
                for (c = 0; c < 3; c++) for (k = 0; k < 3; k++) q[n].p[c][k] = o->pos[k] + (o->m[k] * b->pos[3 * r + c][0] + o->m[3 + k] * b->pos[3 * r + c][1] + o->m[6 + k] * b->pos[3 * r + c][2]) * o->size;
                q[n].tri = -1, q[n++].thing = g->thing[i];
            }
        }
    }
    return n;
}
int ground_ray_near(const ground *g, const ground_piece *q, int n, const float a[3], const float b[3], ground_hit *h)
{
    float d[3], t = 1, m[3], best[3] = {0, 1, 0}, u, v, bu = 0, bv = 0; int k, i, tri = -1, thing = -1;
    for (k = 0; k < 3; k++) d[k] = b[k] - a[k];
    for (i = 0; i < n; i++) if (meets(a, d, q[i].p[0], q[i].p[1], q[i].p[2], &t, m, &u, &v)) tri = q[i].tri, thing = q[i].thing, memcpy(best, m, 12), bu = u, bv = v;
    return found(g, d, t, best, tri, thing, bu, bv, h);
}
