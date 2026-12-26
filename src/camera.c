/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see camera.h */
#include <math.h>
#include <string.h>
#include "camera.h"
#define TAN 0.52f                                        /* half the picture's height, at a stand */
static struct { float head[3], bonnet[3], bumper[3], tail[3], tall, back, rope[2]; int inside; } g_seat;
static struct { float yaw, y, turn, over /* 1 = in a loop */, ahead[3], top[3], was[3], vel[3], tilt[2][3], look; int view, behind; } g;
int camera_ours; static struct { float q[3], up[3], zoom, burn; } g_rope;
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static void unit(float *a) { const float l = fmaxf(sqrtf(dot(a, a)), 1e-6f); a[0] /= l, a[1] /= l, a[2] /= l; }
static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

/* the files know no driver: the windscreen says where he sits. What is glass and above the middle of the body are the windows */
void camera_car(const car *c)
{
    const car_mesh *m = &c->mesh[0]; float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, a[3] = {1e9f, 1e9f, 1e9f}, b[3] = {-1e9f, -1e9f, -1e9f}; int i, k, n = 0;
    memset(&g_seat, 0, sizeof g_seat);
    if (!c->nmeshes || !m->nverts) return;
    for (i = 0; i < m->nverts; i++) for (k = 0; k < 3; k++) lo[k] = fminf(lo[k], m->vert[i].pos[k]), hi[k] = fmaxf(hi[k], m->vert[i].pos[k]);
    for (i = 0; i < m->nparts; i++) if (m->part[i].surface == SURFACE_GLASS) for (k = m->part[i].first; k < m->part[i].first + m->part[i].count && k < m->nverts; k++) {
        const float *v = m->vert[k].pos; int j;
        if (v[1] < lo[1] + .5f * (hi[1] - lo[1])) continue;                                   /* the lamps' glass */
        for (n++, j = 0; j < 3; j++) a[j] = fminf(a[j], v[j]), b[j] = fmaxf(b[j], v[j]);
    }
    if (n < 6 || b[1] - a[1] < 1.5f) a[0] = lo[0], a[1] = lo[1] + .6f * (hi[1] - lo[1]), a[2] = lo[2] * .4f, b[0] = hi[0], b[1] = hi[1], b[2] = hi[2] * .35f;
    g_seat.head[0] = lo[0] * .36f, g_seat.head[1] = a[1] + (b[1] - a[1]) * .62f, g_seat.head[2] = fmaxf(b[2] - 11, (a[2] + b[2]) * .5f), g_seat.inside = 1;
    g_seat.bonnet[1] = a[1] + (b[1] - a[1]) * .45f, g_seat.bonnet[2] = b[2] + 1.5f;
    g_seat.bumper[1] = lo[1] + (hi[1] - lo[1]) * .36f, g_seat.bumper[2] = hi[2] + 1;
    if (c->eyes && (c->eye[0] != 0 || c->eye[2] != 0)) memcpy(g_seat.head, c->eye, 12), g_seat.head[1] = limit(g_seat.head[1], a[1] + .4f * (b[1] - a[1]), a[1] + .68f * (b[1] - a[1]));     /* half of them have no such place; some would sit in the roof */
    if (c->eyes) g_seat.bonnet[1] = c->eye[3], g_seat.bonnet[2] = c->eye[4], g_seat.bumper[1] = c->eye[5];      /* World Racing 2 knows it for each car */
    g_seat.tall = fmaxf(hi[1] - 17, 0), g_seat.tall = fminf(g_seat.tall, 20), g_seat.back = limit(-lo[2] - 28, 0, 40);     /* buses, vans, lorries: seen from higher up and further away */
    g_seat.rope[0] = c->eyes && c->eye[6] > 10 ? c->eye[6] : 38 + g_seat.back + 2 * g_seat.tall, g_seat.rope[1] = c->eyes && c->eye[7] > 4 ? c->eye[7] : 16 + 1.2f * g_seat.tall;      /* N.I.C.E. knows no such place: what World Racing 2 gives most cars */
    g_seat.tail[1] = lo[1] + (hi[1] - lo[1]) * .8f, g_seat.tail[2] = lo[2] - 1;
}
int camera_can(int view) { return view < VIEW_INSIDE || g_seat.inside; }
void camera_axes(float yaw, float pitch, camera_look *o)
{
    o->fwd[0] = sinf(yaw) * cosf(pitch), o->fwd[1] = sinf(pitch), o->fwd[2] = cosf(yaw) * cosf(pitch);
    o->right[0] = cosf(yaw), o->right[1] = 0, o->right[2] = -sinf(yaw);
    o->up[0] = -sinf(yaw) * sinf(pitch), o->up[1] = cosf(pitch), o->up[2] = -cosf(yaw) * sinf(pitch);
}
/* the head holds against half of the car's nodding and rolling, and looks a little into the bend */
static void seated(const drive_pose *p, float dt, int view, int behind, const float turned[2], camera_look *o)
{
    const float *at = behind ? g_seat.tail : view == VIEW_INSIDE ? g_seat.head : view == VIEW_BONNET ? g_seat.bonnet : g_seat.bumper, k_ = dt < 0 ? 1 : 1 - expf(-dt * 3), hold = view == VIEW_INSIDE ? .5f : .25f; float f[3], r[3], u[3], yaw, x; int k;
    for (k = 0; k < 3; k++) g.tilt[0][k] += (p->axis[1][k] - g.tilt[0][k]) * k_, g.tilt[1][k] += (p->axis[2][k] - g.tilt[1][k]) * k_;
    for (k = 0; k < 3; k++) f[k] = p->axis[2][k], u[k] = p->axis[1][k];
    if (p->axis[1][1] > .5f) for (f[1] += (g.tilt[1][1] - f[1]) * hold, k = 0; k < 3; k++) u[k] += (g.tilt[0][k] - u[k]) * hold;
    for (k = 0; k < 3; k++) o->eye[k] = p->pos[k] + p->axis[0][k] * at[0] + p->axis[1][k] * at[1] + p->axis[2][k] * at[2];
    unit(f), cross(u, f, r), unit(r), cross(f, r, u);
    x = view == VIEW_INSIDE && !behind ? limit(p->steer * .45f, -.22f, .22f) * limit(p->pace / 6, 0, 1) : 0, g.look = dt < 0 ? x : g.look + (x - g.look) * (1 - expf(-dt * 5));
    yaw = turned[0] + g.look + (behind ? 3.14159265f : 0);
    for (k = 0; k < 3; k++) o->fwd[k] = f[k] * cosf(yaw) + r[k] * sinf(yaw), o->right[k] = r[k] * cosf(yaw) - f[k] * sinf(yaw);
    x = view == VIEW_INSIDE ? -.05f - turned[1] : -turned[1];
    for (k = 0; k < 3; k++) f[k] = o->fwd[k], o->fwd[k] = f[k] * cosf(x) + u[k] * sinf(x), o->up[k] = u[k] * cosf(x) - f[k] * sinf(x);
}
/* in a loop "above" is where the car's roof points: behind it along its own axes, gone over to smoothly, as at both ends of a loop that is the same place */
static void over_head(const drive_pose *p, float dt, float far_, float high, const float turned[2], int behind, const ground *ground_, camera_look *o)
{
    const float k_ = dt < 0 || g.over <= 0 ? 1 : 1 - expf(-dt * 8), to = p->loop && dt != 0 ? 1.f : p->loop ? g.over : 0, yaw = turned[0] + (behind ? 3.14159265f : 0); float f[3], r[3], u[3], a[3], b[3], w; ground_hit h; int k;
    for (k = 0; k < 3; k++) g.ahead[k] += (p->axis[2][k] - g.ahead[k]) * k_, g.top[k] += (p->axis[1][k] - g.top[k]) * k_;
    g.over = dt < 0 ? to : limit(g.over + limit(to - g.over, -1.5f * dt, 3 * dt), 0, 1);
    if (g.over <= 0) return;
    memcpy(f, g.ahead, 12), unit(f), cross(g.top, f, r), unit(r), cross(f, r, u), w = g.over * g.over * (3 - 2 * g.over);
    for (k = 0; k < 3; k++) { const float x = f[k]; f[k] = x * cosf(yaw) + r[k] * sinf(yaw); a[k] = p->pos[k] + u[k] * 9, b[k] = a[k] - f[k] * far_ * cosf(turned[1]) + u[k] * (high + far_ * sinf(turned[1])); }
    if (ground_ && ground_ray(ground_, a, b, &h) && h.kind != GROUND_THING) for (k = 0; k < 3; k++) b[k] = a[k] + (b[k] - a[k]) * h.t * .9f;
    for (k = 0; k < 3; k++) f[k] = a[k] + u[k] - b[k];
    for (unit(f), k = 0; k < 3; k++) o->eye[k] += (b[k] - o->eye[k]) * w, o->fwd[k] += (f[k] - o->fwd[k]) * w, o->up[k] += (u[k] - o->up[k]) * w;
    unit(o->fwd), cross(o->up, o->fwd, o->right), unit(o->right), cross(o->fwd, o->right, o->up);
}
/* the original's: as if drawn behind on a rope. Only the direction trails the way the car takes, the distance never. The lens gets wider with speed and nitro */
static void roped(const drive_pose *p, float dt, int far_, int behind, const float turned[2], camera_look *o, float *yaw, float *pitch)
{
    const float still = dt < 0 ? 1 : fminf(1, 2 * dt), high = g_seat.rope[1] * (far_ ? 1.35f : 1), away = g_seat.rope[0] * (far_ ? 1.25f : 1) * (g_rope.zoom + .9f) / 1.8f; float n[3], d[3], u, s, c, x; int k;
    memcpy(n, p->axis[1], 12);
    if (n[1] < 0) for (k = 0; k < 3; k++) n[k] = -n[k];
    n[1] += .5f, unit(n);
    if (dt < 0) memcpy(g_rope.up, n, 12); else for (k = 0; k < 3; k++) g_rope.up[k] += (n[k] - g_rope.up[k]) * still;
    unit(g_rope.up);
    for (k = 0; k < 3; k++) d[k] = dt < 0 ? -p->axis[2][k] : g_rope.q[k] - p->pos[k];
    for (u = dot(d, g_rope.up), k = 0; k < 3; k++) d[k] -= u * g_rope.up[k];
    if (dot(d, d) < 1) for (k = 0; k < 3; k++) d[k] = -p->axis[2][k];
    for (unit(d), k = 0; k < 3; k++) g_rope.q[k] = p->pos[k] + d[k] * 25;
    s = sinf(turned[0] + (behind ? 3.14159265f : 0)), c = cosf(turned[0] + (behind ? 3.14159265f : 0)), x = d[0], d[0] = x * c + d[2] * s, d[2] = d[2] * c - x * s;       /* looks aside or back */
    for (k = 0; k < 3; k++) o->eye[k] = p->pos[k] + d[k] * away * cosf(turned[1]) + g_rope.up[k] * (high + away * sinf(turned[1]));
    *yaw = atan2f(-d[0], -d[2]), *pitch = asinf(limit(-d[1], -1, 1)) - (far_ ? .22f : .15f) - turned[1];
}
void camera_follow(const drive_pose *p, float dt, int view, int behind, const float turned[2], const ground *ground_, const water *water_, camera_look *o)
{
    const float heading = atan2f(p->axis[2][0], p->axis[2][2]), fast = limit(p->pace / 75, 0, 1), q = dt < 0 ? 1 : 1 - expf(-dt * 12), k_ = dt < 0 ? 1 : 1 - expf(-dt * 5); float want, slide = 0, a[3], b[3], far_, high, l = 0, yaw, pitch; ground_hit h; int i;
    if (dt < 0 || view != g.view || behind != g.behind) { if (dt < 0) g.yaw = heading, g.y = p->pos[1], memset(g.vel, 0, sizeof g.vel), g.turn = 0; g.view = view, g.behind = behind, g.look = 0, memcpy(g.tilt[0], p->axis[1], 12), memcpy(g.tilt[1], p->axis[2], 12); }
    else if (dt > 0) for (i = 0; i < 3; i++) g.vel[i] += ((p->pos[i] - g.was[i]) / dt * .1f - g.vel[i]) * (1 - expf(-dt * 10));
    memcpy(g.was, p->pos, 12);
    o->tan_y = TAN * (1 + (view < VIEW_INSIDE ? .15f : .10f) * fast * fast) * (view == VIEW_INSIDE ? 1.25f : 1);          /* the world rushes by */
    if (!camera_ours) {                                  /* the original's lens: at 1 it sees 90 degrees from side to side of 4:3 */
        const float a_ = limit((p->pace - 2) / 10, 0, 1), b_ = limit(p->pace / 139, 0, 1) * limit(p->pace / 139, 0, 1);
        g_rope.burn = dt < 0 ? 0 : limit(g_rope.burn + (p->boost ? .66f : -1) * dt, 0, 1), g_rope.zoom = view == VIEW_INSIDE ? .7f : .9f / (1 + a_ * a_ * fmaxf(g_rope.burn * g_rope.burn, b_) * .25f);
        o->tan_y = .75f / g_rope.zoom * (view == VIEW_INSIDE ? .625f : 1);
    }
    if (p->axis[1][1] > .2f) g.yaw += remainderf(heading - g.yaw, 6.2831853f) * k_;            /* not while it rolls over */
    g.y += (p->pos[1] - g.y) * q;
    if (view >= VIEW_INSIDE) { seated(p, dt, view, behind, turned, o); return; }
    for (i = 0; i < 3; i += 2) l += g.vel[i] * g.vel[i];
    if (l > 64 && p->speed > 5) slide = limit(remainderf(atan2f(g.vel[0], g.vel[2]) - heading, 6.2831853f), -.6f, .6f) * .35f;         /* in a drift one looks where it goes */
    g.turn += (slide - g.turn) * (dt < 0 ? 1 : 1 - expf(-dt * 3)), far_ = (60 + fminf(fabsf(p->speed), 60) * .25f) * (view == VIEW_NEAR ? .7f : 1) + 1.8f * g_seat.tall + .8f * g_seat.back, high = (view == VIEW_NEAR ? 6.5f : 9) + .8f * g_seat.tall;
    want = g.yaw + g.turn + turned[0] + (behind ? 3.14159265f : 0);
    memcpy(a, p->pos, 12), a[1] = limit(g.y, a[1] - 6, a[1] + 6) + (view == VIEW_NEAR ? 9 : 11) + .4f * g_seat.tall;
    b[0] = a[0] - sinf(want) * far_ * cosf(turned[1]), b[2] = a[2] - cosf(want) * far_ * cosf(turned[1]), b[1] = a[1] + high + far_ * sinf(turned[1]);
    if (!camera_ours) roped(p, dt, view == VIEW_FAR, behind, turned, o, &yaw, &pitch), memcpy(b, o->eye, 12), far_ = g_seat.rope[0], high = g_seat.rope[1] - 5;
    if (ground_ && ground_ray(ground_, a, b, &h) && h.kind != GROUND_THING) for (i = 0; i < 3; i++) b[i] = a[i] + (b[i] - a[i]) * h.t * .9f;
    memcpy(o->eye, b, 12), b[1] -= 6;
    if (ground_ && ground_ray(ground_, a, b, &h) && h.kind != GROUND_THING && h.normal[1] > .5f) o->eye[1] = a[1] + (b[1] - a[1]) * h.t + 6;        /* not into a slope behind the car */
    memcpy(a, o->eye, 12), memcpy(b, o->eye, 12), a[1] = fmaxf(a[1], p->pos[1] + 11) + 10, b[1] -= 5;                 /* nor under one that rises beside the way there: the ray went through between two faces */
    if (ground_ && ground_ray(ground_, a, b, &h) && h.kind != GROUND_THING && h.normal[1] > .5f) o->eye[1] = fmaxf(o->eye[1], a[1] + (b[1] - a[1]) * h.t + 5);
    memcpy(a, p->pos, 12), a[1] = limit(g.y, a[1] - 6, a[1] + 6) + (view == VIEW_NEAR ? 9 : 11) + .4f * g_seat.tall;
    { float level, up = -1e9f; water_splash s; int t; const water_swim *w = drive_swims(0, &s, &t); if (w && w->in) up = w->level; if (water_ && water_over(water_, ground_, o->eye, &level)) up = fmaxf(up, level); if (o->eye[1] < up + 5) o->eye[1] = up + 5; }      /* as in the original it stays above the water */
    if (camera_ours) yaw = atan2f(a[0] - o->eye[0], a[2] - o->eye[2]), pitch = atan2f(a[1] - 1 - o->eye[1], hypotf(a[0] - o->eye[0], a[2] - o->eye[2]));
    camera_axes(yaw, pitch, o);
    over_head(p, dt, far_, high, turned, behind, ground_, o);
}
void camera_watch(const float eye[3], const float at[3], float dt, camera_look *o)
{
    static float yaw, pitch, zoom; const float x = at[0] - eye[0], y = at[1] + 5 - eye[1], z = at[2] - eye[2], far_ = sqrtf(x * x + y * y + z * z), a = atan2f(x, z), b = atan2f(y, hypotf(x, z)), k = dt < 0 ? 1 : 1 - expf(-dt * 9), t = limit(42 / fmaxf(far_, 1), .06f, .6f);
    yaw += remainderf(a - yaw, 6.2831853f) * k, pitch += (b - pitch) * k, zoom = dt < 0 ? t : zoom + (t - zoom) * (1 - expf(-dt * 3));       /* whoever holds it follows a little late */
    memcpy(o->eye, eye, 12), o->tan_y = zoom, camera_axes(yaw, pitch, o);
}
int (*camera_leaves)(const float a[3], const float b[3]);
static int sees(const ground *g, const float *a, const float *p) { ground_hit h; float b[3]; memcpy(b, p, 12), b[1] += 9; return !g || !ground_ray(g, a, b, &h); }
/* the original's cameras stand at the nodes of the track, left, right or on its middle, 16 dm up. These look for a place ahead of the car, whatever way it takes */
void camera_tv(const drive_pose *p, const float vel[3], float dt, const ground *ground_, const water *water_, camera_look *o)
{
    static float eye[3], hidden, stood; static int there, turn; static const float aside[8] = {55, -55, 80, -80, 35, -35, 110, -110}, up[4] = {16, 28, 55, 12}; float d[3], far_ = 0, level; int k, i;
    for (k = 0; k < 3; k++) d[k] = p->pos[k] - eye[k], far_ += d[k] * d[k];
    far_ = sqrtf(far_), stood += fmaxf(dt, 0), hidden = sees(ground_, eye, p->pos) ? 0 : hidden + fmaxf(dt, 0);
    if (dt < 0 || !there || far_ > 1300 || hidden > .4f || (stood > 2.5f && far_ > 500 && d[0] * vel[0] + d[2] * vel[2] > 0) || stood > 12) {
        const float v = sqrtf(vel[0] * vel[0] + vel[2] * vel[2]), ahead = limit(v * 10 * 2.2f, 150, 900), x = v > 2 ? vel[0] / v : p->axis[2][0], z = v > 2 ? vel[2] / v : p->axis[2][2]; float best = -1, to[3];
        for (turn++, i = 0; i < 24; i++) {
            const float a = aside[(i + turn) & 7], far2 = ahead * (i < 8 ? 1 : i < 16 ? .55f : .2f); float at[3], down[3], score; ground_hit h;
            at[0] = p->pos[0] + x * far2 + z * a, at[2] = p->pos[2] + z * far2 - x * a, at[1] = p->pos[1] + 120, memcpy(down, at, 12), down[1] -= 500;
            if (ground_) { if (!ground_ray(ground_, at, down, &h) || h.normal[1] < .6f) continue; at[1] += (down[1] - at[1]) * h.t; } else at[1] = p->pos[1];
            if (water_ && water_over(water_, ground_, at, &level)) at[1] = level;
            at[1] += up[(i + turn) & 3];
            if (!sees(ground_, at, p->pos) || (camera_leaves && camera_leaves(at, p->pos))) continue;
            for (score = 1 - .03f * i, k = 1; k < 4; k++) to[0] = p->pos[0] + x * ahead * k * .4f, to[1] = p->pos[1], to[2] = p->pos[2] + z * ahead * k * .4f, score += sees(ground_, at, to) && !(camera_leaves && camera_leaves(at, to));
            if (score > best) best = score, memcpy(eye, at, 12);
        }
        if (best < 0) for (eye[0] = p->pos[0] - x * 70, eye[1] = p->pos[1] + 45, eye[2] = p->pos[2] - z * 70, k = 0; k < 1; k++) ;          /* a tunnel, say */
        there = 1, hidden = 0, stood = best < 0 ? 10.5f : 0, dt = -1;
    }
    camera_watch(eye, p->pos, dt, o);
}
void camera_round(const drive_pose *p, float dt, const ground *ground_, camera_look *o)
{
    static float turn; float a[3], b[3]; ground_hit h; int i;
    turn = fmodf(turn + fmaxf(dt, 0) * .35f, 6.2831853f), memcpy(a, p->pos, 12), a[1] += 9;
    b[0] = a[0] + sinf(turn) * 62, b[2] = a[2] + cosf(turn) * 62, b[1] = a[1] + 12 + 8 * sinf(turn * 2);
    if (ground_ && ground_ray(ground_, a, b, &h)) for (i = 0; i < 3; i++) b[i] = a[i] + (b[i] - a[i]) * h.t * .92f;
    memcpy(o->eye, b, 12), o->tan_y = .45f, camera_axes(atan2f(a[0] - b[0], a[2] - b[2]), atan2f(a[1] - 3 - b[1], hypotf(a[0] - b[0], a[2] - b[2])), o);
}
