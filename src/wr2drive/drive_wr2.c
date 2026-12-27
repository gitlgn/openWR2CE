/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drives a car of World Racing 2 with physics.c on the ground of its sceneries. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "physics.h"
#include "../drive.h"
#include "../wr2.h"

typedef struct { wr2_phys car; wr2_car_data data; float hold[4] /* the ground's grip */, lift /* the body's origin over the road */, met, favour /* times the grip */; setup set; int kind[4], sounds[4], surface[4], tex[4], scrapes, there, ghost, foreign /* another computer drives it */; ground_hit touch; } one;
static one g_all[DRIVE_CARS], *g_me = g_all; static float g_ease = .5f; static const ground *g_ground;

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
/* ours: the set-up. physics.c only gets other numbers */
static void tuned(one *o)
{
    wr2_phys *c = &o->car; const setup *s = &o->set; const float ratio = setup_times(s, SET_GEARS); int i;
    if (setup_plain(s)) return;
    for (i = 0; i < 9; i++) c->ratio[i] *= ratio;
    c->spring *= setup_times(s, SET_SPRINGS), c->damper *= setup_times(s, SET_DAMPERS), c->stabilizer *= setup_times(s, SET_ROLL);
    c->lock = fmaxf(0, fminf(1, c->lock + setup_more(s, SET_LOCK))), c->brakes_front = setup_more(s, SET_BRAKES);
}
static void tune(const setup *s) { g_me->set = *s, tuned(g_me); }
static void place(const wr2_phys *c, const float *a, float *o) { int k; for (k = 0; k < 3; k++) o[k] = c->pos[k] + dot(c->m[k], a); }

static int start(const ground *g, const char *game, const char *code, char *why, int nwhy)
{
    wr2_car_data d;
    static int read; char path[400], *t = NULL; int n;
    memset(g_me, 0, sizeof *g_me);
    if (!read) { read = 1, snprintf(path, sizeof path, "%s/damage.txt", game); t = (char *)wr2_load_file(path, &n), wr2_damage_read(t), free(t); }
    if (!wr2_car_facts(game, code, &d, why, nwhy)) return 0;
    wr2_phys_setup(&g_me->car, &d, g_ease), g_me->data = d, g_ground = g, g_me->lift = (d.radius[0] + d.radius[1]) / 2 - d.wheel_y, g_me->scrapes = 0;
    g_me->favour = 1, g_me->ghost = 0, memset(&g_me->touch, 0, sizeof g_me->touch), g_me->touch.object = g_me->touch.mat = -1, g_me->there = 1;
    return 1;
}

void drive_ease(float ease) { int i; for (g_ease = ease < 0 ? 0 : ease > 1 ? 1 : ease, i = 0; i < DRIVE_CARS; i++) if (g_all[i].there) wr2_phys_ease(&g_all[i].car, &g_all[i].data, g_ease), tuned(&g_all[i]), g_all[i].car.grip *= g_all[i].favour; }
static void who(int car) { g_me = &g_all[car]; }
static void leave(void) { g_me->there = 0; }
static void favour(float grip) { g_me->car.grip *= grip / g_me->favour, g_me->favour = grip; }
static int ghost(int on)
{
    const one *o; float at[3], d[3]; int k;
    if (!(g_me->ghost = on)) return 0;
    for (o = g_all; o < g_all + DRIVE_CARS; o++) if (o->there && o != g_me) { for (k = 0; k < 3; k++) d[k] = o->car.pos[k] - g_me->car.pos[k]; if (dot(d, d) < 150 * 150 && wr2_phys_overlap(&g_me->car, &g_me->data, &o->car, &o->data, at)) return 1; }
    return 0;
}
static void think(wr2_rival *r, const wr2_track *t, const wr2_other *other, int n, int me, int go)
{
    r->tyre = g_me->car.grip * fminf(1, g_me->car.grip_rear) / 1.2f;     /* the original reckons with the car's own grip and gives it 1.2 times that; without this gift it must reckon with less */
    { const float f = drive_holds(NULL, 1, 1, 0); if (f < 1) r->tyre *= f; }
    int i, behind = 0;
    wr2_rival_think(r, &g_me->car, t, other, n, me, go, 1.f / DRIVE_RATE);
    for (i = 0; i < n; i++) behind += i != me && !other[i].stranger && other[i].spot->laps * t->length + other[i].spot->along < other[me].spot->laps * t->length + other[me].spot->along;
    if (go) wr2_rival_boost(r, &g_me->car, behind, 1.f / DRIVE_RATE);
}

static int ask(void *who, int wheel, const float from[3], const float to[3], wr2_touch *t)
{
    float a[3], x, l = 0, gone = 0, all; ground_hit h; int k, tries;
    (void)who, g_me->kind[wheel] = -1, memcpy(a, from, 12);
    for (k = 0; k < 3; k++) l += (to[k] - from[k]) * (to[k] - from[k]);
    for (all = l = sqrtf(l), tries = 0; tries < 12 && l > .1f; tries++) {
        if (!ground_ray(g_ground, a, to, &h)) return 0;
        for (x = 0, k = 0; k < 3; k++) x -= h.normal[k] * (to[k] - from[k]) / all, t->point[k] = a[k] + (to[k] - a[k]) * h.t;
        gone += h.t * l;
        if (h.object < 0 && x > .25f && gone > 6) {      /* neither a wall beside the wheel nor a ceiling over it; and only the ground itself carries, as in the original */
            const wr2_surface *s = h.surface >= 0 ? &ground_scenery(g_ground)->surface[h.surface] : NULL;
            memcpy(t->normal, h.normal, 12), t->grip = s ? wheel < 2 ? s->grip : s->grip_rear : 1, t->roll = s ? s->roll : 0, t->marks = s && s->marks & 1, g_me->surface[wheel] = h.surface, g_me->tex[wheel] = h.tex, g_me->kind[wheel] = h.kind, g_me->sounds[wheel] = s ? s->sounds : 0, g_me->hold[wheel] = t->grip;
            { const float f = drive_holds(t->point, h.kind == GROUND_ROAD, h.normal[1] > .98f, sqrtf(dot(g_me->car.vel, g_me->car.vel))); if (f < 1) g_me->hold[wheel] *= f, t->grip *= sqrtf(f); }      /* the physics takes it squared */
            return 1;
        }
        for (k = 0; k < 3; k++) a[k] = t->point[k] + (to[k] - from[k]) / all * .05f;
        gone += .05f, l = all - gone;
    }
    return 0;
}

/* everything near the body in this step, for wr2_phys_collide; then the cars with a smaller number, as in the original: the one with the larger is put aside, the push is for both */
static void body(void *who, wr2_phys *c, float dt)
{
    static ground_piece near[4000]; static float tri[4000][3][3]; one *o; float lo[3], hi[3], a[3], b[3], hard; int i, k, n, things = 0, tries = 0;
    for (i = 0; i < 8; i++) {
        for (k = 0; k < 3; k++) a[k] = i >> k & 1 ? g_me->data.hi[k] : g_me->data.lo[k];
        for (place(c, a, b), k = 0; k < 3; k++) { if (!i || b[k] < lo[k]) lo[k] = b[k]; if (!i || b[k] > hi[k]) hi[k] = b[k]; }
    }
    for (k = 0; k < 3; k++) { float w = c->pos[k] - c->old_pos[k]; lo[k] -= fmaxf(0, w) + 2, hi[k] -= fminf(0, w) - 2; }        /* where it came from, and a little for turning */
    if ((n = ground_near(g_ground, lo, hi, near, sizeof near / sizeof *near)) < 0) n = sizeof near / sizeof *near;
    if (drive_rides) {                                   /* ours, only on N.I.C.E. 1's loops: the wheels carry it, the body goes over the edges between the road's flat pieces */
        int j = 0;
        for (i = 0; i < n; i++) {
            float u[3], v[3], q[3], up = 0, l = 0;
            for (k = 0; k < 3; k++) u[k] = near[i].p[1][k] - near[i].p[0][k], v[k] = near[i].p[2][k] - near[i].p[0][k];
            for (k = 0; k < 3; k++) q[k] = u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3], up += q[k] * drive_road_up[k], l += q[k] * q[k];
            if (near[i].thing >= 0 || up * up < .25f * l) near[j++] = near[i];
        }
        n = j;
    }
    for (i = 0; i < n; i++) memcpy(tri[i], near[i].p, sizeof *tri), things |= near[i].thing >= 0;
    for (;;) {                                           /* ours: a thin tree gives way, then the rest is tried without it */
        static wr2_phys was; float slows[3], hit[3], dv[3]; int thing, j;
        if (things) was = *c;
        (void)who, hard = wr2_phys_collide(c, &g_me->data, (const float (*)[3][3])tri, n, dt, &i), g_me->scrapes = hard >= 0;
        if (hard < 0 || !things || (thing = near[i].thing) < 0 || tries++ == 4 || !drive_trunk(thing, was.pos, was.vel, was.mass, slows)) break;
        *c = was;
        for (k = 0; k < 3; k++) for (dv[k] = hit[k] = 0, j = 0; j < 3; j++) hit[k] += c->m[j][k] * (ground_scenery(g_ground)->obj[thing].pos[j] - c->pos[j]), dv[k] += c->m[j][k] * slows[j] * 20;
        for (hit[1] = 0, k = 0; k < 3; k += 2) hit[k] = fmaxf(g_me->data.lo[k], fminf(g_me->data.hi[k], hit[k]));
        for (wr2_damage_hit(&c->hurt, hit, dv, c->vel), k = 0; k < 3; k++) c->vel[k] += slows[k];
        for (j = i = 0; i < n; i++) if (near[i].thing != thing) near[j] = near[i], memcpy(tri[j++], near[i].p, sizeof *tri);
        n = j;
    }
    if (g_me->scrapes) g_me->touch.object = near[i].thing, g_me->touch.mat = near[i].tri < 0 ? -1 : ground_mat(g_ground, near[i].tri);
    if (hard > 4) {
        const wr2_scenery *s = ground_scenery(g_ground); int is = near[i].tri < 0 ? 3 : 0;
        if (near[i].thing < 0 && near[i].tri >= 0) k = s->mat[g_me->touch.mat].tex[0], k = k < 256 ? s->surface_of[k] : 0, is = k < s->nsurfaces ? s->surface[k].made_of : 0;
        drive_banged(BANG_WALL, is, c->pos, hard);
    }
    for (o = g_all; o < g_me && !g_me->ghost; o++) if (o->there && !o->ghost && (hard = wr2_phys_crash(c, &g_me->data, &o->car, &o->data)) > 0) g_me->met = fmaxf(g_me->met, hard), o->met = fmaxf(o->met, hard), drive_banged(BANG_CAR, (int)(o - g_all) + 1, c->pos, hard);
    if (drive_others && !g_me->ghost && drive_others->meet(c, &g_me->data, a, &hard)) g_me->met = fmaxf(g_me->met, hard), drive_banged(BANG_CAR, 0, a, hard);
}

static void put(const float at[3], float m[3][3])
{
    float p[3]; int k;
    for (k = 0; k < 3; k++) p[k] = at[k] + m[1][k] * g_me->lift;
    wr2_phys_stand(&g_me->car, p, m[0], m[1], m[2]), g_me->scrapes = 0;
}
/* gears by hand. The original refuses nothing; ours: a gear that would tear the engine apart, and reverse at speed, do not go in */
static void hand(wr2_phys *c, const drive_input *in)
{
    if (!in && g_me->foreign) { c->by_itself = c->self_reverse = 0; return; }
    c->by_itself = !in || !in->by_hand, c->self_reverse = !in || in->by_hand < 2;
    if (!in) return;
    if (!in->by_hand) { if (c->gear < 1 && c->reversing != 1) c->gear = 1; return; }
    if (in->shift < 0) {
        const float v = (c->vel[0] * c->m[0][2] + c->vel[1] * c->m[1][2] + c->vel[2] * c->m[2][2]) / (c->radius[c->drive != 1] * .1f) * 9.5492966f;
        if (c->gear > 1 ? v * c->ratio[c->gear] > c->top_revs * 1.08f : c->gear == 0 && v > 300) return;
    }
    if (in->shift) wr2_phys_shift(c, in->shift);
}
static struct { wr2_rival *r; const wr2_track *t; const wr2_spot *at; int full; } g_aid;           /* for the next step only */
static void aid(wr2_rival *r, const wr2_track *t, const wr2_spot *at, int full) { r->tyre = g_me->car.grip * fminf(1, g_me->car.grip_rear), r->tyre *= drive_holds(NULL, 1, 1, 0), g_aid.r = r, g_aid.t = t, g_aid.at = at, g_aid.full = full; }
static int step(const drive_input *in)
{
    const wr2_phys *c = &g_me->car; const one *o; int k, ok = 1;
    g_me->met = 0, hand(&g_me->car, in);
    if (in) g_me->car.boost = in->nitro && g_me->car.nitro > 0, wr2_phys_driver(&g_me->car, in->hand == HAND_EVEN ? in->steer < 0 ? -sqrtf(-in->steer) : sqrtf(in->steer) : in->steer, in->pedal < 0 ? in->gas : in->pedal, fmaxf(0, -in->pedal), in->handbrake);
    if (in && in->hand == HAND_WHEEL) { const float v = sqrtf(dot(c->vel, c->vel)) / 30, x = fmaxf(-1, fminf(1, in->steer)); g_me->car.want_steer = fmaxf(-.6f, fminf(.6f, (.3f * x + .6f * x * fabsf(x)) / (1 + v * v))); }      /* the original's rule for steering wheels: nothing holds it back, nothing helps */
    if (in && g_aid.r) wr2_rival_aid(g_aid.r, &g_me->car, g_aid.t, g_aid.at, g_aid.full);
    g_aid.r = NULL, g_me->car.traction = !in || !in->loose, g_me->car.plus = in && in->plus;
    memset(g_me->car.air, 0, sizeof g_me->car.air), g_me->car.nscrapes = 0;
    for (o = g_all; o < g_all + DRIVE_CARS; o++) if (o->there && o != g_me && !o->ghost && !g_me->ghost) wr2_phys_wake(&g_me->car, &o->car, g_me->favour > 1 ? .5f : 1);       /* the original's cars with more grip have half of it */
    const float grip = g_me->car.grip, tank = g_me->car.nitro;
    if (drive_hexed) {
        const drive_hex *h = drive_hexed; wr2_phys *q = &g_me->car;
        q->grip *= h->grip, q->want_steer *= h->steer, q->gas *= h->gas, q->brake *= h->brake;
        if (h->limit > 0 && sqrtf(dot(q->vel, q->vel)) > h->limit) q->gas = 0;
        if (h->forced) q->gas = 1, q->boost = 1, q->nitro = 1;
        if (h->dead) q->gas = 0, q->boost = 0, q->want_steer = q->steer;
    }
    wr2_phys_step(&g_me->car, 1.f / DRIVE_RATE, ask, body, NULL), g_me->car.grip = grip, g_me->car.nitro = drive_hexed && drive_hexed->forced ? tank : g_me->car.nitro, wr2_phys_wear(&g_me->car, 1.f / DRIVE_RATE);
    for (k = 0; k < 3; k++) ok &= fabsf(c->pos[k]) < 1e5f && fabsf(c->vel[k]) < 1e3f && fabsf(c->spin[k]) < 1e3f;
    for (k = 0; k < 9; k++) ok &= fabsf(c->m[k / 3][k % 3]) < 1.1f;
    for (k = 0; k < 4; k++) { ok &= fabsf(c->wheel[k]) < 1e5f; if (fabsf(c->turn[k]) > 6e3f) g_me->car.turn[k] = fmodf(c->turn[k], 6.2831853f); }
    return ok;
}
static void look(drive_pose *p)
{
    const wr2_phys *c = &g_me->car; int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) p->axis[i][k] = c->m[k][i];
    for (k = 0; k < 3; k++) p->pos[k] = c->pos[k] - p->axis[1][k] * g_me->lift;
    for (i = 0; i < 4; i++) p->spring[i] = c->mount[i / 2][1] - (c->banked ? .5f : 0) + c->travel[i] + g_me->lift, p->turn[i] = c->turn[i], p->kind[i] = c->touching & 1 << i ? g_me->kind[i] : -1;
    p->speed = dot(c->vel, p->axis[2]), p->pace = sqrtf(dot(c->vel, c->vel)), p->steer = c->steer, p->brakes = c->brake > .05f, p->rpm = c->revs, p->gear = c->gear, p->touching = c->touching & 15, p->scraping = g_me->scrapes, p->object = g_me->touch.object, p->mat = g_me->touch.mat, p->met = g_me->met, p->nitro = c->nitro, p->boost = c->boost, p->held = c->held, p->up = wr2_phys_up(c);
}
static void as_body(loose_car *b)
{
    const wr2_phys *c = &g_me->car; int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) b->axis[i][k] = c->m[k][i];
    place(c, c->centre, b->pos), b->mass = c->mass, memcpy(b->inertia, c->inertia, 12), memcpy(b->vel, c->vel, 12);
    memcpy(b->from, c->pos, 12), b->nhull = g_me->data.nhull, b->nfaces = g_me->data.nfaces, b->hull = (const float (*)[3])g_me->data.hull, b->face = (const uint16_t (*)[3])g_me->data.face, b->side = (const float (*)[3])g_me->data.side;
    for (k = 0; k < 3; k++) b->lo[k] = g_me->data.lo[k] - c->centre[k], b->hi[k] = g_me->data.hi[k] - c->centre[k], b->spin[k] = c->m[k][0] * c->spin[0] + c->m[k][1] * c->spin[1] - c->m[k][2] * c->spin[2];
}
static void push(const float move[3], const float vel[3], const float spin[3], const float at[3], const float hard[3])
{
    static const float along[3]; wr2_phys *c = &g_me->car; int i, k; float a[3], b[3];
    for (i = 0; i < 3; i++) for (a[i] = b[i] = 0, k = 0; k < 3; k++) a[i] += c->m[k][i] * (at[k] - c->pos[k]), b[i] += c->m[k][i] * hard[k] * 4;        /* 4 times: the original's */
    if (dot(b, b) > 0) wr2_damage_hit(&c->hurt, a, b, along);
    for (k = 0; k < 3; k++) for (c->pos[k] += move[k], c->vel[k] += vel[k], i = 0; i < 4; i++) c->last[i][k] += move[k];
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) c->spin[i] += (i == 2 ? -1 : 1) * c->m[k][i] * spin[k];
}
static float *nitro(void) { return &g_me->car.nitro; }
static const wr2_damage *damage(int set) { if (set >= 0) wr2_damage_new(&g_me->car.hurt, set, g_me->data.offroad, 77 + 1000 * (uint32_t)(g_me - g_all)), g_me->car.hurt.high = g_me->lift; return &g_me->car.hurt; }
static void noise(drive_noise *q)
{
    const wr2_phys *c = &g_me->car; const wr2_car_data *d = &g_me->data; float most = 1, hold = 9; int i;
    memcpy(q->pos, c->pos, 12), memcpy(q->vel, c->vel, 12), memcpy(q->sound, d->sound, sizeof q->sound);
    for (i = 0; i < 22; i++) most = fmaxf(most, c->torque[i]);
    q->pace = sqrtf(dot(c->vel, c->vel)), q->revs = c->revs, q->top = c->top_revs, q->sample_revs = d->sound_revs, q->gas = c->power, q->load = wr2_phys_torque(c, c->revs, c->power) / most, q->loud = d->loud * .01f, q->gear = c->gear, q->runs = !c->hurt.dead, q->burst = c->hurt.burst != 0;
    for (i = 0; i < 4; i++) q->ground[i] = c->touching >> i & 1 ? g_me->sounds[i] : -1, q->slide[i] = c->touching >> i & 1 ? c->hurt.slide[i] : 0, q->weight[i] = c->load[i] / (c->mass * 9.81f), hold = c->touching >> i & 1 ? fminf(hold, g_me->hold[i]) : hold;
    q->boost = c->boost, q->grip = c->grip * (hold < 9 ? hold : 1);
}
static int wheels(drive_wheel w[4], drive_scrape s[4])
{
    const wr2_phys *c = &g_me->car; int i, k; float f[3], r[3], l;
    for (i = 0; i < 4; i++) {
        drive_wheel *o = &w[i]; const float turn = i < 2 ? c->steer : 0;
        o->touches = (c->touching >> i & 1) && g_me->kind[i] >= 0, o->width = g_me->data.width[i / 2], o->slide = c->hurt.slide[i], o->spins = c->slips[i] == 1, o->burst = c->hurt.burst >> i & 1, o->surface = g_me->surface[i], o->tex = g_me->tex[i];
        memcpy(o->at, c->last[i], 12), memcpy(o->normal, c->normal[i], 12);
        for (k = 0; k < 3; k++) f[k] = c->m[k][2] * cosf(turn) + c->m[k][0] * sinf(turn);
        for (l = dot(f, o->normal), k = 0; k < 3; k++) f[k] -= l * o->normal[k];
        for (l = fmaxf(1e-3f, sqrtf(dot(f, f))), k = 0; k < 3; k++) f[k] /= l;
        r[0] = o->normal[1] * f[2] - o->normal[2] * f[1], r[1] = o->normal[2] * f[0] - o->normal[0] * f[2], r[2] = o->normal[0] * f[1] - o->normal[1] * f[0];
        memcpy(o->ahead, f, 12), memcpy(o->side, r, 12), o->slip[0] = dot(c->wheel_vel[i], r), o->slip[1] = dot(c->wheel_vel[i], f) - c->radius[i / 2] * .1f * c->wheel[i];
    }
    for (i = 0; i < c->nscrapes; i++) memcpy(s[i].at, c->scrape[i].at, 12), memcpy(s[i].hard, c->scrape[i].hard, 12), memcpy(s[i].normal, c->scrape[i].normal, 12), memcpy(s[i].along, c->scrape[i].along, 12);
    return c->nscrapes;
}
static void spell(const drive_spell *s)
{
    wr2_phys *c = &g_me->car;
    c->doubled = s->doubled, c->banked = s->banked, c->falls = s->gravity;
    if (s->mends) wr2_damage_mend(&c->hurt, 20.f / DRIVE_RATE);
}
static void wants(drive_state *s, int set)
{
    wr2_phys *c = &g_me->car;
    if (!s) { g_me->foreign = 0; return; }
    if (!set) { s->wants.steer = c->want_steer, s->wants.gas = c->gas, s->wants.brake = c->brake, s->wants.hand = c->handbrake > .5f, s->wants.boost = c->boost, s->wants.gear = c->gear, s->wants.nitro = c->nitro; return; }
    g_me->foreign = 1, c->want_steer = fmaxf(-1, fminf(1, s->wants.steer)), c->gas = s->wants.gas, c->brake = s->wants.brake, c->handbrake = (float)(s->wants.hand != 0), c->boost = s->wants.boost, c->gear = s->wants.gear < -1 ? -1 : s->wants.gear > c->gears ? c->gears : s->wants.gear, c->reversing = 0, c->nitro = s->wants.nitro;
}
static void turn(const float axis[3][3])
{
    wr2_phys *c = &g_me->car; float d[3], l[3]; int i, k, w;
    for (w = 0; w < 4; w++) {                            /* where its wheels touch goes with it */
        for (k = 0; k < 3; k++) d[k] = c->last[w][k] - c->pos[k];
        for (i = 0; i < 3; i++) l[i] = c->m[0][i] * d[0] + c->m[1][i] * d[1] + c->m[2][i] * d[2];
        for (k = 0; k < 3; k++) c->last[w][k] = c->pos[k] + axis[0][k] * l[0] + axis[1][k] * l[1] + axis[2][k] * l[2];
    }
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) c->m[k][i] = axis[i][k];
}
const drive_physics drive_wr2 = {start, put, step, look, as_body, push, who, leave, ghost, favour, think, damage, noise, nitro, wheels, aid, spell, tune, wants, turn};
