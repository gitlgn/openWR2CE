/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see loose.h. A thing gives way as soon as the car's body touches it, however slow: it is put just outside the car and its point of
 * contact gets 1.4 times the car's speed there, shared by mass. After that it flies, bounces on its corners and falls asleep. Things do not push each other. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "loose.h"
#include "clip.h"
#define AWAKE 64

typedef struct { int known, n, nf; float p[64][3], lo[3], hi[3], mid[3] /* centre of mass */; uint16_t f[128][3]; } shape;       /* as in the file, not scaled */
typedef struct {
    int obj, state /* 0 where the game put it, 1 moves, 2 lies somewhere else */, fresh /* its last place differs from the one before */; unsigned since;
    const shape *body; float size, com[3] /* from the object's origin */, mass, inertia[3], drag, bounce, reach /* from the origin */;
    float pos[3] /* centre of mass */, m[3][3] /* right, up, forward */, vel[3], spin[3], old_pos[3], old_m[3][3], last[3] /* where it was after the last step */, rest /* s */, gone[3], turned[3] /* since rest began */, quiet /* s until it may be heard again */;
} thing;
struct loose { wr2_scenery *s; int n, awake[AWAKE], nawake; unsigned clock; thing *t; shape *body; loose_bang bang[16]; int nbangs; };

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }

int loose_kind(const wr2_scenery *s, int kind) { return s->prop[kind][1] >= 1 && s->prop[kind][1] <= 4; }

/* the body for kinds 3 and 4: Colli/<name>.cob if there is one, else the model's box */
static int body_of(const wr2_scenery *s, int kind, shape *b)
{
    static const uint16_t faces[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 6, 7}, {4, 7, 5}, {0, 4, 5}, {0, 5, 1}, {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 5, 7}, {1, 7, 3}};
    wr2_mesh m; char path[400]; uint8_t *f; int i, k, n = 0, len, any = 0; float low;
    if (!world_object(s, kind, &m)) return 0;
    for (i = 0; i < m.nparts; i++) if (m.part[i].lod <= 0) for (k = m.part[i].first; k < m.part[i].first + m.part[i].count; k++) { const float *p = m.vert[m.index[k]].pos; int c; for (c = 0; c < 3; c++) { if (!any || p[c] < b->lo[c]) b->lo[c] = p[c]; if (!any || p[c] > b->hi[c]) b->hi[c] = p[c]; } any = 1; }
    wr2_free_mesh(&m);
    if (!any) return 0;
    for (low = b->lo[1], k = 0; k < 3; k++) b->lo[k] = fminf(b->lo[k], -.5f), b->hi[k] = fmaxf(b->hi[k], .5f), b->mid[k] = k == 1 ? .7f * b->lo[k] + .3f * b->hi[k] : (b->lo[k] + b->hi[k]) / 2;
    snprintf(path, sizeof path, "%s/All/Colli/%s.cob", s->folder, s->kind[kind]);
    if ((f = wr2_load_file(path, &len))) {
        int32_t nv = 0, nt = 0;
        if (len >= 44) memcpy(&nv, f, 4), memcpy(&nt, f + 4, 4);
        if (nv > 3 && nv <= 64 && nt > 3 && nt <= 128 && 44 + 12 * nv + 18 * nt <= len) {
            memcpy(b->p, f + 44, 12 * (size_t)nv), memcpy(b->f, f + 44 + 12 * nv, 6 * (size_t)nt), n = nv, b->nf = nt;
            for (i = 0; i < 3 * nt; i++) if (b->f[i / 3][i % 3] >= nv) n = 0;
            for (i = 0; i < 3 * nv; i++) if (!(fabsf(b->p[i / 3][i % 3]) < 1e4f)) n = 0;
        }
        if (n) for (k = 0; k < 3; k++) { float lo, hi; memcpy(&lo, f + 20 + 8 * k, 4), memcpy(&hi, f + 24 + 8 * k, 4); if (fabsf(lo) < 1e4f && fabsf(hi) < 1e4f) b->mid[k] = k == 1 ? .7f * lo + .3f * hi : (lo + hi) / 2; }
        free(f);
    }
    if (!n) for (memcpy(b->f, faces, sizeof faces), b->nf = 12, n = 8, i = 0; i < 8; i++) for (k = 0; k < 3; k++) b->p[i][k] = i >> k & 1 ? b->hi[k] : k == 1 ? low : b->lo[k];        /* its real foot; the game lets it hang half a dm lower and so stand in the air */
    b->n = n;
    return 1;
}
/* cones and beacons have bodies of their own */
static void cone(shape *b)
{
    static const float p[5][3] = {{-2.5f, 0, 2.5f}, {2.5f, 0, 2.5f}, {2.5f, 0, -2.5f}, {-2.5f, 0, -2.5f}, {0, 7.5f, 0}}; static const uint16_t f[6][3] = {{0, 2, 1}, {0, 3, 2}, {4, 0, 1}, {4, 1, 2}, {4, 2, 3}, {4, 3, 0}};
    memcpy(b->p, p, sizeof p), memcpy(b->f, f, sizeof f), b->n = 5, b->nf = 6, b->mid[1] = 3.2f;
}
static void beacon(shape *b)
{
    static const float p[6][3] = {{-12.5f, 0, 3.5f}, {12.5f, 0, 3.5f}, {12.5f, 0, -3.5f}, {-12.5f, 0, -3.5f}, {-12.5f, 15, 0}, {12.5f, 15, 0}}; static const uint16_t f[8][3] = {{0, 2, 1}, {0, 3, 2}, {4, 2, 3}, {4, 5, 2}, {5, 4, 0}, {5, 0, 1}, {4, 3, 0}, {5, 1, 2}};
    memcpy(b->p, p, sizeof p), memcpy(b->f, f, sizeof f), b->n = 6, b->nf = 8, b->mid[1] = 6;
}

loose *loose_make(wr2_scenery *s)
{
    loose *l = calloc(1, sizeof *l); int i, k, r;
    if (!l || !(l->body = calloc((size_t)s->nkinds + 1, sizeof *l->body)) || !(l->t = calloc((size_t)s->nobjs + 1, sizeof *l->t))) { loose_free(l); return NULL; }
    for (l->s = s, i = 0; i < s->nobjs; i++) {
        const wr2_object *o = &s->obj[i]; thing *t = &l->t[l->n]; shape *b; int give; float x[3];
        if (o->kind < 0 || o->kind >= s->nkinds || !loose_kind(s, o->kind) || !(o->size > 1e-3f)) continue;
        b = &l->body[o->kind], give = s->prop[o->kind][1];
        if (!b->known) { b->known = 1; if (give == 1) cone(b); else if (give == 2) beacon(b); else if (!body_of(s, o->kind, b)) b->known = -1; }
        if (b->known < 0) continue;
        t->obj = i, t->body = b, t->size = o->size, t->drag = give == 1 ? .01f : give == 2 ? .1f : 1.5f, t->bounce = give == 4 ? .05f : .33f;
        if (give < 3) t->mass = give == 1 ? 5.f : 50.f, t->inertia[0] = t->inertia[1] = t->inertia[2] = give == 1 ? .8f : 50.f;
        else {
            for (k = 0; k < 3; k++) x[k] = fmaxf(.1f, (b->hi[k] - b->lo[k]) * o->size * .1f);
            t->mass = s->prop[o->kind][2] ? s->prop[o->kind][2] : 8 * sqrtf(50 * x[0] * x[1] * x[2]);
            for (k = 0; k < 3; k++) r = (k + 1) % 3, t->inertia[k] = (dot(x, x) - x[k] * x[k]) * t->mass / 12;
        }
        for (k = 0; k < b->n; k++) t->reach = fmaxf(t->reach, sqrtf(dot(b->p[k], b->p[k])) * o->size);
        for (k = 0; k < 3; k++) t->com[k] = b->mid[k] * o->size, memcpy(t->m[k], o->m + 3 * k, 12);
        for (k = 0; k < 3; k++) for (t->pos[k] = o->pos[k], r = 0; r < 3; r++) t->pos[k] += t->m[r][k] * t->com[r];
        memcpy(t->old_pos, t->pos, 12), memcpy(t->last, t->pos, 12), memcpy(t->old_m, t->m, sizeof t->m), l->n++;
    }
    return l;
}
void loose_free(loose *l) { if (l) free(l->t), free(l->body), free(l); }

static void origin(const thing *t, float *o) { int i, k; for (k = 0; k < 3; k++) for (o[k] = t->pos[k], i = 0; i < 3; i++) o[k] -= t->m[i][k] * t->com[i]; }
static void corner(const thing *t, int i, float *o) { int j, k; for (k = 0; k < 3; k++) for (o[k] = t->pos[k], j = 0; j < 3; j++) o[k] += t->m[j][k] * (t->body->p[i][j] * t->size - t->com[j]); }
int loose_heavy(const loose *l, int *from, float least, float (*at)[3], int most)
{
    while (*from >= 0 && *from < l->n) {
        const thing *t = &l->t[(*from)++]; int i;
        if (t->mass < least || t->state || t->body->n > most) continue;
        for (i = 0; i < t->body->n; i++) corner(t, i, at[i]);
        return t->body->n;
    }
    return 0;
}
/* the thing's faces are cut off at those of the car; the middle of what is left, by area, is where they touch */
static int touches(const thing *t, const loose_car *c, float at[3])
{
    float p[64][3], sum[3] = {0}, all = 0; int i, j, k, f;
    for (i = 0; i < t->body->n; i++) { float w[3]; for (corner(t, i, w), k = 0; k < 3; k++) w[k] -= c->from[k]; for (k = 0; k < 3; k++) p[i][k] = dot(c->axis[k], w); }
    for (i = 0; i < t->body->nf; i++) {
        float buf[2][25][3], (*a)[3] = buf[0], (*b)[3] = buf[1]; int n = 3; void *swap;
        for (j = 0; j < 3; j++) memcpy(a[j], p[t->body->f[i][j]], 12);
        for (f = 0; f < c->nfaces && n > 2 && n < 24; f++) n = cut((const float (*)[3])a, n, c->hull[c->face[f][0]], c->side[f], b), swap = a, a = b, b = swap;
        for (j = 1; j < n - 1; j++) {
            float u[3], v[3], w[3], x;
            for (k = 0; k < 3; k++) u[k] = a[j][k] - a[0][k], v[k] = a[j + 1][k] - a[0][k];
            for (cross(u, v, w), x = sqrtf(dot(w, w)), all += 3 * x, k = 0; k < 3; k++) sum[k] += (a[0][k] + a[j][k] + a[j + 1][k]) * x;
        }
    }
    if (!(all >= 1e-4f)) return 0;
    for (k = 0; k < 3; k++) for (at[k] = c->from[k], i = 0; i < 3; i++) at[k] += c->axis[i][k] * sum[i] / all;
    return 1;
}

static void speed_at(const float *vel, const float *spin, const float *r, float *v) { int k; for (cross(spin, r, v), k = 0; k < 3; k++) v[k] = v[k] * .1f + vel[k]; }
/* a push p (kg m/s) at r (dm) */
static void push(float *vel, float *spin, const float (*m)[3], const float *inertia, float mass, const float *r, const float *p)
{
    float turn[3]; int i, k;
    for (cross(r, p, turn), k = 0; k < 3; k++) vel[k] += p[k] / mass;
    for (i = 0; i < 3; i++) { float x = dot(turn, m[i]) * .1f / inertia[i]; for (k = 0; k < 3; k++) spin[k] += m[i][k] * x; }
}
/* the push that changes the speed at r by dv */
static void push_for(const float (*m)[3], const float *inertia, float mass, const float *r, const float *dv, float *p)
{
    static const float none[3]; float a[3][3], x[3], det; int i;
    for (i = 0; i < 3; i++) { float vel[3] = {0}, spin[3] = {0}, one[3] = {0}; one[i] = 1, push(vel, spin, m, inertia, mass, r, one), speed_at(vel, spin, r, a[i]); }      /* columns; three equations */
    cross(a[1], a[2], x), det = dot(a[0], x), memcpy(p, none, 12);
    if (!(fabsf(det) > 1e-30f)) return;
    p[0] = dot(dv, x) / det, cross(a[2], a[0], x), p[1] = dot(dv, x) / det, cross(a[0], a[1], x), p[2] = dot(dv, x) / det;
}

static void still(loose *l, int slot) { thing *t = &l->t[l->awake[slot]]; t->state = 2, l->awake[slot] = l->awake[--l->nawake], memset(t->vel, 0, 12), memset(t->spin, 0, 12); }
static void wake(loose *l, const ground *g, int i)
{
    thing *t = &l->t[i]; int j, k, oldest = 0; float at[3], top = -1e30f; ground_hit h;
    t->since = ++l->clock;
    if (t->state == 1) return;
    if (l->nawake == AWAKE) { for (j = 1; j < AWAKE; j++) if (l->t[l->awake[j]].since < l->t[l->awake[oldest]].since) oldest = j; still(l, oldest); }
    for (origin(t, at), j = 0; j < t->body->n; j++) { float p[3]; corner(t, j, p), top = fmaxf(top, p[1]); }
    t->state = 1, t->fresh = 1, t->rest = 0, memset(t->gone, 0, 12), memset(t->turned, 0, 12), memcpy(t->last, t->pos, 12), l->awake[l->nawake++] = i;
    memcpy(at, t->pos, 12), at[1] += 10;
    if (ground_ray(g, at, t->pos, &h) && h.object < 0 && h.normal[1] > .5f) t->pos[1] += (1 - h.t) * 10 + .3f, memcpy(t->last, t->pos, 12);       /* flat ones on a slope: the middle is in the ground, it would fall for ever */
    origin(t, at);
    for (j = 0; j < l->n && l->nawake < AWAKE; j++) if (l->t[j].state != 1) {              /* what stands on it falls. Not so in the game */
        float o[3], d[3], x[2]; for (origin(&l->t[j], o), k = 0; k < 3; k++) d[k] = o[k] - at[k];
        if (fabsf(o[1] - top) > 2 || t->body->hi[0] <= 0) continue;
        x[0] = dot(d, t->m[0]) / t->size, x[1] = dot(d, t->m[2]) / t->size;
        if (x[0] > t->body->lo[0] && x[0] < t->body->hi[0] && x[1] > t->body->lo[2] && x[1] < t->body->hi[2]) wake(l, g, j);
    }
}

static void heard(loose *l, thing *t, int bounced, const float *at, float hard)
{
    loose_bang *b = &l->bang[l->nbangs];
    if (hard < 5 || t->quiet > 0 || l->nbangs == 16) return;
    l->nbangs++, t->quiet = .2f, b->kind = l->s->obj[t->obj].kind, b->bounced = bounced, b->hard = hard, memcpy(b->at, at, 12);
}
int loose_bangs(loose *l, loose_bang *o, int most) { int n = l->nbangs < most ? l->nbangs : most; memcpy(o, l->bang, (size_t)n * sizeof *o), l->nbangs = 0; return n; }

/* moved out along the line from the car, by halves; then the speeds */
static int hit(loose *l, const ground *g, int i, loose_car *c, float reach)
{
    thing *t = &l->t[i]; float o[3], d[3], at[3], in[3], out[3], r[3], q[3], v[3], w[3], dv[3], p[3], len; int k, n;
    for (origin(t, o), k = 0; k < 3; k++) d[k] = o[k] - c->from[k];
    if (dot(d, d) >= (reach + t->reach) * (reach + t->reach) || !touches(t, c, at)) return 0;
    wake(l, g, i), len = fmaxf(sqrtf(dot(d, d)), 1e-3f);
    for (k = 0; k < 3; k++) in[k] = t->pos[k], out[k] = in[k] + d[k] / len * (reach + t->reach) - d[k];
    for (n = 0; n < 8; n++) { for (k = 0; k < 3; k++) t->pos[k] = (in[k] + out[k]) / 2; memcpy(touches(t, c, at) ? in : out, t->pos, 12); }
    for (memcpy(t->pos, out, 12), k = 0; k < 3; k++) r[k] = at[k] - c->pos[k], q[k] = at[k] - t->pos[k];
    for (speed_at(c->vel, c->spin, r, v), speed_at(t->vel, t->spin, q, w), k = 0; k < 3; k++) dv[k] = 1.4f * (v[k] - w[k]) * c->mass / (c->mass + t->mass);
    push_for((const float (*)[3])t->m, t->inertia, t->mass, q, dv, p), push(t->vel, t->spin, (const float (*)[3])t->m, t->inertia, t->mass, q, p);
    heard(l, t, 0, at, sqrtf(dot(t->vel, t->vel)));
    for (k = 0; k < 3; k++) dv[k] *= -t->mass / c->mass;
    if (dot(dv, dv) > dot(c->by, c->by)) memcpy(c->by, dv, 12), memcpy(c->struck, at, 12);
    push_for((const float (*)[3])c->axis, c->inertia, c->mass, r, dv, p), push(c->vel, c->spin, (const float (*)[3])c->axis, c->inertia, c->mass, r, p);
    return 1;
}

typedef struct { float r[3], n[3], to, push, side[3]; } corner_hit;
/* it bounces on up to six corners and rubs there */
static void bounce(thing *t, corner_hit *h, int n)
{
    int i, k, round; float v[3], p[3], a[3], x, y;
    for (i = 0; i < n; i++) speed_at(t->vel, t->spin, h[i].r, v), h[i].to = -t->bounce * fminf(0, dot(v, h[i].n));
    for (round = 0; round < 24; round++) for (i = 0; i < n; i++) for (k = 0; k < 2; k++) {
        corner_hit *c = &h[i]; float dir[3], vel[3] = {0}, spin[3] = {0}; int j;
        speed_at(t->vel, t->spin, c->r, v), x = dot(v, c->n);
        if (!k) memcpy(dir, c->n, 12);
        else { for (j = 0; j < 3; j++) dir[j] = v[j] - x * c->n[j]; if ((y = sqrtf(dot(dir, dir))) < 1e-6f) continue; for (j = 0; j < 3; j++) dir[j] /= y; }
        push(vel, spin, (const float (*)[3])t->m, t->inertia, t->mass, c->r, dir), speed_at(vel, spin, c->r, a), y = dot(a, dir);
        if (!(y > 0)) continue;
        if (!k) y = (c->to - x) / y, x = c->push, c->push = fmaxf(0, x + y), x = c->push - x; else x = -dot(v, dir) / y;
        if (k) {
            float was[3], l; memcpy(was, c->side, 12);
            for (j = 0; j < 3; j++) c->side[j] += dir[j] * x;
            if ((l = sqrtf(dot(c->side, c->side))) > .85f * c->push) for (j = 0; j < 3; j++) c->side[j] *= .85f * c->push / l;
            for (j = 0; j < 3; j++) p[j] = c->side[j] - was[j];
        } else for (j = 0; j < 3; j++) p[j] = dir[j] * x;
        push(t->vel, t->spin, (const float (*)[3])t->m, t->inertia, t->mass, c->r, p);
    }
}
/* one step; 1 = it has lain still for four seconds */
static int move(loose *l, thing *t, const ground *g, float dt)
{
    float was[3], len, x, a[3], out[3] = {0}, at[6][3]; ground_hit h; corner_hit c[6]; int i, k, n = 0;
    memcpy(was, t->last, 12), t->quiet = fmaxf(0, t->quiet - dt);
    for (k = 0; k < 3; k++) t->pos[k] += t->vel[k] * dt * 10;
    if ((len = sqrtf(dot(t->spin, t->spin))) > 1e-6f) for (i = 0; i < 3; i++) {
        const float s = sinf(len * dt) / len, q = (1 - cosf(len * dt)) / len / len; float d[3], e[3];
        for (cross(t->spin, t->m[i], d), cross(t->spin, d, e), k = 0; k < 3; k++) t->m[i][k] += s * d[k] + q * e[k];
    }
    for (i = 0; i < 2; i++) { for (x = i ? dot(t->m[1], t->m[0]) : 0, k = 0; k < 3; k++) t->m[i][k] -= x * t->m[0][k]; for (len = sqrtf(dot(t->m[i], t->m[i])), k = 0; k < 3; k++) t->m[i][k] /= len; }
    cross(t->m[0], t->m[1], a), x = dot(a, t->m[2]) < 0 ? -1.f : 1.f;
    for (k = 0; k < 3; k++) t->m[2][k] = a[k] * x;
    if (ground_ray(g, was, t->pos, &h)) for (k = 0; k < 3; k++) t->pos[k] = was[k] + (t->pos[k] - was[k]) * h.t + h.normal[k] * .1f;       /* its middle never goes through anything */
    for (i = 0; i < t->body->n && n < 6; i++) {
        float d[3], deep;
        if (corner(t, i, at[n]), !ground_ray(g, t->pos, at[n], &h)) continue;
        for (k = 0; k < 3; k++) d[k] = (t->pos[k] - at[n][k]) * (1 - h.t);
        for (memset(&c[n], 0, sizeof *c), memcpy(c[n].n, h.normal, 12), deep = dot(d, h.normal), k = 0; k < 3; k++) c[n].r[k] = at[n][k] - t->pos[k], out[k] += h.normal[k] * deep;
        n++;
    }
    if (n) {
        for (k = 0; k < 3; k++) a[k] = t->pos[k], t->pos[k] += out[k] / n;
        if (ground_ray(g, a, t->pos, &h)) memcpy(t->pos, a, 12);         /* out of one thing, but not into the next */
        for (memcpy(a, t->vel, 12), bounce(t, c, n), k = 0; k < 3; k++) a[k] -= t->vel[k];
        heard(l, t, 1, t->pos, sqrtf(dot(a, a)));
    }
    for (x = 0, k = 0; k < 3; k++) a[k] = t->pos[k] - t->last[k], x += a[k] * a[k], t->gone[k] += a[k], t->turned[k] += t->spin[k] * dt;
    if (n && x < dt * dt && dot(t->spin, t->spin) < .25f) t->rest += dt;               /* it only creeps. Not so in the game */
    else if (dot(t->turned, t->turned) > .01f || dot(t->gone, t->gone) > 1.5f * 1.5f) t->rest = 0, memset(t->gone, 0, 12), memset(t->turned, 0, 12); else t->rest += dt;
    for (len = sqrtf(dot(t->vel, t->vel)), k = 0; k < 3; k++) t->vel[k] *= fmaxf(0, 1 - dt / t->mass * .6f * t->drag * len), t->spin[k] *= 1 - .1f * dt;
    memcpy(t->last, t->pos, 12), t->vel[1] -= 9.81f * dt, t->fresh = 1;
    if (loose_level && loose_level(g, t->pos, &x)) {     /* half out of the water, or if it is heavy for its size only just */
        const float high = fmaxf(1, (t->body->hi[1] - t->body->lo[1]) * t->size * .5f), up = fminf(1.6f, (x - t->pos[1]) / high * (t->mass > 150 ? .8f : 1.4f));
        for (t->vel[1] += 9.81f * up * dt, k = 0; k < 3; k++) t->vel[k] *= 1 - 1.5f * dt, t->spin[k] *= 1 - 1.2f * dt;
    }
    return t->rest > 4 || t->pos[1] < -4000 || !(fabsf(t->pos[0]) + fabsf(t->pos[2]) < 1e6f);
}

int loose_strong; int (*loose_level)(const ground *g, const float at[3], float *level);
/* our own, in the game they go through each other: one that flies takes others with it. As if both were balls, for the push alone */
static void knock(loose *l, const ground *g, thing *a)
{
    int i, k; float d[3], v[3], len, fast, by, turn[3];
    if (dot(a->vel, a->vel) < 9) return;
    for (i = 0; i < l->n && l->nawake < AWAKE; i++) {
        thing *b = &l->t[i]; const float near_ = .5f * (a->reach + b->reach);
        if (b == a || fabsf(b->pos[0] - a->pos[0]) > near_ || fabsf(b->pos[2] - a->pos[2]) > near_) continue;
        for (k = 0; k < 3; k++) d[k] = b->pos[k] - a->pos[k];
        if ((len = sqrtf(dot(d, d))) > near_ || len < .01f) continue;
        for (k = 0; k < 3; k++) d[k] /= len, v[k] = a->vel[k] - (b->state == 1 ? b->vel[k] : 0);
        if ((fast = dot(v, d)) < 1.5f) continue;
        for (wake(l, g, i), by = 1.3f * fast / (1 / a->mass + 1 / b->mass), k = 0; k < 3; k++) a->vel[k] -= d[k] * by / a->mass, b->vel[k] += (d[k] + (k == 1) * .15f) * by / b->mass;
        turn[0] = d[2], turn[1] = .3f, turn[2] = -d[0], fast = fminf(9, by / b->mass * 5 / fmaxf(b->reach, 3));
        for (k = 0; k < 3; k++) b->spin[k] += turn[k] * fast;
        heard(l, b, 0, b->pos, by / b->mass);
    }
}
int loose_step(loose *l, const ground *g, loose_car *c, float dt)
{
    int i, k, hits = 0; float reach = 0, p[8][3], side[6][3] = {{0}}; uint16_t face[6][3] = {{0}};
    for (i = 0; dt > 0 && i < l->n; i++) if (l->t[i].fresh) memcpy(l->t[i].old_pos, l->t[i].pos, 12), memcpy(l->t[i].old_m, l->t[i].m, sizeof l->t[i].m), l->t[i].fresh = l->t[i].state == 1;
    if (c) {
        loose_car b = *c; memset(b.by, 0, 12);
        if (!b.nfaces) {
            for (i = 0; i < 8; i++) for (k = 0; k < 3; k++) p[i][k] = i >> k & 1 ? c->hi[k] : c->lo[k];
            for (i = 0; i < 6; i++) side[i][i / 2] = i & 1 ? 1.f : -1.f, face[i][0] = i & 1 ? 7 : 0;
            b.nhull = 8, b.nfaces = 6, b.hull = (const float (*)[3])p, b.face = (const uint16_t (*)[3])face, b.side = (const float (*)[3])side, memcpy(b.from, c->pos, 12);
        }
        for (i = 0; i < b.nhull; i++) reach = fmaxf(reach, dot(b.hull[i], b.hull[i]));
        for (reach = sqrtf(reach), i = 0; i < l->n; i++) hits += hit(l, g, i, &b, reach);
        memcpy(c->vel, b.vel, 12), memcpy(c->spin, b.spin, 12), memcpy(c->struck, b.struck, 12), memcpy(c->by, b.by, 12);
    }
    if (loose_strong && dt > 0) for (i = l->nawake - 1; i >= 0; i--) knock(l, g, &l->t[l->awake[i]]);
    for (i = l->nawake - 1; dt > 0 && i >= 0; i--) if (move(l, &l->t[l->awake[i]], g, dt)) still(l, i);
    return hits;
}
void loose_show(loose *l, float x)
{
    int i, j, k;
    for (i = 0; i < l->n; i++) {
        thing *t = &l->t[i]; wr2_object *o; float m[3][3], len;
        if (!t->fresh) continue;
        for (o = &l->s->obj[t->obj], j = 0; j < 3; j++) { for (k = 0; k < 3; k++) m[j][k] = t->old_m[j][k] + (t->m[j][k] - t->old_m[j][k]) * x; for (len = sqrtf(dot(m[j], m[j])), k = 0; k < 3; k++) o->m[3 * j + k] = m[j][k] /= len; }
        for (k = 0; k < 3; k++) for (o->pos[k] = t->old_pos[k] + (t->pos[k] - t->old_pos[k]) * x, j = 0; j < 3; j++) o->pos[k] -= m[j][k] * t->com[j];
    }
}
void loose_look(const loose *l, const ground *g, loose_count *c)
{
    int i;
    for (memset(c, 0, sizeof *c), c->n = l->n, c->awake = l->nawake, c->lowest = 1e9f, i = 0; i < l->n; i++) if (l->t[i].state) {
        const thing *t = &l->t[i]; float to[3]; ground_hit h;
        memcpy(to, t->pos, 12), to[1] -= 100, c->moved++, c->fastest = fmaxf(c->fastest, sqrtf(dot(t->vel, t->vel))), c->lowest = fminf(c->lowest, ground_ray(g, t->pos, to, &h) ? h.t * 100 : t->state == 1 ? 100 : -1);
    }
}
