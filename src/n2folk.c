/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2folk.h */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "n2folk.h"
#include "world.h"

static int same(const char *a, const char *b) { for (; *a && *b; a++, b++) if ((*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) != *b) return 0; return *a == *b; }
static int starts(const char *a, const char *b) { for (; *b; a++, b++) if ((*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) != *b) return 0; return 1; }
/* World Racing 2 has nobody who stands on the road's side, only five flat pictures of people with a flag, from the hips up. middle: of the body, dm */
static const struct { const char *name; float middle; } g_flag[5] = {{"Zus_f1", 1.4f}, {"Zus_f2", -.7f}, {"Zus_f3", -.9f}, {"Zus_f4", .2f}, {"Zus_f5", -.4f}};
#define TALL 16.5f                                       /* dm, a bystander */
#define HIPS 9.5f                                        /* the flag's picture begins so high, behind those in front */
static int flag_of(const char *place, int n)             /* Japan, America, Germany, Mexico, Australia: at home most are the land's own */
{
    static const struct { const char *place; int flag; } home[] = {{"Hawaii", 1}, {"Arizona", 1}, {"Austral", 4}, {"AustKang", 4}, {"Germany", 2}, {"Deutschl", 2}}; int i;
    for (i = 0; i < (int)(sizeof home / sizeof *home) && n % 3; i++) if (strstr(place, home[i].place)) return home[i].flag;
    return n % 5;
}
static int load(const char *game, const char *place, const char *name, wr2_scenery *from, wr2_mesh *m)
{
    static char kind[1][32];
    memset(from, 0, sizeof *from), memset(m, 0, sizeof *m), snprintf(from->folder, sizeof from->folder, "%s/Scenarios/%s", game, place), snprintf(kind[0], sizeof kind[0], "%s", name), from->kind = kind, from->nkinds = 1;
    if (!wr2_load_object(from, 0, m)) return 0;
    if (m->nparts > 0 && m->nindex > 2) return 1;
    wr2_free_mesh(m);
    return 0;
}
static float where(const wr2_scenery *s, const wr2_mesh *m, float lo, float hi, float tall)    /* behind whom of them: where the picture is full at the height of a chest */
{
    const wr2_mesh_vertex *a = &m->vert[m->index[0]], *b = &m->vert[m->index[1]], *c = &m->vert[m->index[2]]; const float x[2] = {b->pos[0] - a->pos[0], c->pos[0] - a->pos[0]}, y[2] = {b->pos[1] - a->pos[1], c->pos[1] - a->pos[1]}, det = x[0] * y[1] - x[1] * y[0];
    wr2_picture q; float best = (lo + hi) / 2, most = -1; int i, j, k, n[48];
    if (fabsf(det) < 1 || !world_object_picture(s, &m->part[0], &q)) return best;
    for (i = 0; i < 48 && q.kind == 4; i++) for (n[i] = j = 0; j < 12; j++) {
        const float dx = lo + (hi - lo) * (i + .5f) / 48 - a->pos[0], dy = tall * (.15f + .06f * j) - a->pos[1], p = (dx * y[1] - x[1] * dy) / det, r = (x[0] * dy - dx * y[0]) / det; float uv[2]; int px, py;
        for (k = 0; k < 2; k++) uv[k] = a->uv[k] + p * (b->uv[k] - a->uv[k]) + r * (c->uv[k] - a->uv[k]), uv[k] -= floorf(uv[k]);
        px = (int)(uv[0] * q.w), py = (int)(uv[1] * q.h), px = px < q.w ? px : q.w - 1, py = py < q.h ? py : q.h - 1;
        n[i] += q.data[0][4 * ((size_t)py * q.w + px) + 3] >= 128;
    }
    for (i = 4; i < 44 && q.kind == 4; i++) { const float much = (float)(n[i - 2] + n[i - 1] + 2 * n[i] + n[i + 1] + n[i + 2]) - .06f * fabsf(i - 23.5f); if (much > most) most = much, best = lo + (hi - lo) * (i + .5f) / 48; }
    wr2_free_picture(&q);
    return best;
}
int n2folk(const char *game, const wr2_scenery *s, int kind, wr2_mesh *m, wr2_scenery *from, int *own)
{
    const char *name; wr2_mesh flat, f; float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, top = 0, one, x, back; int i, k, n;
    memset(m, 0, sizeof *m), *own = 0;
    if (s->game != 2 || kind < 0 || kind >= s->nkinds) return FOLK_NONE;
    name = s->kind[kind], name += *name == '&';
    n = same(name, "kuh2d") || same(name, "aust_rind") ? FOLK_COW : starts(name, "zusch") ? FOLK_PEOPLE : FOLK_NONE;
    if (!n || !world_object(s, kind, &flat)) return FOLK_NONE;
    for (i = 0; i < flat.nverts; i++) for (k = 0; k < 3; k++) lo[k] = fminf(lo[k], flat.vert[i].pos[k]), hi[k] = fmaxf(hi[k], flat.vert[i].pos[k]);
    if (flat.nparts < 1 || flat.nindex < 3 || !(hi[1] > 1)) { wr2_free_mesh(&flat); return FOLK_NONE; }
    if (n == FOLK_COW) {                                 /* as high as the flat one, whose horns the picture's edge is */
        wr2_free_mesh(&flat);
        if (!load(game, "Italien", "Kuhl1", from, m)) return FOLK_NONE;
        for (i = 0; i < m->nverts; i++) top = fmaxf(top, m->vert[i].pos[1]);
        for (one = (hi[1] - lo[1]) / fmaxf(top, 1) * (*s->kind[kind] == '&' ? .8f : 1), i = 0; i < m->nverts; i++) for (k = 0; k < 3; k++) m->vert[i].pos[k] = m->vert[i].pos[k] * one + (k == 1 ? lo[1] : 0);
        return FOLK_COW;
    }
    if (flat.nparts != 1 || hi[0] - lo[0] < 80) { wr2_free_mesh(&flat); return FOLK_NONE; }       /* nobody hides behind one alone */
    for (i = 0; name[i] && (name[i] < '0' || name[i] > '9'); i++) ;
    k = flag_of(s->name, name[i] ? name[i] - '0' + (int)strlen(s->name) + s->name[strlen(s->name) - 1] : 0);
    if (!load(game, "HHeimRing", g_flag[k].name, from, &f)) { wr2_free_mesh(&flat); return FOLK_NONE; }
    one = hi[1] / TALL, x = where(s, &flat, lo[0], hi[0], hi[1]);
    {
        const wr2_mesh_vertex *a = &flat.vert[flat.index[0]], *b = &flat.vert[flat.index[1]], *c = &flat.vert[flat.index[2]], *d = &f.vert[f.index[0]], *e = &f.vert[f.index[1]], *g = &f.vert[f.index[2]];
        const float front = (b->pos[0] - a->pos[0]) * (c->pos[1] - a->pos[1]) - (b->pos[1] - a->pos[1]) * (c->pos[0] - a->pos[0]), other = (e->pos[0] - d->pos[0]) * (g->pos[1] - d->pos[1]) - (e->pos[1] - d->pos[1]) * (g->pos[0] - d->pos[0]), look = front * other < 0 ? -1.f : 1.f;
        back = front > 0 ? hi[2] + 1.5f * one : lo[2] - 1.5f * one;      /* triangles that turn left look towards -z */
        m->vert = malloc((flat.nverts + f.nverts) * sizeof *m->vert), m->index = malloc((flat.nindex + f.nindex) * sizeof *m->index), m->part = malloc((1 + f.nparts) * sizeof *m->part);
        if (!m->vert || !m->index || !m->part) { wr2_free_mesh(&flat), wr2_free_mesh(&f), wr2_free_mesh(m); return FOLK_NONE; }
        memcpy(m->vert, flat.vert, flat.nverts * sizeof *m->vert), memcpy(m->index, flat.index, flat.nindex * sizeof *m->index), m->part[0] = flat.part[0], memcpy(m->part + 1, f.part, f.nparts * sizeof *m->part);
        for (i = 0; i < f.nverts; i++) { wr2_mesh_vertex *v = &m->vert[flat.nverts + i]; *v = f.vert[i], v->pos[0] = x + look * (v->pos[0] - g_flag[k].middle) * one, v->pos[1] = (v->pos[1] + HIPS) * one, v->pos[2] = back, memcpy(v->normal, flat.vert[0].normal, 12); }
        for (i = 0; i < f.nindex; i++) m->index[flat.nindex + i] = f.index[i] + (uint32_t)flat.nverts;
        for (i = 1; i <= f.nparts; i++) m->part[i].first += flat.nindex, m->part[i].cut = 1, m->part[i].lod = -1;
        m->nverts = flat.nverts + f.nverts, m->nindex = flat.nindex + f.nindex, m->nparts = 1 + f.nparts, *own = 1;
    }
    wr2_free_mesh(&flat), wr2_free_mesh(&f);
    return FOLK_PEOPLE;
}
