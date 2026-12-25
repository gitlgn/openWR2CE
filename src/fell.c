/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see fell.h. What may move is judged by its solid part between 3 and 10 dm above the foot (the object's origin). A felled thing turns
 * about its foot under gravity until the line from foot to crown meets something; a shaken one swings about its foot and comes back exactly. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "fell.h"
#include "loose.h"
#define ACTIVE 128
#define BANGS 16
#define G 98.1f                                          /* dm/s2 */
enum { HOME, SHAKING, FALLING, LIES };

typedef struct { int n /* corners of the solid part */; float (*pos)[3], top, tip[2] /* middle of the crown, x z */, crown, leafy /* how far leaves reach from its axis */, low /* the lowest of them */; } model;
typedef struct {
    uint8_t state, thin, tree, hits /* times it has struck the ground */;
    float wide, high;                                    /* dm; wide 0 = never moves */
    float leaf[3], round, tall;                          /* the leaves: their middle, half their width and height, dm; round 0 = none */
    float home[3], first[9] /* pos and m as the scenery had them */;
    float arm[3] /* foot to crown, in the world */, len;
    float x[2], v[2];                                    /* shaking: tilt towards x, z (rad), and its speed */
    float way[2] /* falling towards x, z */, angle, rate, twist, turning, off[3] /* of the foot */, lift /* its speed up */, slide /* dm/s */, rest_y, age;
    float old[6], now[6];                                /* tilt x z (or angle, twist), off: before and after the last step */
} thing;
struct fell { wr2_scenery *s; thing *t; int active[ACTIVE], nactive; fell_bang bang[BANGS]; int nbangs; };

/* boats, scaffolds, aircraft, buildings and what fences off: they neither swing nor break */
static int never(const char *name)
{
    static const char *const part[] = {"boot", "boat", "orca", "dc3", "geruest", "haus", "house", "wall", "mauer", "zaun", "fence", "gitter", "bruecke", "bridge", "gantry", "planke", "guard", "windkraft"};
    int i, k, j;
    for (i = 0; i < (int)(sizeof part / sizeof *part); i++) for (k = 0; k < 32 && name[k]; k++) {
        for (j = 0; part[i][j] && k + j < 32 && (name[k + j] | 32) == (part[i][j] | 32); j++) ;
        if (!part[i][j]) return 1;
    }
    return 0;
}

/* the solid part as in ground.c (of a tree its coarsest trunk), and how high and wide the crown is */
static void read_model(const wr2_scenery *s, int kind, model *o)
{
    wr2_mesh m; int i, k, c, pass, n = 0, tree = s->prop[kind][0] == 16, count = 0; float sum[2] = {0};
    if (!world_object(s, kind, &m)) return;
    for (i = 0; i < m.nparts; i++) if (m.part[i].first < 0 || m.part[i].count < 0 || m.part[i].count > m.nindex - m.part[i].first) m.part[i].count = 0;
    for (i = 0; i < m.nindex; i++) if (m.index[i] >= (uint32_t)m.nverts) { wr2_free_mesh(&m); return; }
    for (pass = 0; pass < 2 && (!pass || o->pos); pass++) {
        for (n = 0, i = 0; i < m.nparts; i++) if (!m.part[i].leaves && !m.part[i].cut && (tree ? m.part[i].lod == 2 : m.part[i].lod <= 0))
            for (k = 0; k < m.part[i].count / 3 * 3; k++, n++) if (pass) memcpy(o->pos[n], m.vert[m.index[m.part[i].first + k]].pos, 12);
        if (!pass) o->pos = malloc(((size_t)n + 1) * 12);
    }
    o->n = o->pos ? n : 0;
    for (i = 0; i < m.nparts; i++) for (k = m.part[i].first; k < m.part[i].first + m.part[i].count; k++) {
        const wr2_mesh_vertex *v = &m.vert[m.index[k]]; const float *p = m.part[i].leaves ? v->centre : v->pos;
        if (p[1] > o->top) o->top = p[1];
    }
    for (i = 0; i < m.nparts; i++) for (k = m.part[i].first; k < m.part[i].first + m.part[i].count; k++) {
        const wr2_mesh_vertex *v = &m.vert[m.index[k]]; const float *p = m.part[i].leaves ? v->centre : v->pos;
        if (p[1] > .75f * o->top) { sum[0] += p[0], sum[1] += p[2], count++; for (c = 0; c < 3; c += 2) if (fabsf(p[c]) > o->crown) o->crown = fabsf(p[c]); }
    }
    for (o->low = o->top, i = 0; i < m.nparts; i++) if (m.part[i].leaves || m.part[i].cut) for (k = m.part[i].first; k < m.part[i].first + m.part[i].count; k++) {
        const wr2_mesh_vertex *v = &m.vert[m.index[k]]; const float *p = m.part[i].leaves ? v->centre : v->pos;
        o->leafy = fmaxf(o->leafy, hypotf(p[0], p[2])), o->low = fminf(o->low, p[1]);
    }
    if (count) o->tip[0] = sum[0] / count, o->tip[1] = sum[1] / count;
    wr2_free_mesh(&m);
}

/* the wider of the two extents of the cut at height y; < 0 = nothing there */
static float cut_at(const model *o, float y)
{
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}; int i, c, k;
    for (i = 0; i + 2 < o->n; i += 3) for (c = 0; c < 3; c++) {
        const float *a = o->pos[i + c], *b = o->pos[i + (c + 1) % 3]; float t;
        if ((a[1] - y) * (b[1] - y) > 0 || a[1] == b[1]) continue;
        for (t = (y - a[1]) / (b[1] - a[1]), k = 0; k < 2; k++) { const float v = a[2 * k] + (b[2 * k] - a[2 * k]) * t; if (v < lo[k]) lo[k] = v; if (v > hi[k]) hi[k] = v; }
    }
    return hi[0] < lo[0] ? -1 : fmaxf(hi[0] - lo[0], hi[1] - lo[1]);
}

static void judge(thing *t, const model *o, float size)
{
    static const float at[4] = {3, 5, 7.5f, 10}; float w[4]; int i, k, n = 0;
    for (i = 0; i < 4; i++) {                            /* sorted: the middle one, so that one branch does not count */
        float v = cut_at(o, at[i] / size);
        if (v < 0) continue;
        for (k = n++; k > 0 && w[k - 1] > v; k--) w[k] = w[k - 1];
        w[k] = v;
    }
    if (!n) return;
    t->high = o->top * size, t->wide = fmaxf(.3f, w[(n - 1) / 2] * size);
    if (!(t->high >= 15 && t->wide <= 40 && t->high > 2.5f * t->wide)) { t->wide = 0; return; }
    t->thin = t->wide <= (t->tree ? 8.f : 4.f) && t->high > 4 * t->wide;
}

fell *fell_make(wr2_scenery *s)
{
    fell *f = calloc(1, sizeof *f); model *o = NULL; uint8_t *known = NULL; int i, k, r;
    if (!f || !(f->t = calloc((size_t)s->nobjs + 1, sizeof *f->t)) || !(o = calloc((size_t)s->nkinds + 1, sizeof *o)) || !(known = calloc((size_t)s->nkinds + 1, 1))) { free(o), free(known), fell_free(f); return NULL; }
    for (f->s = s, i = 0; i < s->nobjs; i++) {
        const wr2_object *q = &s->obj[i]; thing *t = &f->t[i]; int move; model *m;
        if (q->kind < 0 || q->kind >= s->nkinds || !(q->size > 1e-3f) || !(q->size < 1e3f)) continue;
        move = s->prop[q->kind][0];
        m = &o[q->kind];
        if (!known[q->kind]) known[q->kind] = 1, read_model(s, q->kind, m);
        if (m->leafy > 0 && m->leafy * q->size < 200) t->round = m->leafy * q->size + 3, t->tall = (m->top - m->low) / 2 * q->size + 3, t->leaf[0] = q->pos[0], t->leaf[1] = q->pos[1] + (m->top + m->low) / 2 * q->size, t->leaf[2] = q->pos[2];
        if (move == 3 || move == 5 || loose_kind(s, q->kind) || never(s->kind[q->kind])) continue;
        if (!m->n) continue;
        t->tree = move == 16 || move == 6, judge(t, m, q->size);
        if (!(t->wide > 0)) continue;
        memcpy(t->home, q->pos, 12), memcpy(t->first, q->m, 36);
        for (k = 0; k < 3; k++) for (t->arm[k] = 0, r = 0; r < 3; r++) t->arm[k] += q->m[3 * r + k] * q->size * (r == 0 ? m->tip[0] : r == 1 ? .9f * m->top : m->tip[1]);
        t->len = sqrtf(t->arm[0] * t->arm[0] + t->arm[1] * t->arm[1] + t->arm[2] * t->arm[2]);
        if (!(t->len > 1 && t->len < 1e5f)) t->wide = 0;
    }
    for (i = 0; i < s->nkinds; i++) free(o[i].pos);
    free(o), free(known);
    return f;
}
void fell_free(fell *f) { if (f) free(f->t), free(f); }

static const thing *get(const fell *f, int obj) { return obj >= 0 && obj < f->s->nobjs && f->t[obj].wide > 0 ? &f->t[obj] : NULL; }
int fell_size(const fell *f, int obj, float *height, float *width)
{
    const thing *t = get(f, obj);
    if (!t) return 0;
    *height = t->high, *width = t->wide;
    return 1;
}
/* 1 dm: 5 m/s, 3 dm: 14 m/s with 1300 kg */
float fell_needs(const fell *f, int obj, float mass)
{
    const thing *t = get(f, obj);
    if (!t || !t->thin || !(mass > 1)) return 0;
    return fmaxf(3.f, 4.7f * t->wide * sqrtf(1300 / mass));
}
int fell_down(const fell *f, int obj) { const thing *t = get(f, obj); return t && t->state >= FALLING; }

static void heard(fell *f, int obj, int what, const float *at, float hard)
{
    fell_bang *b;
    if (f->nbangs >= BANGS) return;
    b = &f->bang[f->nbangs++], b->obj = obj, b->what = what, b->tree = f->t[obj].tree, b->hard = hard, memcpy(b->at, at, 12);
    b->size = f->t[obj].tree ? fmaxf(f->t[obj].wide, f->t[obj].high * .25f) : f->t[obj].high * .5f;
}
int fell_bangs(fell *f, fell_bang *o, int most) { int n = f->nbangs < most ? f->nbangs : most; if (n < 0) n = 0; memcpy(o, f->bang, (size_t)n * sizeof *o), f->nbangs = 0; return n; }

/* v turned by angle about the unit axis k */
static void turn(const float *k, float angle, const float *v, float *o)
{
    const float c = cosf(angle), s = sinf(angle), d = (k[0] * v[0] + k[1] * v[1] + k[2] * v[2]) * (1 - c);
    const float x[3] = {k[1] * v[2] - k[2] * v[1], k[2] * v[0] - k[0] * v[2], k[0] * v[1] - k[1] * v[0]};
    int i;
    for (i = 0; i < 3; i++) o[i] = v[i] * c + x[i] * s + k[i] * d;
}
/* the thing tilted by angle towards (x, z), after turning by twist about its own length */
static void place(fell *f, int obj, float angle, float x, float z, float twist, const float *off)
{
    const thing *t = &f->t[obj]; wr2_object *o = &f->s->obj[obj]; const float axis[3] = {z, 0, -x}, own[3] = {t->arm[0] / t->len, t->arm[1] / t->len, t->arm[2] / t->len}; float a[3], b[3]; int r, k;
    if (angle == 0 && twist == 0) memcpy(o->m, t->first, 36);
    else for (r = 0; r < 3; r++) { turn(own, twist, t->first + 3 * r, a), turn(axis, angle, a, b); for (k = 0; k < 3; k++) o->m[3 * r + k] = b[k]; }
    for (k = 0; k < 3; k++) o->pos[k] = t->home[k] + off[k];
}
/* v: tilt x z or angle and twist, then the foot */
static void write(fell *f, int obj, const float *v)
{
    const thing *t = &f->t[obj];
    if (t->state == SHAKING || t->state == HOME) {
        const float a = sqrtf(v[0] * v[0] + v[1] * v[1]);
        place(f, obj, a, a > 0 ? v[0] / a : 0, a > 0 ? v[1] / a : 0, 0, v + 2);
    } else place(f, obj, v[0], t->way[0], t->way[1], v[1], v + 2);
}

static int enlist(fell *f, int obj)
{
    if (f->nactive >= ACTIVE) return 0;
    f->active[f->nactive++] = obj;
    return 1;
}

int fell_hit(fell *f, ground *g, int obj, const float at[3], const float vel[3], float mass, float slows[3])
{
    thing *t; float speed, to[2], l, into = 1, need, way[2];
    slows[0] = slows[1] = slows[2] = 0;
    if (!get(f, obj)) return 0;
    t = &f->t[obj], speed = sqrtf(vel[0] * vel[0] + vel[2] * vel[2]);
    if (t->state >= FALLING || !(speed > .5f && speed < 1e3f) || !(mass > 1 && mass < 1e6f)) return 0;
    way[0] = vel[0] / speed, way[1] = vel[2] / speed;
    to[0] = t->home[0] - at[0], to[1] = t->home[2] - at[2], l = sqrtf(to[0] * to[0] + to[1] * to[1]);
    if (l > .1f) into = (to[0] * way[0] + to[1] * way[1]) / l;
    into = into < .5f ? .5f : into > 1 ? 1 : into;                 /* a graze counts half */
    need = fell_needs(f, obj, mass);
    if (need > 0 && speed * into >= need && (t->state == SHAKING || enlist(f, obj))) {
        const unsigned dice = (unsigned)obj * 2654435761u; const float aside = ((dice >> 8 & 255) / 255.f - .5f) * .35f, c = cosf(aside), s = sinf(aside), w = fmaxf(t->wide, .7f);
        float left = speed * speed - 2 * 7500 * w * w / mass, ratio, under[3], down[3]; ground_hit h;
        ratio = sqrtf(fmaxf(left, .25f * speed * speed)) / speed;
        slows[0] = vel[0] * (ratio - 1), slows[2] = vel[2] * (ratio - 1);
        ground_drop(g, obj);
        t->way[0] = way[0] * c - way[1] * s, t->way[1] = way[0] * s + way[1] * c;
        t->state = FALLING, t->hits = 0, t->age = 0, t->angle = 0, t->twist = 0, t->turning = ((dice >> 16 & 255) / 255.f - .5f) * .8f;
        t->rate = fminf(2.5f, fmaxf(1.f, speed * 4 / fmaxf(t->len, 20)));
        t->lift = fminf(24, speed * 1.6f), t->slide = fminf(25, speed * 1.2f);
        t->off[0] = t->off[1] = t->off[2] = 0;
        /* where the foot comes to lie: by the lie of the ground a little on */
        t->rest_y = fminf(t->wide * .5f, 2);
        memcpy(under, t->home, 12), memcpy(down, t->home, 12), under[1] += 8, down[1] -= 20;
        if (ground_ray(g, under, down, &h) && h.normal[1] > .5f) t->rest_y -= (h.normal[0] * t->way[0] + h.normal[2] * t->way[1]) / h.normal[1] * t->slide / 5;
        memset(t->old, 0, sizeof t->old), memset(t->now, 0, sizeof t->now);
        heard(f, obj, 1, at, speed);
        return 1;
    }
    {
        const float hz = fminf(4.f, fmaxf(1.2f, 4.3f - .3f * t->wide)), om = 6.2831853f * hz;
        float a = .07f * fminf(1, speed * into / 12) * fminf(1, 3 / t->wide) * fminf(1.5f, fmaxf(.5f, sqrtf(mass / 1300))), have, add;
        a = fminf(a, .07f);
        if (t->state == HOME) { if (!enlist(f, obj)) return 0; t->state = SHAKING, memset(t->x, 0, 8), memset(t->v, 0, 8), memset(t->old, 0, sizeof t->old), memset(t->now, 0, sizeof t->now); }
        /* a car that keeps leaning on it does not pump it up */
        have = t->v[0] * way[0] + t->v[1] * way[1], add = a * om - have;
        if (add > 0 && t->x[0] * way[0] + t->x[1] * way[1] < .5f * a) {
            t->v[0] += add * way[0], t->v[1] += add * way[1];
            if (add > .5f * a * om && speed > 2) heard(f, obj, 0, at, speed * into);
        }
    }
    return 0;
}

/* is there ground (or, once well tipped over, anything) in the way of the lying line? */
static int meets(const ground *g, const thing *t, float angle)
{
    static const float at[6] = {.3f, .45f, .6f, .75f, .9f, 1};
    const float axis[3] = {t->way[1], 0, -t->way[0]}, rad = fminf(t->wide * .5f, 3); float arm[3], a[3], b[3]; ground_hit h; int i, k;
    turn(axis, angle, t->arm, arm);
    for (k = 0; k < 3; k++) a[k] = t->home[k] + t->off[k] + arm[k] * .2f, b[k] = t->home[k] + t->off[k] + arm[k];
    a[1] -= rad, b[1] -= rad;
    if (ground_ray(g, a, b, &h) && (h.object < 0 || angle > .6f)) return 1;
    memcpy(b, t->home, 12), b[1] += t->off[1] + 5;       /* and the stump end: a slope may rise right beside it */
    if (angle < 1 && ground_ray(g, b, a, &h) && h.object < 0 && h.kind != GROUND_THING) return 1;
    for (i = 0; i < 6; i++) {                            /* and from above, for a line wholly under the ground */
        for (k = 0; k < 3; k++) b[k] = a[k] = t->home[k] + t->off[k] + arm[k] * at[i];
        b[1] -= rad, a[1] += 15;
        if (ground_ray(g, a, b, &h) && h.normal[1] > .5f && h.object < 0 && h.kind != GROUND_THING && (angle > .6f || h.t > .6f)) {
            float c[3]; ground_hit low;                  /* with ground below it too it is only something overhead */
            memcpy(c, b, 12), c[1] -= 100;
            if (!ground_ray(g, b, c, &low) || low.object >= 0) return 1;
        }
    }
    return 0;
}

/* 1 = it lies still */
static int drop(fell *f, const ground *g, int obj, float dt)
{
    thing *t = &f->t[obj]; const float axis[3] = {t->way[1], 0, -t->way[0]}; float arm[3], next; int flying;
    t->age += dt;
    /* the stump jumps and slides on a little */
    t->lift -= G * dt, t->off[1] += t->lift * dt;
    flying = 1;
    if (t->lift < 0 && t->off[1] <= t->rest_y) t->off[1] = t->rest_y, t->lift = 0, flying = 0;
    t->off[0] += t->way[0] * t->slide * dt, t->off[2] += t->way[1] * t->slide * dt, t->slide *= fmaxf(0, 1 - (flying ? 2 : 8) * dt);
    if (t->hits < 3) {
        turn(axis, t->angle, t->arm, arm);
        t->rate += 1.5f * G / fmaxf(t->len, 20) * (arm[0] * t->way[0] + arm[2] * t->way[1]) / t->len * dt;
        if (!t->hits) t->rate = fmaxf(t->rate, .5f), t->twist += t->turning * dt;
        next = t->angle + t->rate * dt;
        if (next < 0) next = 0, t->rate = 0;
        if (t->rate > 0 && meets(g, t, next)) {
            const float hard = t->rate * t->len * .1f;
            if (!meets(g, t, t->angle)) {
                float lo = t->angle, hi = next; int i; float tip[3]; int k;
                for (i = 0; i < 8; i++) { const float mid = (lo + hi) / 2; if (meets(g, t, mid)) hi = mid; else lo = mid; }
                t->angle = lo;
                if (hard > 1.5f) { turn(axis, lo, t->arm, arm); for (k = 0; k < 3; k++) tip[k] = t->home[k] + t->off[k] + arm[k]; heard(f, obj, 2, tip, hard); }
                if (++t->hits < 3 && hard > 2) t->rate *= -.22f; else t->hits = 3, t->rate = 0;
            } else if (t->angle < .6f) t->angle = next;          /* stood in something from the start: on */
            else t->hits = 3, t->rate = 0;
        } else t->angle = next;
        if (t->angle > 2.5f) t->hits = 3, t->rate = 0;           /* over an edge */
    }
    return (t->hits >= 3 && !flying && t->slide < 1) || t->age > 7;
}

void fell_step(fell *f, const ground *g, float dt)
{
    int i;
    if (!(dt > 0)) return;
    if (dt > .05f) dt = .05f;
    for (i = f->nactive - 1; i >= 0; i--) {
        const int obj = f->active[i]; thing *t = &f->t[obj]; int done;
        memcpy(t->old, t->now, sizeof t->old);
        if (t->state == SHAKING) {
            const float om = 6.2831853f * fminf(4.f, fmaxf(1.2f, 4.3f - .3f * t->wide)); int k; float a;
            for (k = 0; k < 2; k++) t->v[k] += (-om * om * t->x[k] - .2f * om * t->v[k]) * dt, t->x[k] += t->v[k] * dt;
            if ((a = sqrtf(t->x[0] * t->x[0] + t->x[1] * t->x[1])) > .07f) t->x[0] *= .07f / a, t->x[1] *= .07f / a;
            done = a < .0015f && sqrtf(t->v[0] * t->v[0] + t->v[1] * t->v[1]) < .0015f * om;
            if (done) t->x[0] = t->x[1] = 0, t->state = HOME;
            memset(t->now, 0, sizeof t->now), memcpy(t->now, t->x, 8);
        } else {
            done = drop(f, g, obj, dt);
            t->now[0] = t->angle, t->now[1] = t->twist, memcpy(t->now + 2, t->off, 12);
            if (done) t->state = LIES;
        }
        if (done) memcpy(t->old, t->now, sizeof t->old), write(f, obj, t->now), f->active[i] = f->active[--f->nactive];
    }
}
void fell_show(fell *f, float x)
{
    int i, k;
    for (i = 0; i < f->nactive; i++) {
        const int obj = f->active[i]; const thing *t = &f->t[obj]; float v[5];
        for (k = 0; k < 5; k++) v[k] = t->old[k] + (t->now[k] - t->old[k]) * x;
        write(f, obj, v);
    }
}
/* leaves between a and b, or a in the midst of them: nothing solid, but nobody sees through. Falling trees count as they stood */
int fell_leaves(const fell *f, const float a[3], const float b[3])
{
    int i, k;
    for (i = 0; i < f->s->nobjs; i++) {
        const thing *t = &f->t[i]; float d[3], w[3], q = 0, l = 0, r = 0;
        if (!(t->round > 0) || fabsf(t->leaf[0] - a[0]) > 1500 || fabsf(t->leaf[2] - a[2]) > 1500) continue;
        for (k = 0; k < 3; k++) { const float size = k == 1 ? t->tall : t->round; d[k] = (b[k] - a[k]) / size, w[k] = (t->leaf[k] - a[k]) / size, l += d[k] * d[k], q += w[k] * d[k], r += w[k] * w[k]; }
        if (r < 1.4f) return 1;
        q = q < 0 ? 0 : q > l ? 1 : q / fmaxf(l, 1e-6f), r = 0;
        for (k = 0; k < 3; k++) r += (w[k] - d[k] * q) * (w[k] - d[k] * q);
        if (r < .6f) return 1;
    }
    return 0;
}
