/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see loose.h. Boxes that meet: the axis on which they overlap least; then impulses at the points of contact, a few rounds. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "loose.h"
#define AWAKE   64
#define TOUCHES 1024
#define ROUNDS  8
#define LIGHT   500.f                                    /* kg: what weighs less slows the car and turns it aside, but neither lifts nor tips it */
#define FOOT    14.f                                     /* dm: a car reaches no higher; of a mast it meets only the foot */

typedef struct { float mid[3], ax[3][3], half[3]; } box;
typedef struct {
    int obj, state /* 0 where the game put it, 1 moves, 2 lies somewhere else */, slow /* steps */, fresh /* its last place differs from the one before */; unsigned since;
    float size, mid[3], half[3], foot[3], foot_half[3];  /* box and its lower part, from the object's origin */
    float mass, inertia[3], reach;
    float pos[3], m[3][3] /* axes of the box in the world */, vel[3], spin[3], old_pos[3], old_m[3][3], safe[3] /* where its middle last was, nothing between here and there */;
} thing;
struct loose { wr2_scenery *s; int n, awake[AWAKE], nawake; unsigned clock; thing *t; };
typedef struct { int a, b /* numbers in t; -1 the ground or something that stands fast, -2 the car */; float ra[3], rb[3], normal[3] /* towards a */, side[2][3], deep, to /* speed wanted along the normal */, sum[3]; int light; } touch;

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }

int loose_kind(const wr2_scenery *s, int kind) { return s->prop[kind][1] >= 2 && s->prop[kind][1] <= 4 && s->prop[kind][0] != 3 && s->prop[kind][2] > 0; }

/* a model's box, and that of what lies below the height of a car */
static int boxes(const wr2_scenery *s, int kind, float up, float all[2][3], float low[2][3])
{
    wr2_mesh m; int i, k, c, e, n = 0, nl = 0; float top;
    if (!wr2_load_object(s, kind, &m)) return 0;
    for (e = 0; e < 2; e++) for (i = 0; i < m.nparts; i++) if (m.part[i].lod <= 0) for (k = m.part[i].first; k < m.part[i].first + m.part[i].count / 3 * 3; k++) {
        const float *a = m.vert[m.index[k]].pos, *b = m.vert[m.index[k % 3 == 2 ? k - 2 : k + 1]].pos; float p[3], q;
        if (!e) { for (c = 0; c < 3; c++) { if (!n || a[c] < all[0][c]) all[0][c] = a[c]; if (!n || a[c] > all[1][c]) all[1][c] = a[c]; } n++; continue; }
        top = all[0][1] + up;
        if (a[1] > top && b[1] > top) continue;
        q = a[1] > top ? (top - a[1]) / (b[1] - a[1]) : 0;
        for (c = 0; c < 3; c++) p[c] = a[c] + (b[c] - a[c]) * q;
        for (c = 0; c < 3; c++) { if (!nl || p[c] < low[0][c]) low[0][c] = p[c]; if (!nl || p[c] > low[1][c]) low[1][c] = p[c]; } nl++;
        q = b[1] > top && a[1] < top ? (top - a[1]) / (b[1] - a[1]) : 0;
        for (c = 0; c < 3; c++) p[c] = a[c] + (b[c] - a[c]) * q, low[0][c] = fminf(low[0][c], p[c]), low[1][c] = fmaxf(low[1][c], p[c]);
    }
    wr2_free_mesh(&m);
    return n && nl;
}
loose *loose_make(wr2_scenery *s)
{
    typedef struct { int known; float up, all[2][3], low[2][3]; } shape;
    loose *l = calloc(1, sizeof *l); shape *q = calloc((size_t)s->nkinds + 1, sizeof *q); int i, k, r;
    if (!l || !q || !(l->t = calloc((size_t)s->nobjs + 1, sizeof *l->t))) { free(q), loose_free(l); return NULL; }
    for (l->s = s, i = 0; i < s->nobjs; i++) {
        const wr2_object *o = &s->obj[i]; thing *t = &l->t[l->n]; shape *b;
        if (o->kind < 0 || o->kind >= s->nkinds || !loose_kind(s, o->kind) || !(o->size > 1e-3f)) continue;
        b = &q[o->kind];
        if (!b->known) b->known = boxes(s, o->kind, FOOT / o->size, b->all, b->low) ? 1 : -1;
        if (b->known < 0) continue;
        t->obj = i, t->size = o->size, t->mass = s->prop[o->kind][2];
        for (k = 0; k < 3; k++) {
            t->mid[k] = (b->all[0][k] + b->all[1][k]) / 2 * o->size, t->half[k] = fmaxf((b->all[1][k] - b->all[0][k]) / 2 * o->size, .4f);
            t->foot[k] = (b->low[0][k] + b->low[1][k]) / 2 * o->size, t->foot_half[k] = fmaxf((b->low[1][k] - b->low[0][k]) / 2 * o->size, .4f);
            memcpy(t->m[k], o->m + 3 * k, 12);
        }
        for (k = 0; k < 3; k++) { for (t->pos[k] = o->pos[k], r = 0; r < 3; r++) t->pos[k] += t->m[r][k] * t->mid[r]; r = (k + 1) % 3, t->inertia[k] = t->mass / 300 * (t->half[r] * t->half[r] + t->half[(k + 2) % 3] * t->half[(k + 2) % 3]); }
        t->reach = sqrtf(dot(t->half, t->half)), memcpy(t->old_pos, t->pos, 12), memcpy(t->safe, t->pos, 12), memcpy(t->old_m, t->m, sizeof t->m), l->n++;
    }
    free(q);
    return l;
}
void loose_free(loose *l) { if (l) free(l->t), free(l); }

static void foot_box(const thing *t, box *b)
{
    int i, k;
    memcpy(b->ax, t->m, sizeof b->ax), memcpy(b->half, t->foot_half, 12);
    for (k = 0; k < 3; k++) for (b->mid[k] = t->pos[k], i = 0; i < 3; i++) b->mid[k] += t->m[i][k] * (t->foot[i] - t->mid[i]);
}
static float wide(const box *b, const float *n) { return fabsf(dot(b->ax[0], n)) * b->half[0] + fabsf(dot(b->ax[1], n)) * b->half[1] + fabsf(dot(b->ax[2], n)) * b->half[2]; }
/* do they overlap? closing: how far a has come towards b in this step. at: the points, how deep each; normal: towards a */
static int meet(const box *a, const box *b, const float *closing, float margin, float at[8][3], float deep[8], float *normal)
{
    float d[3], best = 1e30f; int i, k, j, n = 0;
    for (k = 0; k < 3; k++) d[k] = a->mid[k] - b->mid[k];
    for (i = 0; i < 15; i++) {
        float x[3], l, over, score;
        if (i < 6) memcpy(x, i < 3 ? a->ax[i] : b->ax[i - 3], 12);
        else { cross(a->ax[(i - 6) / 3], b->ax[(i - 6) % 3], x), l = sqrtf(dot(x, x)); if (l < .1f) continue; for (k = 0; k < 3; k++) x[k] /= l; }
        l = dot(d, x), over = wide(a, x) + wide(b, x) - fabsf(l);
        if (over < -margin) return 0;
        if (l < 0) for (k = 0; k < 3; k++) x[k] = -x[k];
        score = over - fmaxf(0, -dot(closing, x)) + (i >= 6 ? .3f : 0);
        if (score < best) best = score, memcpy(normal, x, 12);
    }
    for (j = 0; j < 2; j++) for (i = 0; i < 8 && n < 8; i++) {      /* corners of the one inside the other */
        const box *p = j ? b : a, *q = j ? a : b; float c[3], r[3], in = 0;
        for (k = 0; k < 3; k++) c[k] = p->mid[k] + (i & 1 ? 1.f : -1.f) * p->ax[0][k] * p->half[0] + (i & 2 ? 1 : -1) * p->ax[1][k] * p->half[1] + (i & 4 ? 1 : -1) * p->ax[2][k] * p->half[2], r[k] = c[k] - q->mid[k];
        for (k = 0; k < 3; k++) in = fmaxf(in, fabsf(dot(r, q->ax[k])) - q->half[k]);
        if (in > .3f) continue;
        deep[n] = wide(q, normal) - dot(r, normal) * (j ? -1 : 1), memcpy(at[n++], c, 12);
    }
    if (!n) {                                            /* two edges: the middle between the outermost points */
        float p[3], q[3];
        for (k = 0; k < 3; k++) p[k] = a->mid[k], q[k] = b->mid[k];
        for (i = 0; i < 3; i++) { float u = dot(a->ax[i], normal), v = dot(b->ax[i], normal); for (k = 0; k < 3; k++) p[k] -= (fabsf(u) < .02f ? 0.f : u > 0 ? 1.f : -1.f) * a->ax[i][k] * a->half[i], q[k] += (fabsf(v) < .02f ? 0.f : v > 0 ? 1.f : -1.f) * b->ax[i][k] * b->half[i]; }
        for (k = 0; k < 3; k++) at[0][k] = (p[k] + q[k]) / 2;
        deep[0] = wide(a, normal) + wide(b, normal) - dot(d, normal), n = 1;
    }
    return n;
}

static void rest(loose *l, int slot) { thing *t = &l->t[l->awake[slot]]; t->state = 2, l->awake[slot] = l->awake[--l->nawake], memset(t->vel, 0, 12), memset(t->spin, 0, 12); }
static void wake(loose *l, int i)
{
    thing *t = &l->t[i], *o; int j, k, oldest = 0; box a, b; float at[8][3], deep[8], n[3]; static const float still[3];
    if (t->state == 1) return;
    if (l->nawake == AWAKE) { for (j = 1; j < AWAKE; j++) if (l->t[l->awake[j]].since < l->t[l->awake[oldest]].since) oldest = j; rest(l, oldest); }
    t->state = 1, t->slow = 0, t->since = ++l->clock, l->awake[l->nawake++] = i;
    for (foot_box(t, &a), j = 0; j < l->n; j++) if ((o = &l->t[j])->state != 1 && o->pos[1] > t->pos[1]) {        /* what stands on it must fall */
        float d[3]; for (k = 0; k < 3; k++) d[k] = o->pos[k] - t->pos[k];
        if (dot(d, d) > (o->reach + t->reach) * (o->reach + t->reach) || l->nawake == AWAKE) continue;
        if (foot_box(o, &b), meet(&a, &b, still, .5f, at, deep, n)) wake(l, j);
    }
}

/* ---- speeds of what takes part in a touch; the ground has none */
static void speed(const loose *l, const loose_car *c, int i, const float *r, float *v)
{
    const float *vel, *spin; int k;
    if (i == -1 || (i >= 0 && l->t[i].state != 1)) { v[0] = v[1] = v[2] = 0; return; }
    vel = i < 0 ? c->vel : l->t[i].vel, spin = i < 0 ? c->spin : l->t[i].spin, cross(spin, r, v);
    for (k = 0; k < 3; k++) v[k] = v[k] * .1f + vel[k];
}
/* p: kg m/s; NULL = only tell how much 1 along dir changes the speed there */
static float kick(loose *l, loose_car *c, int i, const float *r, const float *dir, float p, int real, int light)
{
    int flat = i == -2 && light; float up, (*m)[3], *in, *vel, *spin, mass, turn[3], w[3] = {0}, v[3]; int k, a;
    if (i == -1 || (i >= 0 && l->t[i].state != 1)) return 0;
    if (i < 0) m = c->axis, in = c->inertia, vel = c->vel, spin = c->spin, mass = c->mass; else m = l->t[i].m, in = l->t[i].inertia, vel = l->t[i].vel, spin = l->t[i].spin, mass = l->t[i].mass;
    for (up = flat ? dot(dir, m[1]) : 0, cross(r, dir, turn), a = flat; a < (flat ? 2 : 3); a++) { float x = dot(turn, m[a]) * .1f / in[a]; for (k = 0; k < 3; k++) w[k] += m[a][k] * x; }
    if (real) for (k = 0; k < 3; k++) vel[k] += (dir[k] - up * m[1][k]) * p / mass, spin[k] += w[k] * p;
    cross(w, r, v);
    return (1 - up * up) / mass + dot(v, dir) * .1f;
}

static touch g_touch[TOUCHES]; static int g_n;
static void add(const loose *l, const loose_car *c, int a, int b, const float *at, const float *normal, float deep, float bounce)
{
    touch *t = &g_touch[g_n]; const float *pa = a < 0 ? c->pos : l->t[a].pos, *pb = b == -1 ? at : b < 0 ? c->pos : l->t[b].pos; float u[3], v[3], x; int k;
    if (g_n == TOUCHES) return;
    memset(t, 0, sizeof *t), t->a = a, t->b = b, t->deep = deep, t->light = b == -2 && l->t[a].mass < LIGHT, memcpy(t->normal, normal, 12), g_n++;
    for (k = 0; k < 3; k++) t->ra[k] = at[k] - pa[k], t->rb[k] = at[k] - pb[k], u[k] = fabsf(normal[k]) < .6f ? 1.f : 0.f;
    cross(normal, u, t->side[0]), x = sqrtf(dot(t->side[0], t->side[0]));
    for (k = 0; k < 3; k++) t->side[0][k] /= x;
    cross(normal, t->side[0], t->side[1]), speed(l, c, a, t->ra, u), speed(l, c, b, t->rb, v), x = dot(u, normal) - dot(v, normal), t->to = x < -1.5f ? -x * bounce : 0;
}
static void solve(loose *l, loose_car *c)
{
    int i, k, round;
    for (round = 0; round < ROUNDS; round++) for (i = 0; i < g_n; i++) for (k = 2; k >= 0; k--) {
        touch *t = &g_touch[i]; const float *dir = k ? t->side[k - 1] : t->normal; float u[3], v[3], w, p, was = t->sum[k], most;
        w = kick(l, c, t->a, t->ra, dir, 0, 0, t->light) + kick(l, c, t->b, t->rb, dir, 0, 0, t->light);
        if (!(w > 0)) continue;
        speed(l, c, t->a, t->ra, u), speed(l, c, t->b, t->rb, v), p = -(dot(u, dir) - dot(v, dir) - (k ? 0 : t->to)) / w;
        if (k) most = t->sum[0] * (t->b == -1 ? .6f : .35f), t->sum[k] = fmaxf(-most, fminf(most, was + p)); else t->sum[0] = fmaxf(0, was + p);
        p = t->sum[k] - was, kick(l, c, t->a, t->ra, dir, p, 1, t->light), kick(l, c, t->b, t->rb, dir, -p, 1, t->light);
    }
}
/* out of each other, the lighter one more */
static void part(loose *l, loose_car *c)
{
    int i, k;
    for (i = 0; i < g_n; i++) {
        touch *t = &g_touch[i]; float x = 0, a, b, sum; int j;
        for (j = i; j && g_touch[j - 1].a == t->a && g_touch[j - 1].b == t->b && dot(g_touch[j - 1].normal, t->normal) > .9f; j--) ;
        if (j != i) continue;                            /* once for all points of a pair: the deepest */
        for (; j < g_n && g_touch[j].a == t->a && g_touch[j].b == t->b && dot(g_touch[j].normal, t->normal) > .9f; j++) x = fmaxf(x, g_touch[j].deep);
        a = t->a == -2 ? 1 / c->mass : 1 / l->t[t->a].mass, b = t->b == -1 || (t->b >= 0 && l->t[t->b].state != 1) ? 0 : t->b == -2 ? 1 / c->mass : 1 / l->t[t->b].mass;
        x = fmaxf(0, x - .1f) * (t->b == -1 ? .4f : .6f), sum = a + b;
        for (k = 0; k < 3; k++) { float *p = t->a == -2 ? c->pos : l->t[t->a].pos; p[k] += t->normal[k] * x * a / sum; if (b > 0) p = t->b == -2 ? c->pos : l->t[t->b].pos, p[k] -= t->normal[k] * x * b / sum; }
        if (t->light) for (sum = t->normal[0] * c->axis[1][0] + t->normal[1] * c->axis[1][1] + t->normal[2] * c->axis[1][2], k = 0; k < 3; k++) c->pos[k] += c->axis[1][k] * sum * x * b / (a + b);
    }
}
static void move(thing *t, const ground *g, float dt)
{
    float from[3], to[3], len, x; ground_hit h; int i, k;
    if ((len = sqrtf(dot(t->vel, t->vel))) > 60) for (k = 0; k < 3; k++) t->vel[k] *= 60 / len;
    if ((len = sqrtf(dot(t->spin, t->spin))) > 25) for (k = 0; k < 3; k++) t->spin[k] *= 25 / len;
    memcpy(from, t->pos, 12);
    for (k = 0; k < 3; k++) to[k] = from[k] + t->vel[k] * dt * 10;
    if (ground_ray(g, from, to, &h)) for (x = dot(t->vel, h.normal), k = 0; k < 3; k++) to[k] = from[k] + (to[k] - from[k]) * h.t + h.normal[k] * .1f, t->vel[k] -= x * 1.2f * h.normal[k];        /* its middle never goes through anything */
    memcpy(t->pos, to, 12);
    for (i = 0; i < 3; i++) { float d[3]; cross(t->spin, t->m[i], d); for (k = 0; k < 3; k++) t->m[i][k] += d[k] * dt; }
    for (i = 0; i < 2; i++) { for (x = 0, k = 0; i && k < 3; k++) x += t->m[1][k] * t->m[0][k]; for (k = 0; k < 3; k++) t->m[i][k] -= x * t->m[0][k]; for (len = sqrtf(dot(t->m[i], t->m[i])), k = 0; k < 3; k++) t->m[i][k] /= len; }
    cross(t->m[0], t->m[1], from), x = dot(from, t->m[2]) < 0 ? -1.f : 1.f;
    for (k = 0; k < 3; k++) t->m[2][k] = from[k] * x;
}

int loose_step(loose *l, const ground *g, loose_car *c, float dt)
{
    enum { PARTS = 2 }; int round, i, j, k, n, hits = 0; float at[8][3], deep[8], normal[3], h = dt / PARTS, way = h > 0 ? h : 1 / 120.f, reach = 0; box car;
    for (i = 0; dt > 0 && i < l->n; i++) if (l->t[i].fresh || l->t[i].state == 1) memcpy(l->t[i].old_pos, l->t[i].pos, 12), memcpy(l->t[i].old_m, l->t[i].m, sizeof l->t[i].m), l->t[i].fresh = l->t[i].state == 1;
    for (round = 0; round < PARTS; round++) {
        for (g_n = 0, i = 0; i < l->nawake; i++) l->t[l->awake[i]].vel[1] -= 9.81f * h, move(&l->t[l->awake[i]], g, h);
        if (c) {
            for (reach = 0, k = 0; k < 3; k++) { memcpy(car.ax[k], c->axis[k], 12), car.half[k] = (c->hi[k] - c->lo[k]) / 2, reach += car.half[k] * car.half[k]; for (car.mid[k] = c->pos[k], j = 0; j < 3; j++) car.mid[k] += c->axis[j][k] * (c->lo[j] + c->hi[j]) / 2; }
            for (reach = sqrtf(reach), i = 0; i < l->n; i++) {
                thing *t = &l->t[i]; float d[3], v[3], all; box b;
                for (k = 0; k < 3; k++) d[k] = t->pos[k] - car.mid[k], v[k] = (t->vel[k] - c->vel[k]) * way * 10;
                all = reach + t->reach;
                if (dot(d, d) > all * all || (foot_box(t, &b), !(n = meet(&b, &car, v, 0, at, deep, normal)))) continue;
                if (t->mass < LIGHT && dot(normal, c->axis[1]) < -.6f) continue;         /* under the car: it drives over it */
                if (t->state != 1) t->fresh = 1, wake(l, i);
                for (hits++, j = 0; j < n; j++) add(l, c, i, -2, at[j], normal, deep[j], .15f);
            }
        }
        for (i = 0; i < l->nawake; i++) {
            thing *t = &l->t[l->awake[i]]; box a; int me = l->awake[i];
            t->fresh = 1, foot_box(t, &a);
            for (j = 0; j < 8; j++) {
                float to[3], x; ground_hit q;
                for (k = 0; k < 3; k++) to[k] = t->pos[k] + (j & 1 ? 1 : -1) * t->m[0][k] * t->half[0] + (j & 2 ? 1 : -1) * t->m[1][k] * t->half[1] + (j & 4 ? 1 : -1) * t->m[2][k] * t->half[2];
                if (!ground_ray(g, t->pos, to, &q)) continue;
                for (x = 0, k = 0; k < 3; k++) x -= (to[k] - t->pos[k]) * q.normal[k];
                add(l, c, me, -1, to, q.normal, x * (1 - q.t), .25f);
            }
            for (j = 0; j < l->n; j++) {
                thing *o = &l->t[j]; float d[3], v[3], all = o->reach + t->reach; box b;
                if (j == me || (o->state == 1 && j < me)) continue;
                for (k = 0; k < 3; k++) d[k] = o->pos[k] - t->pos[k], v[k] = (t->vel[k] - o->vel[k]) * way * 10;
                if (dot(d, d) > all * all || (foot_box(o, &b), !(n = meet(&a, &b, v, 0, at, deep, normal)))) continue;
                if (o->state != 1 && dot(v, normal) < -.5f * way * 10) wake(l, j);
                for (k = 0; k < n; k++) add(l, c, me, j, at[k], normal, deep[k], .15f);
            }
        }
        solve(l, c), part(l, c);
        for (i = 0; i < l->nawake; i++) {                /* pressed through something? back to this side */
            thing *t = &l->t[l->awake[i]]; ground_hit q;
            if (ground_ray(g, t->safe, t->pos, &q)) for (k = 0; k < 3; k++) t->pos[k] = t->safe[k] + (t->pos[k] - t->safe[k]) * q.t + q.normal[k] * .1f;
            memcpy(t->safe, t->pos, 12);
        }
    }
    for (i = l->nawake - 1; dt > 0 && i >= 0; i--) {
        thing *t = &l->t[l->awake[i]]; int held = 0; float v = dot(t->vel, t->vel), w = dot(t->spin, t->spin) * t->reach * t->reach * .01f;
        for (j = 0; j < g_n && !held; j++) held = g_touch[j].a == l->awake[i] || g_touch[j].b == l->awake[i];
        for (k = 0; k < 3; k++) t->vel[k] *= 1 - .1f * dt, t->spin[k] *= 1 - (held ? 1.5f : .3f) * dt;
        if (held && v + w < 1) for (k = 0; k < 3; k++) t->vel[k] *= 1 - 3 * dt, t->spin[k] *= 1 - 6 * dt;       /* comes to rest */
        t->slow = held && v + w < .06f ? t->slow + 1 : 0;
        if (t->slow > .5f / dt || t->pos[1] < -4000 || !(fabsf(t->pos[0]) + fabsf(t->pos[2]) < 1e6f)) rest(l, i);
    }
    return hits;
}
void loose_show(loose *l, float x)
{
    int i, j, k;
    for (i = 0; i < l->n; i++) {
        thing *t = &l->t[i]; wr2_object *o; float m[3][3], len;
        if (!t->fresh) continue;
        for (o = &l->s->obj[t->obj], j = 0; j < 3; j++) { for (k = 0; k < 3; k++) m[j][k] = t->old_m[j][k] + (t->m[j][k] - t->old_m[j][k]) * x; for (len = sqrtf(dot(m[j], m[j])), k = 0; k < 3; k++) o->m[3 * j + k] = m[j][k] /= len; }
        for (k = 0; k < 3; k++) for (o->pos[k] = t->old_pos[k] + (t->pos[k] - t->old_pos[k]) * x, j = 0; j < 3; j++) o->pos[k] -= m[j][k] * t->mid[j];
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
