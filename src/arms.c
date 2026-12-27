/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see arms.h. Rules and numbers after opennice (engine/items_*.c), written anew for any track, up to eight cars and the traffic. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "arms.h"
#include "n1race.h"
#define SHOTS ARMS_SHOTS
#define LINED .2f                                        /* aside / ahead: so far from the middle a target may be */
#define SIGHT 1000.f
/* N.I.C.E. 1's: opennice game/n1arms.c */
#define BALL_LOADS 5
#define BALL_LIFE 20.f                                   /* s on the road */
#define BALL_ACROSS 74.f                                 /* half a load's size across and along the way it was dropped */
#define BALL_ALONG 46.f
#define BALL_BEHIND 70.f                                 /* so far behind the car's middle it falls */
#define BALL_GRIP .25f                                   /* what the tyres can still do, for a second after touching them */
#define KNOCK 2.f                                        /* m/s in one step: no tyre does that */
#define GLANCE .92f                                      /* the speed kept when the deflector turns a car */
#define SCRAPE .5f                                       /* s: the hits of one glance count once */
enum { OIL, EMP, SHRINK, STEERING, MOTOR, BRAKES, TURBO, CARRERA, GROUND, SLICER, REPAIR, BALLS, SPELLS };
static const signed char load_[ARMS_ALL] = {100, 5, 5, 100, 5, 10, 8, 4, 30, 5, 5, 5, 0, 5, 0, 5, 5, 5, 5, 5, 8, 0, 0, 0};         /* the guns: in twos, see below */
static const signed char spell_of[ARMS_ALL] = {-1, -1, -1, -1, SLICER, -1, -1, -1, -1, REPAIR, CARRERA, GROUND, -1, SHRINK, -1, -1, STEERING, MOTOR, BRAKES, TURBO, -1, -1, -1, -1};
static const float lasts[SPELLS] = {5, 5, 15, 7, 10, 15, 5, 5, 5, 5, 7, 1};
static const char *const name[ARMS_ALL] = {"Gatling gun", "Oil", "Nails", "Nail gun", "Slicer", "Mines", "Missile", "EMP missile", "Grenades", "Tyre repair", "On rails", "Ground effect", "", "Shrink", "", "Bungee", "Steering swap", "Engine jam", "Brake jam", "Turbo boost", "Missile control", "", "Ball bearings", "Deflector"};
typedef struct { int kind /* ARM_ + 1, 0 = free */, by, target, uses; float pos[3], vel[3], axis[3][3], age, left; } shot;
typedef struct { int self, arm, count[ARMS_ALL] /* -1 = it has not got it */, full[ARMS_ALL], held, trigger, turn; float again; int grudge[ARMS_BODIES]; float cool, delay, tick; int plan, rounds, aim;
    float mend_wait /* s until a computer driver of N.I.C.E. 1 takes its repair set again */;
    int deflect, seen, struck /* a weapon moved it in the last step */; float glance /* s */, wait /* s until the computer may drop balls */, vel[3], pos[3]; /* of the step before */ } owner;
static struct { const ground *g; int on, n1, racers, n, streets, hunt; float from, time, lap, half; unsigned dice; owner o[DRIVE_CARS]; float spell[ARMS_BODIES][SPELLS]; drive_hex hex[ARMS_BODIES]; int hexed[ARMS_BODIES], by[ARMS_BODIES]; float since[ARMS_BODIES]; shot s[SHOTS]; arms_body b[ARMS_BODIES]; arms_hit hit[64]; int nhits; arms_news news[64]; int nnews; } g;

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static int roll(int n) { g.dice ^= g.dice << 13, g.dice ^= g.dice >> 17, g.dice ^= g.dice << 5; return (int)((g.dice >> 4) % (unsigned)n); }
static void unit(float *a) { const float l = fmaxf(sqrtf(dot(a, a)), 1e-6f); a[0] /= l, a[1] /= l, a[2] /= l; }
static void tell(int what, int kind, int body, const float *at) { arms_news *q = &g.news[g.nnews]; if (g.nnews < 64) q->what = what, q->kind = kind, q->body = body, memcpy(q->at, at, 12), g.nnews++; }
static arms_hit *strike(int body, int by, int what, const float *at)
{
    static arms_hit none; arms_hit *h = g.nhits < 64 ? &g.hit[g.nhits++] : &none;
    memset(h, 0, sizeof *h), h->body = body, h->by = by, h->what = what, h->keeps = 1, memcpy(h->at, at, 12);
    if (by >= 0) g.by[body] = by, g.since[body] = 0;
    return h;
}
static void mind(int a, int b, int more) { int *x; if (a < 0 || a >= g.racers || b < 0) return; x = &g.o[a].grudge[b], *x += more, *x = *x < -20 ? -20 : *x > 50 ? 50 : *x; }
static void blame(int victim, int by, int more, int less) { mind(victim, by, more), mind(by, victim, -less); }
int  arms_on(void) { return g.on; }
void arms_n1(int on, unsigned seed)
{
    int i;
    g.n1 = on != 0;
    for (i = 0; i < DRIVE_CARS; i++) { owner *o = &g.o[i]; o->count[ARM_BALLS] = o->full[ARM_BALLS] = on ? BALL_LOADS : 0, o->deflect = on ? 5 + (int)(((seed >> (i * 3 % 30)) ^ (unsigned)(i * 5)) % 6u) : 0; }
}
void arms_load(int car, const int *shots)
{
    owner *o; int k;
    if (car < 0 || car >= DRIVE_CARS || !shots) return;
    for (o = &g.o[car], k = 0; k < ARMS_ALL; k++) { const int n = (k < ARMS && !load_[k]) || shots[k] < 0 ? -1 : shots[k] > 9999 ? 9999 : shots[k], most = k == ARM_BALLS ? BALL_LOADS : k < ARMS ? load_[k] * (k == ARM_GATLING || k == ARM_NAILGUN ? 2 : 1) : 0; o->count[k] = n, o->full[k] = n < 0 ? 0 : n > most ? n : most; }
    o->deflect = o->count[ARM_DEFLECTOR] > 0 ? o->count[ARM_DEFLECTOR] : 0;
    if (o->count[ARM_BALLS] > 0 || o->deflect) g.n1 = 1;                 /* the others have nothing of the two unless they were given it */
    if (o->count[ARM_DEFLECTOR] > 0) o->count[ARM_DEFLECTOR] = 0;        /* not a thing to hold in the hands */
    o->full[ARM_DEFLECTOR] = 0, o->glance = 0, o->plan = -1, o->trigger = o->held = o->turn = 0;
    for (k = 0; k < ARMS_ALL && o->count[o->arm] <= 0; k++) o->arm = k;
    if (o->count[o->arm] <= 0) o->arm = 0;
}
void arms_left(int car, int *shots)
{
    int k;
    for (k = 0; shots && k < ARMS_ALL; k++) shots[k] = car < 0 || car >= DRIVE_CARS ? -1 : k == ARM_DEFLECTOR && g.o[car].count[k] >= 0 ? g.o[car].deflect : g.o[car].count[k];
}
void arms_stop(void) { g.on = g.nhits = g.nnews = g.n = 0, memset(g.s, 0, sizeof g.s), memset(g.spell, 0, sizeof g.spell), memset(g.hexed, 0, sizeof g.hexed); }
void arms_start(const ground *gr, int racers, float from, int streets, int hunt)
{
    int i, k;
    memset(&g, 0, sizeof g), g.g = gr, g.on = 1, g.racers = racers, g.from = from, g.streets = streets, g.hunt = hunt, g.dice = 2463534242u, g.half = 1;
    for (i = 0; i < DRIVE_CARS; i++) for (g.o[i].plan = -1, g.o[i].cool = .3f * i, g.o[i].wait = 3.f + (float)(i * 7 % 10) /* before the first balls fall */, k = 0; k < ARMS; k++) g.o[i].count[k] = g.o[i].full[k] = load_[k] * (k == ARM_GATLING || k == ARM_NAILGUN ? 2 : 1);
    for (i = 0; i < ARMS_BODIES; i++) g.by[i] = -1;
}
void arms_self(int car, int on) { g.o[car].self = on; }
void arms_give(int car, int arm) { if (arm >= 0 && arm < ARMS_ALL && (load_[arm] || (arm == ARM_BALLS && g.n1))) g.o[car].arm = arm; }
const char *arms_name(int arm) { return arm >= 0 && arm < ARMS_ALL ? name[arm] : ""; }
int  arms_struck(int body) { return g.since[body] < 10 ? g.by[body] : -1; }
int  arms_hits(const arms_hit **h) { *h = g.hit; return g.nhits; }
int  arms_told(const arms_news **q) { *q = g.news; return g.nnews; }
int arms_working(int car, int arm) { return g.on && car >= 0 && car < DRIVE_CARS && arm >= 0 && arm < ARMS_ALL && spell_of[arm] && g.spell[car][spell_of[arm]] > 0; }
int arms_mending(int car) { return g.on && car >= 0 && car < DRIVE_CARS && g.b[car].old && g.spell[car][REPAIR] > 0; }
const drive_hex *arms_spell(int body) { return g.on && g.hexed[body] ? &g.hex[body] : NULL; }
float arms_size(int i) { const float t = g.spell[i][SHRINK]; return !g.on || t <= 0 ? 1 : 1 - .5f * fminf(1, fminf(t, lasts[SHRINK] - t)); }
void arms_fire(int car, int held, int turn) { owner *o = &g.o[car]; if (held && !o->held) o->trigger = 1; o->held = held; if (turn) o->turn = turn; }

/* ---- where things are */
static void up_from(const arms_body *b, float up, float *o) { int k; for (k = 0; k < 3; k++) o[k] = b->pos[k] + b->axis[1][k] * up; }
static void middle(const arms_body *b, float *o) { up_from(b, b->hi[1] / 2, o); }
/* from a to b through a car's box, r larger: how much of the way, > 1 = past it. normal: of the side it came in by */
static float through(const arms_body *c, const float *a, const float *b, float r, float *normal)
{
    float in = 0, out = 1; int i, k, side = -1, sign = 1;
    for (i = 0; i < 3; i++) {
        float p = 0, d = 0, t0, t1; const float lo = c->lo[i] - r, hi = c->hi[i] + r;
        for (k = 0; k < 3; k++) p += (a[k] - c->pos[k]) * c->axis[i][k], d += (b[k] - a[k]) * c->axis[i][k];
        if (fabsf(d) < 1e-6f) { if (p < lo || p > hi) return 2; continue; }
        t0 = ((d > 0 ? lo : hi) - p) / d, t1 = ((d > 0 ? hi : lo) - p) / d;
        if (t0 > in) in = t0, side = i, sign = d > 0 ? -1 : 1;
        out = fminf(out, t1);
        if (in > out) return 2;
    }
    if (normal) { if (side >= 0) for (k = 0; k < 3; k++) normal[k] = c->axis[side][k] * sign; else { for (k = 0; k < 3; k++) normal[k] = a[k] - b[k]; unit(normal); } }
    return in;
}
static int first(const float *a, const float *b, float r, int but, float *t, float *normal)          /* the first car on this way, -1 = none */
{
    int i, got = -1; float n[3], x;
    for (*t = 2, i = 0; i < g.n; i++) if (i != but && g.b[i].there && (x = through(&g.b[i], a, b, r, n)) < *t) *t = x, got = i, memcpy(normal, n, 12);
    return got;
}
static float aside(int me, int him, float *ahead)        /* how far beside the way this car looks, dm */
{
    float at[3], d[3], l; int k;
    for (middle(&g.b[him], at), k = 0; k < 3; k++) d[k] = at[k] - g.b[me].pos[k];
    *ahead = l = dot(d, g.b[me].axis[2]);
    for (k = 0; k < 3; k++) d[k] -= l * g.b[me].axis[2][k];
    return sqrtf(dot(d, d));
}
static int may_aim(int arm, int him)                     /* does this weapon do anything to that one? */
{
    if (!g.b[him].there || g.b[him].out) return 0;
    if (arm == ARM_MISSILE || arm == ARM_EMP || arm == ARM_BUNGEE) return 1;
    if (arm < ARM_SHRINK || arm > ARM_TURBO || (him >= g.racers && arm != ARM_SHRINK)) return 0;
    return g.spell[him][spell_of[arm]] <= 0 && !(arm == ARM_TURBO && g.b[him].tank <= 0);
}
static int aims(int arm) { return arm == ARM_MISSILE || arm == ARM_EMP || (arm >= ARM_SHRINK && arm <= ARM_TURBO); }
static int target(int me, int arm)                       /* that game's rule: the one nearest to the middle of the sight */
{
    float best = 1e9f, d, s; int i, got = -1;
    if (aims(arm)) for (i = 0; i < g.n; i++) if (i != me && may_aim(arm, i)) { s = aside(me, i, &d); if (d > 0 && d < SIGHT && s < LINED * d && s < best) best = s, got = i; }
    return got;
}
static int chaser(int me) { int i; for (i = 0; i < SHOTS; i++) if ((g.s[i].kind == ARM_MISSILE + 1 || g.s[i].kind == ARM_EMP + 1) && g.s[i].target == me) return i; return -1; }

/* ---- firing */
static shot *fresh(int kind, int me)
{
    int i, at = 0; shot *s;
    for (i = 0; i < SHOTS; i++) if (!g.s[i].kind) { at = i; break; } else if (g.s[i].age > g.s[at].age) at = i;         /* none free: the oldest */
    s = &g.s[at], memset(s, 0, sizeof *s), s->kind = kind + 1, s->by = me, s->target = -1, memcpy(s->axis, g.b[me].axis, sizeof s->axis);
    return s;
}
static int drop(int kind, int me, float left, float behind)            /* onto the ground under the car, or so far behind it */
{
    const arms_body *b = &g.b[me]; ground_hit h; float a[3], e[3], l; shot *s; int k;
    for (up_from(b, 5, a), k = 0; k < 3; k++) a[k] -= b->axis[2][k] * behind, e[k] = a[k] - b->axis[1][k] * 25;
    if (!g.g || !ground_ray(g.g, a, e, &h) || h.object >= 0) {
        if (kind != ARM_BALLS) return 0;
        s = fresh(kind, me), s->left = left;             /* nothing under that place (there they fall at the car's height) */
        for (k = 0; k < 3; k++) s->pos[k] = b->pos[k] - b->axis[2][k] * behind;
        return 1;
    }
    s = fresh(kind, me), s->left = left;
    for (k = 0; k < 3; k++) s->axis[1][k] = h.normal[k], s->pos[k] = a[k] + (e[k] - a[k]) * h.t + h.normal[k] * .3f;
    for (l = dot(s->axis[2], h.normal), k = 0; k < 3; k++) s->axis[2][k] -= l * h.normal[k];
    for (unit(s->axis[2]), k = 0; k < 3; k++) s->axis[0][k] = s->axis[1][(k + 1) % 3] * s->axis[2][(k + 2) % 3] - s->axis[1][(k + 2) % 3] * s->axis[2][(k + 1) % 3];
    return 1;
}
static int use(int me, int arm, int aim)                 /* 0 = it cannot be done */
{
    owner *o = &g.o[me]; const arms_body *b = &g.b[me]; shot *s; int k;
    if (o->count[arm] <= 0) return 0;
    if (aim < 0 || !may_aim(arm, aim)) aim = target(me, arm);
    switch (arm) {
    case ARM_GATLING: case ARM_NAILGUN:
        s = fresh(arm, me), s->left = .4f, up_from(b, 8, s->pos);
        if (arm == ARM_NAILGUN) { for (k = 0; k < 3; k++) s->axis[2][k] += (roll(256) - 128) * .00025f; unit(s->axis[2]); }
        for (k = 0; k < 3; k++) s->pos[k] += b->axis[2][k] * b->hi[2], s->vel[k] = 300 * s->axis[2][k];
        break;
    case ARM_OIL: if (!drop(arm, me, 90, 0)) return 0; break;
    case ARM_NAILS: if (!drop(arm, me, 30, 0)) return 0; break;
    case ARM_MINE: if (!drop(arm, me, 1e9f, 0)) return 0; break;
    case ARM_BALLS: if (!drop(arm, me, BALL_LIFE, BALL_BEHIND)) return 0; break;
    case ARM_MISSILE: case ARM_EMP: for (s = fresh(arm, me), s->target = aim, s->left = aim < 0 ? 7.f : 20.f, up_from(b, 6, s->pos), k = 0; k < 3; k++) s->vel[k] = b->vel[k] + 10 * b->axis[2][k]; break;
    case ARM_GRENADE: for (s = fresh(arm, me), s->left = 10, up_from(b, 4, s->pos), k = 0; k < 3; k++) s->vel[k] = b->vel[k] + 30 * b->axis[2][k] + 3 * b->axis[1][k]; break;
    case ARM_REPAIR:
        if (b->old) { if (!(b->flat || b->hurt >= N1_REPAIR_FROM) || g.spell[me][REPAIR] > 0) return 0; g.spell[me][REPAIR] = N1_REPAIR_TIME; break; }
        if (!b->flat) return 0; /* fall through */
    case ARM_SLICER: case ARM_CARRERA: case ARM_GROUND: if (g.spell[me][spell_of[arm]] > 0) return 0; g.spell[me][spell_of[arm]] = lasts[spell_of[arm]]; break;
    case ARM_COUNTER: {                                  /* the first that follows this car now follows the one who sent it */
        float d[3]; const int i = chaser(me); int him;
        if (i < 0) return 0;
        for (s = &g.s[i], him = s->by, s->by = me, s->target = him, s->age = 0, k = 0; k < 3; k++) d[k] = s->pos[k] - b->pos[k];
        for (unit(d), k = 0; k < 3; k++) s->vel[k] += 16 * d[k];
        break; }
    case ARM_BUNGEE: if (aim < 0) return 0; else {
        float at[3]; arms_hit *h; middle(&g.b[aim], at), h = strike(aim, me, arm, at), h->keeps = 0;
        for (k = 0; k < 3; k++) h->dv[k] = -10 * g.b[aim].axis[2][k] - .3f * b->vel[k];
        break; }
    case ARM_SHRINK: case ARM_STEERING: case ARM_MOTOR: case ARM_BRAKES: case ARM_TURBO: if (aim < 0) return 0; g.spell[aim][spell_of[arm]] = lasts[spell_of[arm]]; if (me >= 0) g.by[aim] = me, g.since[aim] = 0; break;
    default: return 0;
    }
    if (arm == ARM_BUNGEE || (arm >= ARM_SHRINK && arm <= ARM_TURBO)) { float at[3]; middle(&g.b[aim], at), tell(ARMS_ZAP, arm, aim, at), blame(aim, me, 10, 7); }       /* there the one who was hit forgave: a slip of the pen, ours not */
    o->count[arm]--, tell(ARMS_FIRE, arm, me, b->pos);
    return 1;
}
static void turn(owner *o, int by) { int i; for (i = 0; i < ARMS_ALL; i++) { o->arm = (o->arm + by + ARMS_ALL) % ARMS_ALL; if (o->count[o->arm] > 0) return; } }
static void hands(int i, float dt)
{
    owner *o = &g.o[i]; const int gun = o->arm == ARM_GATLING || o->arm == ARM_NAILGUN;
    if (o->turn) turn(o, o->turn), o->again = 0;
    o->again = fmaxf(0, o->again - dt);
    if (g.time < g.from || g.b[i].out || g.b[i].finished || !g.b[i].there) { o->trigger = o->turn = 0; return; }
    if (gun ? o->held && o->again <= 0 : o->trigger) {
        if (use(i, o->arm, o->self ? o->aim : -1)) o->again += 1 / 6.f; else if (o->trigger) tell(ARMS_TICK, o->arm, i, g.b[i].pos);
        if (o->count[o->arm] <= 0 && !o->self && !(o->held && gun)) turn(o, 1);
    }
    o->trigger = o->turn = 0;
}

/* ---- the computer's */
static float gap(int me, int him) { float d = (g.b[him].along - g.b[me].along) * 10; if (g.lap > 0) d = remainderf(d, g.lap * 10); return d; }        /* dm ahead of it on the track */
static void plan(int me)
{
    owner *o = &g.o[me]; const arms_body *b = &g.b[me]; int who[ARMS_BODIES], worth[ARMS_BODIES], n = 0, i, k, last = 1, victim = -1; const float speed = dot(b->vel, b->axis[2]);
    int arm = -1, rounds = 1; float cool = 3, delay = .2f;
    if (!roll(3) && o->count[ARM_COUNTER] > 0) o->arm = ARM_COUNTER;
    for (i = 0; i < g.racers; i++) if (i != me && g.b[i].there && !g.b[i].out && (victim < 0 || o->grudge[i] > o->grudge[victim])) victim = i;
    for (i = 0; i < g.n; i++) if (i != me && g.b[i].there && !g.b[i].out && (i < g.racers || g.streets)) {
        const int w = roll(512) + 256 * (i < g.racers ? o->grudge[i] : 12) + (i ? 0 : 0xa00);
        for (k = n++; k > 0 && worth[k - 1] < w; k--) who[k] = who[k - 1], worth[k] = worth[k - 1];
        who[k] = i, worth[k] = w;
        if (i < g.racers && gap(me, i) < 0) last = 0;
    }
    for (i = 0; i < n && arm < 0; i++) {
        const int him = who[i], street = him >= g.racers, hates = street ? 12 : o->grudge[him]; const arms_body *h = &g.b[him]; float d, side = aside(me, him, &d), x = 0; const float width = h->hi[0], long_ = b->hi[2] + h->hi[2];
        for (k = 0; k < 3; k++) x += (h->pos[k] - b->pos[k]) * b->axis[0][k];
        if (!street && fabsf(d) < long_ && fabsf(x) < 60 && i < 3 && speed > 15 && fabsf(speed - dot(h->vel, b->axis[2])) < 8.3f && (hates > 16 || !roll(8)) && !(h->flat & (x > 0 ? 1 : 2)) && o->count[ARM_SLICER] > 0) { arm = ARM_SLICER, delay = 0; break; }
        if (d > long_ && d <= (street ? 800 : 500) && side < LINED * d) {
            const int sure = side < .8f * fmaxf(width, 6); int pick[8], np = 0, w;
#define PUT(a, much) if (o->count[a] > 0) for (w = 0; w < (much) && np < 8; w++) pick[np++] = a
            if (!street && hates <= 25 && !(g.hunt && him == victim && sure) && him && roll(i + 2) != 1) continue;
            if (!street && hates < 10) {
                static const signed char far_[6] = {ARM_SHRINK, ARM_BUNGEE, ARM_STEERING, ARM_MOTOR, ARM_BRAKES, ARM_TURBO};
                if (roll(8) && !g.hunt) continue;
                if (roll(2)) continue;
                if (k = far_[roll(6)], o->count[k] > 0 && may_aim(k, him)) arm = k, delay = 0, cool = 5;
                break;
            }
            if (!sure) { PUT(ARM_MISSILE, 3); PUT(ARM_EMP, 2); }
            else { const int gun = h->flat || roll(2) ? ARM_GATLING : ARM_NAILGUN; PUT(gun, 3); PUT(ARM_GRENADE, 2); PUT(ARM_MISSILE, 2); PUT(ARM_EMP, 1); }
#undef PUT
            if (np) { arm = pick[roll(np)], rounds = arm == ARM_GRENADE ? sure ? hates < 20 ? 5 : hates / 20 + 5 : 3 : arm == ARM_GATLING || arm == ARM_NAILGUN ? 18 : 1; if (arm == ARM_EMP || arm == ARM_MISSILE) o->aim = him; break; }
        }
        if (!street && d < 0 && d >= -300 && speed >= 3 && fabsf(x) < 2 * width && (hates > 25 || !roll(16) || (g.hunt && him == victim && d > -100))) {
            k = roll(4), k = k == 0 ? ARM_OIL : k == 1 ? ARM_NAILS : ARM_MINE;
            if (o->count[k] > 0) { arm = k, delay = .5f; break; }
        }
    }
    if (arm < 0 && speed > 5.5f && !roll(g.hunt ? 32 : 240)) { arm = last ? ARM_MINE : roll(2) ? ARM_MINE : ARM_OIL, cool = 5; if (o->count[arm] <= 0) arm = -1; }         /* there one of 32 at each look, here fewer: or the whole track is oil after two laps */
    if (arm < 0) { o->cool = .25f; return; }
    if (arm != ARM_EMP && arm != ARM_MISSILE) o->aim = i < n ? who[i] : -1;
    o->plan = arm, o->arm = arm, o->rounds = rounds, o->delay = delay, o->cool = cool + (roll(3) ? 0 : 5);
}
static void think(int me, float dt)
{
    owner *o = &g.o[me]; const arms_body *b = &g.b[me];
    o->held = 0;
    if (g.time < g.from || b->out || b->finished || !b->there) { o->plan = -1; return; }
    o->mend_wait = fmaxf(0, o->mend_wait - dt);
    if (b->old && (b->hurt > N1_REPAIR_AI || b->flat) && o->mend_wait <= 0 && g.spell[me][REPAIR] <= 0 && o->plan < 0 && o->count[ARM_REPAIR] > 0) { o->mend_wait = N1_REPAIR_WAIT, o->arm = ARM_REPAIR, o->trigger = 1; return; }
    if (!b->old && b->flat && !g.hunt && g.spell[me][REPAIR] <= 0 && o->plan < 0 && (o->tick += dt) > 5) { o->tick = 0; if (o->count[ARM_REPAIR] > 0) { o->arm = ARM_REPAIR, o->trigger = 1; return; } }
    if (o->plan < 0 && o->arm == ARM_COUNTER && chaser(me) >= 0) { if ((o->delay -= dt) <= 0) o->trigger = 1, o->delay = 1; return; }
    o->cool -= dt;
    if (o->plan >= 0) {
        if ((o->delay -= dt) > 0) return;
        o->arm = o->plan, o->held = o->plan == ARM_GATLING || o->plan == ARM_NAILGUN;
        if (!o->held) o->trigger = 1;
        o->delay = o->held ? 0 : .2f;
        if (o->held && o->again > dt) return;
        if (--o->rounds <= 0) o->plan = -1, o->delay = .5f + roll(15) * .1f;
        return;
    }
    if (o->cool <= 0) plan(me);
}

/* ---- N.I.C.E. 1's */
static int alone(int me, float reach)                    /* no other car near: what hit it was no car */
{
    int i, k;
    for (i = 0; i < g.n; i++) if (i != me && g.b[i].there) { float l = 0; for (k = 0; k < 3; k++) l += (g.b[i].pos[k] - g.b[me].pos[k]) * (g.b[i].pos[k] - g.b[me].pos[k]); if (l < reach * reach) return 0; }
    return 1;
}
/* a blow from the side while no car is near: it glances off along the barrier, or along the road if that is known. Head on there is no glancing */
static void deflect(int me, float dt)
{
    owner *o = &g.o[me]; const arms_body *b = &g.b[me]; float d[2], f[2], v[3], kick, s, l, was = 0; int k; arms_hit *h;
    memcpy(v, b->vel, 12), o->glance = fmaxf(0, o->glance - dt);
    for (k = 0; k < 3; k++) was += (b->pos[k] - o->pos[k]) * (b->pos[k] - o->pos[k]);
    d[0] = b->vel[0] - o->vel[0], d[1] = b->vel[2] - o->vel[2], kick = sqrtf(d[0] * d[0] + d[1] * d[1]), s = sqrtf(o->vel[0] * o->vel[0] + o->vel[2] * o->vel[2]);
    if (o->seen && !o->struck && kick >= KNOCK && dot(v, v) > 1 && was < 50 * 50 && s >= 20 && (o->deflect > 0 || o->glance > 0) && alone(me, 60)) {      /* slow: it simply hit something; at a standstill or far off: it was put back */
        l = sqrtf(b->road[0] * b->road[0] + b->road[2] * b->road[2]);
        if (l > 1e-3f) f[0] = b->road[0] / l, f[1] = b->road[2] / l;
        else f[0] = o->vel[0] / s, f[1] = o->vel[2] / s;              /* the way it went */
        if (o->vel[0] * f[0] + o->vel[2] * f[1] < 0) f[0] = -f[0], f[1] = -f[1];     /* it drives the other way round */
        if ((d[0] * f[0] + d[1] * f[1]) / kick >= -.8f && b->axis[1][1] > .8f) {      /* not head on, not in a loop */
            if (!(l > 1e-3f)) { const float m = sqrtf(v[0] * v[0] + v[2] * v[2]); if (m > 1) f[0] = v[0] / m, f[1] = v[2] / m; }       /* the road not known: where the blow has turned it */
            h = strike(me, -1, ARM_DEFLECTOR, b->pos), v[0] = f[0] * s * GLANCE, v[2] = f[1] * s * GLANCE, h->dv[0] = v[0] - b->vel[0], h->dv[2] = v[2] - b->vel[2];
            tell(ARMS_SPARK, ARM_DEFLECTOR, me, b->pos);
            if (o->glance <= 0) o->deflect--;
            o->glance = SCRAPE;
        }
    }
    memcpy(o->vel, v, 12), memcpy(o->pos, b->pos, 12), o->seen = b->there;
}
static void behind(int me, float dt)                     /* a computer driver drops a load on one close behind */
{
    owner *o = &g.o[me]; const arms_body *b = &g.b[me]; int i;
    if (g.time < g.from || b->out || b->finished || !b->there || o->count[ARM_BALLS] <= 0) return;
    if ((o->wait = fmaxf(0, o->wait - dt)) > 0) return;
    for (i = 0; i < g.racers && i < g.n; i++) if (i != me && g.b[i].there && !g.b[i].out) {
        const float d = gap(me, i);
        if (d < -20 && d >= -165) { if (use(me, ARM_BALLS, -1)) o->wait = 4; return; }
    }
}

/* ---- each step */
static void fly(shot *s, float dt)
{
    float to[3], nose[3], normal[3] = {0, 1, 0}, t = 2, wall = 2, at[3], l; ground_hit h; int i, k, him; const int kind = s->kind - 1, rocket = kind == ARM_MISSILE || kind == ARM_EMP;
    s->age += dt;
    if ((s->left -= dt) <= 0) { s->kind = 0; return; }
    if (kind == ARM_OIL || kind == ARM_NAILS || kind == ARM_BALLS) return;                                                                   /* the wheels find them */
    if (kind == ARM_MINE) {
        for (k = 0; k < 3; k++) to[k] = s->pos[k] + s->axis[1][k] * 12;
        him = first(s->pos, to, 0, s->age < 1.5f ? s->by : -1, &t, normal);
        if (him < 0) return;
        { arms_hit *q = strike(him, s->by, kind, s->pos); q->hurt = 10; for (k = 0; k < 3; k++) q->dv[k] = 20 * s->axis[1][k]; }
        blame(him, s->by, 25, 5), tell(ARMS_BOOM, kind, him, s->pos), s->kind = 0;
        return;
    }
    if (rocket) {
        if (s->target >= 0 && !g.b[s->target].there) s->target = -1;
        if (s->target >= 0) for (middle(&g.b[s->target], at), k = 0; k < 3; k++) s->axis[2][k] = at[k] - s->pos[k];
        unit(s->axis[2]), l = dot(s->vel, s->axis[2]);
        for (k = 0; k < 3; k++) { const float along = l * s->axis[2][k], across = s->vel[k] - along; s->vel[k] = along * (1 - .01f * dt) + across * (1 - (s->target >= 0 ? 4.f : 1.f) * dt) + 50 * dt * s->axis[2][k]; }        /* there 1, and a missile went round its target; see docs */
    } else if (kind == ARM_GRENADE) for (s->vel[1] -= 9.81f * dt, k = 0; k < 3; k++) s->vel[k] *= 1 - .02f * dt;
    for (k = 0; k < 3; k++) to[k] = s->pos[k] + s->vel[k] * dt * 10, nose[k] = to[k] + (rocket ? 8 * s->axis[2][k] : 0);
    him = first(s->pos, nose, 0, s->age < (rocket ? .8f : kind == ARM_GRENADE ? .3f : 9) ? s->by : -1, &t, normal);
    if (g.g && ground_ray(g.g, s->pos, nose, &h)) wall = h.t;
    if (him >= 0 && t <= wall) {
        arms_hit *q; const arms_body *b = &g.b[him]; const float kick = 15000 / (500 + b->mass / 2);
        for (k = 0; k < 3; k++) at[k] = s->pos[k] + (nose[k] - s->pos[k]) * t;
        q = strike(him, s->by, kind, at), s->kind = 0;
        switch (kind) {
        case ARM_GATLING: q->keeps = .85f, q->hurt = 1, q->spin = roll(2) ? .5f : -.5f, blame(him, s->by, 4, 1), tell(ARMS_SPARK, kind, him, at); break;
        case ARM_NAILGUN: {
            float y = 0, z = 0, x = 0;
            for (k = 0; k < 3; k++) x += (at[k] - b->pos[k]) * b->axis[0][k], y += (at[k] - b->pos[k]) * b->axis[1][k], z += (at[k] - b->pos[k]) * b->axis[2][k];
            if (y < 7.5f && roll(3) == 0 && !(b->flat & (x < 0 ? 1 : 2))) q->flat = x < 0 ? 1 : 2, blame(him, s->by, 10, 15); else q->keeps = .85f, blame(him, s->by, 4, 1);          /* there it asks the wheels' meshes */
            tell(ARMS_SPARK, kind, him, at);
            break; }
        case ARM_MISSILE: for (q->hurt = 10, k = 0; k < 3; k++) q->dv[k] = -normal[k] * kick; q->dv[1] = 10, blame(him, s->by, 10, 20), tell(ARMS_BOOM, kind, him, at); break;
        case ARM_EMP: g.spell[him][EMP] = lasts[EMP], blame(him, s->by, 10, 20), tell(ARMS_ZAP, kind, him, at); break;
        case ARM_GRENADE: for (q->hurt = 2.5f, k = 0; k < 3; k++) q->dv[k] = -normal[k] * kick; blame(him, s->by, 3, 4), tell(ARMS_BOOM, kind, him, at); break;
        }
        return;
    }
    if (wall <= 1) {
        for (k = 0; k < 3; k++) at[k] = s->pos[k] + (nose[k] - s->pos[k]) * wall;
        if (kind != ARM_GRENADE || !roll(16)) { tell(kind == ARM_EMP ? ARMS_ZAP : rocket || kind == ARM_GRENADE ? ARMS_BOOM : ARMS_SPARK, kind, -1, at), s->kind = 0; return; }
        for (l = dot(s->vel, h.normal), k = 0; k < 3; k++) s->vel[k] = (s->vel[k] - 2 * l * h.normal[k]) * .9f, to[k] = at[k] + h.normal[k] * .3f;
        if (fabsf(l) > 1) tell(ARMS_BOUNCE, kind, -1, at);
    }
    memcpy(s->pos, to, 12);
    if (kind == ARM_GRENADE) for (i = 0; i < 2; i++) { const float a = 9 * dt, x[3] = {s->axis[1][0], s->axis[1][1], s->axis[1][2]}; if (!i) for (k = 0; k < 3; k++) s->axis[1][k] = x[k] * cosf(a) + s->axis[2][k] * sinf(a), s->axis[2][k] = s->axis[2][k] * cosf(a) - x[k] * sinf(a); }
}
static void patches(int i)                               /* oil and nails under its wheels */
{
    const arms_body *b = &g.b[i]; int j, w, k;
    for (j = 0; j < SHOTS; j++) {
        shot *s = &g.s[j]; const int oil = s->kind == ARM_OIL + 1;
        if (s->kind == ARM_BALLS + 1) {                  /* an oval across the way it was dropped: whoever's middle is on it slides */
            float d[3], x, z;
            for (k = 0; k < 3; k++) d[k] = b->pos[k] - s->pos[k];
            x = dot(d, s->axis[0]) / BALL_ACROSS, z = dot(d, s->axis[2]) / BALL_ALONG;
            if (x * x + z * z < 1 && fabsf(dot(d, s->axis[1])) < 15) { if (g.spell[i][BALLS] <= 0) g.by[i] = s->by, g.since[i] = 0; g.spell[i][BALLS] = lasts[BALLS]; }
            continue;
        }
        if ((!oil && s->kind != ARM_NAILS + 1) || (s->by == i && s->age < 1)) continue;
        if (fabsf(s->pos[0] - b->pos[0]) > 60 || fabsf(s->pos[2] - b->pos[2]) > 60) continue;
        for (w = 0; w < 4; w++) {
            float d = 0; const float x = w & 1 ? b->hi[0] - 1 : b->lo[0] + 1, z = w < 2 ? b->hi[2] - 8 : b->lo[2] + 8;
            for (k = 0; k < 3; k++) { const float e = b->pos[k] + b->axis[0][k] * x + b->axis[2][k] * z - s->pos[k]; d += e * e; }
            if (d >= 256) continue;
            if (oil) { if (g.spell[i][OIL] <= 0) { g.spell[i][OIL] = lasts[OIL], g.by[i] = s->by, g.since[i] = 0; if (i != s->by) blame(i, s->by, 5, 5); if (++s->uses >= 5) s->kind = 0; } }
            else if (!(b->flat & (w & 1 ? 2 : 1))) { arms_hit *q = strike(i, s->by, ARM_NAILS, s->pos); q->flat = w & 1 ? 2 : 1; if (i != s->by) blame(i, s->by, 10, 15); }
            break;
        }
    }
}
static void slice(int me)                                /* the blades at its sides: any tyre that comes near */
{
    const arms_body *b = &g.b[me]; int i, w, k;
    for (i = 0; i < g.n; i++) if (i != me && g.b[i].there) {
        const arms_body *h = &g.b[i]; float d[3], side = 0, r = 3.3f;
        for (k = 0; k < 3; k++) d[k] = b->pos[k] - h->pos[k], side += d[k] * h->axis[0][k];
        if (dot(d, d) > 100 * 100 || h->flat & (side < 0 ? 1 : 2)) continue;
        for (w = 0; w < 4; w++) {
            const float x = side < 0 ? h->lo[0] : h->hi[0], z = (w & 1 ? h->hi[2] - 8 : h->lo[2] + 8) + (w < 2 ? r : -r); float p[3], q[3] = {0}; int j;
            for (k = 0; k < 3; k++) p[k] = h->pos[k] + h->axis[0][k] * x + h->axis[2][k] * z + h->axis[1][k] * r;
            for (j = 0; j < 3; j++) for (k = 0; k < 3; k++) q[j] += (p[k] - b->pos[k]) * b->axis[j][k];
            if (q[0] < b->lo[0] - r || q[0] > b->hi[0] + r || q[1] < -r || q[1] > b->hi[1] + r || q[2] < b->lo[2] - r || q[2] > b->hi[2] + r) continue;
            strike(i, me, ARM_SLICER, p)->flat = side < 0 ? 1 : 2, blame(i, me, 10, 15), tell(ARMS_CUT, ARM_SLICER, i, p), g.spell[me][SLICER] = 0;
            return;
        }
    }
}
static void rivals(float dt)                             /* death match: whoever has come off best so far is everybody's prey */
{
    int i, best = -1; float least = 1e9f;
    if ((g.half -= dt) > 0) return;
    for (g.half = .5f, i = 0; i < g.racers; i++) if (g.b[i].there && !g.b[i].out && g.b[i].hurt - (g.o[i].self ? 0 : 20) < least) least = g.b[i].hurt - (g.o[i].self ? 0 : 20), best = i;
    for (i = 0; best >= 0 && i < g.racers; i++) if (i != best && g.o[i].self) mind(i, best, 1);
}
static void hexes(int i)
{
    const float *t = g.spell[i]; drive_hex *h = &g.hex[i]; int k; static const drive_hex none = {1, 1, 1, 1, 0, 0, 0, 0, 0};
    for (*h = none, g.hexed[i] = 0, k = 0; k < SPELLS; k++) g.hexed[i] |= t[k] > 0 && k != SLICER && k != REPAIR;
    if (t[OIL] > 0) h->grip = .1f;
    if (t[GROUND] > 0) h->grip *= 2, h->down = 19.62f;
    if (t[BALLS] > 0) h->grip = fminf(h->grip, BALL_GRIP);
    if (t[STEERING] > 0) h->steer = -1;
    if (t[MOTOR] > 0) h->gas = .1f;
    if (t[SHRINK] > 0) h->gas *= .5f;
    if (t[BRAKES] > 0) h->brake = .1f;
    if (t[TURBO] > 0) h->forced = 1;
    if (t[CARRERA] > 0) h->holds = 1;
    if (t[EMP] > 0) h->dead = 1;
    if (g.hunt && i < g.racers && g.o[i].self && !g.b[i].out) {      /* not far ahead of everybody: it waits for its prey */
        float d, near_ = -1e9f; const float v = dot(g.b[i].vel, g.b[i].axis[2]);
        for (k = 0; k < g.racers; k++) if (k != i && !g.b[k].out && g.b[k].there) { d = gap(i, k), near_ = d > 0 ? 1e9f : fmaxf(near_, d); if (d > 0) break; }
        if (near_ < -300 && near_ > -1e8f) h->limit = fmaxf(16.7f, v * (1 - fminf(1, (-near_ - 300) / 700))), g.hexed[i] = 1;
    }
}
void arms_step(const arms_body *b, int n, float time, float lap, float dt)
{
    int i, k;
    g.nhits = g.nnews = 0;
    if (!g.on) return;
    memcpy(g.b, b, (size_t)n * sizeof *b), g.n = n, g.time = time, g.lap = lap;
    if (g.hunt && time > 0) rivals(dt);
    for (i = 0; i < n; i++) {
        g.since[i] += dt;
        if (!g.b[i].there) { memset(g.spell[i], 0, sizeof g.spell[i]), g.since[i] = 1e6f, g.by[i] = -1; continue; }
        if (g.spell[i][REPAIR] > 0 && g.b[i].old) {      /* N.I.C.E. 1's: it mends as it goes, the tyres at its end */
            const int done = g.spell[i][REPAIR] <= dt || g.b[i].hurt <= 0;
            strike(i, -1, ARM_REPAIR, g.b[i].pos)->heal = N1_REPAIR_RATE * dt;
            if (done) strike(i, -1, ARM_REPAIR, g.b[i].pos)->mends = 1, g.spell[i][REPAIR] = 0;
        } else if (g.spell[i][REPAIR] > 0 && g.spell[i][REPAIR] <= dt) strike(i, -1, ARM_REPAIR, g.b[i].pos)->mends = 1;
        for (k = 0; k < SPELLS; k++) g.spell[i][k] = fmaxf(0, g.spell[i][k] - dt);
    }
    if (g.n1) for (i = 0; i < g.racers && i < n; i++) { deflect(i, dt); if (g.o[i].self) behind(i, dt); }
    for (i = 0; i < g.racers && i < n; i++) { if (g.o[i].self) think(i, dt); hands(i, dt); }
    for (i = 0; i < SHOTS; i++) if (g.s[i].kind) fly(&g.s[i], dt);
    for (i = 0; i < n; i++) if (g.b[i].there) patches(i);
    for (i = 0; i < g.racers && i < n; i++) if (g.spell[i][SLICER] > 0) slice(i);
    for (i = 0; i < n; i++) hexes(i);
    if (g.n1) for (i = 0; i < g.racers && i < n; i++) for (g.o[i].struck = 0, k = 0; k < g.nhits; k++) if (g.hit[k].body == i) g.o[i].struck = 1;      /* what weapons, or the deflector itself, do to it is not the barrier's doing */
}
int arms_shots(arms_shot *o, int most)
{
    int i, n = 0;
    for (i = 0; g.on && i < SHOTS && n < most; i++) if (g.s[i].kind) o[n].kind = g.s[i].kind - 1, memcpy(o[n].pos, g.s[i].pos, 12), memcpy(o[n].axis, g.s[i].axis, 36), o[n].left = g.s[i].left, o[n++].age = g.s[i].age;
    return n;
}
void arms_look(int car, arms_view *v)
{
    const owner *o = &g.o[car]; const int a = o->arm, s = spell_of[a];
    memset(v, 0, sizeof *v), v->arm = a, v->count = o->count[a] > 0 ? o->count[a] : 0, v->full = o->full[a], v->deflector = o->deflect, v->wait = g.time < g.from ? (int)ceilf(g.from - g.time) : 0;
    v->busy = s >= SLICER - 2 && g.spell[car][s] > 0, v->aims = aims(a) || a == ARM_GATLING || a == ARM_NAILGUN || a == ARM_GRENADE, v->target = g.n ? target(car, a) : -1, v->chased = chaser(car) >= 0;
    if (v->target >= 0) middle(&g.b[v->target], v->at);
}
