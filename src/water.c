/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see water.h. The triangles of the water are listed in cells of 6.4 m, seen from above. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "water.h"

#define CELL 64.f
#define RESERVE 30.f /* s it swims as if tight */
typedef struct { int first, count; } span;
struct water { int painted; float (*tri)[3][3]; int n, w, h, *list; float x0, z0; span *at; };

static int cell(float v) { return (int)floorf(v / CELL); }
static int inside(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* flat enough to lie on: a fall of water is no surface to be under */
static int surface_of(const float (*p)[3])
{
    float e[3], f[3], y, l; int k, c;
    for (c = 0; c < 3; c++) for (k = 0; k < 3; k++) if (!(fabsf(p[c][k]) < 1e6f)) return 0;
    for (k = 0; k < 3; k++) e[k] = p[1][k] - p[0][k], f[k] = p[2][k] - p[0][k];
    y = e[2] * f[0] - e[0] * f[2];
    l = hypotf(y, hypotf(e[1] * f[2] - e[2] * f[1], e[0] * f[1] - e[1] * f[0]));
    return l > 1e-3f && fabsf(y) > .3f * l;
}

/* of N.I.C.E. 2 the water is a picture on the ground, "CAUSTIC": n2track.c gives it a surface nothing touches */
static int wet_part(const wr2_scenery *s, const wr2_part *p)
{
    const wr2_material *m = &s->mat[p->mat]; const char *t; int i, k;
    if (s->game != 2) return (m->mode & 0xf0) == 224;
    if (m->tex[0] >= s->ntex) return 0;
    for (t = s->tex[m->tex[0]], i = 0; t[i]; i++) { for (k = 0; k < 7 && (t[i + k] | 32) == "caustic"[k]; k++) ; if (k == 7) return 1; }
    return 0;
}
water *water_make(const wr2_scenery *s)
{
    water *w; int i, k, c, x, z, round, n = 0, total = 0; float hi[2] = {0, 0};
    for (i = 0; i < s->nparts; i++) if (wet_part(s, &s->part[i])) n += s->part[i].npoly;
    if (!n || !(w = calloc(1, sizeof *w))) return NULL;
    w->painted = s->game == 2;
    if (!(w->tri = malloc((size_t)n * sizeof *w->tri))) { free(w); return NULL; }
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i];
        if (!wet_part(s, p)) continue;
        for (k = p->poly; k < p->poly + p->npoly; k++) {
            float (*t)[3] = w->tri[w->n];
            for (c = 0; c < 3; c++) memcpy(t[c], s->vert[s->index[3 * (size_t)k + c]].pos, 12);
            if (!surface_of((const float (*)[3])t)) continue;
            for (c = 0; c < 3; c++) for (x = 0; x < 2; x++) {
                const float v = t[c][2 * x]; float *lo = x ? &w->z0 : &w->x0;
                if ((!w->n && !c) || v < *lo) *lo = v;
                if ((!w->n && !c) || v > hi[x]) hi[x] = v;
            }
            w->n++;
        }
    }
    if (!w->n) { water_free(w); return NULL; }
    w->w = cell(hi[0] - w->x0) + 1, w->h = cell(hi[1] - w->z0) + 1;
    if (w->w < 1 || w->h < 1 || w->w > 8192 || w->h > 8192 || !(w->at = calloc((size_t)w->w * w->h, sizeof *w->at))) { water_free(w); return NULL; }
    for (round = 0; round < 2; round++) {                /* count, then fill */
        for (i = 0; i < w->n; i++) {
            const float (*t)[3] = (const float (*)[3])w->tri[i];
            const int x1 = inside(cell(fmaxf(t[0][0], fmaxf(t[1][0], t[2][0])) - w->x0), w->w), z1 = inside(cell(fmaxf(t[0][2], fmaxf(t[1][2], t[2][2])) - w->z0), w->h);
            for (z = inside(cell(fminf(t[0][2], fminf(t[1][2], t[2][2])) - w->z0), w->h); z <= z1; z++)
                for (x = inside(cell(fminf(t[0][0], fminf(t[1][0], t[2][0])) - w->x0), w->w); x <= x1; x++) {
                    span *q = &w->at[z * w->w + x];
                    if (round) w->list[q->first + q->count] = i;
                    q->count++;
                }
        }
        if (round) break;
        for (i = 0; i < w->w * w->h; i++) w->at[i].first = total, total += w->at[i].count, w->at[i].count = 0;
        if (!(w->list = malloc(((size_t)total + 1) * sizeof *w->list))) { water_free(w); return NULL; }
    }
    return w;
}
int water_painted(const water *w) { return w && w->painted; }
void water_free(water *w)
{
    if (!w) return;
    free(w->tri), free(w->list), free(w->at), free(w);
}

/* the surface at x, z: the one nearest to y, or with above the lowest one over y */
static int surface(const water *w, float x, float z, float y, int above, float *level)
{
    const span *q; int i, cx, cz, found = 0; float best = 0;
    if (!w || !(fabsf(x) < 1e6f) || !(fabsf(z) < 1e6f) || !(fabsf(y) < 1e6f)) return 0;
    cx = cell(x - w->x0), cz = cell(z - w->z0);
    if (cx < 0 || cz < 0 || cx >= w->w || cz >= w->h) return 0;
    q = &w->at[cz * w->w + cx];
    for (i = q->first; i < q->first + q->count; i++) {
        const float (*t)[3] = (const float (*)[3])w->tri[w->list[i]];
        const float ax = t[1][0] - t[0][0], az = t[1][2] - t[0][2], bx = t[2][0] - t[0][0], bz = t[2][2] - t[0][2], px = x - t[0][0], pz = z - t[0][2], det = ax * bz - az * bx;
        float u, v, at;
        u = (px * bz - pz * bx) / det, v = (ax * pz - az * px) / det;
        if (!(u >= -1e-3f && v >= -1e-3f && u + v <= 1.002f)) continue;      /* a little over the edges: no cracks between them */
        at = t[0][1] + u * (t[1][1] - t[0][1]) + v * (t[2][1] - t[0][1]);
        if (above ? !(at > y) || (found && at >= best) : found && fabsf(at - y) >= fabsf(best - y)) continue;
        best = at, found = 1;
    }
    if (found) *level = best;
    return found;
}
int water_top(const water *w, float x, float z, float near_y, float *level) { return surface(w, x, z, near_y, 0, level); }

/* roads run below the level of the water in tunnels and behind walls: only if nothing solid lies between */
int water_over(const water *w, const ground *g, const float p[3], float *level)
{
    float at, to[3]; ground_hit h;
    if (!surface(w, p[0], p[2], p[1], 1, &at)) return 0;
    to[0] = p[0], to[1] = at, to[2] = p[2];
    if (g && ground_ray(g, p, to, &h)) return 0;
    *level = at;
    return 1;
}
/* does a triangle touch the box? p: its corners from the box's middle along the box's axes, e: half its sizes. By separating axes */
static int touches(float p[3][3], const float *e)
{
    float f[3][3], n[3]; int i, j, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) f[i][k] = p[(i + 1) % 3][k] - p[i][k];
    for (k = 0; k < 3; k++) if (fminf(p[0][k], fminf(p[1][k], p[2][k])) > e[k] || fmaxf(p[0][k], fmaxf(p[1][k], p[2][k])) < -e[k]) return 0;
    for (k = 0; k < 3; k++) n[k] = f[0][(k + 1) % 3] * f[1][(k + 2) % 3] - f[0][(k + 2) % 3] * f[1][(k + 1) % 3];
    if (fabsf(dot(n, p[0])) > e[0] * fabsf(n[0]) + e[1] * fabsf(n[1]) + e[2] * fabsf(n[2])) return 0;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) {       /* each edge of the box against each of the triangle */
        const int a = (k + 1) % 3, b = (k + 2) % 3; float lo = 0, hi = 0; const float r = e[a] * fabsf(f[i][b]) + e[b] * fabsf(f[i][a]);
        for (j = 0; j < 3; j++) { const float x = p[j][b] * f[i][a] - p[j][a] * f[i][b]; if (!j || x < lo) lo = x; if (!j || x > hi) hi = x; }
        if (lo > r || hi < -r) return 0;
    }
    return 1;
}
/* the highest surface that touches the box: 0 = none, 1 = level ones only, 2 = a sloping one (a river) is the highest */
static int meets(const water *w, const loose_car *c, const float *mid, const float *half, const float *lo, const float *hi, float *level)
{
    int x, z, i, k, n, found = 0;
    const int x0 = inside(cell(lo[0] - w->x0), w->w), x1 = inside(cell(hi[0] - w->x0), w->w), z0 = inside(cell(lo[2] - w->z0), w->h), z1 = inside(cell(hi[2] - w->z0), w->h);
    for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
        const span *q = &w->at[z * w->w + x];
        for (i = q->first; i < q->first + q->count; i++) {
            const float (*t)[3] = (const float (*)[3])w->tri[w->list[i]];
            const float bottom = fminf(t[0][1], fminf(t[1][1], t[2][1])), top = fmaxf(t[0][1], fmaxf(t[1][1], t[2][1]));
            float p[3][3], ax, az, bx, bz, det, u, v, y;
            if (bottom > hi[1] || top < lo[1]) continue;
            for (n = 0; n < 3; n++) { float d[3]; for (k = 0; k < 3; k++) d[k] = t[n][k] - mid[k]; for (k = 0; k < 3; k++) p[n][k] = dot(d, c->axis[k]); }
            if (!touches(p, half)) continue;
            ax = t[1][0] - t[0][0], az = t[1][2] - t[0][2], bx = t[2][0] - t[0][0], bz = t[2][2] - t[0][2], det = ax * bz - az * bx;
            u = ((mid[0] - t[0][0]) * bz - (mid[2] - t[0][2]) * bx) / det, v = (ax * (mid[2] - t[0][2]) - az * (mid[0] - t[0][0])) / det;
            y = clampf(t[0][1] + u * (t[1][1] - t[0][1]) + v * (t[2][1] - t[0][1]), bottom, top);        /* its height at the car */
            if (!found || y > *level) *level = y, found = top - bottom > 1 ? 2 : 1;
        }
    }
    return found;
}

/* where the level cuts the box: its edges give the corners of the cut, then 16 points evenly round it */
static void cut(const float corner[8][3], float level, water_splash *o)
{
    float p[12][2], angle[12], mid[2] = {0}, all = 0, gone = 0; int i, k, n = 0, j;
    for (i = 0; i < 8; i++) for (k = 1; k < 8; k <<= 1) {
        const float *a = corner[i], *b = corner[i | k]; float t;
        if (i & k || (a[1] > level) == (b[1] > level)) continue;
        t = (level - a[1]) / (b[1] - a[1]), p[n][0] = a[0] + t * (b[0] - a[0]), p[n][1] = a[2] + t * (b[2] - a[2]), n++;
    }
    o->n = 0;
    if (n < 3) return;
    for (i = 0; i < n; i++) mid[0] += p[i][0] / n, mid[1] += p[i][1] / n;
    for (i = 0; i < n; i++) {                            /* in turn round the middle */
        const float x = p[i][0], z = p[i][1], a = atan2f(z - mid[1], x - mid[0]);
        for (j = i; j > 0 && angle[j - 1] > a; j--) angle[j] = angle[j - 1], memcpy(p[j], p[j - 1], sizeof *p);
        angle[j] = a, p[j][0] = x, p[j][1] = z;
    }
    for (i = 0; i < n; i++) all += hypotf(p[(i + 1) % n][0] - p[i][0], p[(i + 1) % n][1] - p[i][1]);
    for (i = 0; i < n && all > 0; i++) {
        const float *a = p[i], *b = p[(i + 1) % n]; const float len = hypotf(b[0] - a[0], b[1] - a[1]);
        for (; o->n < 16 && all * o->n / 16 < gone + len; o->n++) {
            const float t = len > 0 ? (all * o->n / 16 - gone) / len : 0;
            o->line[o->n][0] = a[0] + t * (b[0] - a[0]), o->line[o->n][1] = a[1] + t * (b[1] - a[1]);
        }
        gone += len;
    }
    o->at[0] = mid[0], o->at[1] = level, o->at[2] = mid[1];
}

int water_float(const water *w, water_swim *s, loose_car *c, float gravity, float faster, float dt, water_splash *o)
{
    float mid[3], half[3], lo[3], hi[3], corner[8][3], at, dv[3] = {0}, turn[3] = {0}; int i, k, n, touched, struck;
    if (!w || !(dt > 0) || !(c->mass > 0)) return 0;
    for (i = 0; i < 3; i++) if (!(fabsf(c->pos[i]) < 1e6f) || !(fabsf(c->vel[i]) < 1e4f) || !(fabsf(c->spin[i]) < 1e4f)) return 0;
    for (k = 0; k < 3; k++) for (mid[k] = c->pos[k], i = 0; i < 3; i++) mid[k] += c->axis[i][k] * (c->lo[i] + c->hi[i]) / 2;
    for (i = 0; i < 3; i++) half[i] = fmaxf(c->hi[i] - c->lo[i], .1f) / 2;
    for (n = 0; n < 8; n++) for (k = 0; k < 3; k++) {
        corner[n][k] = mid[k];
        for (i = 0; i < 3; i++) corner[n][k] += c->axis[i][k] * (n & 1 << i ? half[i] : -half[i]);
        if (!n || corner[n][k] < lo[k]) lo[k] = corner[n][k];
        if (!n || corner[n][k] > hi[k]) hi[k] = corner[n][k];
    }
    s->time += dt;

    /* the level: of a surface that touches the box, or that the middle has passed in this step (the box is not tall, a fall is fast) */
    touched = meets(w, c, mid, half, lo, hi, &at);
    if (!touched && c->vel[1] < 0 && surface(w, mid[0], mid[2], mid[1], 1, &at) && at <= mid[1] - c->vel[1] * dt * 10) touched = 1;
    struck = touched && !s->in;
    if (touched) s->level = s->in && touched == 1 ? fmaxf(s->level, at) : at, s->in = 1;           /* a river falls: there the new one holds */
    else if (s->in && lo[1] > s->level) s->in = 0;
    s->under = s->in ? clampf((s->level - lo[1]) / fmaxf(hi[1] - lo[1], .1f), 0, 1) : 0, s->deep = 0;

    if (s->in && s->level > mid[1]) {                    /* it swims: all there is up and down, gravity included */
        const float h = s->level - mid[1] + 2.5f * sinf(.5f * s->time), r = RESERVE - s->used;
        float a = h <= 0 ? -9.81f : h < 2 ? -9.81f * (1 - h / 2) : h < 10 ? (h - 2) * .25f : 2;
        if (r < 10 && a > -2) a = a * (r / 10) - 2 * (1 - r / 10);
        dv[1] = (a + gravity) * dt;
        s->used = fminf(RESERVE, s->used + (1 + fmaxf(0, faster)) * dt);
    } else s->used = fmaxf(0, s->used - .25f * dt);

    /* the water holds back the middle of each side that is in it, up to 1/4 of its speed a second: it turns it less, too */
    for (n = 0; s->in && n < 6; n++) {
        const float side = n & 1 ? half[n / 2] : -half[n / 2]; float r[3], v[3], p[3], d, f;
        for (k = 0; k < 3; k++) r[k] = mid[k] + c->axis[n / 2][k] * side - c->pos[k];
        d = s->level - (c->pos[1] + r[1]);
        if (!(d > 0)) continue;
        s->deep = fmaxf(s->deep, d), f = .25f * fminf(d, 10) / 10 * dt;
        for (k = 0; k < 3; k++) v[k] = c->vel[k] + (c->spin[(k + 1) % 3] * r[(k + 2) % 3] - c->spin[(k + 2) % 3] * r[(k + 1) % 3]) * .1f;
        for (k = 0; k < 3; k++) p[k] = -v[k] * f * c->mass, dv[k] -= v[k] * f;
        for (k = 0; k < 3; k++) turn[k] += r[(k + 1) % 3] * p[(k + 2) % 3] - r[(k + 2) % 3] * p[(k + 1) % 3];
    }
    for (k = 0; k < 3; k++) c->vel[k] += dv[k];
    for (i = 0; i < 3; i++) {
        const float x = dot(turn, c->axis[i]) * .1f / fmaxf(c->inertia[i], 1e-3f);
        for (k = 0; k < 3; k++) c->spin[k] += c->axis[i][k] * x;
    }

    if (!touched || !(lo[1] < s->level && hi[1] > s->level)) return 0;
    if (o) {
        o->hard = .125f * hypotf(c->vel[0], c->vel[2]) + 2 * fabsf(c->vel[1]), o->size = sqrtf(4 * half[0] * half[2]);
        o->at[0] = mid[0], o->at[1] = s->level, o->at[2] = mid[2];
        cut((const float (*)[3])corner, s->level, o);
    }
    return struck ? 2 : 1;
}
