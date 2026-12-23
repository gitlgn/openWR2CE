/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drives a car of World Racing 2 with physics.c on the ground of its sceneries. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "physics.h"
#include "../drive.h"

static wr2_phys g_car; static wr2_car_data g_data; static float g_ease = .5f; static const ground *g_ground; static float g_lift /* the body's origin over the road */; static int g_kind[4], g_scrapes; static ground_hit g_touch;

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void place(const wr2_phys *c, const float *a, float *o) { int k; for (k = 0; k < 3; k++) o[k] = c->pos[k] + dot(c->m[k], a); }

static int start(const ground *g, const char *game, const char *code, char *why, int nwhy)
{
    wr2_car_data d;
    if (!wr2_car_facts(game, code, &d, why, nwhy)) return 0;
    wr2_phys_setup(&g_car, &d, g_ease), g_data = d, g_ground = g, g_lift = (d.radius[0] + d.radius[1]) / 2 - d.wheel_y, g_scrapes = 0;
    memset(&g_touch, 0, sizeof g_touch), g_touch.object = g_touch.mat = -1;
    return 1;
}

void drive_ease(float ease) { g_ease = ease < 0 ? 0 : ease > 1 ? 1 : ease; if (g_data.mass > 0) wr2_phys_ease(&g_car, &g_data, g_ease); }

static int ask(void *who, int wheel, const float from[3], const float to[3], wr2_touch *t)
{
    float a[3], x, l = 0, gone = 0, all; ground_hit h; int k, tries;
    (void)who, g_kind[wheel] = -1, memcpy(a, from, 12);
    for (k = 0; k < 3; k++) l += (to[k] - from[k]) * (to[k] - from[k]);
    for (all = l = sqrtf(l), tries = 0; tries < 6 && l > .1f; tries++) {
        if (!ground_ray(g_ground, a, to, &h)) return 0;
        for (x = 0, k = 0; k < 3; k++) x -= h.normal[k] * (to[k] - from[k]) / all, t->point[k] = a[k] + (to[k] - a[k]) * h.t;
        gone += h.t * l;
        if (x > .25f && gone > 6) {                      /* neither a wall beside the wheel nor a ceiling over it */
            const wr2_surface *s = h.surface >= 0 ? &ground_scenery(g_ground)->surface[h.surface] : NULL;
            memcpy(t->normal, h.normal, 12), t->grip = s ? wheel < 2 ? s->grip : s->grip_rear : 1, t->roll = s ? s->roll : 0, g_kind[wheel] = h.kind;
            return 1;
        }
        for (k = 0; k < 3; k++) a[k] = t->point[k] + (to[k] - from[k]) / all * .05f;
        gone += .05f, l = all - gone;
    }
    return 0;
}

/* everything near the body in this step, for wr2_phys_collide */
static void body(void *who, wr2_phys *c, float dt)
{
    static ground_piece near[4000]; static float tri[4000][3][3]; float lo[3], hi[3], a[3], b[3], hard; int i, k, n;
    for (i = 0; i < 8; i++) {
        for (k = 0; k < 3; k++) a[k] = i >> k & 1 ? g_data.hi[k] : g_data.lo[k];
        for (place(c, a, b), k = 0; k < 3; k++) { if (!i || b[k] < lo[k]) lo[k] = b[k]; if (!i || b[k] > hi[k]) hi[k] = b[k]; }
    }
    for (k = 0; k < 3; k++) { float w = c->pos[k] - c->old_pos[k]; lo[k] -= fmaxf(0, w) + 2, hi[k] -= fminf(0, w) - 2; }        /* where it came from, and a little for turning */
    if ((n = ground_near(g_ground, lo, hi, near, sizeof near / sizeof *near)) < 0) n = sizeof near / sizeof *near;
    for (i = 0; i < n; i++) memcpy(tri[i], near[i].p, sizeof *tri);
    (void)who, hard = wr2_phys_collide(c, &g_data, (const float (*)[3][3])tri, n, dt, &i), g_scrapes = hard >= 0;
    if (g_scrapes) g_touch.object = near[i].thing, g_touch.mat = near[i].tri < 0 ? -1 : ground_mat(g_ground, near[i].tri);
}

static void put(const float at[3], float m[3][3])
{
    float p[3]; int k;
    for (k = 0; k < 3; k++) p[k] = at[k] + m[1][k] * g_lift;
    wr2_phys_stand(&g_car, p, m[0], m[1], m[2]), g_scrapes = 0;
}
static int step(const drive_input *in)
{
    const wr2_phys *c = &g_car; int k, ok = 1;
    wr2_phys_driver(&g_car, in->steer, fmaxf(0, in->pedal), fmaxf(0, -in->pedal), in->handbrake), wr2_phys_step(&g_car, 1.f / DRIVE_RATE, ask, body, NULL);
    for (k = 0; k < 3; k++) ok &= fabsf(c->pos[k]) < 1e5f && fabsf(c->vel[k]) < 1e3f && fabsf(c->spin[k]) < 1e3f;
    for (k = 0; k < 9; k++) ok &= fabsf(c->m[k / 3][k % 3]) < 1.1f;
    for (k = 0; k < 4; k++) { ok &= fabsf(c->wheel[k]) < 1e5f; if (fabsf(c->turn[k]) > 6e3f) g_car.turn[k] = fmodf(c->turn[k], 6.2831853f); }
    return ok;
}
static void look(drive_pose *p)
{
    const wr2_phys *c = &g_car; int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) p->axis[i][k] = c->m[k][i];
    for (k = 0; k < 3; k++) p->pos[k] = c->pos[k] - p->axis[1][k] * g_lift;
    for (i = 0; i < 4; i++) p->spring[i] = c->mount[i / 2][1] + c->travel[i] + g_lift, p->turn[i] = c->turn[i], p->kind[i] = c->touching & 1 << i ? g_kind[i] : -1;
    p->speed = dot(c->vel, p->axis[2]), p->pace = sqrtf(dot(c->vel, c->vel)), p->steer = c->steer, p->rpm = c->revs, p->gear = c->gear, p->touching = c->touching & 15, p->scraping = g_scrapes, p->object = g_touch.object, p->mat = g_touch.mat;
}
static void as_body(loose_car *b)
{
    const wr2_phys *c = &g_car; int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) b->axis[i][k] = c->m[k][i];
    place(c, c->centre, b->pos), b->mass = c->mass, memcpy(b->inertia, c->inertia, 12), memcpy(b->vel, c->vel, 12);
    for (k = 0; k < 3; k++) b->lo[k] = g_data.lo[k] - c->centre[k], b->hi[k] = g_data.hi[k] - c->centre[k], b->spin[k] = c->m[k][0] * c->spin[0] + c->m[k][1] * c->spin[1] - c->m[k][2] * c->spin[2];
}
static void push(const float move[3], const float vel[3], const float spin[3])
{
    wr2_phys *c = &g_car; int i, k;
    for (k = 0; k < 3; k++) for (c->pos[k] += move[k], c->vel[k] += vel[k], i = 0; i < 4; i++) c->last[i][k] += move[k];
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) c->spin[i] += (i == 2 ? -1 : 1) * c->m[k][i] * spin[k];
}
const drive_physics drive_wr2 = {start, put, step, look, as_body, push};
