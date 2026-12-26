/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - how the cars of World Racing 2 drive, see physics.h. */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "physics.h"
#include "../clip.h"

#define RPM 9.55f                                        /* rad/s -> revolutions a minute */
#define G   9.81f
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float limit(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static float sign_of(float x) { return x < 0 ? -1.f : 1.f; }
static void axis(const float m[3][3], int k, float *a) { a[0] = m[0][k], a[1] = m[1][k], a[2] = m[2][k]; }
static void cross(const float *a, const float *b, float *o) { float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0]; o[0] = x, o[1] = y, o[2] = z; }
static void out(const float m[3][3], const float *v, float *o) { int k; float r[3]; for (k = 0; k < 3; k++) r[k] = dot(m[k], v); memcpy(o, r, 12); }     /* car -> world */
static void times(const float a[3][3], const float b[3][3], float o[3][3])
{
    float r[3][3]; int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) r[i][k] = a[i][0] * b[0][k] + a[i][1] * b[1][k] + a[i][2] * b[2][k];
    memcpy(o, r, sizeof r);
}
/* e^x for small x, and slip^0.3: how much of its grip a tyre has at a part of the slip where it holds best */
static float little_exp(float x) { return ((((x * .008333334f + .04166667f) * x + .1666667f) * x + .5f) * x + 1) * x + 1; }
static float bite(float part) { return part > 0 ? fmaxf(0, little_exp(logf(part) * .3f)) : 0; }

/* ---- the car out of the game's table. The slider makes it slower to turn, lower and gives it more grip */
void wr2_phys_setup(wr2_phys *c, const wr2_car_data *d, float ease)
{
    float a = (ease * .75f + .25f) * (ease * .75f + .25f), wide = (d->hi[0] - d->lo[0]) * .1f, high = (d->hi[1] - d->lo[1]) * .1f, long_ = (d->hi[2] - d->lo[2]) * .1f, turn, up, most = 0; int i;
    memset(c, 0, sizeof *c);
    c->mass = d->mass, turn = (wide * wide + long_ * long_) * (d->mass / 10) * (1 + .5f * a);
    c->inertia[0] = turn * 1.2f, c->inertia[1] = turn, c->inertia[2] = turn * .7f, c->drag = high * wide * .3f;
    for (i = 0; i < 2; i++) c->radius[i] = d->radius[i], c->mount[i][0] = d->half[i], c->mount[i][1] = d->wheel_y + (i ? -.6f : .6f) * (d->radius[0] - d->radius[1]), c->mount[i][2] = d->z[i];
    c->front = d->front_weight * .01f;
    up = (d->radius[0] + d->radius[1]) * .5f + d->centre_y - d->wheel_y;          /* the centre of mass over the road */
    c->centre[1] = up / (1 + 1.25f * a) - up + d->centre_y, c->centre[2] = (1 - c->front) * d->z[1] + c->front * d->z[0];
    c->spring = d->spring, c->damper = d->damper, c->low = -d->out, c->high = d->in, c->stabilizer = d->stabilizer;
    c->grip = (1 + a) * d->grip, c->grip_rear = (1 - a * .66f) * (d->grip_rear - 1) + 1;
    for (i = 0; i < 2; i++) c->slip[i] = (1 + .25f * a) * d->slip[i], c->slip_less[i] = d->slip_less[i];
    c->back_force = d->back_force / (1 + .5f * a), c->drive = d->drive - 1, c->lock = d->lock * .01f;
    c->gears = d->gears, c->ratio[0] = d->ratio * d->reverse;
    for (i = 0; i < 7; i++) c->ratio[i + 2] = d->ratio * d->gear[i];
    c->torque_step = d->torque_step;
    for (i = 0; i < 21; i++) {
        c->torque[i] = d->torque_percent * .01f * (1 + .5f * a) * d->torque[i], most = fmaxf(most, c->torque[i]);
    }
    for (i = 0; c->torque[i] != 0; i++) ;                /* the last is 0 */
    c->top_revs = i ? i * c->torque_step : d->max_revs;
    c->clutch_most = 2 * most, c->flywheel = most * .5f / 1000, c->engine_brake = most * .9f / 1500;
    for (i = 0; i < 16; i++) if (c->torque[i] > 0) c->torque[i] += i * c->torque_step * (c->engine_brake / RPM);     /* the table is meant without what the engine itself holds back */
    c->by_itself = c->self_reverse = 1, c->falls = 1, c->doubled = 1;
}
void wr2_phys_ease(wr2_phys *c, const wr2_car_data *d, float ease) { wr2_phys n; wr2_phys_setup(&n, d, ease), memcpy(c, &n, offsetof(wr2_phys, want_steer)); }      /* only what the car is, not how it moves */
void wr2_phys_stand(wr2_phys *c, const float pos[3], const float right[3], const float up[3], const float forward[3])
{
    int i, k;
    memcpy(c->pos, pos, 12);
    for (k = 0; k < 3; k++) c->m[k][0] = right[k], c->m[k][1] = up[k], c->m[k][2] = forward[k], c->vel[k] = c->spin[k] = 0;
    for (i = 0; i < 4; i++) {
        const float *o = c->mount[i / 2]; float at[3] = {i & 1 ? o[0] : -o[0], o[1] - c->radius[i / 2], o[2]};
        out(c->m, at, c->last[i]);
        for (k = 0; k < 3; k++) c->last[i][k] += pos[k], c->normal[i][k] = up[k], c->wheel_vel[i][k] = 0;
        c->travel[i] = c->mean_travel[i] = c->load[i] = c->load_now[i] = c->wheel[i] = c->ahead[i] = 0, c->slips[i] = 0;
    }
    memcpy(c->old_pos, c->pos, 12), memcpy(c->old_m, c->m, sizeof c->m);
    c->steer = c->want_steer = c->gas = c->brake = c->handbrake = c->lock_to[0] = c->lock_to[1] = 0, c->revs = c->mean_revs = 1000, c->clutch = c->shift_wait = c->shift_cut = 0, c->gear = 1, c->touching = 0, c->reversing = 0;
}

/* ---- forces */
void wr2_phys_push(wr2_phys *c, int n, const float (*at)[3], const float (*force)[3], float dt)
{
    float sum[3] = {0}, turn[3] = {0}, mid[3], r[3], t[3], a[3]; int i, k;
    out(c->m, c->centre, mid);
    for (i = 0; i < n; i++) { for (k = 0; k < 3; k++) r[k] = (at[i][k] - mid[k]) * .1f, a[k] = force[i][k] * dt, sum[k] += a[k]; cross(r, a, t); for (k = 0; k < 3; k++) turn[k] += t[k]; }
    for (k = 0; k < 3; k++) c->vel[k] += sum[k] / c->mass, axis(c->m, k, a), c->spin[k] += (k == 2 ? -1 : 1) * dot(turn, a) / c->inertia[k];
}
static void round_axis(const wr2_phys *c, float *w) { int k; for (k = 0; k < 3; k++) w[k] = c->m[k][0] * c->spin[0] + c->m[k][1] * c->spin[1] - c->m[k][2] * c->spin[2]; }
static void speed_at(const wr2_phys *c, const float *w, const float *lever, float *v) { int k; cross(w, lever, v); for (k = 0; k < 3; k++) v[k] += c->vel[k]; }
static void lever_of(const wr2_phys *c, const float *at, float *r) { int k; out(c->m, c->centre, r); for (k = 0; k < 3; k++) r[k] = (at[k] - r[k]) * .1f; }

/* a blow for the damage: how much the car's speed changes, m/s; the original counts it ten times, a mere scrape fifty times */
static void blow(wr2_phys *c, const float *at, const float *change, float times_, const float *along, const float *normal)
{
    float a[3], v[3], s[3], x[3]; int i, k;
    if (normal && c->nscrapes < 4) for (i = c->nscrapes++, k = 0; k < 3; k++) c->scrape[i].at[k] = c->pos[k] + at[k], c->scrape[i].hard[k] = change[k] * times_, c->scrape[i].normal[k] = normal[k], c->scrape[i].along[k] = along[k];
    if (c->hurt.on) { for (k = 0; k < 3; k++) axis(c->m, k, x), a[k] = dot(at, x), v[k] = dot(change, x) * times_, s[k] = dot(along, x); wr2_damage_hit(&c->hurt, a, v, s); }
}
/* Searches two forces of 0.1 s: along the normal, until the point no longer goes into the thing, and to the side, until it no longer
 * slides, but half as strong as the first at most. Each step guesses from the last two how much a force does. */
static float apart(const float *a, const float *b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }
float wr2_phys_bounce(wr2_phys *c, const float at[3], const float normal[3])
{
    float two[2][3], force[2][3] = {{0}}, last[2][3] = {{0}}, left[2][3], was[2][3] = {{0}}, much[2] = {1, 1}, lever[3], w[3], before[3], v[3] = {0}, vel[3], spin[3], n, x; int i, k, pass;
    lever_of(c, at, lever), round_axis(c, w), speed_at(c, w, lever, before);
    if (dot(before, normal) >= 0) return 0;
    memcpy(two[0], at, 12), memcpy(two[1], at, 12), memcpy(vel, c->vel, 12), memcpy(spin, c->spin, 12);
    for (pass = 0; pass < 24; pass++) {
        wr2_phys_push(c, 2, (const float (*)[3])two, (const float (*)[3])force, .1f), round_axis(c, w), speed_at(c, w, lever, v);
        memcpy(c->vel, vel, 12), memcpy(c->spin, spin, 12);
        for (n = dot(v, normal), k = 0; k < 3; k++) left[0][k] = n * normal[k], left[1][k] = v[k] - left[0][k];
        for (i = 0; i < 2; i++) {
            if (pass) much[i] = (apart(last[i], force[i]) + 1e-4f) / (apart(was[i], left[i]) + 1e-4f);
            for (k = 0; k < 3; k++) was[i][k] = left[i][k], last[i][k] = force[i][k], force[i][k] -= left[i][k] * much[i];
        }
        n = sqrtf(dot(force[0], force[0])) * .5f, x = sqrtf(dot(force[1], force[1]));
        if (x > n) for (k = 0; k < 3; k++) force[1][k] *= n / x;
    }
    wr2_phys_push(c, 2, (const float (*)[3])two, (const float (*)[3])force, .1f);
    for (x = 0, k = 0; k < 3; k++) n = force[0][k] + force[1][k], x += n * n;
    if (!(sqrtf(x) > .1f)) return 0;
    x = apart(v, before);
    for (n = dot(before, normal), k = 0; k < 3; k++) w[k] = v[k] - before[k], spin[k] = before[k] - n * normal[k];
    blow(c, at, w, x > .2f * sqrtf(dot(before, before)) ? 10.f : 50.f, spin, normal);
    return x;
}

/* ---- moving: turns about the centre of mass */
void wr2_phys_move(wr2_phys *c, float dt)
{
    float s[3], q[3], e[3][3], a[3], b[3], r[3], u[3], f[3], l; int k;
    for (k = 0; k < 3; k++) s[k] = sinf(dt * c->spin[k]), q[k] = cosf(dt * c->spin[k]);
    e[0][0] = q[2] * q[1] - s[1] * s[0] * s[2], e[0][1] = s[1] * s[0] * q[2] + s[2] * q[1], e[0][2] = s[1] * q[0];
    e[1][0] = -q[0] * s[2], e[1][1] = q[2] * q[0], e[1][2] = -s[0];
    e[2][0] = -s[1] * q[2] - s[0] * q[1] * s[2], e[2][1] = s[0] * q[1] * q[2] - s[2] * s[1], e[2][2] = q[1] * q[0];
    out(c->old_m, c->centre, a), times(c->old_m, e, c->m);
    axis(c->m, 0, r), axis(c->m, 1, u), cross(r, u, f), l = sqrtf(dot(f, f));
    for (k = 0; k < 3; k++) f[k] /= l;
    for (cross(f, r, u), l = sqrtf(dot(u, u)), k = 0; k < 3; k++) u[k] /= l;
    cross(u, f, r);
    for (k = 0; k < 3; k++) c->m[k][0] = r[k], c->m[k][1] = u[k], c->m[k][2] = f[k];
    for (out(c->m, c->centre, b), k = 0; k < 3; k++) c->pos[k] = c->vel[k] * 10 * dt + c->old_pos[k] + a[k] - b[k];
}
/* ---- the body: each triangle is cut off at all faces of the simple body. The areas left inside say where it touches and, together, in which
 * direction; those that face the car count double, those that look away less. */
int wr2_phys_inside(const wr2_phys *c, const wr2_car_data *d, const float (*tri)[3][3], int n, wr2_dent *o)
{
    float all = 0, sum[3] = {0}, dir[3] = {0}, points[256][3], far, most = -1e30f, least = 1e30f, x; int hits = 0, np = 0, i, j, k, f;
    for (far = 0, i = 0; i < d->nhull; i++) far = fmaxf(far, dot(d->hull[i], d->hull[i]));
    for (far = sqrtf(far), i = 0; i < n; i++) {
        float buf[2][24][3], (*p)[3] = buf[0], (*q)[3] = buf[1], area[3] = {0}, mid[3] = {0}, l; int np_ = 3, m, skip = 0;
        for (k = 0; k < 3; k++) { float a = tri[i][0][k] - c->pos[k], b = tri[i][1][k] - c->pos[k], e = tri[i][2][k] - c->pos[k]; skip |= (a > far && b > far && e > far) || (a < -far && b < -far && e < -far); }
        if (skip) continue;
        for (j = 0; j < 3; j++) { float w[3]; for (k = 0; k < 3; k++) w[k] = tri[i][j][k] - c->pos[k]; for (k = 0; k < 3; k++) p[j][k] = c->m[0][k] * w[0] + c->m[1][k] * w[1] + c->m[2][k] * w[2]; }
        for (f = 0; f < d->nfaces && np_ > 2; f++) {
            void *swap; m = cut((const float (*)[3])p, np_, d->hull[d->face[f][0]], d->side[f], q);
            swap = p, p = q, q = swap, np_ = m;
        }
        if (np_ < 3) continue;
        if (!hits) o->first = i;
        for (hits++, j = 0; j < np_; j++) { float w[3]; out(c->m, p[j], w), memcpy(p[j], w, 12); }
        if (np + np_ < 256) memcpy(points[np], p, 12 * (size_t)np_), np += np_;
        for (j = 1; j < np_ - 1; j++) {
            float u[3], v[3], w[3];
            for (k = 0; k < 3; k++) u[k] = p[j][k] - p[0][k], v[k] = p[j + 1][k] - p[0][k];
            for (cross(u, v, w), l = sqrtf(dot(w, w)), all += 3 * l, k = 0; k < 3; k++) area[k] += w[k], x = (p[0][k] + p[j][k] + p[j + 1][k]) * l, mid[k] += x, sum[k] += x;
        }
        x = 1;
        if ((l = sqrtf(dot(mid, mid))) > 1e-5f) { x = 1 - dot(area, mid) / l / sqrtf(dot(area, area)); if (x > 1) x = 2; }
        for (k = 0; k < 3; k++) dir[k] += area[k] * x;
    }
    if (!hits || !(all >= 1e-4f) || !((x = sqrtf(dot(dir, dir))) > 0)) return 0;
    for (k = 0; k < 3; k++) o->at[k] = sum[k] / all, o->normal[k] = dir[k] / x;
    for (i = 0; i < np; i++) most = fmaxf(most, dot(o->normal, points[i]));
    for (i = 0; i < d->nhull; i++) { float w[3]; out(c->m, d->hull[i], w), least = fminf(least, dot(o->normal, w)); }
    for (k = 0; k < 3; k++) o->out[k] = np ? fmaxf(0, most - least) * o->normal[k] : 0;
    return hits;
}
/* when in this step did it touch? Halved five times; it bounces there, starts the step anew with its new speed, and leaves what it is still in */
float wr2_phys_collide(wr2_phys *c, const wr2_car_data *d, const float (*tri)[3][3], int n, float dt, int *which)
{
    wr2_dent o; float from = 0, to = dt, t, hard, l; int i, k;
    if (!wr2_phys_inside(c, d, tri, n, &o)) return -1;
    if (which) *which = o.first;
    for (i = 0; i < 5; i++) if (t = (from + to) * .5f, wr2_phys_move(c, t), wr2_phys_inside(c, d, tri, n, &o)) to = t; else from = t;
    hard = wr2_phys_bounce(c, o.at, o.normal);
    if ((l = sqrtf(dot(o.at, o.at))) <= 1e-4f) l = 1;
    for (k = 0; k < 3; k++) c->spin[k] -= 2 * fabsf(c->m[0][k] * o.at[0] + c->m[1][k] * o.at[1] + c->m[2][k] * o.at[2]) / l * c->spin[k] * dt;
    wr2_phys_move(c, dt);
    if (wr2_phys_inside(c, d, tri, n, &o)) for (k = 0; k < 3; k++) c->pos[k] += o.out[k];
    return hard;
}

/* ---- two cars. The faces of b are cut off at those of a: the middle of what is left, by area, is where they touch */
int wr2_phys_overlap(const wr2_phys *a, const wr2_car_data *da, const wr2_phys *b, const wr2_car_data *db, float at[3])
{
    float mid[3], corner[2][128][3], side[128][3], sum[3] = {0}, all = 0; int i, j, k, f;
    for (k = 0; k < 3; k++) mid[k] = (a->pos[k] + b->pos[k]) * .5f;
    for (j = 0; j < da->nhull; j++) for (out(a->m, da->hull[j], corner[0][j]), k = 0; k < 3; k++) corner[0][j][k] = corner[0][j][k] + a->pos[k] - mid[k];      /* in this order, see cut() */
    for (j = 0; j < db->nhull; j++) for (out(b->m, db->hull[j], corner[1][j]), k = 0; k < 3; k++) corner[1][j][k] = corner[1][j][k] + b->pos[k] - mid[k];
    for (f = 0; f < da->nfaces; f++) out(a->m, da->side[f], side[f]);
    for (i = 0; i < db->nfaces; i++) {
        float buf[2][25][3], (*p)[3] = buf[0], (*q)[3] = buf[1]; int n = 3; void *swap;
        for (j = 0; j < 3; j++) memcpy(p[j], corner[1][db->face[i][j]], 12);
        for (f = 0; f < da->nfaces && n > 2 && n < 24; f++) n = cut((const float (*)[3])p, n, corner[0][da->face[f][0]], side[f], q), swap = p, p = q, q = swap;
        for (j = 1; j < n - 1; j++) {
            float u[3], v[3], w[3], l;
            for (k = 0; k < 3; k++) u[k] = p[j][k] - p[0][k], v[k] = p[j + 1][k] - p[0][k];
            for (cross(u, v, w), l = sqrtf(dot(w, w)), all += 3 * l, k = 0; k < 3; k++) sum[k] += (p[0][k] + p[j][k] + p[j + 1][k]) * l;
        }
    }
    if (!(all >= 1e-4f)) return 0;
    for (k = 0; k < 3; k++) at[k] = sum[k] / all + mid[k];
    return 1;
}
/* a is moved away from b until they are free of each other, only then they push: along the line between them and so hard that they part half as fast
 * as they met. The mass of each decides, nobody is favoured. */
float wr2_phys_crash(wr2_phys *a, const wr2_car_data *da, wr2_phys *b, const wr2_car_data *db)
{
    static const float none[3];
    float at[3], last[3], in[3], free_[3], ra = 0, rb = 0, l = 0, lever[2][3], w[3], va[3], vb[3], dir[3], met, one[2][3], force[2][3], x; wr2_phys *c[2]; int i, k, pass;
    for (i = 0; i < da->nhull; i++) ra = fmaxf(ra, dot(da->hull[i], da->hull[i]));
    for (i = 0; i < db->nhull; i++) rb = fmaxf(rb, dot(db->hull[i], db->hull[i]));
    for (ra = sqrtf(ra) + sqrtf(rb), k = 0; k < 3; k++) dir[k] = a->pos[k] - b->pos[k], l += dir[k] * dir[k];
    if (l > ra * ra || !wr2_phys_overlap(a, da, b, db, at)) return -1;
    if ((l = sqrtf(l)) <= 1e-4f) axis(a->m, 0, dir), l = 1;
    for (memcpy(last, at, 12), k = 0; k < 3; k++) in[k] = a->pos[k], free_[k] = in[k] + dir[k] * (ra / l), a->pos[k] = (in[k] + free_[k]) * .5f;
    for (i = 0; i < 17; i++)
        if (wr2_phys_overlap(a, da, b, db, last)) for (k = 0; k < 3; k++) in[k] = a->pos[k], a->pos[k] = (in[k] + free_[k]) * .5f;
        else { for (k = 0; k < 3; k++) free_[k] = a->pos[k], a->pos[k] = (in[k] + free_[k]) * .5f; if (i >= 8) break; }
    for (l = 0, k = 0; k < 3; k++) at[k] = (at[k] + last[k]) * .5f, dir[k] = a->pos[k] - b->pos[k], l += dir[k] * dir[k];
    for (l = sqrtf(l), c[0] = a, c[1] = b, i = 0; i < 2; i++) for (k = 0; k < 3; k++) one[i][k] = at[k] - c[i]->pos[k];
    if (l < 1e-4f) return 0;
    lever_of(a, one[0], lever[0]), lever_of(b, one[1], lever[1]);
    round_axis(a, w), speed_at(a, w, lever[0], va), round_axis(b, w), speed_at(b, w, lever[1], vb);
    for (met = 0, k = 0; k < 3; k++) dir[k] /= l, force[0][k] = dir[k], force[1][k] = -dir[k], met += (vb[k] - va[k]) * dir[k];
    if (met <= 0) return 0;
    for (pass = 0; pass < 12; pass++) {
        float v[2][3], keep[6]; double much;
        for (i = 0; i < 2; i++) {
            memcpy(keep, c[i]->vel, 12), memcpy(keep + 3, c[i]->spin, 12);
            wr2_phys_push(c[i], 1, (const float (*)[3])one[i], (const float (*)[3])force[i], .1f), round_axis(c[i], w), speed_at(c[i], w, lever[i], v[i]);
            memcpy(c[i]->vel, keep, 12), memcpy(c[i]->spin, keep + 3, 12);
        }
        for (x = 0, k = 0; k < 3; k++) x += ((vb[k] - va[k]) - (v[1][k] - v[0][k])) * dir[k];
        if (fabsf(x) < 1e-5f) break;
        if (!((much = met * 1.5 / x) > 0)) return 0;
        for (i = 0; i < 2; i++) for (k = 0; k < 3; k++) force[i][k] = (float)(force[i][k] * much);
    }
    for (i = 0; i < 2; i++) wr2_phys_push(c[i], 1, (const float (*)[3])one[i], (const float (*)[3])force[i], .1f);
    for (i = 0; i < 2; i++) { for (k = 0; k < 3; k++) va[k] = force[i][k] / c[i]->mass; blow(c[i], one[i], va, 1, none, NULL); }       /* N x 0.1 s / kg x 10 */
    return met;
}

/* ---- the engine */
float wr2_phys_torque(const wr2_phys *c, float revs, float gas)
{
    const float v = sqrtf(dot(c->vel, c->vel)); float k = revs / (c->torque_step * (c->boost ? 1.2f : 1) * (c->tow > 0 && v > 1 ? 1 + .15f * fminf(1, c->tow / v) : 1)), t = 0; int i = (int)k;      /* behind another car it pulls up to higher revs */
    if (revs < 0) return 0;
    if (k < 21) t = (k - i) * (c->torque[i + 1] - c->torque[i]) + c->torque[i];
    return (c->boost ? 3 : 1) * t * gas - revs / RPM * c->engine_brake;
}
static int driven(const wr2_phys *c, int wheel) { return c->drive == 2 || (c->drive == 1) == (wheel < 2); }
static float driven_revs(const wr2_phys *c)
{
    const float *w = c->wheel;
    return (c->drive == 2 ? (w[0] + w[1] + w[2] + w[3]) * .25f : c->drive == 1 ? (w[0] + w[1]) * .5f : (w[2] + w[3]) * .5f) * RPM;
}
static float ratio(const wr2_phys *c, int gear) { return c->ratio[gear + 1]; }
static float pull(const wr2_phys *c, int gear, float revs) { return ratio(c, gear) * wr2_phys_torque(c, revs * ratio(c, gear), 1); }
int wr2_phys_up(const wr2_phys *c)
{
    const int g = c->gear; float next, now;
    if (g < 1 || g >= c->gears || ratio(c, g) <= 0) return 0;
    next = ratio(c, g + 1) * wr2_phys_torque(c, c->revs * ratio(c, g + 1) / ratio(c, g), 1), now = ratio(c, g) * wr2_phys_torque(c, c->revs, 1);
    return next > now && next > 1;
}
static int other_gear(const wr2_phys *c, int by)         /* the next one that still works; 0 = none */
{
    int g = c->gear + by;
    while (g > 0 && g <= c->gears && c->hurt.lost >> g & 1) g += by;
    return g > 0 && g <= c->gears ? g : 0;
}
static void change(wr2_phys *c, int gear, float wait) { c->gear = gear, c->shift_wait = wait, c->clutch = 0, c->shift_cut = .5f; if (c->hurt.bad_gearbox > 0) c->shift_cut += wr2_damage_chance(&c->hurt) * c->hurt.bad_gearbox * 3; }
/* by hand, as the original does it: at any speed, nothing is refused; between reverse, neutral and first the drive is not cut */
int wr2_phys_shift(wr2_phys *c, int by)
{
    const int next = by < 0 && c->gear < 2 ? c->gear - 1 : by > 0 && c->gear < 0 ? 0 : other_gear(c, by); const float wait = c->shift_wait;
    if (next < -1 || next == c->gear || (!next && c->gear > 1) || (!next && by > 0 && c->gear >= 0)) return 0;
    if (by < 0 && c->gear < 2) c->gear = next, c->clutch = 0, c->shift_cut = 0; else { change(c, next, wait); if (next == 1) c->shift_cut -= .5f; }
    c->reversing = 0;
    return 1;
}
static void gearbox(wr2_phys *c, float dt)
{
    float revs = driven_revs(c), lim = fmaxf(1500, c->top_revs * .33f), at = revs * ratio(c, c->gear), want; int i, any = 0, next;
    if (c->shift_wait > 0) c->shift_wait = fmaxf(0, c->shift_wait - dt); else if (c->shift_wait < 0) c->shift_wait = fminf(0, c->shift_wait + dt);
    for (i = 0; i < 4; i++) if (driven(c, i)) { any |= c->slips[i]; if (c->slips[i] == 2) c->clutch = 0; }
    /* it changes where the neighbour pulls 5 % better, not while a wheel slips, and not back and forth */
    if (!any && c->by_itself && c->gear > 0) {
        if (c->shift_wait >= 0) while (c->gear > 1 && .95f * pull(c, c->gear - 1, revs) > pull(c, c->gear, revs) && (next = other_gear(c, -1))) change(c, next, .5f);
        if (c->shift_wait <= 0) while (c->gear < c->gears && .95f * pull(c, c->gear + 1, revs) > pull(c, c->gear, revs) && (next = other_gear(c, 1))) change(c, next, -1.5f);
    }
    if (c->gear == 0 || (c->revs < 1200 && at < 1200)) c->clutch = 0;
    else if (c->clutch < 1) {
        if (at > c->revs) { if (c->revs > lim) c->clutch = 1; }
        else {
            float over = c->top_revs - lim, back = limit((c->revs - at) / over * .66f, 0, .5f);
            want = limit((.5f - back) * .5f + 2 * (c->revs - lim) / over, 0, 1);
            c->clutch = want > c->clutch ? fminf(want, c->clutch + dt * 6) : fmaxf(want, c->clutch - dt * 6);
        }
    }
    c->power = c->boost ? 1 : c->gas;
    if (c->shift_cut > 0) c->clutch = 0, c->shift_cut -= 2 * dt, c->power = 0;
}
/* less gas while the driven wheels spin; cars with all wheels driven have none */
static void traction(wr2_phys *c, const float *slip)
{
    float most[4], x; int i;
    c->held = 0;
    if (!c->traction || c->boost || c->drive == 2) return;
    for (i = 0; i < 4; i++) {
        float v = c->ahead[i], w = c->radius[i / 2] * .1f * c->wheel[i];
        if (c->load[i] <= 1) { most[i] = .9f; continue; }
        most[i] = w * (w - v) < 0 ? 0 : bite(fminf(1, fabsf(w - v) / (sqrtf(w * w + v * v) + 1e-4f) * fminf(1, fabsf(v)) / slip[i]));
    }
    x = fmaxf(0, ((c->drive ? most[0] + most[1] : most[2] + most[3]) * .5f - .8f) / .2f), c->power *= limit(1 - x * x, 0, 1), c->held = x > 0;
}
/* what goes through the clutch, and what is left for the engine to turn faster */
static float through_clutch(const wr2_phys *c, float engine, float dt, float more)
{
    float at = driven_revs(c) * ratio(c, c->gear), can = c->clutch_most * c->clutch * more, all = (c->revs - at) / RPM / dt * (c->flywheel * more) + engine;
    if (!c->gear) can = 0;
    return fabsf(can) > fabsf(all) ? all : all < 0 ? -can : can;
}

/* ---- steering: the wheel turns with 4 rad/s, back to the middle twice as fast; the inner front wheel turns further */
static void steering(wr2_phys *c, float dt)
{
    float s = c->steer, want = c->want_steer + c->hurt.bad_springs * c->hurt.pull * .1f, l, x;
    if (s > want) s = fmaxf(want, s - dt * (s > 0 ? 8 : 4)); else s = fminf(want, s + dt * (s < 0 ? 8 : 4));
    c->steer = s = limit(s, -.8f, .8f), c->lock_to[0] = c->lock_to[1] = s;
    if (fabsf(s) <= 1e-4f) return;
    l = c->mount[0][2] - c->mount[1][2], x = l / tanf(s);
    c->lock_to[0] = atanf(l / (x + c->mount[0][0])), c->lock_to[1] = atanf(l / (x - c->mount[0][0]));
}

/* ---- wheels: where they touch, and the springs */
static void mount_of(const wr2_phys *c, int i, float y, float *o) { const float *w = c->mount[i / 2]; float a[3]; a[0] = i & 1 ? w[0] : -w[0], a[1] = w[1] - (c->banked ? .5f : 0) - c->radius[i / 2] + y, a[2] = w[2]; out(c->m, a, o); }
static void rattle(float *hit, const float *up) { float x = (sinf(hit[2] * .4f) + sinf(hit[0] * .5f)) * .5f * .2f - .5f; int k; for (k = 0; k < 3; k++) hit[k] += x * up[k]; }      /* a flat tyre: half a dm lower, and not round */
static int springs(wr2_phys *c, float dt, wr2_ask ask, void *who, float grip[4], float roll[4], int marks[4])          /* below which wheels there is ground, even if it hangs just over it */
{
    int met = 0; float up[3], at[4][3], force[4][3], mean[4], over[4], lift = 0, range = c->high - c->low; const float spring = c->spring * (c->banked ? 2.5f : 1); int i, k;
    axis(c->m, 1, up);
    for (i = 0; i < 4; i++) {
        float from[3], to[3], was, now; wr2_touch t; float hit[3];
        mount_of(c, i, 0, at[i]);
        for (was = 0, k = 0; k < 3; k++) was += (c->last[i][k] - c->pos[k] - at[i][k]) * up[k];
        for (k = 0; k < 3; k++) from[k] = c->pos[k] + at[i][k] + up[k] * (fmaxf(0, was) + 15), to[k] = c->pos[k] + at[i][k] + up[k] * (c->low - .5f);
        t.marks = 0;
        if (ask(who, i, from, to, &t)) {
            marks[i] = t.marks, met |= 1 << i, c->touching |= 1 << i, memcpy(hit, t.point, 12), memcpy(c->normal[i], t.normal, 12), grip[i] *= t.grip * t.grip, roll[i] = t.roll, memcpy(c->last[i], hit, 12);
            if (c->hurt.burst >> i & 1) rattle(hit, up);
            for (now = 0, k = 0; k < 3; k++) now += (hit[k] - c->pos[k] - at[i][k]) * up[k];
        } else {
            c->touching &= ~(1 << i), now = c->travel[i] = c->mean_travel[i] = c->low, roll[i] = 0;
            for (k = 0; k < 3; k++) hit[k] = c->pos[k] + at[i][k] + up[k] * c->low, c->normal[i][k] = up[k];
            memcpy(c->last[i], hit, 12);
        }
        if (now < c->low) c->touching &= ~(1 << i), now = c->low;
        over[i] = 0;
        if (now > c->high) over[i] = now - c->high, lift = fmaxf(lift, over[i]), now = c->high;
        mean[i] = (c->travel[i] + now) * .5f, c->travel[i] = now;
    }
    for (k = 0; k < 3; k++) c->pos[k] += lift * up[k];       /* a spring at its end lifts the car */
    for (i = 0; i < 4; i++) {
        float share = 2 * (i < 2 ? c->front : 1 - c->front), v = (mean[i] - c->mean_travel[i]) / dt, x = (mean[i] - c->low + over[i]) / range, other = mean[i ^ 1], hold, bear, slope;
        hold = (mean[i] - other) / range * spring * c->stabilizer * .25f + ((1 - c->hurt.bad_springs) * .9f + .1f) * (share * (c->damper / range * 4.5f * v));
        hold += share * ((mean[i] - other - (c->mean_travel[i] - c->mean_travel[i ^ 1])) / dt * (c->stabilizer * c->damper * .25f));
        if (c->hurt.on && over[i] > 0) c->hurt.springs += (1.01f - c->hurt.springs * .01f) * (x / dt * .25f) * (c->hurt.offroad ? wr2_rules.offroad : 1) * wr2_rules.bottom * 1e-5f;
        if (x < 1) x *= x;
        bear = share * (2 * x * spring), slope = fmaxf(.2f, dot(c->normal[i], up));
        for (k = 0; k < 3; k++) force[i][k] = (hold + bear) / slope * c->normal[i][k];
        c->load_now[i] = fmaxf(0, bear / slope), c->load[i] = fmaxf(0, c->load_now[i] * .5f + c->load[i] * .5f);
    }
    memcpy(c->mean_travel, mean, sizeof mean);
    wr2_phys_push(c, 4, (const float (*)[3])at, (const float (*)[3])force, dt);
    return met;
}

/* ---- what wears down */
/* how much each tyre slides, 0 .. 1: to the side from 8 degrees on, along if it spins or is locked, and only if it also has to hold something */
static void tyres(wr2_phys *c, const float *side, const float *fore, const float *side_speed, const float *fore_speed, const float *angle, const int *marks, float dt)
{
    wr2_damage *h = &c->hurt; int i;
    for (i = 0; i < 4; i++) {
        float share = (i < 2 ? c->front : 1 - c->front) * (c->grip * c->mass * G) * .5f, own = c->radius[i / 2] * .1f * c->wheel[i], v = c->ahead[i], part, x;
        part = fabsf(v) > 1e-4f ? fminf(1, fabsf((own - v) / v)) : 1;
        x = fminf(1, fabsf(side[i]) / share * 4) * (limit((fabsf(side_speed[i]) - .25f) / 15, 0, 1) * limit((asinf(fminf(1, angle[i])) * 90 / 1.57079637f - 8) / 14, 0, 1));
        x += fminf(1, fabsf(fore[i]) / share * 4) * (limit((fabsf(fore_speed[i]) - .25f) / 3, 0, 1) * part);
        h->slide[i] = x = fminf(1, x);
        if (!h->on) continue;                            /* only to be heard */
        if (h->tyre[i] < 100 && c->touching >> i & 1 && x > .5f) h->tyre[i] += x * dt * wr2_rules.drift;
        h->skid[i] = fmaxf(0, h->skid[i] - dt);
        if (!(c->touching >> i & 1) || !marks[i] || x <= .5f || (x - .4f) * 1.6666f <= .65f || c->slips[i] != 1) continue;
        if ((h->skid[i] += 2 * dt) > 1) h->skid[i] = fminf(4, h->skid[i]), h->tyre[i] += wr2_rules.hot_tyre * h->skid[i] * dt;     /* it smokes */
    }
}
void wr2_phys_wear(wr2_phys *c, float dt)
{
    wr2_damage *h = &c->hurt; const wr2_damage_rules *r = &wr2_rules; const int g = c->gear; float a = 1.1f, b = 1, part = c->revs / c->top_revs, v, x; int i;
    if (!h->on) return;
    if (h->time > 0 || dot(c->vel, c->vel) > 4) h->time += dt;
    /* over the revs where the next gear would pull better: engine and gearbox suffer */
    if (g > 0) x = ratio(c, g), a = g < 7 ? ratio(c, g + 1) * wr2_phys_torque(c, x > 0 ? c->revs * (ratio(c, g + 1) / x) : c->revs, 1) : 0, b = x * wr2_phys_torque(c, c->revs, 1);
    if (a > b && a > 1) {
        if (part > .9f && h->time > 10) h->heat += part * dt * r->heat * r->over_revs;
        h->gearbox += (1 - (float)(g / c->gears)) * (((a - b) / a + 1) * part) * r->shifting * dt;
    }
    if (c->boost) h->heat += r->heat * r->nitro * dt;
    h->gearbox = fminf(100, h->gearbox);
    if (h->gearbox >= 100 - 5 * (c->gears - h->nlost) && c->gears > h->nlost + 1) for (i = 0; i < 64; i++) {
        const int k = 1 + (int)(wr2_damage_chance(h) * c->gears);
        if (k > c->gears || h->lost >> k & 1 || k == g) continue;
        h->lost |= 1 << k, h->nlost++; break;
    }
    if (c->power > .1f && h->time > 10) h->heat += r->heat * dt * part;
    h->heat = limit(h->heat - r->cool * dt * (1 - c->tow / fmaxf(3, sqrtf(dot(c->vel, c->vel)))), 0, 1);      /* behind another car there is less air to cool it */
    if ((r->water_high - r->water_low) * h->heat >= 10) h->motor += r->hot_motor * dt * h->heat;
    x = apart(c->pos, c->old_pos) * .1f;
    if (x > 0 && x < 20) for (i = 0; i < 4; i++) if (c->touching >> i & 1) h->tyre[i] += x * r->wear;
    if ((c->touching & 15) == 5 || (c->touching & 15) == 10) for (i = 0; i < 4; i++) if (c->touching >> i & 1) h->tyre[i] += r->two_wheels * dt;
    v = sqrtf(dot(c->vel, c->vel)), x = v / 27.8f;
    h->brake_heat += fminf(1, sqrtf((1 - h->fade) * (1 - h->bad_brakes))) * ((c->load[0] + c->load[1] + c->load[2] + c->load[3]) / (c->mass * G) * (x * c->brake)) * r->brake_heat * dt;
    if (v > 1 && h->brake_heat > 0) h->brake_heat -= (1 - .5f * c->tow / v) * r->brake_cool * dt * x * x * .75f;
    h->brake_heat = limit(h->brake_heat, 0, 100), h->fade = limit((h->brake_heat - 90) / 20, 0, 1);
    h->brakes += h->fade * r->hot_brake * dt;
    wr2_damage_sum(h);
    if (c->want_steer > .2f) h->pull = -1; else if (c->want_steer < -.2f) h->pull = 1;
    if (h->bad_motor <= 0) h->stutter = 0, h->runs = 1;
    else {
        if (h->stutter > 0 && (h->stutter -= dt) <= 0) h->stutter = 0, h->runs = 2 * (1 - h->bad_motor * .9f) * wr2_damage_chance(h) + .1f;
        if (h->runs > 0 && (h->runs -= dt) <= 0) h->runs = 0, h->stutter = wr2_damage_chance(h) * h->bad_motor + .1f;
    }
}

/* ---- the step */
typedef struct { float at[3], lever[3], side[3], fore[3], light /* 1 / what turns with the wheel */; } contact;
static void differential(const wr2_phys *c, int first, float torque, float *t)
{
    float a = fmaxf(0, c->load[first]) + 1, b = fmaxf(0, c->load[first + 1]) + 1;
    t[first] = (a / (a + b) * c->lock + (1 - c->lock) * .5f) * torque, t[first + 1] = (b / (a + b) * c->lock + (1 - c->lock) * .5f) * torque;
}
void wr2_phys_wake(wr2_phys *c, const wr2_phys *lead, float share)
{
    float back[3], d[3], v = sqrtf(dot(lead->vel, lead->vel)), behind = 0, beside, wide; int k;
    if (v < 1 || !(c->touching & 15)) return;
    for (k = 0; k < 3; k++) back[k] = -lead->vel[k] / v, d[k] = c->pos[k] - lead->pos[k], behind += d[k] * back[k];
    if (behind < 1 || behind > v * 20) return;           /* two seconds long */
    for (k = 0; k < 3; k++) d[k] -= behind * back[k];
    beside = sqrtf(dot(d, d)), wide = fmaxf(0, beside - 10) / behind * 8;
    if (wide > 1) return;
    for (share *= (1 - behind / (v * 20)) * (1 - wide) * .5f, k = 0; k < 3; k++) c->air[k] += (lead->vel[k] - c->air[k]) * share;
}
void wr2_phys_step(wr2_phys *c, float dt, wr2_ask ask, wr2_body body, void *who)
{
    float wind[3], more = 1; const int own = c->drive;
    enum { PARTS = 24 };                                 /* the tyres need shorter steps */
    float grip[4], roll[4], v, h = dt / PARTS, engine, axle, turn[4] = {0}, stop[2], share[2], all, idle, push[4][3], slip[4], hold_side[4] = {1, 1, 1, 1}, hold_fore[4] = {1, 1, 1, 1}, was_side[4] = {0}, was_fore[4] = {0};
    contact w[4]; float at[4][3], sides[4] = {0}, fores[4] = {0}, angle[4] = {0}; int i, k, part, met, marks[4] = {0}; const wr2_damage *h_ = &c->hurt;
    for (i = 0; i < 4; i++) grip[i] = i < 2 ? c->grip : c->grip * c->grip_rear, slip[i] = c->slip[i / 2] * (h_->burst >> i & 1 ? wr2_rules.burst_slip : 1);
    for (i = 0; i < 4; i++) if (h_->tyre[i] > 50) grip[i] *= 1 - (h_->tyre[i] - 50) / 50 * wr2_rules.tyre_grip;
    /* nitro: for that long all wheels are driven, but in the first gear */
    if (c->nitro <= 0) c->boost = 0;
    if (c->boost) c->nitro = fmaxf(0, c->nitro - .075f * dt), more = 3;
    k = (c->boost && c->gear > 1) || (c->plus && (c->gear > 1 || (c->all && dot(c->vel, c->vel) > 2.5f * 2.5f))), c->all = k;
    if (k) c->drive = 2;
    /* air */
    if ((v = sqrtf(dot(c->vel, c->vel))) > .1f) c->tow = dot(c->vel, c->air) / v;
    for (k = 0; k < 3; k++) wind[k] = c->vel[k] - c->air[k];
    if ((v = sqrtf(dot(wind, wind))) > .001f) { float a = v * c->drag * v * .5f * 1.2f * (h_->bad_body + h_->bad_body + 1) * (dt / c->mass); for (k = 0; k < 3; k++) c->vel[k] -= wind[k] / v * a; }
    memcpy(c->old_pos, c->pos, 12), memcpy(c->old_m, c->m, sizeof c->m);
    wr2_phys_move(c, dt);
    if (body) body(who, c, dt);
    met = springs(c, dt, ask, who, grip, roll, marks);
    /* engine, clutch, gears */
    idle = limit((750 - c->revs) / 800, 0, 1), c->gas = fmaxf(c->gas, idle);
    gearbox(c, dt), traction(c, slip);
    if (h_->stutter > 0) c->power = fminf(.25f, c->power), c->boost = 0;
    if (h_->dead) c->power = 0;
    engine = wr2_phys_torque(c, c->mean_revs, c->power), axle = through_clutch(c, engine, dt, more) * ratio(c, c->gear);
    steering(c, dt);
    /* the wheels on the ground */
    for (i = 0; i < 4; i++) {
        contact *q = &w[i]; float f[3], l, r = ratio(c, c->gear);
        axis(c->m, 2, f), axis(c->m, 0, q->side);
        if (met & 1 << i) {
            const float *n = c->normal[i];
            for (cross(n, f, q->side), l = sqrtf(dot(q->side, q->side)), k = 0; k < 3; k++) q->side[k] /= fmaxf(l, 1e-6f);
            cross(q->side, n, f);
        }
        if (i < 2) { float a = c->lock_to[i], s = sinf(a), o = cosf(a), t; for (k = 0; k < 3; k++) t = q->side[k] * o - f[k] * s, f[k] = q->side[k] * s + f[k] * o, q->side[k] = t; }
        memcpy(q->fore, f, 12), mount_of(c, i, c->travel[i], q->at), memcpy(at[i], q->at, 12), lever_of(c, q->at, q->lever);
        q->light = 2;
        if (c->gear && driven(c, i) && c->clutch > .01f) q->light = 1 / (fabsf(c->flywheel * more * r * r * (c->drive == 2 ? .25f : .5f)) + .5f);
    }
    /* brakes: shared out by weight; a little always drags */
    all = c->grip * c->mass * G;
    for (i = 0; i < 2; i++) share[i] = fmaxf(.1f, grip[2 * i] * c->load[2 * i] + grip[2 * i + 1] * c->load[2 * i + 1] + all * .1f);
    for (v = share[0] + share[1], i = 0; i < 2; i++) stop[i] = c->radius[i] * .1f * .5f * fmaxf(.01f, fminf(1, 1 - fmaxf(h_->fade, h_->bad_brakes)) * c->brake) * (share[i] / v * all * 1.05f) * (i ? 1 - c->brakes_front : 1 + c->brakes_front);
    stop[1] = fmaxf(stop[1], all * .5f * c->handbrake * (c->radius[1] * .1f));
    if (c->drive != 1) differential(c, 2, axle * (c->drive ? .6f : 1), turn);
    if (c->drive) differential(c, 0, axle * (c->drive == 2 ? .4f : 1), turn);
    for (part = 0; part < PARTS; part++) {
        float round[3], back = 0, hold[4];
        round_axis(c, round);
        for (i = 0; i < 4; i++) {
            float p[3], fore, side, own, less, rim, x, y, s, l, n, q, load = grip[i] * c->load[i];
            speed_at(c, round, w[i].lever, p), fore = dot(p, w[i].fore), side = dot(p, w[i].side), own = c->radius[i / 2] * .1f * c->wheel[i], rim = fabsf(own);
            less = (fmaxf(0, rim - 10) / c->slip_less[i / 2] + 1) / slip[i];                    /* the faster, the less slip it stands */
            if (!part) angle[i] = fabsf(side) / (sqrtf(side * side + own * own) + 1e-4f);
            x = bite(fminf(1, fabsf(side) / (sqrtf(side * side + own * own) + 1e-4f) * less));
            q = x * 1.8f <= 1 ? sqrtf(x * 1.8f) : 1 / fmaxf(0, little_exp((x * 1.8f - 1) * .05f));
            q *= fminf(1, fabsf(fore)), back += load * (own * side < 0 ? -q : q);               /* turns the car back into its direction */
            y = bite(fminf(1, fabsf(own - fore) / (sqrtf(fore * fore + own * own) + 1e-4f) * less));
            s = -sign_of(side) * load * x * hold_side[i], fore -= own, l = -sign_of(fore) * hold_fore[i] * load * y;
            n = sqrtf(fore * fore + side * side) + 1e-4f, l *= (fabsf(fore) + 1e-4f) / n, s *= (fabsf(side) + 1e-4f) / n;    /* both together have the grip of one */
            for (k = 0; k < 3; k++) push[i][k] = l * w[i].fore[k] + s * w[i].side[k];
            hold[i] = l, sides[i] = s, fores[i] = l;
            if (part) { if (side * was_side[i] < 0) hold_side[i] *= .7071f; if (fore * was_fore[i] < 0) hold_fore[i] *= .7071f; }       /* not to and fro */
            was_side[i] = side, was_fore[i] = fore;
        }
        wr2_phys_push(c, 4, (const float (*)[3])at, (const float (*)[3])push, h);
        c->spin[1] += c->back_force * .028f * back / c->inertia[1] * h;
        c->vel[1] -= h * G * c->falls;
        if (c->doubled && !(c->touching & 15) && c->vel[1] > -14) c->vel[1] -= fminf(1, (c->vel[1] + 14) * .25f) * G * h * c->falls;       /* in the air it falls twice as fast */
        for (i = 0; i < 4; i++) {
            float a = (turn[i] - hold[i] * c->radius[i / 2] * .1f) * h * w[i].light + c->wheel[i], b = a - sign_of(a) * h * stop[i / 2] * w[i].light;
            c->wheel[i] = b * a > 0 ? b : 0;
        }
    }
    /* soft ground holds back */
    { float round[3]; round_axis(c, round), memset(push, 0, sizeof push);
      for (i = 0; i < 4; i++) if (roll[i] > 0) {
        float p[3], n; speed_at(c, round, w[i].lever, p), n = dot(p, c->normal[i]);
        for (k = 0; k < 3; k++) p[k] -= n * c->normal[i][k];
        if ((n = sqrtf(dot(p, p))) > .001f) for (k = 0; k < 3; k++) push[i][k] = -p[k] / n * fminf(1, n / 10) * roll[i] * c->load[i];
      }
      wr2_phys_push(c, 4, (const float (*)[3])at, (const float (*)[3])push, dt), round_axis(c, round);
      for (i = 0; i < 4; i++) {
        float own = c->radius[i / 2] * .1f * c->wheel[i], x;
        speed_at(c, round, w[i].lever, c->wheel_vel[i]), x = c->ahead[i] = dot(c->wheel_vel[i], w[i].fore);
        c->slips[i] = fabsf(x) > 1 ? fabsf(own / x) > 1.5f ? 1 : fabsf(own / x) < .5f ? 2 : 0 : fabsf(own) > 2;
        c->turn[i] += c->wheel[i] * dt;
      } }
    v = c->revs, c->revs = fmaxf(100, c->revs + (engine - through_clutch(c, engine, dt, more)) * RPM * dt / (c->flywheel * more)), c->mean_revs = (v + c->revs) * .5f;
    tyres(c, sides, fores, was_side, was_fore, angle, marks, dt);
    c->drive = own;
}

/* ---- the driver: how far the wheel goes depends on the bend the tyres still hold; the car helps to catch it when it slides */
void wr2_phys_driver(wr2_phys *c, float steer, float gas, float brake, int handbrake)
{
    float up[3], f[3], r[3], g[3], v = 0, l, forward, slide = 0, slide_now = 0, most = .6f, x; int k;
    axis(c->m, 0, r), axis(c->m, 1, up), axis(c->m, 2, f), forward = dot(c->vel, f);
    for (k = 0; k < 3; k++) g[k] = (c->wheel_vel[0][k] + c->wheel_vel[1][k]) * .5f;
    for (l = dot(g, up), k = 0; k < 3; k++) g[k] -= l * up[k];
    if ((l = sqrtf(dot(g, g))) > .1f) {
        for (k = 0; k < 3; k++) g[k] /= l;
        if ((x = dot(g, f)) > 0) {
            slide_now = slide = acosf(fminf(1, x)) * (dot(g, r) < 0 ? -1 : 1);
            if (forward > .1f) slide_now += 2 * (c->mount[0][2] - c->mount[1][2]) * -c->spin[1] * .1f / forward;
        }
        slide_now *= fminf(1, l / 8.33f);
    }
    steer = limit(steer, -1, 1), x = steer * fabsf(steer);
    if (forward >= 0) {
        float a, turns; const float *z = c->load;
        v = sqrtf(dot(c->vel, c->vel)), turns = v * v / (limit((z[0] + z[1] + z[2] + z[3]) / c->mass, 5, 20) * c->grip);   /* the smallest circle */
        a = asinf(fminf(1, (c->mount[0][2] - c->mount[1][2]) * .1f / fmaxf(.001f, turns) * .5f)), l = fmaxf(0, forward - 10);
        a = atanf(c->slip[0] / (l / c->slip_less[0] + 1) - c->slip[1] / (l / c->slip_less[1] + 1)) + 2 * a * 4;
        if (slide_now * x > 0) a = fmaxf(fabsf(slide_now), a);
        most = fminf(.6f, a * 1.2f);
    }
    c->want_steer = limit(limit((1 - fabsf(x)) * slide_now * .66f, -.2f, .2f) + most * x, -.6f, .6f);
    /* the brake becomes reverse if pressed anew at a stand */
    gas = limit(gas, 0, 1), brake = limit(brake, 0, 1), c->handbrake = handbrake ? 1.f : 0.f;
    if (c->self_reverse) {
        if (c->reversing == 1) { if (forward > -.5f && brake < .05f) c->gear = 1, c->reversing = 0; }
        else {
            if (brake < .05f && forward > -.5f) c->reversing = -1;
            if (brake > .05f) { if (forward > .5f) c->reversing = 0; else if (c->reversing == -1 && c->gear != -1) c->reversing = 1, c->gear = -1; }
        }
    } else c->reversing = 0;
    if (c->reversing == 1) x = gas, gas = brake, brake = x;
    c->gas = gas * gas, c->brake = brake * brake;
}
