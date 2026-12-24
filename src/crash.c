/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see crash.h */
#include <math.h>
#include <string.h>
#include "crash.h"

int crash_strong = 1;
static crash_bit g_bit[CRASH_BITS]; static int g_there[CRASH_BITS], g_next, g_nbangs; static crash_bang g_bang[16];
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static void about(const float a[3], float t, float m[3][3])                  /* turns t about a, for columns */
{
    const float c = cosf(t), s = sinf(t), k = 1 - c; int i, j;
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) m[i][j] = a[i] * a[j] * k + (i == j ? c : 0);
    m[0][1] -= a[2] * s, m[1][0] += a[2] * s, m[0][2] += a[1] * s, m[2][0] -= a[1] * s, m[1][2] -= a[0] * s, m[2][1] += a[0] * s;
}
static void times(const float a[3][3], const float b[3][3], float o[3][3]) { float r[3][3]; int i, j; for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j]; memcpy(o, r, sizeof r); }

/* ---- on the car */
void flaps_clear(flaps *f) { memset(f, 0, sizeof *f), f->fresh = 1; }
void flaps_hurt(flaps *f, const car *c, const float *moved, float factor)
{
    int i;
    if (crash_strong) factor *= 3;
    for (i = 0; i < c->njoints; i++) if (moved[i] > 0) f->f[i].hurt += factor * moved[i] / sqrtf(fmaxf(c->joint[i].radius, 1));
}
void flaps_place(const flaps *f, const car *c, int joint, float m[3][4])
{
    float r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, t[3] = {0}; int j, i, k, deep = 0;
    for (j = joint; j >= 0 && deep < CAR_JOINTS; j = c->joint[j].up, deep++) {
        const car_joint *q = &c->joint[j]; float a[3][3], b[3][3], p[3], n[3];
        if (f->f[j].state == 0) continue;
        about(q->axis[0], f->f[j].turn[0], a), about(q->axis[1], f->f[j].turn[1], b), times(a, b, a), about(q->axis[2], f->f[j].turn[2], b), times(a, b, a);
        for (k = 0; k < 3; k++) p[k] = t[k] - q->at[k];
        for (i = 0; i < 3; i++) n[i] = dot(a[i], p) + q->at[i];
        times(a, r, r), memcpy(t, n, 12);
    }
    for (i = 0; i < 3; i++) memcpy(m[i], r[i], 12), m[i][3] = t[i];
}
static void drop(flaps *f, const car *c, int j, int owner, const float pos[3], const float axis[3][3], const float *vel, const float *spin, float kick)
{
    const car_joint *q = &c->joint[j]; float m[3][4], p[3]; crash_bit *b; int i, k, n;
    flaps_place(f, c, j, m), f->f[j].state = -1, f->gone |= 1ull << j, f->open &= ~(1ull << j);
    if (!(q->box[1][0] > q->box[0][0])) return;          /* nothing to be seen of it */
    b = &g_bit[g_next], g_there[g_next] = 1, g_next = (g_next + 1) % CRASH_BITS, memset(b, 0, sizeof *b), b->owner = owner, b->joint = j;
    for (k = 0; k < 3; k++) b->half[k] = fmaxf((q->box[1][k] - q->box[0][k]) / 2, .15f), b->middle[k] = (q->box[0][k] + q->box[1][k]) / 2, b->vel[k] = vel[k] + kick * axis[1][k], b->spin[k] = spin[k];
    for (i = 0; i < 3; i++) p[i] = dot(m[i], b->middle) + m[i][3];
    for (k = 0; k < 3; k++) for (b->pos[k] = pos[k], n = 0; n < 3; n++) for (b->pos[k] += axis[n][k] * p[n], b->turn[k][n] = 0, i = 0; i < 3; i++) b->turn[k][n] += axis[i][k] * m[i][n];
    b->mass = 8 * sqrtf(50 * fmaxf(.02f, 8 * b->half[0] * b->half[1] * b->half[2] / 1000));
}
void flaps_step(flaps *f, const car *c, int owner, const float pos[3], const float axis[3][3], int jumped, float body, float dt)
{
    float now[3] = {0}, d[3], more[3]; int i, j, k; const int first = f->fresh || jumped;
    if (!c->njoints) return;
    if (!first) for (i = 0; i < 3; i++) { float n[3]; cross(f->axis[i], axis[i], n); for (k = 0; k < 3; k++) now[k] += n[k] * .5f / dt; }       /* how it turns, rad/s, world */
    for (k = 0; k < 3; k++) more[k] = first ? 0 : now[k] - f->turns[k];
    for (j = 0; j < c->njoints; j++) {
        const car_joint *q = &c->joint[j]; flap *p = &f->f[j]; float v[3], arm[3], w[3], t[3], rr, x; int up;
        for (k = 0; k < 3; k++) d[k] = first ? 0 : (pos[k] - f->pos[k] + (axis[0][k] - f->axis[0][k]) * q->at[0] + (axis[1][k] - f->axis[1][k]) * q->at[1] + (axis[2][k] - f->axis[2][k]) * q->at[2]) * .1f / dt;
        memcpy(v, d, 12);
        if (first) for (k = 0; k < 3; k++) p->was[k] = 0;
        for (k = 0; k < 3; k++) d[k] = first ? 0 : v[k] - p->was[k], p->was[k] = v[k];
        if (p->state < 0) continue;
        if (!p->state) { if (p->hurt <= .5f && body < 100) continue; p->state = 1, f->open |= 1ull << j, memset(p->turn, 0, 12), memset(p->spin, 0, 12);
            if (crash_strong) for (i = 0; i < (q->lid ? 1 : 3); i++) p->spin[i] = (q->hi[i] > -q->lo[i] ? 1 : q->lo[i] < 0 ? -1 : 0) * fminf(9, 4 + 3 * p->hurt);      /* it springs open */
        }
        else if (!q->keeps && (p->hurt > 2 || body >= 100)) {
            float s[3] = {0}; int n, m;                  /* it goes, and first all that hangs on it */
            for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) s[k] += (axis[0][k] * q->axis[i][0] + axis[1][k] * q->axis[i][1] + axis[2][k] * q->axis[i][2]) * p->spin[i];
            for (k = 0; k < 3; k++) s[k] += now[k];
            for (n = c->njoints - 1; n >= 0; n--) { for (up = c->joint[n].up, m = 0; up >= 0 && up != j && m < CAR_JOINTS; m++) up = c->joint[up].up; if (up == j && f->f[n].state >= 0) drop(f, c, n, owner, pos, axis, v, s, crash_strong ? 2.f : 0); }
            drop(f, c, j, owner, pos, axis, v, s, crash_strong ? 2.5f : 0);
            continue;
        }
        if (!q->lid) d[1] += 9.81f * dt;
        for (i = 0; i < 3; i++) t[i] = q->arm[i] * .1f;            /* m, in the car */
        for (k = 0; k < 3; k++) arm[k] = axis[0][k] * t[0] + axis[1][k] * t[1] + axis[2][k] * t[2];
        if (!((rr = dot(arm, arm)) > 1e-5f)) rr = 1;
        cross(arm, d, w);
        if (crash_strong) {                              /* the air: it lifts what is hinged at its rear and tears at everything that stands open */
            const float fast = v[0] * axis[2][0] + v[1] * axis[2][1] + v[2] * axis[2][2];
            if (fast > 12 && q->lid && q->arm[2] > 0) { float l[3] = {0, 1, 0}, u[3]; for (k = 0; k < 3; k++) l[k] = -axis[1][k] * fast * fast * .018f * (1 + .4f * sinf(pos[0] * .31f + pos[2] * .37f)) * dt; cross(arm, l, u); for (k = 0; k < 3; k++) w[k] += u[k]; }
            if (fast > 25) p->hurt += (fast - 25) * dt * .012f * fminf(1, fabsf(p->turn[0]) + fabsf(p->turn[1]) + fabsf(p->turn[2]));
        }
        for (i = 0; i < (q->lid ? 1 : 3); i++) {
            float a[3];
            for (k = 0; k < 3; k++) a[k] = axis[0][k] * q->axis[i][0] + axis[1][k] * q->axis[i][1] + axis[2][k] * q->axis[i][2];
            p->spin[i] += (-2 * p->spin[i] - (crash_strong ? 12 : 60) * p->turn[i]) * dt - dot(w, a) / rr - dot(more, a);
            x = p->turn[i] + p->spin[i] * dt;
            if (x < q->lo[i]) x = q->lo[i], p->spin[i] *= -.8f; else if (x > q->hi[i]) x = q->hi[i], p->spin[i] *= -.8f;
            if (!(fabsf(p->spin[i]) < 100)) p->spin[i] = 0;
            p->turn[i] = x;
        }
    }
    memcpy(f->pos, pos, 12), memcpy(f->axis, axis, 36), memcpy(f->turns, now, 12), f->fresh = 0;
}

/* ---- on the ground: boxes */
void bits_clear(int owner) { int i; for (i = 0; i < CRASH_BITS; i++) if (owner < 0 || g_bit[i].owner == owner) g_there[i] = 0; }
int bits_show(int i, float back, float at[3][4], int *owner, int *joint)
{
    const crash_bit *b = &g_bit[i]; int k;
    if (!g_there[i]) return 0;
    for (k = 0; k < 3; k++) memcpy(at[k], b->turn[k], 12), at[k][3] = b->pos[k] - b->vel[k] * back * 10 - dot(b->turn[k], b->middle);
    *owner = b->owner, *joint = b->joint;
    return 1;
}
int bits_bangs(crash_bang *b, int most) { const int n = g_nbangs < most ? g_nbangs : most; memcpy(b, g_bang, (size_t)n * sizeof *b), g_nbangs = 0; return n; }
static void push(crash_bit *b, const float *r /* m */, const float *n, float v, float mu, float back)      /* it meets something with a corner; v = how fast along n, below 0 = towards it */
{
    float w[3], u[3], s[3], t[3], in, k, l, j; int i; const float size = .01f * (dot(b->half, b->half)) * .45f + .004f;       /* m2, about any axis: near enough for a sheet */
    cross(r, n, w), in = 1 + dot(w, w) / size, j = -(1 + back) * v / in;
    for (i = 0; i < 3; i++) b->vel[i] += n[i] * j, b->spin[i] += w[i] * j / size;
    cross(b->spin, r, u);
    for (i = 0; i < 3; i++) s[i] = b->vel[i] + u[i];
    k = dot(s, n); for (i = 0; i < 3; i++) s[i] -= n[i] * k;
    if ((l = sqrtf(dot(s, s))) < 1e-3f) return;
    for (i = 0; i < 3; i++) t[i] = -s[i] / l;
    cross(r, t, w), k = fminf(mu * j, l / (1 + dot(w, w) / size));
    for (i = 0; i < 3; i++) b->vel[i] += t[i] * k, b->spin[i] += w[i] * k / size;
}
void bits_step(const ground *g, const crash_car *car, int ncars, float dt)
{
    int i, c, k, q;
    for (i = 0; i < CRASH_BITS; i++) {
        crash_bit *b = &g_bit[i]; float hard = 0, l, big = sqrtf(dot(b->half, b->half)), slow; int touch = 0;
        if (!g_there[i]) continue;
        if (!(dot(b->pos, b->pos) < 1e12f) || !(dot(b->vel, b->vel) < 1e6f)) { g_there[i] = 0; continue; }
        b->age += dt;
        for (c = 0; c < ncars; c++) {                    /* a car sweeps it away */
            const crash_car *a = &car[c]; float d[3], p[3], out[3], least = 1e9f, n[3], v; int side = 0; const float r = fminf(big, 2) * .5f;
            for (k = 0; k < 3; k++) d[k] = b->pos[k] - a->pos[k];
            if (dot(d, d) > 1600) continue;
            for (k = 0; k < 3; k++) p[k] = dot(d, a->axis[k]);
            for (k = 0; k < 3; k++) { const float x = p[k] - a->lo[k] + r, y = a->hi[k] + r - p[k]; out[k] = fminf(x, y); if (k == 1) out[k] = y > x ? 1e6f : y; if (x <= 0 || y <= 0) out[k] = -1; if (out[k] < least) least = out[k], side = x < y ? -(k + 1) : k + 1; }
            if (least < 0 || (b->owner == c && b->age < .35f)) continue;
            for (q = side < 0 ? -side - 1 : side - 1, k = 0; k < 3; k++) n[k] = (side < 0 ? -1 : 1) * a->axis[q][k];
            v = (b->vel[0] - a->vel[0]) * n[0] + (b->vel[1] - a->vel[1]) * n[1] + (b->vel[2] - a->vel[2]) * n[2];
            for (k = 0; k < 3; k++) b->pos[k] += n[k] * least;
            if (v < 0) {
                hard = fmaxf(hard, -v), b->still = 0, b->rest = 0;
                for (k = 0; k < 3; k++) b->vel[k] -= n[k] * v * 1.3f;
                b->vel[1] += fminf(-v * .3f, 5), b->spin[0] += n[2] * -v * .6f, b->spin[2] -= n[0] * -v * .6f, b->spin[1] += -v * .25f * (i & 1 ? 1 : -1);
            }
        }
        if (!b->still) {
            ground_piece near_[160]; float lo[3], hi[3], push_[3] = {0}; int n; const float air = 1 - fminf(.5f, (.05f + .004f * sqrtf(dot(b->vel, b->vel))) * dt * 6);
            for (k = 0; k < 3; k++) lo[k] = b->pos[k] - big - 4 - fabsf(b->vel[k]) * dt * 10, hi[k] = b->pos[k] + big + 4 + fabsf(b->vel[k]) * dt * 10;
            n = ground_near(g, lo, hi, near_, 160), b->vel[1] -= 9.81f * dt;
            for (k = 0; k < 3; k++) b->vel[k] *= air, b->spin[k] *= 1 - .1f * dt;
            {   /* never through a wall or the road, however fast */
                float to[3]; ground_hit h; for (k = 0; k < 3; k++) to[k] = b->pos[k] + b->vel[k] * dt * 10;
                if (n < 0 ? ground_ray(g, b->pos, to, &h) : ground_ray_near(g, near_, n, b->pos, to, &h)) { const float v = dot(b->vel, h.normal); if (v < 0) { hard = fmaxf(hard, -v); for (k = 0; k < 3; k++) b->vel[k] -= h.normal[k] * v * 1.3f; } }
            }
            for (k = 0; k < 3; k++) b->pos[k] += b->vel[k] * dt * 10;
            if ((l = sqrtf(dot(b->spin, b->spin))) > 1e-4f) {
                float a[3], m[3][3], x; for (k = 0; k < 3; k++) a[k] = b->spin[k] / l;
                if (l > 40) for (k = 0; k < 3; k++) b->spin[k] *= 40 / l;
                about(a, fminf(l, 40) * dt, m), times(m, b->turn, b->turn);
                for (k = 0; k < 3; k++) { x = 1 / sqrtf(fmaxf(1e-6f, b->turn[0][k] * b->turn[0][k] + b->turn[1][k] * b->turn[1][k] + b->turn[2][k] * b->turn[2][k])); for (q = 0; q < 3; q++) b->turn[q][k] *= x; }
            }
            for (c = 0; c < 8; c++) {
                float r[3], to[3], u[3], v; ground_hit h; const float s[3] = {c & 1 ? b->half[0] : -b->half[0], c & 2 ? b->half[1] : -b->half[1], c & 4 ? b->half[2] : -b->half[2]};
                for (k = 0; k < 3; k++) r[k] = dot(b->turn[k], s), to[k] = b->pos[k] + r[k];
                if (!(n < 0 ? ground_ray(g, b->pos, to, &h) : ground_ray_near(g, near_, n, b->pos, to, &h))) continue;
                touch = 1, l = -(1 - h.t) * dot(r, h.normal);                 /* so deep */
                for (k = 0; k < 3; k++) if (fabsf(h.normal[k] * l) > fabsf(push_[k])) push_[k] = h.normal[k] * l;
                for (k = 0; k < 3; k++) r[k] *= .1f;
                cross(b->spin, r, u), v = dot(b->vel, h.normal) + dot(u, h.normal);
                if (v < 0) hard = fmaxf(hard, -v), push(b, r, h.normal, v, .55f, v < -1 ? .3f : 0);
            }
            for (k = 0; k < 3; k++) b->pos[k] += push_[k] * .7f;
            slow = dot(b->vel, b->vel) + dot(b->spin, b->spin) * .05f;
            if (touch) for (k = 0; k < 3; k++) b->spin[k] *= 1 - 1.5f * dt;
            b->rest = touch && slow < .15f ? b->rest + dt : 0;
            if (b->rest > 1) b->still = 1, memset(b->vel, 0, 12), memset(b->spin, 0, 12);
        }
        if (hard > 1.5f && g_nbangs < 16) { crash_bang *o = &g_bang[g_nbangs++]; memcpy(o->at, b->pos, 12), o->hard = hard, o->size = big; }
    }
}
