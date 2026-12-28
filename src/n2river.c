/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2river.h
 * The strip of water lies at the top of the picture MAUER and always runs lengthwise along v. So the two corners of a face with the same v lie across the stream:
 * joined over all faces they are its rungs, and from rung to rung goes the water, downhill. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "n2river.h"
#define STRIP .17f                                       /* so far down the picture the water goes */
typedef struct { float at[3]; int rung, stream; } spot;
typedef struct { float at[3], dir[3], way, wide, fast; int n, stream, next[2], nnext, seen; } rung;
typedef struct { int poly, c[3], low, high; } face;      /* low, high: rungs, by v */

static int is_wall(const char *a) { const char *b = "MAUER"; for (; *a && *b; a++, b++) if ((*a >= 'a' && *a <= 'z' ? *a - 32 : *a) != *b) return 0; return *a == *b; }
static int root(spot *k, int i, int stream) { for (;;) { int *u = stream ? &k[i].stream : &k[i].rung; if (*u == i) return i; i = *u; } }
static void join(spot *k, int a, int b, int stream) { a = root(k, a, stream), b = root(k, b, stream); if (stream) k[a].stream = b; else k[a].rung = b; }
static float apart(const float *a, const float *b) { return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); }
static uint8_t byte(float x) { return (uint8_t)(x < 0 ? 0 : x > 255 ? 255 : x + .5f); }
static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

static void walk(rung *r, int from)                      /* along the chain from one end: how far */
{
    int i = from, k;
    for (r[i].way = 0, r[i].seen = 1;;) {
        for (k = 0; k < r[i].nnext && r[r[i].next[k]].seen; k++) ;
        if (k == r[i].nnext) return;
        k = r[i].next[k], r[k].way = r[i].way + apart(r[i].at, r[k].at), r[k].seen = 1, i = k;
    }
}
int n2river_make(const wr2_scenery *s, n2sea *o)
{
    int i, j, k, l, m, nf = 0, ns = 0, nr = 0, room = 0, ok = 0; face *f = NULL; spot *p = NULL; rung *r = NULL; int *of = NULL; const int alps = s->name && strstr(s->name, "ustria");
    memset(o, 0, sizeof *o);
    if (s->game != 2) return 0;
    for (i = 0; i < s->nparts; i++) if (s->mat[s->part[i].mat].tex[0] < s->ntex && is_wall(s->tex[s->mat[s->part[i].mat].tex[0]])) room += s->part[i].npoly;
    if (room < 1 || room > s->npolys || !(f = malloc(room * sizeof *f)) || !(p = malloc(3 * (size_t)room * sizeof *p)) || !(r = calloc(3 * (size_t)room, sizeof *r)) || !(of = malloc(3 * (size_t)room * sizeof *of))) goto done;
    for (i = 0; i < s->nparts; i++) {
        if (s->mat[s->part[i].mat].tex[0] >= s->ntex || !is_wall(s->tex[s->mat[s->part[i].mat].tex[0]]) || (s->mat[s->part[i].mat].mode & 0xf0) >= 208) continue;
        for (j = s->part[i].poly; j < s->part[i].poly + s->part[i].npoly && j < s->npolys && nf < room; j++) {
            const wr2_vertex *c[3]; float a[3], b[3], n[3]; int wrong = 0, same = 0;
            for (k = 0; k < 3; k++) c[k] = &s->vert[s->index[3 * j + k]], wrong |= !(c[k]->uv[1] > -.01f && c[k]->uv[1] < STRIP && c[k]->uv[0] > .14f && c[k]->uv[0] < .86f);
            for (k = 0; k < 3; k++) wrong |= !(fabsf(c[k]->pos[0]) < 1e6f && fabsf(c[k]->pos[1]) < 1e6f && fabsf(c[k]->pos[2]) < 1e6f), same += fabsf(c[k]->uv[1] - c[(k + 1) % 3]->uv[1]) < .02f;
            for (k = 0; k < 3; k++) a[k] = c[1]->pos[k] - c[0]->pos[k], b[k] = c[2]->pos[k] - c[0]->pos[k];
            n[0] = a[1] * b[2] - a[2] * b[1], n[1] = a[2] * b[0] - a[0] * b[2], n[2] = a[0] * b[1] - a[1] * b[0];
            if (wrong || same != 1 || n[0] * n[0] + n[1] * n[1] + n[2] * n[2] < 1e4f) continue;           /* the strip's rest, and slivers */
            for (k = 0; k < 3; k++) {
                for (l = 0; l < ns && apart(p[l].at, c[k]->pos) > 1; l++) ;
                if (l == ns) memcpy(p[ns].at, c[k]->pos, 12), p[ns].rung = p[ns].stream = ns, ns++;
                f[nf].c[k] = l;
            }
            for (f[nf].poly = j, k = 0; k < 3; k++) {
                join(p, f[nf].c[k], f[nf].c[(k + 1) % 3], 1);
                if (fabsf(c[k]->uv[1] - c[(k + 1) % 3]->uv[1]) < .02f) join(p, f[nf].c[k], f[nf].c[(k + 1) % 3], 0);
            }
            nf++;
        }
    }
    if (!nf) goto done;
    for (i = 0; i < ns; i++) of[i] = -1;
    for (i = 0; i < ns; i++) {
        k = root(p, i, 0);
        if (of[k] < 0) r[nr].stream = root(p, i, 1), of[k] = nr++;
        for (l = 0; l < 3; l++) r[of[k]].at[l] += p[i].at[l];
        r[of[k]].n++;
    }
    for (i = 0; i < nr; i++) for (l = 0; l < 3; l++) r[i].at[l] /= r[i].n;
    for (i = 0; i < ns; i++) { k = of[root(p, i, 0)]; r[k].wide = fmaxf(r[k].wide, 2 * apart(p[i].at, r[k].at)); }
    for (i = 0; i < nf; i++) {
        float v[3], lo = 9, hi = -9;
        for (k = 0; k < 3; k++) { v[k] = s->vert[s->index[3 * f[i].poly + k]].uv[1]; if (v[k] < lo) lo = v[k], f[i].low = of[root(p, f[i].c[k], 0)]; if (v[k] > hi) hi = v[k], f[i].high = of[root(p, f[i].c[k], 0)]; }
        for (k = 0; k < 2; k++) {
            rung *a = &r[k ? f[i].high : f[i].low]; const int b = k ? f[i].low : f[i].high;
            for (l = 0; l < a->nnext && a->next[l] != b; l++) ;
            if (l == a->nnext && a->nnext < 2 && a != &r[b]) a->next[a->nnext++] = b;
        }
    }
    for (m = 0; m < nr; m++) {                           /* each stream */
        float wide = 0, slope = 0, top, vote = 0; int end = m, first = 1, lake;
        for (i = 0; i < m; i++) if (r[i].stream == r[m].stream) first = 0;
        if (!first) continue;
        for (i = 0; i < nr; i++) if (r[i].stream == r[m].stream) { wide = fmaxf(wide, r[i].wide); if (r[i].nnext == 1) end = i; }
        lake = wide > 600;
        walk(r, end);
        for (i = 0; i < nr; i++) if (r[i].stream == r[m].stream && !r[i].seen) walk(r, i);
        for (top = 0, i = 0; i < nr; i++) if (r[i].stream == r[m].stream) top = fmaxf(top, r[i].way);
        for (i = 0; i < nf; i++) if (r[f[i].low].stream == r[m].stream) {           /* downhill; where it is level as the picture lies, which is the same all along */
            const rung *a = &r[f[i].low], *b = &r[f[i].high]; const float on = b->way > a->way ? 1.f : -1.f;
            vote += on * (a->at[1] - b->at[1]) + on * .01f;
        }
        if (vote < 0) for (i = 0; i < nr; i++) if (r[i].stream == r[m].stream) r[i].way = top - r[i].way;
        for (i = 0; i < nr; i++) if (r[i].stream == r[m].stream) {
            float l_ = 0; const float *a = r[i].at, *b = r[i].at;
            for (k = 0; k < r[i].nnext; k++) { const rung *q = &r[r[i].next[k]]; if (fabsf(q->way - r[i].way) < 2 * apart(q->at, r[i].at) + 1) { if (q->way < r[i].way) a = q->at; else b = q->at; } }
            for (k = 0; k < 3; k++) r[i].dir[k] = b[k] - a[k], l_ += r[i].dir[k] * r[i].dir[k];
            if ((l_ = sqrtf(l_)) > 0) for (k = 0; k < 3; k++) r[i].dir[k] /= l_; else r[i].dir[0] = 1;
            slope = fmaxf(slope, -r[i].dir[1]);
        }
        for (i = 0; i < nr; i++) if (r[i].stream == r[m].stream) r[i].fast = slope > .5f || (lake && alps) ? 63.75f : lake ? 0 : limit((alps ? 13 : 5) + slope * 200, 5, 24);
    }
    if (!(o->vert = malloc(3 * (size_t)nf * sizeof *o->vert))) goto done;
    for (i = 0; i < nf; i++) for (k = 0; k < 3; k++) {
        wr2_vertex *v = &o->vert[o->nsea++]; const spot *q = &p[f[i].c[k]]; const rung *g = &r[of[root(p, f[i].c[k], 0)]]; float h = hypotf(g->dir[0], g->dir[2]), across; const rung *a = &r[f[i].low], *b = &r[f[i].high];
        *v = s->vert[s->index[3 * f[i].poly + k]];
        across = h > .05f ? ((q->at[0] - g->at[0]) * g->dir[2] - (q->at[2] - g->at[2]) * g->dir[0]) / h : 0;
        v->blend[0] = byte(v->uv[1] / STRIP * 255), v->blend[1] = byte(g->fast * 4), v->blend[2] = byte(across + 128);
        v->uv[1] = g->way;
        if (fabsf(a->way - b->way) > 1.5f * apart(a->at, b->at) + 5) { if (g->way > fminf(a->way, b->way) + 1) ; else v->uv[1] = fmaxf(a->way, b->way) + apart(a->at, b->at); }      /* a ring closes here */
        for (l = 0; l < 3; l++) v->light[2 - l] = byte(g->dir[l] * 127.5f + 127.5f);
    }
    ok = 1;
done:
    free(f), free(p), free(r), free(of);
    if (!ok) n2sea_free(o);
    return ok;
}
