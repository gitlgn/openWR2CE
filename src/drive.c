/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - driving, what does not depend on the physics: see drive.h. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "wr2drive/box.h"
#include "drive.h"

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void unit(float *a) { float l = sqrtf(dot(a, a)); int k; if (l > 0) for (k = 0; k < 3; k++) a[k] /= l; }

static const ground *g_ground; static loose *g_loose; static int g_car;
static wr2_track g_track; static int g_new_track = 1; static float g_quiet[DRIVE_CARS], g_calm[DRIVE_CARS], g_clear[DRIVE_CARS][2];
static struct { const drive_physics *drive; wr2_spot spot; wr2_rival rival; wr2_other seen; int self, go; float safe, full, fill, fill_for; struct { float pos[3], forward[3]; } good[4]; int since, resets; float stuck; water_swim swim; water_splash splash; int touches, washed; float drowned; drive_spell spell; } g_all[DRIVE_CARS], *g_me = g_all;

void drive_who(int car) { g_car = car, g_me = &g_all[car]; if (g_me->drive && g_me->drive->who) g_me->drive->who(car); }
void drive_leave(void) { if (g_me->drive && g_me->drive->leave) g_me->drive->leave(); g_me->drive = NULL; }
int drive_start(const ground *g, const char *game, const char *code, char *why, int nwhy)
{
    drive_leave(), memset(g_me, 0, sizeof *g_me), g_quiet[g_car] = g_calm[g_car] = g_clear[g_car][0] = g_clear[g_car][1] = 0, g_ground = g, g_me->go = 1, g_me->drive = code[0] == '@' ? &drive_wr2 : &drive_nice2;
    if (!g_me->drive->who && g_car) { snprintf(why, nwhy, "only cars of World Racing 2 can be the others"); g_me->drive = NULL; return 0; }
    drive_who(g_car);
    if (!g_me->drive->start(g, game, code + (code[0] == '@'), why, nwhy)) return 0;
    drive_repair();
    return 1;
}
static void find(void);
void drive_place(const float at[3], const float forward[3])
{
    float from[3], to[3], m[3][3], l; ground_hit h; int k, i;
    for (k = 0; k < 3; k++) from[k] = to[k] = at[k];
    from[1] += 15, to[1] -= 400;
    if (ground_ray(g_ground, from, to, &h) && h.normal[1] > .3f) from[1] += h.t * (to[1] - from[1]), memcpy(m[1], h.normal, 12);
    else from[1] = at[1], m[1][0] = m[1][2] = 0, m[1][1] = 1;
    for (l = 0, k = 0; k < 3; k++) l += forward[k] * m[1][k];
    for (k = 0; k < 3; k++) m[2][k] = forward[k] - l * m[1][k];
    l = sqrtf(m[2][0] * m[2][0] + m[2][1] * m[2][1] + m[2][2] * m[2][2]);
    if (!(l > 1e-3f)) m[2][0] = 0, m[2][1] = -m[1][2], m[2][2] = m[1][1], l = sqrtf(m[2][1] * m[2][1] + m[2][2] * m[2][2]);
    for (k = 0; k < 3; k++) m[2][k] /= l;
    for (k = 0; k < 3; k++) m[0][k] = m[1][(k + 1) % 3] * m[2][(k + 2) % 3] - m[1][(k + 2) % 3] * m[2][(k + 1) % 3];
    g_me->drive->place(from, m);
    for (i = 0; i < 4; i++) memcpy(g_me->good[i].pos, from, 12), memcpy(g_me->good[i].forward, m[2], 12);
    g_me->resets++, g_me->stuck = 0, g_me->since = 0, g_me->safe = 0, memset(&g_me->swim, 0, sizeof g_me->swim), g_me->touches = 0, g_me->drowned = 0, find();
}
#define SAFE 3.99f                                       /* s, as in the original */
void drive_back(void) { float p[3], f[3]; memcpy(p, g_me->good[3].pos, 12), memcpy(f, g_me->good[3].forward, 12), drive_place(p, f), g_me->safe = SAFE; }
void drive_look(drive_pose *p) { memset(p, 0, sizeof *p), g_me->drive->look(p), p->resets = g_me->resets, p->safe = g_me->safe; }

/* ---- the race */
static void find(void)                                   /* where on the track, and what the others see of it */
{
    loose_car b = {0};
    if (!g_track.n) return;
    g_me->drive->body(&b), wr2_track_find(&g_track, b.pos, &g_me->spot);
    g_me->seen.spot = &g_me->spot, g_me->seen.speed = dot(b.vel, g_me->spot.m[2]), g_me->seen.half[0] = (b.hi[0] - b.lo[0]) / 2, g_me->seen.half[1] = (b.hi[2] - b.lo[2]) / 2, g_me->seen.ghost = g_me->safe > 0;
}
int drive_track(const wr2_node *node, int n)
{
    int i, was = g_car;
    wr2_track_free(&g_track), g_new_track = 1;
    for (i = 0; i < DRIVE_CARS; i++) g_all[i].spot.at = -1, g_all[i].spot.laps = 0;
    if (!node) return 1;
    if (!wr2_track_make(&g_track, node, n)) return 0;
    for (i = 0; i < DRIVE_CARS; i++) if (g_all[i].drive) drive_who(i), find();
    drive_who(was);
    return 1;
}
void drive_grid(int place, float further)                               /* the first 12 m before the line, on the right, each next one 4 m behind, 2.5 m to either side */
{
    float p[3], f[3];
    if (!g_track.n) return;
    further = -120 - 40.f * place + 10 * further, wr2_track_put(&g_track, further, place & 1 ? -25.f : 25.f, p, f), g_me->spot.at = -1, drive_place(p, f), g_me->spot.laps = (int)floorf(further / g_track.length);
}
void drive_self(float strength, int favoured)
{
    if (!g_me->drive || !g_me->drive->think) return;
    g_me->self = strength > 0, wr2_rival_start(&g_me->rival, strength, favoured), g_me->rival.dice = 77 + 1000u * (unsigned)g_car, g_me->drive->favour(g_me->self && favoured ? 1.2f : 1);
}
void drive_nitro(float full, int slowly)
{
    float *tank = g_me->drive && g_me->drive->nitro ? g_me->drive->nitro() : NULL;
    if (!tank) return;
    g_me->full = full, g_me->fill = slowly ? fmaxf(0, full - *tank) : 0, g_me->fill_for = 2, g_me->rival.boosts = 0;
    if (!slowly) *tank = full;
}
static void refill(void)
{
    const float x = fminf(g_me->fill, .5f / DRIVE_RATE);
    if (g_me->fill <= 0 || g_me->fill_for <= 0) return;
    *g_me->drive->nitro() += x, g_me->fill -= x, g_me->fill_for -= 1.f / DRIVE_RATE;
}
/* the original's zones (0x506830), after each step. Not here: 0, 1 and 9 (the wrong way), 5 and 6 (points for jumps), 11 (puts the car elsewhere), 16 */
static const wr2_zone *g_zone; static int g_nzones;
void drive_zones(const wr2_zone *z, int n) { g_zone = z, g_nzones = z ? n : 0; }
static void zones(void)
{
    drive_spell s = {1, 0, 0, 1}; loose_car b = {0}; float *tank; int i;
    g_me->washed = 0, g_me->spell = s;
    if (!g_me->drive->spell) return;
    if (g_nzones) g_me->drive->body(&b);
    for (tank = g_me->drive->nitro(), i = 0; i < g_nzones; i++) if (wr2_in_zone(&g_zone[i], b.from)) switch (g_zone[i].kind) {
        case 2: s.doubled = 1; break;
        case 3: s.doubled = 0; break;                    /* over a long jump */
        case 4: s.gravity = g_zone[i].value[0]; break;
        case 7: s.mends = 1; break;                      /* the pits */
        case 8: if (g_me->full > 0) g_me->fill = fmaxf(0, g_zone[i].value[0] / 100 - *tank), g_me->fill_for = 2; break;        /* a bottle */
        case 10: if (g_me->safe <= 0) s.banked = 1; break;
        case 14: g_me->washed = 1; break;
        case 15: if (*tank < g_me->full) *tank = fminf(g_me->full, *tank + .2f / DRIVE_RATE); break;
    }
    g_me->drive->spell(&s), g_me->spell = s;
}
void drive_go(int go) { g_me->go = go; }
int drive_where(int car, drive_spot *s)
{
    if (!g_track.n || car < 0 || car >= DRIVE_CARS || !g_all[car].drive) return 0;
    memcpy(s->ahead, g_all[car].spot.m[2], 12), s->laps = g_all[car].spot.laps, s->along = g_all[car].spot.along / 10, s->offset = g_all[car].spot.offset / 10, s->lap = g_track.length / 10, s->strength = g_all[car].self ? g_all[car].rival.strength : 0;
    return 1;
}
const drive_strangers *drive_others;
void drive_with(const drive_strangers *s) { drive_others = s; }
enum { STRANGERS = 16 };
static int strangers(wr2_other *o)                       /* where they are along the track, reckoned once for all in a step */
{
    static wr2_spot spot[STRANGERS]; static int resets[STRANGERS], last, n; static drive_stranger s[STRANGERS]; int i;
    if (!drive_others || g_me->safe > 0) return 0;       /* just put back it goes through them */
    if (g_new_track) memset(spot, 0, sizeof spot), last = DRIVE_CARS;
    if (g_car <= last) for (n = drive_others->list(s, STRANGERS), i = 0; i < n; i++) { if (g_new_track || resets[i] != s[i].resets) memset(&spot[i], 0, sizeof *spot), spot[i].at = -1; wr2_track_find(&g_track, s[i].pos, &spot[i]), resets[i] = s[i].resets; }
    for (last = g_car, g_new_track = 0, i = 0; i < n; i++) memset(&o[i], 0, sizeof *o), o[i].spot = &spot[i], o[i].speed = s[i].vel[0] * spot[i].m[2][0] + s[i].vel[1] * spot[i].m[2][1] + s[i].vel[2] * spot[i].m[2][2], memcpy(o[i].half, s[i].half, 8), o[i].stranger = 1;
    return n;
}
static int stranger_near(void)                           /* could it be in one of them? */
{
    drive_stranger s[STRANGERS]; loose_car c = {0}; int i, k; float l, d[3]; const int n = drive_others ? drive_others->list(s, STRANGERS) : 0;
    if (n) g_me->drive->body(&c);
    for (i = 0; i < n; i++) { for (l = 0, k = 0; k < 3; k++) d[k] = s[i].pos[k] - c.pos[k], l += d[k] * d[k]; if (l < (s[i].half[1] + 26) * (s[i].half[1] + 26)) return 1; }
    return 0;
}
static void think(void)
{
    wr2_other o[DRIVE_CARS + STRANGERS]; int i, n = 0, me = 0, between = 0; float gap;
    if (g_all[0].drive && g_all[0].seen.spot && g_car && g_me->rival.favoured) {
        for (gap = wr2_track_gap(&g_track, &g_all[0].spot, &g_me->spot), i = 1; i < DRIVE_CARS; i++) if (g_all[i].drive && i != g_car) { const float q = wr2_track_gap(&g_track, &g_all[0].spot, &g_all[i].spot); between += q * gap > 0 && fabsf(q) < fabsf(gap); }
        wr2_rival_band(&g_me->rival, gap / 10, between, 1.f / DRIVE_RATE);
    }
    for (i = 0; i < DRIVE_CARS; i++) if (g_all[i].drive && g_all[i].seen.spot) { if (i == g_car) me = n; o[n++] = g_all[i].seen; }
    n += strangers(o + n);
    g_me->drive->think(&g_me->rival, &g_track, o, n, me, g_me->go);
}
void drive_loose(loose *l) { g_loose = l; }
static const water *g_water; static int level_over(const ground *g, const float at[3], float *level) { return water_over(g_water, g, at, level); }
void drive_water(const water *w) { g_water = w, loose_level = w ? level_over : NULL; }
static fell *g_fell; static ground *g_felling; void drive_trees(fell *f, ground *g) { g_fell = f, g_felling = g; }
static int g_breaks;
void drive_breaks(int on) { g_breaks = on; }
static int g_lively; void drive_lively(int on) { g_lively = on; }
void drive_hurt(float motor) { wr2_damage *h = g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL; if (h && h->on) h->motor = motor, wr2_damage_sum(h); }
int drive_washed(int car) { return g_all[car].drive && g_all[car].washed; }
const water_swim *drive_swims(int car, water_splash *s, int *touches) { *s = g_all[car].splash, *touches = g_all[car].drive ? g_all[car].touches : 0; return &g_all[car].swim; }
int drive_trunk(int object, const float at[3], const float vel[3], float mass, float slows[3]) { return g_fell && g_lively && g_me->safe <= 0 && fell_hit(g_fell, g_felling, object, at, vel, mass, slows); }
void drive_shove(const float vel[3]) { static const float none[3]; loose_car c = {0}; g_me->drive->body(&c), g_me->drive->push(none, vel, none, c.pos, none); }
static void lively(int seen, const loose_car *was)       /* a part of what the blow took away comes back, where it was hit: so it turns, too */
{
    static const float none[3]; const wr2_damage *h = g_me->drive->damage(-1); loose_car c = {0}; float dv[3], sum[3] = {0}, spin[3] = {0}, real = 0; int i, k;
    if (h->blows == seen || g_me->safe > 0) return;
    for (g_me->drive->body(&c), k = 0; k < 3; k++) real += (c.vel[k] - was->vel[k]) * (c.vel[k] - was->vel[k]);
    for (real = sqrtf(real), i = seen > h->blows - WR2_BLOWS ? seen : h->blows - WR2_BLOWS; i < h->blows; i++) {
        const wr2_blow *b = &h->blow[i % WR2_BLOWS]; const float back = fminf(6, .3f * fminf(b->hard / 10, real) / (h->blows - seen)); float r[3], w[3], a;
        for (k = 0; k < 3; k++) dv[k] = back * (c.axis[0][k] * b->dir[0] + c.axis[1][k] * b->dir[1] + c.axis[2][k] * b->dir[2]) + (k == 1) * back * .3f, r[k] = .1f * (c.axis[0][k] * b->at[0] + c.axis[1][k] * b->at[1] + c.axis[2][k] * b->at[2]), sum[k] += dv[k];
        w[0] = r[1] * dv[2] - r[2] * dv[1], w[1] = r[2] * dv[0] - r[0] * dv[2], w[2] = r[0] * dv[1] - r[1] * dv[0];
        for (k = 0; k < 3; k++) { a = (w[0] * c.axis[k][0] + w[1] * c.axis[k][1] + w[2] * c.axis[k][2]) * c.mass / fmaxf(c.inertia[k], 1) * .7f, a = fmaxf(-3, fminf(3, a)); spin[0] += a * c.axis[k][0], spin[1] += a * c.axis[k][1], spin[2] += a * c.axis[k][2]; }
    }
    g_me->drive->push(none, sum, spin, c.pos, none);
}
void drive_repair(void) { if (g_me->drive && g_me->drive->damage) g_me->drive->damage(g_breaks); }
const wr2_damage *drive_damage(int car) { const wr2_damage *d = NULL; const int was = g_car; if (g_all[car].drive && g_all[car].drive->damage) drive_who(car), d = g_me->drive->damage(-1), drive_who(was); return d; }
int drive_sounds(int car, drive_noise *q)
{
    const int was = g_car;
    memset(q, 0, sizeof *q);
    if (!g_all[car].drive) return 0;
    drive_who(car), g_me->drive->noise(q), drive_who(was);
    return 1;
}
int drive_wheels(int car, drive_wheel w[4], drive_scrape s[4])
{
    const int was = g_car; int i, k, n;
    memset(w, 0, 4 * sizeof *w);
    if (!g_all[car].drive || !g_ground) return -1;
    drive_who(car), n = g_me->drive->wheels(w, s), drive_who(was);
    for (i = 0; i < 4; i++) {
        const wr2_scenery *c = ground_scenery(g_ground); const wr2_surface *q = w[i].touches && w[i].surface >= 0 && w[i].surface < c->nsurfaces ? &c->surface[w[i].surface] : NULL;
        w[i].hard = q ? q->marks & 1 : 1, w[i].soft = q && q->marks & 2, w[i].stones = q && q->sounds == 2, w[i].dust = q ? q->dust : 0;
        for (k = 0; k < 3; k++) w[i].colour[k] = w[i].tex >= 0 && w[i].tex < 256 ? c->mean[w[i].tex][k] / 255.f : .5f;
    }
    return n;
}
static drive_bang g_bang[32]; static int g_nbangs, g_looked;
float drive_calm(int car) { return g_calm[car]; }
float drive_clear(int car, int what) { return g_clear[car][what == BANG_CAR]; }
void drive_banged(int what, int kind, const float at[3], float hard)
{
    drive_bang *b = &g_bang[g_nbangs];
    if (what < BANG_KICK) g_calm[g_car] = g_clear[g_car][what == BANG_CAR] = 0;
    if (g_nbangs == 32 || (what < BANG_KICK && g_quiet[g_car] > 0)) return;
    if (what < BANG_KICK) g_quiet[g_car] = .15f;         /* a car that rubs along something is not to rattle */
    b->what = what, b->kind = kind, b->hard = hard, memcpy(b->at, at, 12), g_nbangs++;
}
int drive_bangs(drive_bang *b, int most) { const int n = g_nbangs < most ? g_nbangs : most; memcpy(b, g_bang, (size_t)n * sizeof *b), g_nbangs = g_looked = 0; return n; }
int drive_fresh(drive_bang *b, int most) { const int n = g_nbangs - g_looked < most ? g_nbangs - g_looked : most; if (g_nbangs == 32) g_nbangs = g_looked = 32 - n; memcpy(b, g_bang + g_looked, (size_t)n * sizeof *b), g_looked += n; if (g_looked >= 32) g_nbangs = g_looked = 0; return n; }
static void meet_things(void)
{
    loose_car a = {0}, b; float d[3][3]; int k; loose_bang q[16];
    if (!g_loose) return;
    g_me->drive->body(&a), b = a;
    if (!loose_step(g_loose, g_ground, g_me->safe > 0 ? NULL : &b, g_car ? 0 : 1.f / DRIVE_RATE)) k = 0; else k = 1;
    for (int i = 0, n = loose_bangs(g_loose, q, 16); i < n; i++) drive_banged(q[i].bounced ? BANG_FALL : BANG_KICK, q[i].kind, q[i].at, q[i].hard);
    if (!k) return;
    for (k = 0; k < 3; k++) d[0][k] = b.pos[k] - a.pos[k], d[1][k] = b.vel[k] - a.vel[k], d[2][k] = b.spin[k] - a.spin[k];
    g_me->drive->push(d[0], d[1], d[2], b.struck, b.by);
}
static void meet_strangers(void)                         /* World Racing 2's cars do this in the middle of their step */
{
    loose_car a = {0}, b; float d[3][3], at[3], hard; static const float soft[3]; int k;
    if (!drive_others || g_me->drive == &drive_wr2 || g_me->safe > 0) return;
    g_me->drive->body(&a), b = a;
    if (!drive_others->bump(&b, at, &hard)) return;
    for (k = 0; k < 3; k++) d[0][k] = b.pos[k] - a.pos[k], d[1][k] = b.vel[k] - a.vel[k], d[2][k] = b.spin[k] - a.spin[k];
    g_me->drive->push(d[0], d[1], d[2], at, soft), drive_banged(BANG_CAR, 0, at, hard);
}
/* two cars of which one or both are of N.I.C.E. 2: as boxes, by the rule of World Racing 2. As there each car meets those with a smaller number */
static void meet_cars(void)
{
    static wr2_car_data d[2]; static const float none[3]; const int me = g_car; int i, k, n;
    for (i = 0; i < me && g_all[me].safe <= 0; i++) {
        loose_car was[2] = {0}, b; wr2_phys c[2]; float hard, at[3], l = 0;
        if (!g_all[i].drive || g_all[i].safe > 0 || (g_all[i].drive == &drive_wr2 && g_all[me].drive == &drive_wr2)) continue;
        for (n = 0; n < 2; n++) drive_who(n ? i : me), g_me->drive->body(&was[n]);
        for (k = 0; k < 3; k++) at[k] = (was[0].pos[k] + was[1].pos[k]) / 2, l += (was[0].pos[k] - was[1].pos[k]) * (was[0].pos[k] - was[1].pos[k]);
        if (l > 150 * 150) continue;
        for (n = 0; n < 2; n++) wr2_box_from(&c[n], &d[n], &was[n]);
        if ((hard = wr2_phys_crash(&c[0], &d[0], &c[1], &d[1])) <= 0) continue;
        for (n = 0; n < 2; n++) {
            float move[3], vel[3], spin[3], blow[3];
            for (b = was[n], wr2_box_to(&b, &c[n]), k = 0; k < 3; k++) move[k] = b.pos[k] - was[n].pos[k], vel[k] = b.vel[k] - was[n].vel[k], spin[k] = b.spin[k] - was[n].spin[k], blow[k] = vel[k] / 4;
            drive_who(n ? i : me), g_me->drive->push(move, vel, spin, at, hard > 1 ? blow : none);
        }
        drive_who(me), drive_banged(BANG_CAR, 0, at, hard);
    }
    drive_who(me);
}
static void swim(int touching)
{
    static const float none[3]; loose_car a = {0}, b; float dv[3], spin[3], fall; const wr2_damage *h = g_me->drive->damage ? g_me->drive->damage(-1) : NULL; int k;
    if (!g_water) { g_me->touches = 0; return; }
    g_me->drive->body(&a), b = a, fall = 9.81f * g_me->spell.gravity;
    if (g_me->drive != &drive_nice2 && g_me->spell.doubled && !touching && a.vel[1] > -14) fall *= 1 + fminf(1, (a.vel[1] + 14) * .25f);           /* as in physics.c */
    g_me->touches = water_float(g_water, &g_me->swim, &b, fall, g_lively ? 1.5f + (h ? h->body * .03f : 0) : 0, 1.f / DRIVE_RATE, &g_me->splash);
    if (g_lively && g_me->swim.in) {                     /* ours: it does not dive for metres but bobs up again, on its wheels, and goes down nose first when its time is up */
        const water_swim *s = &g_me->swim; const float full = fmaxf(0, 1 - s->used / 30), dt = 1.f / DRIVE_RATE; float up[3], turn[3];
        for (k = 0; k < 3; k++) up[k] = k == 1 ? .97f : -a.axis[2][k] * .25f * (1 - full);
        b.vel[1] += (full * fminf(9, s->deep * .35f) - (b.vel[1] < 0 ? 2.2f : 1.2f) * s->under * b.vel[1] * (.3f + .7f * full)) * dt;
        for (turn[0] = a.axis[1][1] * up[2] - a.axis[1][2] * up[1], turn[1] = a.axis[1][2] * up[0] - a.axis[1][0] * up[2], turn[2] = a.axis[1][0] * up[1] - a.axis[1][1] * up[0], k = 0; k < 3; k++) b.spin[k] += (turn[k] * 5 - b.spin[k] * 1.6f) * s->under * dt;
    }
    for (k = 0; k < 3; k++) dv[k] = b.vel[k] - a.vel[k], spin[k] = b.spin[k] - a.spin[k];
    if (dot(dv, dv) > 0 || dot(spin, spin) > 0) g_me->drive->push(none, dv, spin, a.pos, none);
    if (g_me->touches == 2 && g_me->splash.hard > 2) drive_banged(BANG_WATER, 0, g_me->splash.at, g_me->splash.hard);
    g_me->drowned = g_me->swim.in && g_me->swim.under > .97f && g_me->swim.used > 22 ? g_me->drowned + 1.f / DRIVE_RATE : 0;
}
void drive_step(const drive_input *in, drive_pose *p)
{
    static const drive_input none; drive_input wet; loose_car was = {0}; int blows = -1, i, thing = 0; float up; g_quiet[g_car] = fmaxf(0, g_quiet[g_car] - 1.f / DRIVE_RATE), g_calm[g_car] = fminf(1e4f, g_calm[g_car] + 1.f / DRIVE_RATE), g_clear[g_car][0] = fminf(1e4f, g_clear[g_car][0] + 1.f / DRIVE_RATE), g_clear[g_car][1] = fminf(1e4f, g_clear[g_car][1] + 1.f / DRIVE_RATE); const int self = g_me->self && g_track.n;
    if (g_me->drive->ghost) { int inside = g_me->drive->ghost(g_me->safe > 0); if (g_me->safe > 0 && g_me->safe < 1) inside |= stranger_near(); if (g_me->safe > 0) { g_me->safe = fmaxf(0, g_me->safe - 1.f / DRIVE_RATE); if (inside && g_me->safe < 1) g_me->safe += 1; } }
    else g_me->safe = fmaxf(0, g_me->safe - 1.f / DRIVE_RATE);
    refill();
    if (self) think();
    { const wr2_damage *h = g_lively && g_me->drive->damage ? g_me->drive->damage(-1) : NULL; if (h && h->on) g_me->drive->body(&was), blows = h->blows; }
    if (g_lively && !self && in && g_me->swim.in && g_me->swim.under > .35f && g_me->swim.used < 24) wet = *in, wet.pedal = fminf(0, wet.pedal), wet.nitro = 0, in = &wet;      /* the engine has drowned; once the car has sunk to the bottom of a ford it may crawl out, as in the original */
    if (!self && in && in->aid && in->pedal > -1 && g_track.n && g_me->spot.at >= 0 && g_me->drive->aid) {      /* on the road and the right way only */
        drive_spot q; drive_pose now;
        g_me->drive->look(&now);
        if (drive_where(g_car, &q) && now.axis[2][0] * q.ahead[0] + now.axis[2][2] * q.ahead[2] > .3f && g_me->spot.offset > g_me->spot.left - 50 && g_me->spot.offset < g_me->spot.right + 50) g_me->drive->aid(&g_me->rival, &g_track, &g_me->spot, in->aid > 1);
    }
    if (!g_me->drive->step(self ? NULL : in ? in : &none)) { drive_back(), drive_look(p); return; }
    meet_strangers(), meet_cars(), meet_things(); if (blows >= 0) lively(blows, &was); zones(), drive_look(p), swim(p->touching), drive_look(p), find(), up = p->axis[1][1];
    if (g_lively && g_me->drowned > 2.5f) { if (self) g_me->rival.reset = 1; else { drive_back(), drive_look(p); return; } }       /* fetched out */
    if (self && (g_me->rival.reset || p->pos[1] < -4000)) {  /* back to the ideal line where it is */
        float at[3], f[3]; const wr2_rival keep = g_me->rival;
        wr2_track_put(&g_track, g_track.node[g_me->spot.at & ~1].along, 1e9f, at, f), drive_place(at, f), g_me->safe = SAFE, g_me->rival = keep, g_me->rival.reset = 0, drive_look(p);
    }
    if (self) return;
    if (p->pos[1] < -4000) { drive_back(), drive_look(p); return; }       /* out of the world */
    if (p->touching == 15 && !p->scraping && up > .85f) {
        for (g_me->stuck = 0, i = 0; i < 4; i++) thing |= p->kind[i] == GROUND_THING;
        if (!thing && ++g_me->since >= DRIVE_RATE / 2) g_me->since = 0, memmove(g_me->good + 1, g_me->good, sizeof g_me->good - sizeof *g_me->good), memcpy(g_me->good[0].pos, p->pos, 12), memcpy(g_me->good[0].forward, p->axis[2], 12);
    } else if (up < .3f && (p->scraping || !p->touching) && p->pace < 5) { if ((g_me->stuck += 1.f / DRIVE_RATE) > 2) drive_back(), drive_look(p); }      /* on its roof or side */
    else if (p->scraping && p->touching != 15 && p->pace < .7f && fabsf(in->pedal) > .3f) { if ((g_me->stuck += 1.f / DRIVE_RATE) > 3) drive_back(), drive_look(p); }        /* hangs on something and does not get off */
    else if (p->pace > 1 || p->touching == 15) g_me->stuck = 0;
}

void drive_between(const drive_pose *a, const drive_pose *b, float t, drive_pose *o)
{
    int i, k;
    *o = *b;
    if (a->resets != b->resets) return;
    for (k = 0; k < 3; k++) { for (i = 0; i < 3; i++) o->axis[k][i] = a->axis[k][i] + (b->axis[k][i] - a->axis[k][i]) * t; unit(o->axis[k]), o->pos[k] = a->pos[k] + (b->pos[k] - a->pos[k]) * t; }
    for (i = 0; i < 4; i++) o->spring[i] = a->spring[i] + (b->spring[i] - a->spring[i]) * t, o->turn[i] = a->turn[i] + (b->turn[i] - a->turn[i]) * t;
    o->steer = a->steer + (b->steer - a->steer) * t, o->speed = a->speed + (b->speed - a->speed) * t;
}
void drive_things(const drive_pose *p, const car *c, float at[5][3][4])
{
    int i, k;
    for (k = 0; k < 3; k++) for (at[0][k][3] = p->pos[k], i = 0; i < 3; i++) at[0][k][i] = p->axis[i][k];
    for (i = 0; i < 4; i++) {
        const car_wheel *w = &c->wheel[i]; float s = sinf(p->turn[i]), q = cosf(p->turn[i]), ts = i < 2 ? sinf(p->steer) : 0, tk = i < 2 ? cosf(p->steer) : 1;
        for (k = 0; k < 3; k++) {
            float axle = tk * p->axis[0][k] - ts * p->axis[2][k], roll = ts * p->axis[0][k] + tk * p->axis[2][k], up = p->axis[1][k];
            at[i + 1][k][0] = (w->mirrored ? -1 : 1) * axle, at[i + 1][k][1] = q * up + s * roll, at[i + 1][k][2] = q * roll - s * up;
            at[i + 1][k][3] = p->pos[k] + p->axis[0][k] * w->at[0] + up * p->spring[i] + p->axis[2][k] * w->at[2];
        }
    }
}

/* ---- the pilot: aims at a point ahead and brakes for the bends it sees */
static float across(const wr2_node *a, int k) { return a->pos[k] + a->m[3 * k] * fmaxf(-80, fminf(80, a->ideal)); }     /* the game's own ideal line beside the middle */
void drive_pilot_start(drive_pilot *d, const wr2_node *node, int n, const drive_pose *p)
{
    int i, k; float best = 1e30f;
    memset(d, 0, sizeof *d), d->node = node, d->n = n;
    for (i = 0; i < n; i++) { float a[3]; for (k = 0; k < 3; k++) a[k] = node[i].pos[k] - p->pos[k]; if (dot(a, a) < best) best = dot(a, a), d->at = i; }
}
static float away(const wr2_node *a, const float *p) { float x = a->pos[0] - p[0], z = a->pos[2] - p[2]; return sqrtf(x * x + z * z); }
static float apart(const wr2_node *a, const wr2_node *b) { float x = across(a, 0) - across(b, 0), z = across(a, 2) - across(b, 2); return sqrtf(x * x + z * z); }
void drive_pilot_think(drive_pilot *d, const drive_pose *p, drive_input *in)
{
    float v = fabsf(p->speed), ahead = 60 + v * 5, gone, side, front, a[3], want = 80, most; int i, k, j;
    for (i = 0; i < 40 && away(&d->node[(d->at + 1) % d->n], p->pos) < away(&d->node[d->at], p->pos); i++) d->at = (d->at + 1) % d->n;
    for (gone = 0, j = d->at, i = 0; i < d->n && gone < ahead; i++) k = (j + 1) % d->n, gone += apart(&d->node[k], &d->node[j]), j = k;
    for (k = 0; k < 3; k++) a[k] = across(&d->node[j], k) - p->pos[k];
    side = dot(a, p->axis[0]), front = dot(a, p->axis[2]), a[0] = atan2f(side, front);
    want = v < 1 ? a[0] : a[0] * (1 + v * v / 1200) * 1.6f, want = fmaxf(-1, fminf(1, want)), most = 5.f / DRIVE_RATE;
    d->wheel += fmaxf(-most, fminf(most, want - d->wheel)), in->steer = d->wheel;
    /* how fast through what comes: the bend over 16 m each, and the way left for braking */
    for (want = 80, gone = 0, i = 0, j = d->at; i < d->n && gone < 200 + v * v * .8f;) {
        float q[3][3], s[3] = {0}, u[2], w[2], turn, len, allowed; int m = j, first = j;
        for (q[0][0] = across(&d->node[j], 0), q[0][2] = across(&d->node[j], 2), k = 1; k < 3; k++) { while (s[k] < 80 && i < d->n) { int next = (m + 1) % d->n; s[k] += apart(&d->node[next], &d->node[m]), m = next, i++; } q[k][0] = across(&d->node[m], 0), q[k][2] = across(&d->node[m], 2); if (k == 1) first = m; }
        u[0] = q[1][0] - q[0][0], u[1] = q[1][2] - q[0][2], w[0] = q[2][0] - q[1][0], w[1] = q[2][2] - q[1][2];
        turn = fabsf(atan2f(u[0] * w[1] - u[1] * w[0], u[0] * w[0] + u[1] * w[1])), len = (s[1] + s[2]) / 20;     /* m */
        allowed = sqrtf(9 * len / fmaxf(turn, 1e-3f));                   /* m/s at 9 m/s2 to the side */
        allowed = sqrtf(allowed * allowed + 2 * 5 * gone / 10);          /* braking with 5 m/s2 until there */
        want = fminf(want, allowed), gone += s[1], i -= (m - first + d->n) % d->n, j = first;
    }
    in->pedal = v < want - 1 ? 1 : v > want + 2 ? -1 : .2f, in->handbrake = 0;
    /* stuck: back out, the wheel turned the other way; the pedal must be let go for a moment before the car changes its direction */
    if (!d->backs) { d->stands = v < 1 ? d->stands + 1 : 0; if (d->stands > 2 * DRIVE_RATE) d->backs = 2 * DRIVE_RATE, d->stands = 0, d->hits++; }
    if (d->backs) k = --d->backs, in->pedal = k > 108 || k < 24 ? 0.f : -1.f, in->steer = -in->steer, in->handbrake = k < 24;
    else if (p->gear < 0) in->pedal = p->speed < -.4f ? 1.f : 0.f;
}
