/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2sea.h */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "n2sea.h"

/* how high the sea stands, dm: under the lowest road of Corsica or at the foot of its viaducts; at Hawaii where its painted strip of water lies */
static const struct { const char *track; float level; } g_coast[] = {{"Korse1", -160}, {"Korse2", -247}, {"Korse3", -132}, {"Hawaii1", -70}, {"Hawaii2", -68}, {"Hawaii3", -1118}};
#define FAR_ 60000.f                                     /* so far it goes on beyond the land */
#define CELL 10.f                                        /* the map of where land is, dm */
#define WIDE 80.f                                        /* a piece of water */
typedef struct { float a[3], b[3], out[2]; int sand; } rim;
typedef struct { const float *a, *b, *c; int mat, turned; } side;
typedef struct { float at[3], out[2], along; int next, seen; } knot;

static int same(const char *a, const char *b) { for (; *a && *b; a++, b++) if ((*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) != (*b >= 'A' && *b <= 'Z' ? *b + 32 : *b)) return 0; return *a == *b; }
static int starts(const char *a, const char *b) { for (; *b; a++, b++) if ((*a >= 'a' && *a <= 'z' ? *a - 32 : *a) != *b) return 0; return 1; }
static int built(const char *tex)                        /* houses and the like, bridges and tunnels: nothing grows down from those */
{
    static const char *const no[] = {"DACH", "HAUS", "FENSTER", "BALKON", "MOBEL", "BRUECKE", "TURM", "TZAUN", "KIRCHE", "TANK", "ZUSCH", "WBANDE", "LEINKRAM"}; int i;
    for (i = 0; i < (int)(sizeof no / sizeof *no); i++) if (starts(tex, no[i])) return 1;
    return 0;
}
static int by_place(const void *a, const void *b) { const side *p = a, *q = b; const int w = memcmp(p->a, q->a, 12); return w ? w : memcmp(p->b, q->b, 12); }
static float rough(float x, float z, int n) { const float v = sinf(x * .173f + z * .311f + n * 2.13f) * 43.7f; return (v - floorf(v)) * 2 - 1; }

typedef struct { float x, z, cell; int w, h; uint8_t *land; } map_;
static int land(const map_ *m, float x, float z) { const int i = (int)floorf((x - m->x) / m->cell), j = (int)floorf((z - m->z) / m->cell); return i >= 0 && j >= 0 && i < m->w && j < m->h && m->land[(size_t)j * m->w + i]; }
static void fill(map_ *m, const float *a, const float *b, const float *c)
{
    const float ax = (a[0] - m->x) / CELL, az = (a[2] - m->z) / CELL, bx = (b[0] - m->x) / CELL, bz = (b[2] - m->z) / CELL, cx = (c[0] - m->x) / CELL, cz = (c[2] - m->z) / CELL, det = (bx - ax) * (cz - az) - (cx - ax) * (bz - az);
    int i, j; const int x0 = (int)fminf(ax, fminf(bx, cx)), x1 = (int)fmaxf(ax, fmaxf(bx, cx)), z0 = (int)fminf(az, fminf(bz, cz)), z1 = (int)fmaxf(az, fmaxf(bz, cz));
    if (fabsf(det) < 1e-6f) return;
    for (j = z0 < 0 ? 0 : z0; j <= z1 && j < m->h; j++) for (i = x0 < 0 ? 0 : x0; i <= x1 && i < m->w; i++) {
        const float x = i + .5f - ax, z = j + .5f - az, u = (x * (cz - az) - (cx - ax) * z) / det, v = ((bx - ax) * z - x * (bz - az)) / det;
        if (u >= 0 && v >= 0 && u + v <= 1) m->land[(size_t)j * m->w + i] = 1;
    }
}
/* how high the road is above each place, the lowest and the highest one there */
typedef struct { const map_ *m; float (*y)[2]; } paved;
static void pave(paved *r, const float *a, const float *b, const float *c)
{
    const map_ *m = r->m; const float bx = b[0] - a[0], bz = b[2] - a[2], cx = c[0] - a[0], cz = c[2] - a[2], det = bx * cz - cx * bz; int i, j;
    const int x0 = (int)((fminf(a[0], fminf(b[0], c[0])) - m->x) / CELL), x1 = (int)((fmaxf(a[0], fmaxf(b[0], c[0])) - m->x) / CELL), z0 = (int)((fminf(a[2], fminf(b[2], c[2])) - m->z) / CELL), z1 = (int)((fmaxf(a[2], fmaxf(b[2], c[2])) - m->z) / CELL);
    if (fabsf(det) < 1e-3f) return;
    for (j = z0 < 0 ? 0 : z0; j <= z1 && j < m->h; j++) for (i = x0 < 0 ? 0 : x0; i <= x1 && i < m->w; i++) {
        const float x = m->x + (i + .5f) * CELL - a[0], z = m->z + (j + .5f) * CELL - a[2], u = (x * cz - cx * z) / det, v = (bx * z - x * bz) / det, y = a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1]); float *at = r->y[(size_t)j * m->w + i];
        if (u >= 0 && v >= 0 && u + v <= 1) at[0] = fminf(at[0], y), at[1] = fmaxf(at[1], y);
    }
}
/* does what hangs between those four corners reach into the room above a road? A tunnel's mouth must stay open */
static int in_the_way(const paved *r, const float *a, const float *b, const float *c, const float *d)
{
    const int n = (int)(fmaxf(hypotf(b[0] - a[0], b[2] - a[2]), hypotf(d[0] - c[0], d[2] - c[2])) / CELL) + 1; int i, j, k;
    for (i = 0; i <= n; i++) for (j = 0; j < 3; j++) {
        const float f = (float)i / n, g = j / 2.f; float p[3], high, low; const float *at; int x, z;
        for (k = 0; k < 3; k++) p[k] = (a[k] + (b[k] - a[k]) * f) * (1 - g) + (c[k] + (d[k] - c[k]) * f) * g;
        x = (int)floorf((p[0] - r->m->x) / CELL), z = (int)floorf((p[2] - r->m->z) / CELL), high = a[1] + (b[1] - a[1]) * f, low = c[1] + (d[1] - c[1]) * f;
        if (x < 0 || z < 0 || x >= r->m->w || z >= r->m->h) continue;
        for (at = r->y[(size_t)z * r->m->w + x], k = 0; k < 2; k++) if (fabsf(at[k]) < 1e8f && fmaxf(high, low) > at[k] + 4 && fminf(high, low) < at[k] + 55) return 1;
    }
    return 0;
}
typedef struct { wr2_vertex *v; int n, room, failed; } heap;
static void corner(heap *h, float x, float y, float z, const float n[3], float u, float v)
{
    wr2_vertex *p; int k;
    if (h->n == h->room) { wr2_vertex *w = realloc(h->v, (size_t)(h->room = 2 * h->room + 4096) * sizeof *w); if (!w) { h->failed = 1, h->room = h->n; return; } h->v = w; }
    p = &h->v[h->n++], memset(p, 0, sizeof *p), p->pos[0] = x, p->pos[1] = y, p->pos[2] = z, p->uv[0] = u, p->uv[1] = v, p->shade = 112;                /* in the sun */
    for (k = 0; k < 3; k++) p->normal[2 - k] = (uint8_t)(n[k] * 127.5f + 127.5f), p->light[k] = 34;
}
static int knot_of(knot *k, int *n, int *table, int size, const float at[3])
{
    uint32_t h = 2166136261u, i; const uint8_t *b = (const uint8_t *)at;
    for (i = 0; i < 12; i++) h = (h ^ b[i]) * 16777619u;
    for (h &= size - 1; table[h] >= 0; h = (h + 1) & (size - 1)) if (!memcmp(k[table[h]].at, at, 12)) return table[h];
    memset(&k[*n], 0, sizeof *k), memcpy(k[*n].at, at, 12), k[*n].next = -1;
    return table[h] = (*n)++;
}
#define RINGS 9
/* rock from each free edge down below the water, a little further out the deeper it is, uneven */
static void rock(rim *r, int n, const map_ *m, const map_ *dip, const paved *road, float level, float deep, float tile, float turned, heap *o)
{
    int size = 1, i, j, k, nk = 0, *table, *ends; knot *q; float (*ring)[RINGS][3];
    while (size < 4 * n + 8) size *= 2;
    table = malloc(size * sizeof *table), q = malloc((2 * (size_t)n + 1) * sizeof *q), ends = malloc((2 * (size_t)n + 1) * sizeof *ends), ring = malloc((2 * (size_t)n + 1) * sizeof *ring);
    if (!table || !q || !ends || !ring) { o->failed = 1; goto done; }
    memset(table, -1, size * sizeof *table);
    for (i = 0; i < n; i++) {
        const int a = knot_of(q, &nk, table, size, r[i].a), b = knot_of(q, &nk, table, size, r[i].b);
        ends[2 * i] = a, ends[2 * i + 1] = b, q[a].next = b;
        for (k = 0; k < 2; k++) q[a].out[k] += r[i].out[k], q[b].out[k] += r[i].out[k];
        if (r[i].sand & 1) q[a].seen |= 2, q[b].seen |= 2;
    }
    for (i = 0; i < nk; i++) if (!(q[i].seen & 1)) {     /* how far along the edge, for the picture */
        float along = 0;
        for (j = i; j >= 0 && !(q[j].seen & 1); j = q[j].next) {
            q[j].seen |= 1, q[j].along = along;
            if (q[j].next >= 0) along += hypotf(q[q[j].next].at[0] - q[j].at[0], q[q[j].next].at[2] - q[j].at[2]);
        }
    }
    for (i = 0; i < nk; i++) {
        const float *p = q[i].at, l = hypotf(q[i].out[0], q[i].out[1]) + 1e-6f, x = q[i].out[0] / l, z = q[i].out[1] / l; float foot = level - 40, drop, lean, d;
        if (land(dip, p[0], p[2])) foot = deep - 40;
        drop = fmaxf(p[1] - foot, 10), lean = q[i].seen & 2 ? 300 : drop * .4f;
        for (d = 20; d < lean + 20 && !land(m, p[0] + x * d, p[2] + z * d); d += 10) ;
        lean = fminf(lean, fmaxf(d - 30, 0) * .6f);
        for (j = 0; j < RINGS; j++) {
            const float f = (float)j / (RINGS - 1), much = j && lean > 5 && !(q[i].seen & 2) ? fminf(drop / RINGS, lean) * .55f : 0, o_ = lean * (.35f * f + .65f * f * f) + much * rough(p[0], p[2], j);
            ring[i][j][0] = p[0] + x * o_, ring[i][j][1] = p[1] - drop * f + (j < RINGS - 1 ? much * .4f * rough(p[2], p[0], j + 20) : 0), ring[i][j][2] = p[2] + z * o_;
        }
    }
    for (i = 0; i < n; i++) for (j = 0; j + 1 < RINGS; j++) if (in_the_way(road, ring[ends[2 * i]][j], ring[ends[2 * i + 1]][j], ring[ends[2 * i]][j + 1], ring[ends[2 * i + 1]][j + 1])) { r[i].sand |= 4; break; }
    for (i = 0; i < n; i++) if (!(r[i].sand & 4)) for (j = 0; j + 1 < RINGS; j++) {
        static const int as[2][6] = {{0, 1, 3, 0, 3, 2}, {0, 3, 1, 0, 2, 3}}; const int a = ends[2 * i], b = ends[2 * i + 1]; const float *p[4]; float e[3], f[3], no[3], l, u[4], from = q[a].along, to = from + hypotf(q[b].at[0] - q[a].at[0], q[b].at[2] - q[a].at[2]); const int *w;
        p[0] = ring[a][j], p[1] = ring[b][j], p[2] = ring[a][j + 1], p[3] = ring[b][j + 1], u[0] = u[2] = from / tile, u[1] = u[3] = to / tile;
        for (k = 0; k < 3; k++) e[k] = p[1][k] - p[0][k] + p[3][k] - p[2][k], f[k] = p[2][k] - p[0][k] + p[3][k] - p[1][k];
        no[0] = e[1] * f[2] - e[2] * f[1], no[1] = e[2] * f[0] - e[0] * f[2], no[2] = e[0] * f[1] - e[1] * f[0], l = sqrtf(no[0] * no[0] + no[1] * no[1] + no[2] * no[2]);
        if (l < 1e-3f) continue;
        k = no[0] * r[i].out[0] + no[2] * r[i].out[1] < 0, l = k ? -l : l;       /* 1: the cross of a -> b and down points into the land */
        no[0] /= l, no[1] /= l, no[2] /= l, w = as[(turned > 0) == (k != 0)];
        for (k = 0; k < 6; k++) {
            const float *at = p[w[k]];                   /* drawn askew by the place, so that no two pieces of the picture look alike */
            corner(o, at[0], at[1], at[2], no, u[w[k]] + .07f * sinf(at[1] * .013f + at[0] * .004f), (level - at[1]) / tile + .15f * sinf(at[0] * .0021f + at[2] * .0028f));
        }
    }
done:
    free(table), free(q), free(ends), free(ring);
}
static void flat(heap *o, float x0, float z0, float x1, float z1, float y, float turned)
{
    static const float up[3] = {0, 1, 0}; const float x[4] = {x0, x0, x1, x1}, z[4] = {z0, z1, z1, z0}; static const int as[2][6] = {{0, 1, 2, 0, 2, 3}, {0, 2, 1, 0, 3, 2}}; int k; const int *w = as[turned < 0];
    for (k = 0; k < 6; k++) { const int at = o->n; corner(o, x[w[k]], y, z[w[k]], up, 0, 0); if (o->n > at) o->v[at].shade = 0, o->v[at].blend[2] = 255; }
}
void n2sea_free(n2sea *o) { free(o->vert), free(o->mat), free(o->painted), memset(o, 0, sizeof *o); }
int n2sea_make(const wr2_scenery *s, n2sea *o)
{
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, level = 0, deep, turned = 0; int i, j, k, t, nside = 0, nrim = 0, stone = -1, ok = 0, w, h; side *e = NULL; rim *r = NULL; map_ m = {0}, dip = {0}; paved road = {0}; heap v = {0}; const char *name = s->name;
    memset(o, 0, sizeof *o);
    for (t = 0; t < (int)(sizeof g_coast / sizeof *g_coast) && !strstr(name, g_coast[t].track); t++) ;
    if (s->game != 2 || t == (int)(sizeof g_coast / sizeof *g_coast) || s->npolys < 1) return 0;
    level = g_coast[t].level;
    for (i = 0; i < 3 * s->npolys; i++) for (k = 0; k < 3; k++) { const float p = s->vert[s->index[i]].pos[k]; lo[k] = fminf(lo[k], p), hi[k] = fmaxf(hi[k], p); }
    if (!(hi[0] - lo[0] < 60000 && hi[2] - lo[2] < 60000)) return 0;
    deep = fminf(level, lo[1] - 20);
    for (i = 0; i < s->nmats && stone < 0; i++) if (s->mat[i].tex[0] < s->ntex && same(s->tex[s->mat[i].tex[0]], "FELS") && (s->mat[i].mode & 0xf0) < 208) stone = i;
    m.x = lo[0], m.z = lo[2], m.cell = CELL, m.w = (int)((hi[0] - lo[0]) / CELL) + 2, m.h = (int)((hi[2] - lo[2]) / CELL) + 2, m.land = calloc((size_t)m.w * m.h, 1);
    dip.x = lo[0] - WIDE, dip.z = lo[2] - WIDE, dip.cell = WIDE, dip.w = w = (int)((hi[0] - lo[0]) / WIDE) + 3, dip.h = h = (int)((hi[2] - lo[2]) / WIDE) + 3, dip.land = calloc((size_t)w * h, 1);
    e = malloc(3 * (size_t)s->npolys * sizeof *e), r = malloc(3 * (size_t)s->npolys * sizeof *r), o->painted = calloc(s->npolys, 1);
    road.m = &m, road.y = malloc((size_t)m.w * m.h * sizeof *road.y);
    if (road.y) for (i = 0; i < m.w * m.h; i++) road.y[i][0] = 1e9f, road.y[i][1] = -1e9f;
    if (stone < 0 || !road.y || !m.land || !dip.land || !e || !r || !o->painted) goto done;
    for (i = 0; i < s->nparts; i++) {
        const int mat = s->part[i].mat, solid = (s->mat[mat].mode & 0xf0) < 208; const char *tex = s->mat[mat].tex[0] < s->ntex ? s->tex[s->mat[mat].tex[0]] : "";
        for (j = s->part[i].poly; j < s->part[i].poly + s->part[i].npoly && j < s->npolys; j++) {
            const wr2_vertex *c[3]; float a[3], b[3], n[3], l; const int water = same(tex, "CAUSTIC");
            for (k = 0; k < 3; k++) c[k] = &s->vert[s->index[3 * j + k]];
            for (k = 0; k < 3; k++) a[k] = c[1]->pos[k] - c[0]->pos[k], b[k] = c[2]->pos[k] - c[0]->pos[k];
            n[0] = a[1] * b[2] - a[2] * b[1], n[1] = a[2] * b[0] - a[0] * b[2], n[2] = a[0] * b[1] - a[1] * b[0], l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (solid && same(tex, "MAUER") && fabsf(n[1]) > .5f * l && c[0]->uv[1] < .17f && c[1]->uv[1] < .17f && c[2]->uv[1] < .17f && starts(g_coast[t].track, "HAWAII")) { o->painted[j] = 1; continue; }
            if (solid && same(tex, "ASPHALT") && fabsf(n[1]) > .9f * l) turned += n[1] > 0 ? 1.f : -1.f, pave(&road, c[0]->pos, c[1]->pos, c[2]->pos);
            if ((solid || water) && fabsf(n[1]) > .2f * l) fill(&m, c[0]->pos, c[1]->pos, c[2]->pos);
            if (solid && fabsf(n[1]) > .7f * l && fminf(c[0]->pos[1], fminf(c[1]->pos[1], c[2]->pos[1])) < level + 10 && !same(tex, "RASSE_UB")) {      /* a valley or a tunnel lower than the sea: there the sea lies below that */
                float a0[2], b0[2]; int x, z;
                for (k = 0; k < 2; k++) a0[k] = fminf(c[0]->pos[2 * k], fminf(c[1]->pos[2 * k], c[2]->pos[2 * k])) - 40, b0[k] = fmaxf(c[0]->pos[2 * k], fmaxf(c[1]->pos[2 * k], c[2]->pos[2 * k])) + 40;
                for (z = (int)((a0[1] - dip.z) / WIDE); z <= (int)((b0[1] - dip.z) / WIDE); z++) for (x = (int)((a0[0] - dip.x) / WIDE); x <= (int)((b0[0] - dip.x) / WIDE); x++) if (x >= 0 && z >= 0 && x < w && z < h) dip.land[(size_t)z * w + x] = 1;
            }
            if (solid && l > 0) for (k = 0; k < 3; k++) {
                side *q = &e[nside++]; const float *x = c[k]->pos, *y = c[(k + 1) % 3]->pos; q->turned = memcmp(x, y, 12) > 0, q->a = q->turned ? y : x, q->b = q->turned ? x : y, q->c = c[(k + 2) % 3]->pos, q->mat = built(tex) ? -1 : mat;
            }
        }
    }
    qsort(e, nside, sizeof *e, by_place);
    for (i = 0; i < nside; i = j) {
        const side *q = &e[i]; float dx, dz, l, far_, out[2]; rim *p = &r[nrim]; const char *tex;
        for (j = i + 1; j < nside && !by_place(&e[i], &e[j]); j++) ;
        if (j > i + 1 || q->mat < 0) continue;
        tex = s->tex[s->mat[q->mat].tex[0]];
        dx = q->b[0] - q->a[0], dz = q->b[2] - q->a[2], l = hypotf(dx, dz);
        if (l < 2) continue;
        out[0] = dz / l, out[1] = -dx / l, far_ = (q->c[0] - q->a[0]) * out[0] + (q->c[2] - q->a[2]) * out[1];
        if (fabsf(far_) < .25f * fabsf(q->c[1] - (q->a[1] + q->b[1]) / 2)) {        /* a wall: only from its foot, on the side it is seen from */
            const float up = (q->c[1] - (q->a[1] + q->b[1]) / 2); float a[3], b[3], n0, n2;
            if (up < 0) continue;
            for (k = 0; k < 3; k++) a[k] = (q->turned ? q->a[k] - q->b[k] : q->b[k] - q->a[k]), b[k] = q->c[k] - (q->turned ? q->b[k] : q->a[k]);
            n0 = a[1] * b[2] - a[2] * b[1], n2 = a[0] * b[1] - a[1] * b[0], far_ = -(n0 * out[0] + n2 * out[1]) * turned;
        }
        if (far_ > 0) out[0] = -out[0], out[1] = -out[1];
        { const float x = (q->a[0] + q->b[0]) / 2, z = (q->a[2] + q->b[2]) / 2; if (land(&m, x + out[0] * 15, z + out[1] * 15) || land(&m, x + out[0] * 28, z + out[1] * 28)) continue; }
        k = out[0] * dz - out[1] * dx < 0, memcpy(p->a, k ? q->b : q->a, 12), memcpy(p->b, k ? q->a : q->b, 12), memcpy(p->out, out, 8), p->sand = same(tex, "RASSE_UB") && q->a[1] < level + 25 && q->b[1] < level + 25, nrim++;
    }
    rock(r, nrim, &m, &dip, &road, level, deep, starts(g_coast[t].track, "HAWAII") ? 430.f : 210.f, turned, &v), o->nrock = v.n;
    for (j = 0; j < h; j++) {                            /* pieces of one height beside each other as one */
        const float z = lo[2] - WIDE + j * WIDE; float from = lo[0] - WIDE, was = 0;
        for (i = 0; i <= w; i++) {
            const float x = lo[0] - WIDE + i * WIDE; float y = level;
            if (i < w && dip.land[(size_t)j * w + i]) y = deep;
            if (i && (i == w || y != was)) flat(&v, from, z, x, z + WIDE, was, turned), from = x;
            was = y;
        }
    }
    { const float x0 = lo[0] - WIDE, z0 = lo[2] - WIDE, x1 = x0 + w * WIDE, z1 = z0 + h * WIDE;
      flat(&v, x0 - FAR_, z0 - FAR_, x1 + FAR_, z0, level, turned), flat(&v, x0 - FAR_, z1, x1 + FAR_, z1 + FAR_, level, turned), flat(&v, x0 - FAR_, z0, x0, z1, level, turned), flat(&v, x1, z0, x1 + FAR_, z1, level, turned); }
    o->nsea = v.n - o->nrock, o->vert = v.v, ok = !v.failed && (o->mat = malloc((o->nrock / 3 + 1) * sizeof *o->mat)) != NULL;
    for (i = 0; ok && i < o->nrock / 3; i++) o->mat[i] = stone;
    if (!ok) o->vert = v.v;
done:
    free(e), free(r), free(m.land), free(dip.land), free(road.y);
    if (!ok) n2sea_free(o);
    return ok;
}
