/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drives a car of World Racing 2 with physics.c on the ground of its sceneries. How the car's body meets walls and things is
 * worked out here in its own way: lines from inside the car to its simple body. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "physics.h"
#include "../drive.h"
#define LINES 160

static wr2_phys g_car; static wr2_car_data g_data; static float g_ease = .5f; static const ground *g_ground; static float g_lift /* the body's origin over the road */, g_line[LINES][2][3]; static int g_lines, g_kind[4], g_scrapes, g_free /* nothing was left inside the car */; static ground_hit g_touch;

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void place(const wr2_phys *c, const float *a, float *o) { int k; for (k = 0; k < 3; k++) o[k] = c->pos[k] + dot(c->m[k], a); }

/* where a line along an axis leaves the simple body: the body may be hollow, so the last triangle counts; 0 = it does not meet it */
static int leaves(const wr2_car_data *d, float x, float y, float z, int along, int sign, float *o)
{
    float p[3], best = 0; int i, k, a = (along + 1) % 3, b = (along + 2) % 3, any = 0;
    p[0] = x, p[1] = y, p[2] = z;
    for (i = 0; i < d->nfaces; i++) {
        const float *q[3]; float w[3], sum, at;
        for (k = 0; k < 3; k++) q[k] = d->hull[d->face[i][k]];
        for (k = 0; k < 3; k++) { const float *r = q[(k + 1) % 3], *s = q[(k + 2) % 3]; w[k] = (r[a] - p[a]) * (s[b] - p[b]) - (r[b] - p[b]) * (s[a] - p[a]); }
        sum = w[0] + w[1] + w[2];
        if (fabsf(sum) < 1e-4f || w[0] * sum < 0 || w[1] * sum < 0 || w[2] * sum < 0) continue;
        at = (w[0] * q[0][along] + w[1] * q[1][along] + w[2] * q[2][along]) / sum;
        if (!any || at * sign > best * sign) best = at, any = 1;
    }
    memcpy(o, p, 12), o[along] = best;
    return any && (best - p[along]) * sign > 1;
}
static void line(const wr2_car_data *d, float x, float y, float z, int along, int sign)
{
    float o[3];
    if (g_lines < LINES && leaves(d, x, y, z, along, sign, o)) g_line[g_lines][0][0] = x, g_line[g_lines][0][1] = y, g_line[g_lines][0][2] = z, memcpy(g_line[g_lines++][1], o, 12);
}
static int start(const ground *g, const char *game, const char *code, char *why, int nwhy)
{
    wr2_car_data d; float mid[3], half[3], y[2]; int i, k, s;
    if (!wr2_car_facts(game, code, &d, why, nwhy)) return 0;
    wr2_phys_setup(&g_car, &d, g_ease), g_data = d, g_ground = g, g_lift = (d.radius[0] + d.radius[1]) / 2 - d.wheel_y, g_lines = g_scrapes = 0;
    memset(&g_touch, 0, sizeof g_touch), g_touch.object = g_touch.mat = -1;
    for (k = 0; k < 3; k++) mid[k] = (d.lo[k] + d.hi[k]) / 2, half[k] = (d.hi[k] - d.lo[k]) / 2;
    y[0] = d.lo[1] + half[1] * .3f, y[1] = d.lo[1] + half[1] * .9f;       /* bumpers, and where the bonnet begins */
    for (s = -1; s < 2; s += 2) {
        for (k = 0; k < 2; k++) {
            for (i = 0; i < 15; i++) line(&d, mid[0] + half[0] * (i - 7) / 7.2f, y[k], mid[2], 2, s);
            for (i = 0; i < 9; i++) line(&d, mid[0], y[k], mid[2] + half[2] * (i - 4) / 4.4f, 0, s);
        }
        for (i = 0; i < 15; i++) line(&d, mid[0] + half[0] * (i % 5 - 2) / 2.2f, d.lo[1] + half[1] * (i < 5 ? .6f : i < 10 ? 1.2f : 1.5f), mid[2], 2, s);          /* rails between these heights */
        for (i = 0; i < 10; i++) line(&d, mid[0] + half[0] * (i & 1 ? .8f : -.8f), s < 0 ? d.hi[1] - half[1] * .9f : y[0], mid[2] + half[2] * (i / 2 - 2) / 2.3f, 1, s);     /* belly, roof */
    }
    if (g_lines < 20) { snprintf(why, nwhy, "%s_colli.cob is no closed body", code); return 0; }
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

/* the lines that something crosses: how deep the body is in it, against its normal */
typedef struct { float at[3], normal[3], deep; } dent;
static int dents(const wr2_phys *c, dent *q)
{
    static ground_piece close[3000]; int i, k, n = 0, m; float a[3], b[3], x, lo[3], hi[3]; ground_hit h;
    for (i = 0; i < 2 * g_lines; i++) for (place(c, g_line[i / 2][i & 1], a), k = 0; k < 3; k++) { if (!i || a[k] < lo[k]) lo[k] = a[k]; if (!i || a[k] > hi[k]) hi[k] = a[k]; }
    m = ground_near(g_ground, lo, hi, close, sizeof close / sizeof *close);
    for (i = 0; i < g_lines; i++) {
        place(c, g_line[i][0], a), place(c, g_line[i][1], b);
        if (!(m < 0 ? ground_ray(g_ground, a, b, &h) : ground_ray_near(g_ground, close, m, a, b, &h))) continue;
        for (x = 0, k = 0; k < 3; k++) q[n].at[k] = a[k] + (b[k] - a[k]) * h.t - c->pos[k], x -= (b[k] - a[k]) * h.normal[k];
        memcpy(q[n].normal, h.normal, 12), q[n].deep = x * (1 - h.t);
        if (!n || q[n].deep > q[0].deep) { dent t = q[0]; q[0] = q[n], q[n] = t, g_touch = h; }
        n++;
    }
    return n;
}
static void body(void *who, wr2_phys *c, float dt)
{
    static dent q[LINES + 1]; int n = dents(c, q), i, k, tries, left; float v[3], w, moved = 0;
    (void)who, g_scrapes = n > 0;
    if (!n) { g_free = 1; return; }
    for (i = 0; i < n; i++) wr2_phys_bounce(c, q[i].at, q[i].normal);
    for (k = 0; k < 3; k++) v[k] = c->m[0][k] * q[0].normal[0] + c->m[1][k] * q[0].normal[1] + c->m[2][k] * q[0].normal[2], w = 1 - fabsf(v[k]) * 2 * dt, c->spin[k] *= w;
    memcpy(c->pos, c->old_pos, 12), memcpy(c->m, c->old_m, sizeof c->m), wr2_phys_move(c, dt);
    for (tries = 0; (left = dents(c, q) && q[0].deep > .02f) && tries < 6; tries++) for (moved += q[0].deep, k = 0; k < 3; k++) c->pos[k] += q[0].normal[k] * (q[0].deep - .01f);
    if (g_free && ((left && q[0].deep > .3f) || moved > 3 + 20 * dt * sqrtf(dot(c->vel, c->vel)))) {      /* no way out, or only right through: it stays where it was */
        memcpy(c->pos, c->old_pos, 12), memcpy(c->m, c->old_m, sizeof c->m);
        for (k = 0; k < 3; k++) c->vel[k] *= .5f, c->spin[k] *= .5f;
    } else g_free = !left || q[0].deep <= .3f;
}

static void put(const float at[3], float m[3][3])
{
    float p[3]; int k;
    for (k = 0; k < 3; k++) p[k] = at[k] + m[1][k] * g_lift;
    wr2_phys_stand(&g_car, p, m[0], m[1], m[2]), g_scrapes = g_free = 0;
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
