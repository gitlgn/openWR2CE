/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2grass.h */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "n2grass.h"
#include "world.h"

#define SMALL 64                                         /* a picture is looked at in so many squares each way: what a tuft covers, not single blades */
#define CELL 256.f
#define GRASS_MOST 4000000
typedef struct { int how; uint8_t *rgb; } plot;

static int starts(const char *s, const char *with) { for (; *with; s++, with++) if ((*s >= 'A' && *s <= 'Z' ? *s + 32 : *s) != *with) return 0; return 1; }
int n2grass_grows(const char *t)
{
    static const struct { const char *name; int how; } k[] = {{"gras", 1}, {"rand", 1}, {"felsen", 1} /* meadows of Germany and Corsica */, {"graben", 1}, {"laub", 3}, {"ground_maya", 1}, {"ground_china", 1}, {"ground_grie", 1}, {"ground_schot", 1}, {"ground_kak", 3}};
    int i;
    for (i = 0; i < (int)(sizeof k / sizeof *k); i++) if (starts(t, k[i].name)) return k[i].how;
    return 0;
}
/* green to straw; not sand, rock, snow, asphalt */
static int alive(const uint8_t *c)
{
    const float r = c[0], g = c[1], b = c[2];
    return g > 26 && g < 175 && g > .80f * r && b < .62f * g && (g > .93f * r || g < 125);
}
static uint8_t *smaller(const wr2_picture *p)
{
    uint8_t *o; int x, y, k;
    if (p->kind != 4 || p->w < 1 || p->h < 1 || !p->data[0] || !(o = malloc(SMALL * SMALL * 3))) return NULL;
    for (y = 0; y < SMALL; y++) for (x = 0; x < SMALL; x++) {
        const int x0 = x * p->w / SMALL, y0 = y * p->h / SMALL; int x1 = (x + 1) * p->w / SMALL, y1 = (y + 1) * p->h / SMALL, i, j; unsigned sum[3] = {0}, n = 0;
        x1 = x1 > x0 ? x1 : x0 + 1, y1 = y1 > y0 ? y1 : y0 + 1;
        for (j = y0; j < y1; j++) for (i = x0; i < x1; i++, n++) for (k = 0; k < 3; k++) sum[k] += p->data[0][4 * ((size_t)j * p->w + i) + 2 - k];
        for (k = 0; k < 3; k++) o[3 * (y * SMALL + x) + k] = (uint8_t)(sum[k] / n);
    }
    return o;
}
static uint32_t mixed(uint32_t x) { x ^= x >> 16, x *= 0x7feb352du, x ^= x >> 15, x *= 0x846ca68bu, x ^= x >> 16; return x; }
static float lot(uint32_t *seed) { *seed = mixed(*seed + 0x9e3779b9u); return (float)(*seed >> 8) / 16777216.f; }
static int four(float v, float dice) { v = (v / 255 - .05f) / 1.45f * 15 + dice; return v < 0 ? 0 : v > 15 ? 15 : (int)v; }        /* grass_vs makes the colour from it */

/* what lies on the meadows: N.I.C.E. 1's ground goes on below its roads. Flat faces without grass, in squares of 6.4 m */
#define SQUARE 64.f
typedef struct { const wr2_scenery *s; float x0, z0; int w, h, *first, *list; } lids;
static int square(float v, float from, int n) { const float c = floorf((v - from) / SQUARE); return !(c > 0) ? 0 : c >= n ? n - 1 : (int)c; }
static int lids_make(lids *l, const wr2_scenery *s, const plot *plots, const float lo[2], const float hi[2])
{
    int pass, i, f, c, x, z, total = 0;
    memset(l, 0, sizeof *l), l->s = s, l->x0 = lo[0], l->z0 = lo[1], l->w = (int)((hi[0] - lo[0]) / SQUARE) + 1, l->h = (int)((hi[1] - lo[1]) / SQUARE) + 1;
    if (!(l->first = calloc((size_t)l->w * l->h + 1, sizeof *l->first))) return 0;
    for (pass = 0; pass < 2; pass++) {                   /* count, then fill from the back */
        for (i = 0; i < s->nparts; i++) {
            const wr2_part *p = &s->part[i]; const int tex = s->mat[p->mat].tex[0];
            if (tex < s->ntex && plots[tex].rgb) continue;
            for (f = p->poly; f < p->poly + p->npoly; f++) {
                float a[2] = {1e9f, 1e9f}, b[2] = {-1e9f, -1e9f}; int x0, x1, z0, z1;
                for (c = 0; c < 3; c++) { const float *v = s->vert[s->index[3 * (size_t)f + c]].pos; a[0] = fminf(a[0], v[0]), a[1] = fminf(a[1], v[2]), b[0] = fmaxf(b[0], v[0]), b[1] = fmaxf(b[1], v[2]); }
                x0 = square(a[0], l->x0, l->w), x1 = square(b[0], l->x0, l->w), z0 = square(a[1], l->z0, l->h), z1 = square(b[1], l->z0, l->h);
                if ((int64_t)(x1 - x0 + 1) * (z1 - z0 + 1) > 4096) continue;
                for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) if (pass) l->list[--l->first[z * l->w + x]] = f; else if (total < 1 << 24) l->first[z * l->w + x]++, total++; else return 0;
            }
        }
        if (!pass) { for (i = 1; i <= l->w * l->h; i++) l->first[i] += l->first[i - 1]; if (!(l->list = malloc(((size_t)total + 1) * sizeof *l->list))) return 0; }
    }
    return 1;
}
static int covered(const lids *l, const float p[3])
{
    const int q = square(p[2], l->z0, l->h) * l->w + square(p[0], l->x0, l->w); int i;
    for (i = l->first[q]; i < l->first[q + 1]; i++) {
        const uint32_t *x = &l->s->index[3 * (size_t)l->list[i]]; const float *a = l->s->vert[x[0]].pos, *b = l->s->vert[x[1]].pos, *c = l->s->vert[x[2]].pos;
        const float ux = b[0] - a[0], uz = b[2] - a[2], vx = c[0] - a[0], vz = c[2] - a[2], px = p[0] - a[0], pz = p[2] - a[2], det = ux * vz - uz * vx; float m, n, y;
        if (fabsf(det) < 1e-3f) continue;
        m = (px * vz - pz * vx) / det, n = (ux * pz - uz * px) / det;
        if (m < -.01f || n < -.01f || m + n > 1.01f) continue;
        if ((y = a[1] + m * (b[1] - a[1]) + n * (c[1] - a[1]) - p[1]) > -2 && y < 40) return 1;
    }
    return 0;
}

/* N.I.C.E. 1's meadows go on to the horizon and Austria's fourth track has wide ones: grass for all of that is far too much (once the last part of the lap had none). How near the track is, in squares of 6.4 m */
#define SEEN 1200.f                                      /* a bit further than grass is drawn */
#define GRASS_FULL 200.f                                 /* so far it is as thick as it can be */
#define GRASS_FALLS 250.f
static uint16_t *near_track(const wr2_node *way, int n, const float lo[2], const lids *l)
{
    uint16_t *o = malloc((size_t)l->w * l->h * sizeof *o); int i, x, z; const int r = (int)(SEEN / SQUARE);
    if (!o) return NULL;
    memset(o, 255, (size_t)l->w * l->h * sizeof *o);
    for (i = 0; i < n; i++) {
        const int cx = (int)floorf((way[i].pos[0] - lo[0]) / SQUARE), cz = (int)floorf((way[i].pos[2] - lo[1]) / SQUARE);
        for (z = cz - r < 0 ? 0 : cz - r; z <= cz + r && z < l->h; z++) for (x = cx - r < 0 ? 0 : cx - r; x <= cx + r && x < l->w; x++) {
            const float d = hypotf((float)(x - cx), (float)(z - cz)) * SQUARE; uint16_t *at = &o[(size_t)z * l->w + x];
            if (d < *at) *at = (uint16_t)d;
        }
    }
    return o;
}
static float share(float d) { return d < GRASS_FULL ? 1 : d < SEEN ? expf((GRASS_FULL - d) / GRASS_FALLS) : 0; }        /* thinner further away */

typedef struct { wr2_tuft t; int cell; } placed;
static int by_cell(const void *a, const void *b) { const int p = ((const placed *)a)->cell, q = ((const placed *)b)->cell; return p < q ? -1 : p > q; }

int n2grass_make(const wr2_scenery *s, const wr2_node *way, int nway, wr2_grass *g)
{
    plot *plots; lids above = {0}; placed *all = NULL; uint16_t *near_ = NULL; double sum = 0; int pass, i, k, c, n = 0, room = 0, w, mown; float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}; const char *name = s->name + (strncmp(s->name, "n2_", 3) ? 0 : 3);
    memset(g, 0, sizeof *g);
    if (s->game != 2 || !(plots = calloc((size_t)s->ntex + 1, sizeof *plots))) return 0;
    mown = starts(name, "deutschl") || starts(name, "belgien") || starts(name, "austkang");         /* race courses */
    for (i = 0; i < s->ntex; i++) {
        wr2_picture p;
        if (!(plots[i].how = n2grass_grows(s->tex[i])) || !world_picture(s, i, &p)) { plots[i].how = 0; continue; }
        if (mown && plots[i].how == 1) plots[i].how = 2;
        plots[i].rgb = smaller(&p), wr2_free_picture(&p);
    }
    for (i = 0; i < s->nverts; i++) for (k = 0; k < 2; k++) { const float v = s->vert[i].pos[2 * k]; lo[k] = v < lo[k] ? v : lo[k], hi[k] = v > hi[k] ? v : hi[k]; }
    if (!(hi[0] - lo[0] < 1e5f && hi[1] - lo[1] < 1e5f)) goto out;
    w = (int)((hi[0] - lo[0]) / CELL) + 1;
    if (!lids_make(&above, s, plots, lo, hi)) goto out;
    for (pass = 0; pass < 2; pass++) {                   /* reckon first how much it would be */
    if (pass && sum > 2500000 && way && nway > 1) near_ = near_track(way, nway, lo, &above);
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i]; const int tex = s->mat[p->mat].tex[0]; const plot *q; int f;
        if (tex >= s->ntex || !(q = &plots[tex])->rgb) continue;
        for (f = p->poly; f < p->poly + p->npoly; f++) {
            const wr2_vertex *v[3]; float a[3], b[3], nor[3], l, area, many; uint32_t seed; int count, j;
            for (c = 0; c < 3; c++) v[c] = &s->vert[s->index[3 * (size_t)f + c]];
            for (k = 0; k < 3; k++) a[k] = v[1]->pos[k] - v[0]->pos[k], b[k] = v[2]->pos[k] - v[0]->pos[k];
            nor[0] = a[1] * b[2] - a[2] * b[1], nor[1] = a[2] * b[0] - a[0] * b[2], nor[2] = a[0] * b[1] - a[1] * b[0], l = sqrtf(nor[0] * nor[0] + nor[1] * nor[1] + nor[2] * nor[2]);
            if (!(l > 1e-3f) || !(l < 1e8f)) continue;
            for (k = 0, l = nor[1] < 0 ? -l : l; k < 3; k++) nor[k] /= l;
            if (nor[1] < .72f) continue;                 /* too steep */
            area = fabsf(l) / 200, seed = mixed((uint32_t)f + 1), many = area * (q->how == 3 ? 1.6f : 5), count = (int)(many + lot(&seed));
            if (!pass) { sum += many; continue; }
            for (j = 0; j < count && n < GRASS_MOST; j++) {
                float x = lot(&seed), y = lot(&seed), u, t, high = lot(&seed), dice = lot(&seed), pos[3]; const uint8_t *col; placed *o; int kind;
                if (x + y > 1) x = 1 - x, y = 1 - y;
                for (k = 0; k < 3; k++) pos[k] = v[0]->pos[k] + a[k] * x + b[k] * y;
                u = v[0]->uv[0] + (v[1]->uv[0] - v[0]->uv[0]) * x + (v[2]->uv[0] - v[0]->uv[0]) * y, t = v[0]->uv[1] + (v[1]->uv[1] - v[0]->uv[1]) * x + (v[2]->uv[1] - v[0]->uv[1]) * y;
                if (!(fabsf(u) < 1e5f && fabsf(t) < 1e5f)) continue;
                u -= floorf(u), t -= floorf(t);
                if (near_) { uint32_t own = mixed(seed ^ 0x51ed270bu); if (lot(&own) >= share(near_[(size_t)square(pos[2], lo[1], above.h) * above.w + square(pos[0], lo[0], above.w)])) continue; }
                col = q->rgb + 3 * (((int)(t * SMALL) & (SMALL - 1)) * SMALL + ((int)(u * SMALL) & (SMALL - 1)));
                if (!alive(col) || covered(&above, pos)) continue;
                if (n == room) { placed *more = realloc(all, (size_t)(room = room ? room * 2 : 65536) * sizeof *all); if (!more) goto out; all = more; }
                o = &all[n++], kind = q->how == 2 ? 3 : q->how == 3 ? 1 : high < .5f ? 1 : high < .8f ? 3 : 0;
                memcpy(o->t.pos, pos, 12), o->cell = (int)((pos[2] - lo[1]) / CELL) * w + (int)((pos[0] - lo[0]) / CELL);
                o->t.look = (uint32_t)kind | (uint32_t)(high * 15) << 2 | (uint32_t)four(col[2], dice) << 6 | (uint32_t)four(col[1], dice) << 10 | (uint32_t)four(col[0], dice) << 14 | (uint32_t)(63.5f + 63 * nor[0]) << 18 | (uint32_t)(63.5f + 63 * nor[2]) << 25;
            }
        }
    }
    }
    if (n) {
        int cells = 1;
        qsort(all, (size_t)n, sizeof *all, by_cell);
        for (i = 1; i < n; i++) cells += all[i].cell != all[i - 1].cell;
        g->tuft = malloc((size_t)n * sizeof *g->tuft), g->cell = calloc((size_t)cells, sizeof *g->cell);
        if (!g->tuft || !g->cell) { free(g->tuft), free(g->cell), memset(g, 0, sizeof *g); goto out; }
        g->n = n;
        for (i = 0; i < n; i = c) {
            wr2_cell *q = &g->cell[g->ncells++]; float a[3] = {1e9f, 1e9f, 1e9f}, b[3] = {-1e9f, -1e9f, -1e9f}, r = 0;
            for (c = i; c < n && all[c].cell == all[i].cell; c++) for (g->tuft[c] = all[c].t, k = 0; k < 3; k++) a[k] = fminf(a[k], all[c].t.pos[k]), b[k] = fmaxf(b[k], all[c].t.pos[k]);
            for (q->first = i, q->count = c - i, k = 0; k < 3; k++) q->centre[k] = (a[k] + b[k]) / 2, r += (b[k] - a[k]) * (b[k] - a[k]) / 4;
            q->radius = sqrtf(r) + 12;
        }
    }
out:
    for (i = 0; i < s->ntex; i++) free(plots[i].rgb);
    free(plots), free(near_), free(all), free(above.first), free(above.list);
    return g->n;
}
