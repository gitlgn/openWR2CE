/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - how the weapons look: shapes of our own, made here, so that they are there without N.I.C.E. 2 as well. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "armshape.h"
#include "night.h"
#define CORNERS 6000                                     /* the ball bearings take 4320 */
static wr2_mesh_vertex *g_v; static int g_n, g_from; static car_part g_part[8]; static int g_parts;
static void corner(const float *p, const float *n) { wr2_mesh_vertex *v; int k; if (g_n >= CORNERS) return; v = &g_v[g_n++], memset(v, 0, sizeof *v); for (k = 0; k < 3; k++) v->pos[k] = p[k], v->normal[k] = n[k], v->colour[k] = 1; v->colour[3] = 1; }
static void face(const float *a, const float *b, const float *c)
{
    float u[3], v[3], n[3], l = 0; int k;
    for (k = 0; k < 3; k++) u[k] = b[k] - a[k], v[k] = c[k] - a[k];
    for (k = 0; k < 3; k++) n[k] = u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3], l += n[k] * n[k];
    if ((l = sqrtf(l)) < 1e-9f) return;
    for (k = 0; k < 3; k++) n[k] /= l;
    corner(a, n), corner(b, n), corner(c, n);
}
static void part(float r, float g, float b, int surface) { car_part *p = &g_part[g_parts++]; memset(p, 0, sizeof *p), p->first = g_from, p->count = g_n - g_from, p->picture = -1, p->surface = surface, p->colour[0] = r, p->colour[1] = g, p->colour[2] = b, g_from = g_n; }
/* turned round an axis (1 up, 2 forward): along it, radius */
static void lathe(const float (*q)[2], int n, int round, int axis)
{
    int i, j, k; float p[4][3], m[4][3];
    for (i = 0; i + 1 < n; i++) for (j = 0; j < round; j++) {
        const float dz = q[i + 1][0] - q[i][0], dr = q[i + 1][1] - q[i][1], l = fmaxf(1e-6f, sqrtf(dz * dz + dr * dr));
        for (k = 0; k < 4; k++) { const float *w = q[i + (k > 1)], a = 6.2831853f * (j + (k == 1 || k == 2)) / round, c = cosf(a), s = sinf(a); const int x = (axis + 1) % 3, y = (axis + 2) % 3; p[k][axis] = w[0], p[k][x] = c * w[1], p[k][y] = s * w[1], m[k][axis] = -dr / l, m[k][x] = c * dz / l, m[k][y] = s * dz / l; }
        corner(p[0], m[0]), corner(p[1], m[1]), corner(p[2], m[2]), corner(p[0], m[0]), corner(p[2], m[2]), corner(p[3], m[3]);
    }
}
static void box(const float (*e)[3], const float (*f)[3])  /* between two ends of four corners each */
{
    float mid[3] = {0}; int i, k;
    for (i = 0; i < 4; i++) for (k = 0; k < 3; k++) mid[k] += (e[i][k] + f[i][k]) / 8;
    for (i = 0; i < 6; i++) {
        const int j = i & 3, m = (j + 1) & 3; const float *q[4]; float u[3], v[3], n = 0;
        if (i < 4) q[0] = e[j], q[1] = e[m], q[2] = f[m], q[3] = f[j]; else for (k = 0; k < 4; k++) q[k] = i == 4 ? e[k] : f[k];
        for (k = 0; k < 3; k++) u[k] = q[1][k] - q[0][k], v[k] = q[2][k] - q[0][k];
        for (k = 0; k < 3; k++) n += (u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3]) * (q[0][k] - mid[k]);
        if (n > 0) face(q[0], q[1], q[2]), face(q[0], q[2], q[3]); else face(q[2], q[1], q[0]), face(q[3], q[2], q[0]);
    }
}
static void bar(float z0, float y0, float z1, float y1, float wide, float high)
{
    const float a[4][3] = {{-wide, y0 - high, z0}, {wide, y0 - high, z0}, {wide, y0 + high, z0}, {-wide, y0 + high, z0}}, b[4][3] = {{-wide, y1 - high, z1}, {wide, y1 - high, z1}, {wide, y1 + high, z1}, {-wide, y1 + high, z1}};
    box(a, b);
}
int arms_post(car *c)
{
    static const float pole[][2] = {{-6, 1.5f}, {9, 1.5f}, {10, .95f}, {72, .6f}}; const float up = NIGHT_HEAD_UP, out = NIGHT_HEAD_OUT;
    memset(c, 0, sizeof *c), g_n = g_from = g_parts = 0;
    if (!(g_v = malloc(CORNERS * sizeof *g_v))) return 0;
    lathe(pole, 4, 10, 1), bar(0, 71.5f, 2.5f, up - 4, .5f, .5f), bar(2.5f, up - 4, 8, up - .5f, .5f, .5f), bar(8, up - .5f, out - 5, up + 1, .45f, .45f), bar(out - 5.5f, up + 1, out + 5, up + 1.2f, 1.7f, .8f), part(.10f, .11f, .11f, SURFACE_DULL);
    bar(out - 4, up, out + 4, up + .2f, 1.3f, .3f), part(1, .80f, .52f, SURFACE_LAMP);
    c->nmeshes = 1, c->mesh[0].vert = g_v, c->mesh[0].nverts = g_n, c->mesh[0].nparts = g_parts;
    if (!(c->mesh[0].part = malloc((size_t)g_parts * sizeof *g_part))) { free(g_v); return 0; }
    memcpy(c->mesh[0].part, g_part, (size_t)g_parts * sizeof *g_part);
    return 1;
}
static float any(int i) { const float x = sinf(i * 12.9898f + 4.1f) * 43758.547f; return x - floorf(x); }
int arms_shape(int kind, car *c)
{
    static const float body[][2] = {{-5, 0}, {-5, .55f}, {-4.4f, .8f}, {3, .8f}}, nose[][2] = {{3, .8f}, {4, .66f}, {4.8f, .38f}, {5.2f, 0}}, ball[][2] = {{-1.1f, 0}, {-.95f, .55f}, {-.55f, .95f}, {0, 1.1f}, {.55f, .95f}, {.95f, .55f}, {1.1f, 0}},
        plate[][2] = {{0, 3.6f}, {.7f, 3.6f}, {1.1f, 3}, {1.1f, 0}}, knob[][2] = {{1.1f, 1.1f}, {1.6f, 1}, {1.9f, .5f}, {2, 0}}, tracer[][2] = {{-9, 0}, {-3, .16f}, {5, .22f}, {7, 0}};
    int i, k;
    memset(c, 0, sizeof *c), g_n = g_from = g_parts = 0;
    if (!(g_v = malloc(CORNERS * sizeof *g_v))) return 0;
    switch (kind) {
    case ARM_GATLING: case ARM_NAILGUN: lathe(tracer, 4, 6, 2), part(1, .78f, .35f, SURFACE_LAMP); break;
    case ARM_MISSILE: case ARM_EMP:
        lathe(body, 4, 12, 2), part(.82f, .82f, .80f, SURFACE_GLOSS), lathe(nose, 4, 12, 2), kind == ARM_EMP ? part(.12f, .25f, .62f, SURFACE_GLOSS) : part(.62f, .09f, .06f, SURFACE_GLOSS);
        for (i = 0; i < 4; i++) {
            const float a = 1.5707963f * i + .7853982f, x = cosf(a), y = sinf(a), f[4][3] = {{x * .7f, y * .7f, -2.6f}, {x * 2.2f, y * 2.2f, -4.6f}, {x * 2.2f, y * 2.2f, -5.4f}, {x * .7f, y * .7f, -5}};
            face(f[0], f[1], f[2]), face(f[0], f[2], f[3]), face(f[2], f[1], f[0]), face(f[3], f[2], f[0]);
        }
        part(.25f, .26f, .28f, SURFACE_DULL);
        break;
    case ARM_GRENADE: lathe(ball, 7, 12, 1), part(.16f, .20f, .11f, SURFACE_GLOSS); break;
    case ARM_MINE: lathe(plate, 4, 18, 1), part(.17f, .18f, .13f, SURFACE_GLOSS), lathe(knob, 4, 10, 1), part(.62f, .07f, .05f, SURFACE_GLOSS); break;
    case ARM_OIL:
        for (i = 0; i < 40; i++) {
            float p[3][3] = {{0}}, a, r;
            for (k = 1; k < 3; k++) a = 6.2831853f * ((i + k - 1) % 40) / 40, r = 12.5f + 1.8f * sinf(3 * a + 1) + 1.5f * sinf(5 * a) + .9f * sinf(9 * a + 2), p[k][0] = cosf(a) * r * .9f, p[k][2] = sinf(a) * r;
            face(p[0], p[2], p[1]);
        }
        part(.012f, .011f, .012f, SURFACE_GLOSS);
        break;
    case ARM_BALLS:                                      /* silver balls lying still, an oval across the way (x) */
        for (i = 0; i < 180; i++) {
            const float a = 6.2831853f * any(i + 40), r = sqrtf(any(i + 700)), x = cosf(a) * r * 72, z = sinf(a) * r * 44, q = .9f + .5f * any(i + 1100);
            const float p[6][3] = {{x + q, q, z}, {x, q, z + q}, {x - q, q, z}, {x, q, z - q}, {x, 2 * q, z}, {x, 0, z}};
            for (k = 0; k < 4; k++) face(p[4], p[(k + 1) % 4], p[k]), face(p[5], p[k], p[(k + 1) % 4]);
        }
        part(.78f, .79f, .82f, SURFACE_GLOSS);
        break;
    case ARM_NAILS:
        for (i = 0; i < 110; i++) {
            const float a = 6.2831853f * any(i), r = 13 * sqrtf(any(i + 500)), x = cosf(a) * r, z = sinf(a) * r, h = .7f + .5f * any(i + 900), t = 6.2831853f * any(i + 300); float p[4][3] = {{x, h, z}};
            for (k = 1; k < 4; k++) p[k][0] = x + cosf(t + 2.0943951f * k) * .55f, p[k][1] = 0, p[k][2] = z + sinf(t + 2.0943951f * k) * .55f;
            for (k = 1; k < 4; k++) face(p[0], p[k % 3 + 1], p[k]);
        }
        part(.55f, .56f, .58f, SURFACE_GLOSS);
        break;
    default: free(g_v); return 0;
    }
    c->nmeshes = 1, c->mesh[0].vert = g_v, c->mesh[0].nverts = g_n, c->mesh[0].nparts = g_parts;
    if (!(c->mesh[0].part = malloc((size_t)g_parts * sizeof *g_part))) { free(g_v); return 0; }
    memcpy(c->mesh[0].part, g_part, (size_t)g_parts * sizeof *g_part);
    return 1;
}
