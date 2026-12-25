/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2pits.h */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "n2pits.h"
#include "n2road.h"
#define ZONES 256                                        /* one file has a mistake that makes its stretch a kilometre long, as in the game */
#define BELOW 10.f                                       /* dm: the zones reach so far under the road and so far over it (ours: the game asks only for the place along and across) */
#define ABOVE 30.f

static int numbers(char *l, float *o, int most)
{
    int n = 0; char *end;
    while (l && n < most) { float v; l += strspn(l, " \t,"), v = strtof(l, &end); if (end == l) break; o[n++] = isfinite(v) && fabsf(v) < 1e7f ? v : 0, l = end + strcspn(end, ","); }
    return n;
}
static int tank(const char *game, const n2road *r, n2pit_lane *l)
{
    char path[200], *b, *at, *s; size_t size = 0; float x[3] = {0}, z[6] = {0}; int ok = 0, k;
    snprintf(path, sizeof path, "%s/%s.txt", r->folder, r->name);
    if (!(b = (char *)n2track_read(game, path, &size))) return 0;
    for (at = b; (s = n2road_line(&at)) && strncmp(s, "#TANK", 5); ) ;
    if (s && numbers(n2road_line(&at), x, 3) == 3) {
        for (k = 0; k < 6 && (s = n2road_line(&at)) && *s != '#'; ) k += numbers(s, z + k, 6 - k);      /* one line or several */
        ok = k == 6;
    }
    free(b);
    if (!ok) return 0;
    if (r->mirrored) { const float t = x[0]; x[0] = -x[2], x[2] = -t, x[1] = -x[1]; }
    l->left = x[0], l->lane = x[1], l->right = x[2];
    for (k = 0; k < 2; k++) l->in[k] = z[k], l->stop[k] = z[2 + k], l->out[k] = z[4 + k];
    return l->right > l->left && l->right - l->left < 2000;
}
int n2pits_read(const char *game, const char *level, int track, n2pit_lane *l)
{
    n2road r; int ok;
    memset(l, 0, sizeof *l);
    if (!n2road_load(game, level, track, &r)) return 0;
    ok = tank(game, &r, l), free(r.p);
    if (!ok) memset(l, 0, sizeof *l);
    return ok;
}

typedef struct { float at[3], right[3], up[3]; } place;
static void between(const n2road *r, int i, float t, place *o)
{
    const n2road_point *a = &r->p[i], *b = &r->p[(i + 1) % r->n]; int k;
    for (k = 0; k < 3; k++) o->at[k] = a->pos[k] + (b->pos[k] - a->pos[k]) * t, o->right[k] = a->right[k] + (b->right[k] - a->right[k]) * t, o->up[k] = a->up[k] + (b->up[k] - a->up[k]) * t;
}
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static int unit(float *a) { const float l = sqrtf(dot(a, a)); if (!(l > 1e-4f)) return 0; a[0] /= l, a[1] /= l, a[2] /= l; return 1; }
/* where two boxes meet in a bend there is a wedge between them out at the side: this much longer they are there */
static float wedge(const place *a, const place *b, const n2pit_lane *l)
{
    float d[3]; int k;
    for (k = 0; k < 3; k++) d[k] = b->right[k] - a->right[k];
    return fminf(100, fmaxf(fabsf(l->left), fabsf(l->right)) * sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 1);
}
/* one box from the first of these places to the last, so much longer before and behind */
static int box(const place *q, int n, const n2pit_lane *l, float before, float behind, wr2_zone *z)
{
    float f[3], x[3], y[3], len; int k;
    for (k = 0; k < 3; k++) f[k] = q[n - 1].at[k] - q[0].at[k], x[k] = q[0].right[k] + q[n - 1].right[k];
    if (!((len = sqrtf(dot(f, f))) > .5f) || !unit(f)) return 0;
    for (k = 0; k < 3; k++) x[k] -= dot(x, f) * f[k];
    if (!unit(x)) return 0;
    for (k = 0; k < 3; k++) y[k] = f[(k + 1) % 3] * x[(k + 2) % 3] - f[(k + 2) % 3] * x[(k + 1) % 3];
    if (dot(y, q[0].up) < 0) for (k = 0; k < 3; k++) y[k] = -y[k];
    if (!unit(y)) return 0;
    memset(z, 0, sizeof *z), z->kind = 7;
    for (k = 0; k < 3; k++) z->at[k] = q[0].at[k] + x[k] * l->left - y[k] * BELOW - f[k] * before, z->m[3 * k] = x[k], z->m[3 * k + 1] = y[k], z->m[3 * k + 2] = f[k];
    z->size[0] = l->right - l->left, z->size[1] = BELOW + ABOVE, z->size[2] = len + before + behind;
    return 1;
}
/* may one box stand for all of them? none off the straight line by more than 4 dm, the road's right the same */
static int straight(const place *q, int n)
{
    float f[3], d[3], at; int i, k;
    for (k = 0; k < 3; k++) f[k] = q[n - 1].at[k] - q[0].at[k];
    if (!unit(f)) return 1;
    for (i = 1; i < n; i++) {
        for (k = 0; k < 3; k++) d[k] = q[i].at[k] - q[0].at[k];
        for (at = dot(d, f), k = 0; k < 3; k++) d[k] -= at * f[k];
        if (dot(d, d) > 16 || dot(q[i].right, q[0].right) < .998f * dot(q[0].right, q[0].right)) return 0;
    }
    return 1;
}
wr2_zone *n2pits_zones(const char *game, const char *level, int track, int *n, n2pit_lane *lane, float sign[3])
{
    n2road r; n2pit_lane l; wr2_zone *z = NULL; place *q = NULL; float from, to, mid, before = 0; int i, k, m = 0, wrap, got = 0;
    *n = 0;
    if (lane) memset(lane, 0, sizeof *lane);
    if (!n2road_load(game, level, track, &r)) return NULL;
    if (!tank(game, &r, &l)) goto out;
    from = fmodf(l.stop[0], r.lap), to = fmodf(l.stop[1], r.lap);
    if (from < 0) from += r.lap;
    if (to < 0) to += r.lap;
    if (to <= from) to += r.lap;                         /* over the start line */
    if (!(to - from > 1) || to - from > r.lap / 2) goto out;
    if (!(z = calloc(ZONES, sizeof *z)) || !(q = malloc((2 * (size_t)r.n + 2) * sizeof *q))) goto out;
    for (wrap = 0; wrap < 2; wrap++) for (i = 0; i < r.n && got < ZONES; i++) {
        const float a = r.p[i].dist + wrap * r.lap, b = (i + 1 < r.n ? r.p[i + 1].dist : r.lap) + wrap * r.lap; place one[2];
        if (!(b > a) || b <= from || a >= to) continue;
        between(&r, i, (fmaxf(a, from) - a) / (b - a), &one[0]), between(&r, i, (fminf(b, to) - a) / (b - a), &one[1]);
        if (!m) q[m++] = one[0];
        q[m++] = one[1];
        if (m > 2 && !straight(q, m)) { const float w = wedge(&q[m - 3], &q[m - 1], &l); got += box(q, m - 1, &l, before, w, &z[got]), before = w, q[0] = q[m - 2], q[1] = q[m - 1], m = 2; }
    }
    if (m > 1 && got < ZONES) got += box(q, m, &l, before, 0, &z[got]);
    if (sign && got) {
        for (mid = fmodf((from + to) / 2, r.lap), i = 0; i + 1 < r.n && r.p[i + 1].dist <= mid; i++) ;
        {   place p; const float b = i + 1 < r.n ? r.p[i + 1].dist : r.lap; between(&r, i, b > r.p[i].dist ? fminf(1, fmaxf(0, (mid - r.p[i].dist) / (b - r.p[i].dist))) : 0, &p);
            for (k = 0; k < 3; k++) sign[k] = p.at[k] + p.right[k] * (l.left + l.right) / 2; }
    }
    if (lane) *lane = l;
out:
    free(q), free(r.p);
    if (!got) free(z), z = NULL;
    *n = got;
    return z;
}
