/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2trees.h */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "n2trees.h"
#include "world.h"

static int same(const char *a, const char *b) { for (; *a && *b; a++, b++) if ((*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) != *b) return 0; return *a == *b; }
/* which of World Racing 2's trees stands for which; "" = made of its own picture, for firs and what is under snow, which the other game has not */
static const struct { const char *plant, *tree; } g_as[] = {
    {"germ_baum", "Ml16a"}, {"germ_baum1", "Ml17a"}, {"germ_baum2", "Ml16a"}, {"germ_baum3", "Ml15a"}, {"germ_baum4", "Ml16a"}, {"baum1n", "Ml16a"}, {"baum3n", "Ml15a"}, {"baum5n", "Ml17a"}, {"baum6n", "Ml17a"}, {"baum7n", "Ml16a"},
    {"kors_baum1", "Ml17a"}, {"kors_baum4", "Ml01a"}, {"kors_baum5", "Ml16a"}, {"haw_baum", "Ml01a"}, {"haw_baum1", "Ml01a"}, {"austra_baum1", "Ml15a"}, {"austra_baum2", "Ml15a"}, {"austra_baum3", "Ml20a"}, {"austra_baum4", "Ml17a"}, {"austra_baum5", "Ml20a"}, {"austra_baum6", "Ml20a"},
    {"kan_baum1", "Ml16a"}, {"kan_baum2", "Ml15a"}, {"kan_baum3", "Ml17a"}, {"ital_baum1", "Ml16m"}, {"ital_baum2", "Ml16m"}, {"ital_baum3", "Ml05a"}, {"ital_baum4", "Ml17m"}, {"ital_baum5", "Ml16m"}, {"gyp_baum", "Ml20a"}, {"gyp_baum1", "Ml20a"},
    {"aust_baum3", ""}, {"aust_baum4", ""}, {"aust_baum2_s", ""}, {"aust_tanne1_s", ""}, {"aust_tanne2_s", ""}, {"aust_tanne3_s", ""}, {"aust_tanne4_s", ""}, {"kan_tanne1", ""}, {"kan_tanne4", ""}, {"kan_tanne5", ""}, {"kan_tanne6", ""}, {"ariz_baum1", ""}, {"ariz_baum2", ""},
};
/* mean colour of what is not clear, in the part of the picture the corners use */
static int colour(const wr2_scenery *s, const wr2_mesh *m, const wr2_mesh_part *p, float o[3])
{
    wr2_picture q; float a[2] = {1e9f, 1e9f}, b[2] = {-1e9f, -1e9f}; double sum[3] = {0}, n = 0; int i, k, x, y;
    for (i = p->first; i < p->first + p->count; i++) for (k = 0; k < 2; k++) { const float v = m->vert[m->index[i]].uv[k]; a[k] = fminf(a[k], v), b[k] = fmaxf(b[k], v); }
    for (k = 0; k < 2; k++) { const float by = floorf((a[k] + b[k]) / 2); a[k] -= by, b[k] -= by; if (a[k] < -.02f || b[k] > 1.02f) a[k] = 0, b[k] = 1; }      /* they may count from another repeat of it */
    if (!world_object_picture(s, p, &q)) return 0;
    if (q.kind == 4) for (y = 0; y < q.h; y++) for (x = 0; x < q.w; x++) {
        const uint8_t *c = q.data[0] + 4 * ((size_t)y * q.w + x); const float u = (x + .5f) / q.w, v = (y + .5f) / q.h;
        if (c[3] < 128 || u < a[0] || u > b[0] || v < a[1] || v > b[1]) continue;
        for (n++, k = 0; k < 3; k++) sum[k] += c[2 - k];
    } else { uint8_t c[3]; if (wr2_mean_colour(&q, c)) for (n = 1, k = 0; k < 3; k++) sum[k] = c[k]; }
    wr2_free_picture(&q);
    for (k = 0; k < 3; k++) o[k] = n > 0 ? (float)(sum[k] / n) : 0;
    return n > 0;
}
#define TIERS 11
#define ROUND 5
static void bunch(wr2_mesh *m, const float at[3], const float from[2], const float half[2], const float uv[2][3], float light)      /* from: its middle on the flat picture, dm */
{
    static const signed char c[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}}; int i, k;
    for (i = 0; i < 6; i++) {
        wr2_mesh_vertex *v = &m->vert[m->nverts]; const float x = c[i][0] * half[0], y = c[i][1] * half[1];
        memset(v, 0, sizeof *v), v->pos[0] = x, v->pos[1] = y, memcpy(v->centre, at, 12), v->normal[1] = 1;
        for (k = 0; k < 2; k++) v->uv[k] = uv[k][0] + uv[k][1] * (from[0] + x) + uv[k][2] * (from[1] + y);
        for (k = 0; k < 4; k++) v->colour[k] = k < 3 ? light : 1;
        m->index[m->nindex++] = (uint32_t)m->nverts++;
    }
}
/* the whole picture as the core, and pieces of it round about, as far out as the tree is wide there */
static int own(const wr2_scenery *s, const wr2_mesh *flat, const float lo[3], const float hi[3], wr2_mesh *m)
{
    const wr2_mesh_vertex *a, *b, *c; wr2_picture q; float uv[2][3], det, x[2], y[2]; int i, j, k;
    if (flat->nindex < 3 || !world_object_picture(s, &flat->part[0], &q)) return 0;
    a = &flat->vert[flat->index[0]], b = &flat->vert[flat->index[1]], c = &flat->vert[flat->index[2]];
    x[0] = b->pos[0] - a->pos[0], x[1] = c->pos[0] - a->pos[0], y[0] = b->pos[1] - a->pos[1], y[1] = c->pos[1] - a->pos[1], det = x[0] * y[1] - x[1] * y[0];
    if (!(fabsf(det) > 1) || q.kind != 4) { wr2_free_picture(&q); return 0; }
    for (k = 0; k < 2; k++) { const float p = b->uv[k] - a->uv[k], r = c->uv[k] - a->uv[k]; uv[k][1] = (p * y[1] - r * y[0]) / det, uv[k][2] = (r * x[0] - p * x[1]) / det, uv[k][0] = a->uv[k] - uv[k][1] * a->pos[0] - uv[k][2] * a->pos[1]; }
    m->vert = calloc((TIERS * ROUND + 1) * 6, sizeof *m->vert), m->index = calloc((TIERS * ROUND + 1) * 6, 4), m->part = calloc(1, sizeof *m->part);
    if (!m->vert || !m->index || !m->part) { wr2_free_picture(&q), wr2_free_mesh(m); return 0; }
    {
        const float high = hi[1] - lo[1], at[3] = {0, (hi[1] + lo[1]) / 2, 0}, from[2] = {(hi[0] + lo[0]) / 2, at[1]}, half[2] = {(hi[0] - lo[0]) / 2, high / 2};
        bunch(m, at, from, half, uv, .86f);
        for (j = 0; j < TIERS; j++) {
            const float up = lo[1] + high * (j + .9f) / (TIERS + .6f); float l = 1e9f, r = -1e9f; int n = 0;
            for (i = 0; i < 64; i++) {                   /* how wide it is there */
                const float p = lo[0] + (hi[0] - lo[0]) * (i + .5f) / 64; float u = uv[0][0] + uv[0][1] * p + uv[0][2] * up, v = uv[1][0] + uv[1][1] * p + uv[1][2] * up; int px, py;
                if (!(fabsf(u) < 1e4f && fabsf(v) < 1e4f)) continue;
                u -= floorf(u), v -= floorf(v), px = (int)(u * q.w), py = (int)(v * q.h);
                if (px >= 0 && py >= 0 && px < q.w && py < q.h && q.data[0][4 * ((size_t)py * q.w + px) + 3] >= 128) l = fminf(l, p), r = fmaxf(r, p), n++;
            }
            if (n < 5 || r - l < .16f * (hi[0] - lo[0])) continue;       /* the bare trunk, the tip */
            for (i = 0; i < ROUND; i++) {
                const float w = (r - l) / 2, turn = 6.2832f * (i + .5f * (j & 1) + .13f * j) / ROUND, out = w * .34f, size[2] = {w * .52f, fminf(high / TIERS * .62f, w * .6f)}, side = i & 1 ? 1.f : -1.f;
                const float o[3] = {cosf(turn) * out, up + (i & 1 ? .02f : -.02f) * high, sinf(turn) * out}, middle[2] = {(l + r) / 2 + side * w * .56f, fminf(fmaxf(o[1], lo[1] + size[1]), hi[1] - size[1])};
                bunch(m, o, middle, size, uv, .88f + .03f * ((i * 7 + j * 3) % 5));
            }
        }
    }
    m->nparts = 1, m->part[0] = flat->part[0], m->part[0].first = 0, m->part[0].count = m->nindex, m->part[0].cut = m->part[0].leaves = 1, m->part[0].lod = -1;
    wr2_free_picture(&q);
    return 1;
}
int n2trees_full(const char *game, const wr2_scenery *s, int kind, wr2_mesh *m, wr2_scenery *from)
{
    static char name[1][32]; const char *plant; wr2_mesh flat; float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, top = 0, wide = 0, want[3], has[3], up, out, wide_; int i, k, t;
    memset(m, 0, sizeof *m);
    if (s->game != 2 || kind < 0 || kind >= s->nkinds || *(plant = s->kind[kind]) != '&') return 0;
    for (t = 0; t < (int)(sizeof g_as / sizeof *g_as) && !same(plant + 1, g_as[t].plant); t++) ;
    if (t == (int)(sizeof g_as / sizeof *g_as) || !world_object(s, kind, &flat)) return 0;
    for (i = 0; i < flat.nverts; i++) for (k = 0; k < 3; k++) lo[k] = fminf(lo[k], flat.vert[i].pos[k]), hi[k] = fmaxf(hi[k], flat.vert[i].pos[k]);
    if (!g_as[t].tree[0]) { k = flat.nparts > 0 && own(s, &flat, lo, hi, m), *from = *s, wr2_free_mesh(&flat); return k; }
    k = flat.nparts > 0 && colour(s, &flat, &flat.part[0], want), wr2_free_mesh(&flat);
    if (!k) return 0;
    memset(from, 0, sizeof *from), snprintf(from->folder, sizeof from->folder, "%s/Scenarios/Italien", game), snprintf(name[0], sizeof name[0], "T\\%s", g_as[t].tree), from->kind = name, from->nkinds = 1;
    if (!wr2_load_object(from, 0, m)) return 0;
    for (i = 0; i < m->nparts; i++) if (m->part[i].leaves) for (k = m->part[i].first; k < m->part[i].first + m->part[i].count; k++) {
        const wr2_mesh_vertex *v = &m->vert[m->index[k]]; top = fmaxf(top, v->centre[1] + v->pos[1]), wide = fmaxf(wide, hypotf(v->centre[0], v->centre[2]) + .6f * fabsf(v->pos[0]));
    }
    if (!(top > 1 && wide > 1)) { wr2_free_mesh(m); return 0; }
    wide_ = (hi[0] - lo[0]) / 2, up = (hi[1] - fmaxf(lo[1], 0)) / top, out = wide_ / wide, out = fminf(fmaxf(out, up * .55f), up * 1.8f);
    for (i = 0; i < m->nparts; i++) if (m->part[i].leaves) {
        const float big = sqrtf(up * out);
        if (colour(from, m, &m->part[i], has)) for (k = 0; k < 3; k++) m->part[i].diffuse[k] = .5f * 1.15f * powf(fminf(2.5f, want[k] / fmaxf(has[k], 8)), want[0] > want[1] * 1.15f ? 1.25f : 1);
        for (k = m->part[i].first; k < m->part[i].first + m->part[i].count; k++) if (m->vert[m->index[k]].normal[0] < 1e8f) {       /* each corner once */
            wr2_mesh_vertex *v = &m->vert[m->index[k]]; int j;
            for (j = 0; j < 3; j++) v->pos[j] *= big, v->centre[j] *= j == 1 ? up : out;
            v->normal[0] = 1e9f;
        }
    }
    for (i = 0; i < m->nverts; i++) { wr2_mesh_vertex *v = &m->vert[i]; if (v->normal[0] > 1e8f) v->normal[0] = 0; else v->pos[0] *= out, v->pos[1] *= up, v->pos[2] *= out; }
    return 1;
}
