/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - driving, what does not depend on the physics: see drive.h. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wr2drive/box.h"
#include "drive.h"
#include "n1race.h"

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void unit(float *a) { float l = sqrtf(dot(a, a)); int k; if (l > 0) for (k = 0; k < 3; k++) a[k] /= l; }

static const ground *g_ground; static loose *g_loose; static int g_car;
static wr2_track g_track; static int g_new_track = 1; static float g_quiet[DRIVE_CARS], g_calm[DRIVE_CARS], g_clear[DRIVE_CARS][2];
static struct { const drive_physics *drive; float grade, graded /* its strength squared x s, and the s */; int done; wr2_spot spot; wr2_rival rival; wr2_other seen; int self, go, held /* 1 from now on, 2 there */; float held_at[2]; float safe, full, fill, fill_for; struct { float pos[3], forward[3]; } good[4]; int since, resets; float below /* s in a gap of the road */, stuck; int fails, failed_at; float spared, wrecked; water_swim swim; water_splash splash; int touches, washed; float drowned; drive_spell spell; float stood /* s, in the pits */; int pit, pit_aim /* a computer driver's stop in N.I.C.E. 1's pit lane: how far, 1 across the lane, 2 back to the middle */; struct { int on, news, dead; float age /* s since the last word */; drive_state s; } far; } g_all[DRIVE_CARS], *g_me = g_all;

static float g_wet, g_snow, (*g_pool)(float, float, float); static struct { int count, roof; } g_dry[DRIVE_CARS];
static struct { int want /* TYRES_ */, kind, on; } g_tyres[DRIVE_CARS];
void drive_wet(float wet, float snow, float (*pool)(float x, float z, float wet)) { int i; if (wet < 0) for (i = 0; i < DRIVE_CARS; i++) g_tyres[i].on = 0; g_wet = wet, g_snow = snow, g_pool = pool; }
void drive_tune(const setup *s) { g_tyres[g_car].want = s->at[SET_TYRES], g_tyres[g_car].on = 0, g_me->drive->tune(s); }
void drive_worn(const float part[6])
{
    wr2_damage *h = g_me->drive && g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL; int i;
    if (!h || !h->on) return;
    h->motor = part[0], h->brakes = part[2], h->springs = part[3], h->body = part[4], h->gearbox = part[5];
    for (i = 0; i < 4; i++) h->tyre[i] = part[1];
    wr2_damage_sum(h);
}
static void nice_pits(float speed)                       /* the car of g_me is in them */
{
    wr2_damage *h = g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL; int i;
    if (!h || !h->on || h->dead || speed > .3f) { g_me->stood = 0; return; }
    {   float p[6] = {h->motor, 0, h->brakes, h->body, h->springs, h->gearbox}; g_me->stood += 1.f / DRIVE_RATE;
        i = n2pits_mend(p, g_me->stood, 1.f / DRIVE_RATE), h->motor = p[0], h->brakes = p[2], h->body = p[3], h->springs = p[4], h->gearbox = p[5];
        if (i && h->burst) for (h->burst = i = 0; i < 4; i++) if (h->tyre[i] >= 99) h->tyre[i] = 30;
        for (i = 0; i < 4; i++) { float q[6] = {0, h->tyre[i]}; n2pits_mend(q, 0, 1.f / DRIVE_RATE), h->tyre[i] = q[1]; }
    }
    wr2_damage_sum(h);
}
/* ---- N.I.C.E. 1's pit lane (its program: car step 0x41131a, computer drivers 0x4123c5): beside the last five road points before the line, five of ours to each */
static struct { int side, back, laps; } g_pit;
static struct { unsigned char *at; int n; } g_turbo; int drive_n1old;
void drive_n1turbo(const unsigned char *mask, int n)
{
    free(g_turbo.at), memset(&g_turbo, 0, sizeof g_turbo);
    if (mask && n > 8 && n == g_track.n && (g_turbo.at = malloc((size_t)n))) memcpy(g_turbo.at, mask, (size_t)n), g_turbo.n = n;
}
static float n1_ahead(void)                              /* road points of that game to the far end of the lane, from 0 up to a lap */
{
    const float n = g_track.n / 5.f, p = (g_me->spot.at + g_me->spot.part) / 5;
    return fmodf((g_pit.back ? 6 - p : n - p) + 2 * n, n);
}
static int n1_in_lane(void) { if (!g_pit.side || g_me->spot.at < 0) return 0; { const float d = n1_ahead(); return n1_pit_in(d, g_me->spot.offset * g_pit.side); } }
static void n1_mend(float speed)                         /* standing in it */
{
    wr2_damage *h = g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL; int i;
    if (!h || !h->on || h->dead || speed >= N1_PIT_SPEED) return;
    {   float p[9] = {h->motor, h->gearbox, h->springs, h->body, h->brakes, h->tyre[0], h->tyre[1], h->tyre[2], h->tyre[3]}; int burst = h->burst;
        if (!n1_pit_mend(p, &burst, 1.f / DRIVE_RATE)) { if (g_me->stood > 0) printf("pit lane: car %d is mended after %.1f s\n", g_car, g_me->stood), g_me->stood = 0; return; }
        if (g_me->stood <= 0) printf("pit lane: car %d stands, damage %.0f %% (motor %.0f, body %.0f), burst %d\n", g_car, h->total, h->motor, h->body, h->burst);
        g_me->stood += 1.f / DRIVE_RATE, h->motor = p[0], h->gearbox = p[1], h->springs = p[2], h->body = p[3], h->brakes = p[4], h->burst = burst;
        for (i = 0; i < 4; i++) h->tyre[i] = p[5 + i];
    }
    wr2_damage_sum(h);
}
static unsigned g_kit;                                   /* cars with repair sets left */
void drive_n1kit(int has) { g_kit = has ? g_kit | 1u << g_car : g_kit & ~(1u << g_car); }
static void n1_stop(void)                                /* a computer driver: from 50 % damage or a flat tyre on */
{
    wr2_rival *r = &g_me->rival; const wr2_damage *h = g_me->drive->damage ? g_me->drive->damage(-1) : NULL; const float n = g_track.n / 5.f; float d, side; int past;
    r->pit = 0;
    if (!g_pit.side || g_me->spot.at < 0 || !h || !h->on || h->dead) { g_me->pit = 0; return; }
    d = n1_ahead(), side = g_me->spot.offset * g_pit.side, past = d < 1 || d > n - 20;
    if (!g_me->pit) {
        if (g_kit >> g_car & 1 || !(h->total > 50 || h->burst) || (g_pit.laps && g_me->spot.laps >= g_pit.laps - 1) || d >= 15 || past) return;
        r->pit = 1, r->pit_speed = 50 / 3.6f;
        if (d < 8) g_me->pit = 1, printf("pit lane: car %d turns in, damage %.0f %%, burst %d\n", g_car, h->total, h->burst);
    }
    if (g_me->pit == 1) {
        r->pit = 2, r->pit_at = 2880 / 12.f * g_pit.side, r->pit_speed = 30 / 3.6f;
        if (d > 1 && d < 4) { if (side < N1_PIT_SIDE) g_me->pit = 2, g_me->pit_aim = 1; else if (h->total <= 0 && !h->burst) g_me->pit = 2, g_me->pit_aim = 0; else r->pit_speed = 0; }
        else if (past) g_me->pit = 2, g_me->pit_aim = side < N1_PIT_SIDE;
    }
    if (g_me->pit == 2) {                                /* out of it: to the line's side of the road again */
        r->pit = 1, r->pit_speed = 50 / 3.6f;
        if (g_me->pit_aim) r->pit = 2, r->pit_at = 400 / 12.f * g_pit.side;
        if (past) g_me->pit_aim = 2;
        if (g_me->pit_aim == 2) { r->pit = 2, r->pit_at = 0; if (fabsf(g_me->spot.offset) < 900 / 12.f) g_me->pit = 0, r->pit = 0, printf("pit lane: car %d is out again, damage %.0f %%\n", g_car, h->total); }
    }
}
int drive_n1pits(int side, int back)
{
    int i, got = 0;
    g_pit.side = g_track.n > 100 && !drive_n1old ? side : 0, g_pit.back = back;
    if (!g_pit.side) return 0;
    /* the lane is paved in another picture than the road, so the borders that are measured stop before it: opened for those who drive by them */
    for (i = 0; i <= 45; i++) {
        wr2_node *a = &g_track.node[back ? i : g_track.n - i];
        if (side > 0) a->right = (int16_t)(a->right > 2700 ? a->right : 2700); else a->left = (int16_t)(a->left < -2700 ? a->left : -2700);
        if (i >= 3 && i < 28) { float from[3], to[3]; ground_hit h; int k; for (k = 0; k < 3; k++) from[k] = a->pos[k] + a->m[3 * k] * side * 2880 / 12.f, to[k] = from[k]; from[1] += 30, to[1] -= 30; got += ground_ray(g_ground, from, to, &h) != 0; }
    }
    g_track.node[g_track.n].left = g_track.node[0].left, g_track.node[g_track.n].right = g_track.node[0].right;
    return got;
}
void drive_n1laps(int laps) { g_pit.laps = laps; }
void drive_spare(int back)
{
    static wr2_damage kept[DRIVE_CARS]; wr2_damage *h = g_me->drive && g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL, *k = &kept[g_car]; int i;
    if (!h || !h->on) return;
    if (!back) { *k = *h; return; }
    h->motor = k->motor, h->gearbox = k->gearbox, h->springs = k->springs, h->body = k->body, h->brakes = k->brakes, h->burst = k->burst, h->dead = k->dead;
    for (i = 0; i < 4; i++) h->tyre[i] = k->tyre[i];
    wr2_damage_sum(h);
}
int drive_tyres(int car) { return g_tyres[car].on ? g_tyres[car].kind : 0; }
int drive_wants(int car) { return g_tyres[car].want; }
static void tyres(void) { if (g_wet >= 0 && !g_tyres[g_car].on) g_tyres[g_car].on = 1, g_tyres[g_car].kind = g_tyres[g_car].want == TYRES_WEATHER ? tyres_for(g_wet, g_snow) : g_tyres[g_car].want; }
float drive_holds(const float at[3], int hard, int level, float pace)
{
    float f, p;
    const int kind = drive_tyres(g_car);
    if (g_wet < 0) return 1;
    if (g_wet == 0 || (at && g_dry[g_car].roof)) return tyres_hold(kind, hard || !at, 0, 0);
    f = tyres_hold(kind, hard || !at, g_wet, g_snow);
    if (!at) f *= 1 - .08f * g_wet * g_snow;             /* who drives there expects ice */
    if (g_snow > 0 && at && hard && level && g_pool && (p = g_pool(at[0], at[2], 1) * g_wet * g_snow) > 0) f *= 1 - (kind == TYRES_SNOW ? .25f : .40f) * p;        /* ice */
    if (at && hard && level && g_pool && pace > 14 && g_snow < 1 && (p = (1 - g_snow) * g_pool(at[0], at[2], g_wet) * fminf(1, fmaxf(0, g_wet * 2 - .6f))) > 0) f *= 1 - (kind == TYRES_RAIN ? .2f : kind == TYRES_SNOW ? .3f : .45f) * p * fminf(1, (pace - 14) / 18);      /* it swims up */
    return f;
}
static void look_up(void)                                /* ten times a second: is there a roof? */
{
    drive_pose p = {0}; float a[3], b[3]; ground_hit h; int k;
    if (g_wet <= 0) { g_dry[g_car].count = g_dry[g_car].roof = 0; return; }
    if (g_dry[g_car].count++ % 6) return;
    g_me->drive->look(&p);
    for (k = 0; k < 3; k++) a[k] = p.pos[k] + (k == 1) * 22, b[k] = a[k] + (k == 1) * 600;
    g_dry[g_car].roof = ground_ray(g_ground, a, b, &h) && h.kind != GROUND_THING;
}
void drive_who(int car) { g_car = car, g_me = &g_all[car]; if (g_me->drive && g_me->drive->who) g_me->drive->who(car); }
void drive_leave(void) { if (g_me->drive && g_me->drive->leave) g_me->drive->leave(); g_me->drive = NULL; }
int drive_start(const ground *g, const char *game, const char *code, char *why, int nwhy)
{
    drive_leave(), memset(g_me, 0, sizeof *g_me), g_quiet[g_car] = g_calm[g_car] = g_clear[g_car][0] = g_clear[g_car][1] = 0, g_ground = g, memset(&g_dry[g_car], 0, sizeof *g_dry), memset(&g_tyres[g_car], 0, sizeof *g_tyres), g_me->go = 1, g_me->drive = code[0] == '@' ? &drive_wr2 : &drive_nice2;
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
    g_me->held = g_me->held != 0;
    for (k = 0; k < 3; k++) from[k] = to[k] = at[k];
    if (g_track.n && g_me->spot.at >= 0 && g_me->spot.at < g_track.n) {      /* put down far from where it was: its place on the track is looked for anew */
        const float *p = g_track.node[g_me->spot.at].pos, d[3] = {at[0] - p[0], at[1] - p[1], at[2] - p[2]};
        if (dot(d, d) > 1500.f * 1500) g_me->spot.at = -1;
    }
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
/* ---- N.I.C.E. 1's gaps and loops (docs/formats.md, "Tracks of N.I.C.E. 1"), from opennice (game/race.c), for any physics */
static struct { signed char *zone; int *land, n; } g_help;
#define ZONE(i) g_help.zone[((i) % g_help.n + g_help.n) % g_help.n]
#define EDGE 6                                           /* ours: not on the very edge of the landing, where cars slid off backwards */
#define RUN 60                                           /* points, 3.6 m each: so long a run-up before a jump */
int drive_help(const signed char *zone, const int *land, int n)
{
    free(g_help.zone), free(g_help.land), memset(&g_help, 0, sizeof g_help);
    if (!zone || n < 8 || n != g_track.n || !(g_help.zone = malloc((size_t)n)) || !(g_help.land = malloc((size_t)n * sizeof *land))) return 0;
    memcpy(g_help.zone, zone, (size_t)n), memcpy(g_help.land, land, (size_t)n * sizeof *land), g_help.n = n;
    return 1;
}
static int looping(void) { return g_help.n && g_me->spot.at >= 0 && ZONE(g_me->spot.at) == HELP_LOOP; }
static int stands(int at)                                /* the last point up to this one where a car stands and has a run-up */
{
    int k, to = (at % g_help.n + g_help.n) % g_help.n;
    for (k = 0; k < g_help.n && ZONE(to); k++) to--;
    for (k = 1; k < RUN && !ZONE(to + k); k++) ;
    if (k < RUN && ZONE(to + k) == HELP_JUMP) for (k = RUN - k; k > 0 && !ZONE(to - EDGE); k--) to--;
    return (to % g_help.n + g_help.n) % g_help.n;
}
static int past(int at)                                  /* the first from this one on from where a car gets away */
{
    int i, k, j;
    for (i = 0; i < g_help.n; i++, at++) {
        for (k = 0; k < RUN && ZONE(at + k) != HELP_JUMP; k++) ;
        for (j = 0; j < 10 && !ZONE(at - j); j++) ;
        if (j == 10 && k == RUN) return at % g_help.n;
    }
    return stands(at);
}
static void put_at(int at)
{
    float p[3], f[3]; const wr2_rival keep = g_me->rival;
    { const int was = g_me->spot.at, laps = g_me->spot.laps; g_me->spot.at = at, g_me->spot.offset = 0, g_me->spot.laps = laps + (was > g_help.n * 3 / 4 && at < g_help.n / 4 ? 1 : was < g_help.n / 4 && at > g_help.n * 3 / 4 ? -1 : 0); }      /* the search does not find its way out of a loop */
    wr2_track_put(&g_track, g_track.node[at].along, 1e9f, p, f), drive_place(p, f), g_me->safe = SAFE, g_me->rival = keep, g_me->rival.reset = 0;
}
void drive_repair(void);
static void again(int at)                                /* a car that needs help at this point: before what stopped it, the third time behind it */
{
    const int far = (at - g_me->failed_at + g_help.n) % g_help.n;
    if (g_me->fails && (far < 80 || far > g_help.n - 80)) g_me->fails++; else g_me->fails = 1, g_me->failed_at = at;
    { const wr2_damage *h = g_me->drive->damage ? g_me->drive->damage(-1) : NULL; if (h && h->dead) drive_repair(); }      /* a fall there is not the end, as in that game */
    put_at(g_me->fails > 2 ? past(at + 8) : stands(at));
}
/* Ours: over a long jump the points of the track hang in the air. Whoever has fallen short of it is put down behind it, not in the gap */
static int in_the_air(int at)
{
    const wr2_node *a = &g_track.node[at % g_track.n]; float from[3], to[3]; ground_hit h;
    memcpy(from, a->pos, 12), memcpy(to, a->pos, 12), from[1] += 15, to[1] -= 60;
    return !ground_ray(g_ground, from, to, &h);
}
static int fell_short(void)
{
    loose_car b; int k; const wr2_spot *s = &g_me->spot; float d = 0;
    if (!g_track.n || g_help.n || s->at < 0) return 0;
    for (g_me->drive->body(&b), k = 0; k < 3; k++) d += (b.pos[k] - s->pos[k]) * s->m[1][k];
    return d < -60 && fabsf(s->offset) < 600;
}
static int solid_from(int at) { int i; for (i = 0; i < g_track.n; i++) if (!in_the_air(at + i) && !in_the_air(at + i + 1) && !in_the_air(at + i + 2)) return (at + i + 2) % g_track.n; return at; }
static int gap_at(int at) { return in_the_air(at) || in_the_air(at + 1) || in_the_air(at + g_track.n - 1); }
static int gap_near(int at) { int i; for (i = -40; i <= 0; i++) if (in_the_air((at + i + g_track.n) % g_track.n)) return 1; return 0; }       /* fell into it, and may have got on below the road behind it */
/* Ours: whoever fails at the same place for the second time is put down 20 m further, then 40 .. and not there again for ever */
static int further(int at)
{
    const wr2_track *t = &g_track; float far = t->node[at].along - (g_me->failed_at < t->n ? t->node[g_me->failed_at].along : 0); int i;
    far = fabsf(far - t->length * floorf(far / t->length + .5f));
    if (g_me->fails && far < 200.f * (g_me->fails + 1)) g_me->fails++; else { g_me->fails = 1, g_me->failed_at = at; return at; }
    for (far = 0, i = 0; i < t->n && far < 200.f * (g_me->fails - 1); i++) { const int b = (at + 1) % t->n; const float d = t->node[b].along - t->node[at].along; far += d < 0 ? d + t->length : d, at = b; }
    return at;
}
static int behind_gap(void)
{
    float p[3], f[3]; const wr2_rival keep = g_me->rival; int to;
    if (!g_track.n || g_help.n || g_me->spot.at < 0 || !(gap_at(g_me->spot.at) || (fell_short() && gap_near(g_me->spot.at)))) return 0;
    to = solid_from(g_me->spot.at), wr2_track_put(&g_track, g_track.node[to].along, 1e9f, p, f), drive_place(p, f), g_me->safe = SAFE, g_me->rival = keep, g_me->rival.reset = 0;
    return 1;
}
void drive_back(void) { if (g_help.n && g_me->spot.at >= 0) { again(g_me->spot.at); return; } if (behind_gap()) return; { float p[3], f[3]; memcpy(p, g_me->good[3].pos, 12), memcpy(f, g_me->good[3].forward, 12), drive_place(p, f), g_me->safe = SAFE; } }
void drive_look(drive_pose *p) { memset(p, 0, sizeof *p), g_me->drive->look(p), p->resets = g_me->resets, p->safe = g_me->safe, p->loop = looping(); }

/* ---- the race */
static void find(void)                                   /* where on the track, and what the others see of it */
{
    loose_car b = {0};
    if (!g_track.n) return;
    g_me->drive->body(&b), wr2_track_find(&g_track, b.pos, &g_me->spot);
    g_me->seen.spot = &g_me->spot, g_me->seen.speed = dot(b.vel, g_me->spot.m[2]), g_me->seen.half[0] = (b.hi[0] - b.lo[0]) / 2, g_me->seen.half[1] = (b.hi[2] - b.lo[2]) / 2, g_me->seen.ghost = g_me->safe > 0;
}
/* Ours: three parked buses in Egypt stand up to 0.9 m in the way of a car on the ideal line. So the line, and the border for overtaking, go around whatever is too heavy to be pushed aside */
#define HEAVY 300.f                                      /* kg */
#define LINE_ROOM 24.f                                   /* dm from the thing to the middle of the car */
#define LINE_EASE 900.f                                  /* dm: over so much it moves aside and back */
#define LINE_NEAR 15.f                                  /* dm from a border to the middle of the car, off the road */
#define LINE_BUSH 250.f                                  /* dm: there it moves aside over so much */
#define LINE_SHUT 300.f                                  /* dm before and after it nobody overtakes on that side */
/* the line stays below edge (above it if low) from first to last, dm from the point base; it goes there and back over so much */
static void aside(float *limit, int low, float base, float first, float last, float edge, float ease)
{
    const wr2_track *t = &g_track; int i;
    for (i = 0; i < t->n; i++) {
        float along = t->node[i].along - base, off, w; const float line = t->node[i].ideal;
        along -= t->length * floorf(along / t->length + .5f), off = fmaxf(0, fmaxf(first - along, along - last));
        if (off >= ease || (low ? edge <= line : edge >= line)) continue;
        w = 1 - off / ease, w = w * w * (3 - 2 * w), w = line + (edge - line) * w;
        limit[i] = low ? fmaxf(limit[i], w) : fminf(limit[i], w);
    }
}
static void around_things(void)
{
    static float c[64][3]; wr2_track *t = &g_track; float *right, *left; int from = 0, i, k, n, lined = 0;
    if (g_help.n || !(right = malloc((size_t)t->n * 2 * sizeof *right))) return;
    for (left = right + t->n, i = 0; i < t->n; i++) right[i] = 1e9f, left[i] = -1e9f, lined |= fabsf(t->node[i].ideal) > .5f;
    if (!lined) for (i = 0; i < t->n; i++) {             /* off the road there is none in the file: the middle, trees and rocks in it; but the borders say where those are */
        const float lo = t->node[i].left * .1f, hi = t->node[i].right * .1f, room = fminf(LINE_NEAR, (hi - lo) / 2);
        if (hi - room < 0) aside(right, 0, t->node[i].along, -30, 30, hi - room, LINE_BUSH);
        if (lo + room > 0) aside(left, 1, t->node[i].along, -30, 30, lo + room, LINE_BUSH);
    }
    while (g_loose && (n = loose_heavy(g_loose, &from, HEAVY, c, 64))) {
        wr2_spot s; float lo = 1e9f, hi = -1e9f, first = 1e9f, last = -1e9f, base, best = 1e18f; int at = -1;
        for (i = 0; i < t->n; i++) { float d[3], q; for (k = 0; k < 3; k++) d[k] = c[0][k] - t->node[i].pos[k]; if ((q = dot(d, d)) < best) best = q, at = i; }
        if (best > 400.f * 400) continue;
        for (base = t->node[at].along, i = 0; i < n; i++) {
            float d[3], along;
            memset(&s, 0, sizeof s), s.at = at, wr2_track_find(t, c[i], &s);
            for (k = 0; k < 3; k++) d[k] = c[i][k] - s.pos[k];
            if (fabsf(dot(d, s.m[1])) > 60) break;       /* on a bridge, or below one */
            along = s.along - base, along -= t->length * floorf(along / t->length + .5f);
            lo = fminf(lo, s.offset), hi = fmaxf(hi, s.offset), first = fminf(first, along), last = fmaxf(last, along);
        }
        if (i < n || lo * hi <= 0) continue;             /* right across the middle: no way to tell on which side */
        aside(lo > 0 ? right : left, lo <= 0, base, first - 60, last + 60, lo > 0 ? lo - LINE_ROOM : hi + LINE_ROOM, LINE_EASE);
        for (i = 0; i < t->n; i++) {
            float along = t->node[i].along - base;
            along -= t->length * floorf(along / t->length + .5f);
            if (along < first - 60 - LINE_SHUT || along > last + 60 + LINE_SHUT) continue;
            if (lo > 0) t->node[i].right = (int16_t)fminf(t->node[i].right, fmaxf(0, (lo - 16) * 10)); else t->node[i].left = (int16_t)fmaxf(t->node[i].left, fminf(0, (hi + 16) * 10));
        }
    }
    for (i = 0; i < t->n; i++) {
        float to = left[i] > right[i] ? (left[i] + right[i]) / 2 : fminf(right[i], fmaxf(left[i], t->node[i].ideal));
        right[i] = to - t->node[i].ideal, t->node[i].ideal = to;
    }
    for (i = 0; i < t->n; i++) {                         /* so it bends otherwise than the file says */
        const int b = (i + t->n - 1) % t->n, a = (i + 1) % t->n; float h0 = t->node[i].along - t->node[b].along, h1 = t->node[a].along - t->node[i].along, k;
        if (!right[b] && !right[i] && !right[a]) continue;
        h0 += h0 < 0 ? t->length : 0, h1 += h1 < 0 ? t->length : 0;
        if (h0 < 1 || h1 < 1) continue;
        k = (t->radius[i] ? 1 / t->radius[i] : 0) + 20 * ((right[a] - right[i]) / h1 - (right[i] - right[b]) / h0) / (h0 + h1), t->radius[i] = fabsf(k) > 1e-4f ? 1 / k : 0;
    }
    t->radius[t->n] = t->radius[0];
    t->node[t->n].ideal = t->node[0].ideal, t->node[t->n].left = t->node[0].left, t->node[t->n].right = t->node[0].right;
    free(right);
}
void drive_line(wr2_node *node, int n) { int i; if (g_track.n && n == g_track.n + 1) for (i = 0; i < n; i++) node[i].ideal = g_track.node[i].ideal; }
int drive_track(const wr2_node *node, int n)
{
    int i, was = g_car;
    wr2_track_free(&g_track), g_new_track = 1, drive_help(NULL, NULL, 0), memset(&g_pit, 0, sizeof g_pit), g_kit = 0, free(g_turbo.at), memset(&g_turbo, 0, sizeof g_turbo);
    for (i = 0; i < DRIVE_CARS; i++) g_all[i].spot.at = -1, g_all[i].spot.laps = 0;
    if (!node) return 1;
    if (!wr2_track_make(&g_track, node, n)) return 0;
    around_things();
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
    g_me->done = 0;
    if (!g_me->drive || !g_me->drive->think) return;
    g_me->self = strength > 0, wr2_rival_start(&g_me->rival, strength, favoured), g_me->grade = 10 * g_me->rival.base * g_me->rival.base, g_me->graded = 10, g_me->rival.dice = 77 + 1000u * (unsigned)g_car, g_me->drive->favour(g_me->self && favoured ? 1.2f : 1);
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
static void bottle(const wr2_zone *z, float *tank)
{
    if (z->kind == 8) { if (g_me->full > 0) g_me->fill = fmaxf(0, z->value[0] / 100 - *tank), g_me->fill_for = 2; }
    else if (*tank < g_me->full) *tank = fminf(g_me->full, *tank + .2f / DRIVE_RATE);
}
static void zones(void)
{
    drive_spell s = {1, 0, 0, 1}; loose_car b = {0}; float *tank; int i;
    g_me->washed = 0, g_me->spell = s;
    if (g_nzones || g_pit.side) g_me->drive->body(&b);
    if (g_wet >= 0 && g_tyres[g_car].want == TYRES_WEATHER) for (i = 0; i < g_nzones; i++) if (g_zone[i].kind == 7 && wr2_in_zone(&g_zone[i], b.from)) g_tyres[g_car].kind = tyres_for(g_wet, g_snow);      /* the pits put on what the road asks for now, also for cars of N.I.C.E. 2 */
    if (!g_me->drive->spell) {
        for (i = 0; i < g_nzones && !(g_zone[i].kind == 7 && wr2_in_zone(&g_zone[i], b.from)); i++) ;
        if (i < g_nzones) nice_pits(sqrtf(dot(b.vel, b.vel))); else if (n1_in_lane()) n1_mend(sqrtf(dot(b.vel, b.vel))); else g_me->stood = 0;
        for (tank = g_me->drive->nitro ? g_me->drive->nitro() : NULL, i = 0; tank && i < g_nzones; i++) if ((g_zone[i].kind == 8 || g_zone[i].kind == 15) && wr2_in_zone(&g_zone[i], b.from)) bottle(&g_zone[i], tank);
        return;
    }
    s.mends = n1_in_lane();                              /* World Racing 2's cars are mended there by their own rule */
    for (tank = g_me->drive->nitro(), i = 0; i < g_nzones; i++) if (wr2_in_zone(&g_zone[i], b.from)) switch (g_zone[i].kind) {
        case 2: s.doubled = 1; break;
        case 3: s.doubled = 0; break;                    /* over a long jump */
        case 4: s.gravity = g_zone[i].value[0]; break;
        case 7: s.mends = 1; break;                      /* the pits */
        case 8: case 15: bottle(&g_zone[i], tank); break;
        case 10: if (g_me->safe <= 0) s.banked = 1; break;
        case 14: g_me->washed = 1; break;
    }
    g_me->drive->spell(&s), g_me->spell = s;
}
void drive_go(int go) { g_me->go = go; }
void drive_hold(int on) { if (on != (g_me->held != 0)) g_me->held = on; }
/* held: it may sink into its springs, no more */
static void hold(void)
{
    static const float none[3]; loose_car b = {0}; float move[3] = {0}, vel[3] = {0}, spin[3] = {0};
    if (!g_me->held) return;
    g_me->drive->body(&b);
    if (g_me->held == 1) g_me->held = 2, g_me->held_at[0] = b.pos[0], g_me->held_at[1] = b.pos[2];
    move[0] = g_me->held_at[0] - b.pos[0], move[2] = g_me->held_at[1] - b.pos[2], vel[0] = -b.vel[0], vel[2] = -b.vel[2], spin[1] = -b.spin[1];
    g_me->drive->push(move, vel, spin, b.pos, none);
}
int drive_where(int car, drive_spot *s)
{
    if (!g_track.n || car < 0 || car >= DRIVE_CARS || !g_all[car].drive) return 0;
    memcpy(s->ahead, g_all[car].spot.m[2], 12), s->laps = g_all[car].spot.laps, s->along = g_all[car].spot.along / 10, s->offset = g_all[car].spot.offset / 10, s->lap = g_track.length / 10, s->strength = g_all[car].self ? g_all[car].rival.strength : 0;
    return 1;
}
float drive_beyond(int car)
{
    const wr2_node *a;
    if (!g_track.n || car < 0 || car >= DRIVE_CARS || !g_all[car].drive || g_all[car].spot.at < 0 || g_all[car].spot.at >= g_track.n) return -1;
    a = &g_track.node[g_all[car].spot.at];
    return fmaxf(g_all[car].spot.offset - a->right * .1f, a->left * .1f - g_all[car].spot.offset) / 10;
}
float drive_due(float from, float to, float most)
{
    float t = 0, d, at; int i, k;
    if (!g_track.n || !(most > .1f)) return 0;
    for (from *= 10, to *= 10, i = 0; i < g_track.n && g_track.node[i + 1].along <= from && i + 1 < g_track.n; i++) { }
    for (d = to - from, d += d < 0 ? g_track.length : 0, at = from, k = 0; k < g_track.n && d > 0; k++, i = (i + 1) % g_track.n) {
        const float end = i + 1 < g_track.n ? g_track.node[i + 1].along : g_track.length, piece = fminf(d, fmaxf(end - at, 0)), r = fabsf(g_track.radius[i]), v = r > 0 ? sqrtf(r * 9.81f) : most;
        t += piece / 10 / fminf(most, fmaxf(v, 1)), d -= piece, at = i + 1 < g_track.n ? end : 0;
    }
    return t;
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
static int g_band, g_band_laps; void drive_band(int how, int laps) { g_band = how, g_band_laps = laps; }
void drive_done(int car) { if (car >= 0 && car < DRIVE_CARS) g_all[car].done = 1; }
float drive_level(void)
{
    float s = 0, t = 0; int i;
    for (i = 1; i < DRIVE_CARS; i++) if (g_all[i].drive && g_all[i].self) s += g_all[i].grade, t += g_all[i].graded;
    return t > 0 ? sqrtf(s / t) : 0;
}
/* what the rubber band pulls at: not what was set, but half way between how strong they are now and how strong they were all the time (0x4efd2a) */
static float level(void)
{
    float s = 0, t = 0, now = 0; int i, n = 0;
    for (i = 1; i < DRIVE_CARS; i++) if (g_all[i].drive && g_all[i].self && !g_all[i].done) n++, now += g_all[i].rival.strength * g_all[i].rival.strength, s += g_all[i].grade, t += g_all[i].graded;
    return n && t > 0 ? .5f * (fminf(1, sqrtf(now / n)) + fminf(1, sqrtf(s / t))) : g_me->rival.base;
}
static float driven(int i) { return g_all[i].spot.laps * g_track.length + g_all[i].spot.along; }        /* dm since the line, in the whole race */
/* N.I.C.E. 2's rule: only while the player is the very last. More than 600 m behind the next one, nobody plans more than 200 km/h, from 1500 m on 40 */
static float waits(void)
{
    float gap = 1e9f, d; int i, n = 0;
    if (!g_all[0].drive || !g_all[0].seen.spot) return 0;
    for (i = 1; i < DRIVE_CARS; i++) if (g_all[i].drive && g_all[i].seen.spot) { n++, d = (driven(i) - driven(0)) / 10; if (d < 0) return 0; gap = fminf(gap, d); }
    return n && gap > 600 ? (200 - 160 * fminf(1, (gap - 600) / 900)) / 3.6f : 0;
}
static void think(void)
{
    wr2_other o[DRIVE_CARS + STRANGERS]; int i, n = 0, me = 0, between = 0; float gap;
    if (g_all[0].drive && g_all[0].seen.spot && g_car && (g_band == 3 ? !g_me->done && !g_all[0].done : g_me->rival.favoured || g_band == 1)) {
        const float own = driven(0), end = g_band_laps * g_track.length;
        for (gap = driven(g_car) - own, i = 1; i < DRIVE_CARS; i++) if (g_all[i].drive && i != g_car) { const float q = driven(i) - own; between += q * gap > 0 && fabsf(q) < fabsf(gap); }
        if (g_band == 3) g_me->rival.base = level();
        wr2_rival_band(&g_me->rival, gap / 10, between, g_band_laps && end - own <= 5000, 1.f / DRIVE_RATE);
        if (g_band == 3 && g_me->go) g_me->grade += g_me->rival.strength * g_me->rival.strength / DRIVE_RATE, g_me->graded += 1.f / DRIVE_RATE;
    }
    g_me->rival.wait = g_car && g_band == 2 ? waits() : 0;
    for (i = 0; i < DRIVE_CARS; i++) if (g_all[i].drive && g_all[i].seen.spot) { if (i == g_car) me = n; o[n++] = g_all[i].seen; }
    n += strangers(o + n);
    n1_stop();
    g_me->rival.turbine = g_turbo.n && g_me->spot.at >= 0 && g_me->spot.at < g_turbo.n && g_turbo.at[g_me->spot.at];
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
const drive_hex *drive_hexed;
/* N.I.C.E. 2's rule for a blow of f at r from the middle: a fifth of what is not towards the middle is lost, that turns the car. Its body, gearbox or engine at 100 % = a wreck */
void drive_struck(const float at[3], const float dv[3], float keeps, float spin, float hurt, int flat, int mends)
{
    static const float none[3]; loose_car c = {0}; float v[3], w[3], r[3], hard[3], l, all = 0; int k; wr2_damage *h;
    if (!g_me->drive || g_me->safe > 0) return;
    for (g_me->drive->body(&c), k = 0; k < 3; k++) r[k] = .1f * (at[k] - c.pos[k]);
    for (l = .8f * dot(r, c.axis[1]), k = 0; k < 3; k++) r[k] -= l * c.axis[1][k];
    for (l = dot(r, dv) / fmaxf(dot(r, r), .01f), k = 0; k < 3; k++) w[k] = dv[k] - r[k] * l;
    for (k = 0; k < 3; k++) v[k] = dv[k] - .2f * w[k] + (keeps - 1) * c.vel[k], hard[k] = dv[k] * (g_me->drive == &drive_wr2 ? 1.5f : 2.5f), all += dv[k] * dv[k];
    {   float t[3]; const float q = 1 / fmaxf(sqrtf(dot(r, r)), .3f);
        for (k = 0; k < 3; k++) t[k] = (r[(k + 1) % 3] * w[(k + 2) % 3] - r[(k + 2) % 3] * w[(k + 1) % 3]) * q * q * .5f + spin * c.axis[1][k];
        for (l = sqrtf(dot(t, t)), k = 0; k < 3; k++) w[k] = l > 4 ? t[k] * 4 / l : t[k];
    }
    g_me->drive->push(none, v, w, at, all > 1 ? hard : none);
    h = g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL;
    if (!h || !h->on) return;
    if (mends) for (h->burst = k = 0; k < 4; k++) h->tyre[k] = h->tyre[k] >= 99 ? 0 : h->tyre[k];
    for (k = 0; k < 4; k++) if (flat >> (k & 1) & 1) h->burst |= 1 << k, h->tyre[k] = 100;
    h->body += hurt, h->motor += hurt * .6f, wr2_damage_sum(h);
    if (h->body >= 100) h->dead = 1;
}
void drive_heal(float x)
{
    wr2_damage *h = g_me->drive && g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL; int i;
    if (!h || !h->on || h->dead) return;
    h->motor = fmaxf(0, h->motor - x), h->gearbox = fmaxf(0, h->gearbox - x), h->springs = fmaxf(0, h->springs - x), h->body = fmaxf(0, h->body - x), h->brakes = fmaxf(0, h->brakes - x);
    for (i = 0; i < 4; i++) if (h->tyre[i] < 99) h->tyre[i] = fmaxf(0, h->tyre[i] - x);       /* a flat one only at the end */
    wr2_damage_sum(h);
}
static void hexed(void)                                  /* after the step: what no pedal does */
{
    static const float none[3]; const drive_hex *h = drive_hexed; loose_car c = {0}; float dv[3] = {0}, l; drive_pose p; int k;
    if (!h || !(h->down > 0 || h->holds || h->dead)) return;
    memset(&p, 0, sizeof p), g_me->drive->body(&c), g_me->drive->look(&p);
    if (!p.touching) return;
    for (k = 0; k < 3; k++) dv[k] -= h->down / DRIVE_RATE * c.axis[1][k];
    if (h->holds) {                                      /* what goes aside goes ahead */
        const float a = dot(c.vel, c.axis[0]), f = dot(c.vel, c.axis[2]), b = a * fminf(1, 12.f / DRIVE_RATE), g = sqrtf(fmaxf(0, f * f + a * a - (a - b) * (a - b)));
        for (k = 0; k < 3; k++) dv[k] += -b * c.axis[0][k] + (f < 0 ? -g - f : g - f) * c.axis[2][k];
    }
    if (h->dead && (l = sqrtf(dot(c.vel, c.vel))) > .1f) for (k = 0; k < 3; k++) dv[k] -= c.vel[k] / l * fminf(l, 12.f / DRIVE_RATE);         /* there it stands at once; ours: 12 m/s2 */
    g_me->drive->push(none, dv, none, c.pos, none);
}
static void lively(int seen, const loose_car *was)       /* a part of what the blow took away comes back, where it was hit: so it turns, too */
{
    static const float none[3]; const wr2_damage *h = g_me->drive->damage(-1); loose_car c = {0}; float dv[3], sum[3] = {0}, spin[3] = {0}, real = 0; int i, k; const int flat = g_me->drive == &drive_nice2;          /* its own physics turns it already: more, and it stands on its tail */
    if (h->blows == seen || g_me->safe > 0) return;
    for (g_me->drive->body(&c), k = 0; k < 3; k++) real += (c.vel[k] - was->vel[k]) * (c.vel[k] - was->vel[k]);
    for (real = sqrtf(real), i = seen > h->blows - WR2_BLOWS ? seen : h->blows - WR2_BLOWS; i < h->blows; i++) {
        const wr2_blow *b = &h->blow[i % WR2_BLOWS]; const float back = fminf(6, .3f * fminf(b->hard / 10, real) / (h->blows - seen)); float r[3], w[3], a;
        for (k = 0; k < 3; k++) dv[k] = back * (c.axis[0][k] * b->dir[0] + c.axis[1][k] * b->dir[1] + c.axis[2][k] * b->dir[2]) + (k == 1 && !flat) * back * .3f, r[k] = .1f * (c.axis[0][k] * b->at[0] + c.axis[1][k] * b->at[1] + c.axis[2][k] * b->at[2]), sum[k] += dv[k];
        w[0] = r[1] * dv[2] - r[2] * dv[1], w[1] = r[2] * dv[0] - r[0] * dv[2], w[2] = r[0] * dv[1] - r[1] * dv[0];
        for (k = 0; k < 3; k++) if (!flat || k == 1) { a = (w[0] * c.axis[k][0] + w[1] * c.axis[k][1] + w[2] * c.axis[k][2]) * c.mass / fmaxf(c.inertia[k], 1) * .7f, a = fmaxf(-3, fminf(3, a)); spin[0] += a * c.axis[k][0], spin[1] += a * c.axis[k][1], spin[2] += a * c.axis[k][2]; }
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
        w[i].hard = q ? q->marks & 1 : 1, w[i].soft = q && q->marks & 2, w[i].stones = q && q->sounds == 2, w[i].dust = q ? q->dust : 0, w[i].dirty = w[i].soft && q->sounds ? q->sounds == 1 /* grass */ ? .6f : 1 : 0;
        for (k = 0; k < 3; k++) w[i].colour[k] = w[i].tex >= 0 && w[i].tex < 256 ? c->mean[w[i].tex][k] / 255.f : .5f;
        if (c->game == 2 && w[i].touches && !w[i].dirty) {      /* of the older games: Egypt's roads are of sand, and Hawaii's beach has no line of its own among the surfaces, so it counts as a road */
            if (w[i].soft && w[i].colour[0] > .6f && w[i].colour[0] - w[i].colour[2] > .15f) w[i].dirty = .25f;
            if (w[i].tex >= 0 && w[i].tex < c->ntex && !strcmp(c->tex[w[i].tex], "RASSE_UB") && strstr(c->name, "awaii")) w[i].dirty = 1;
        }
        w[i].snow = c->game == 2 && w[i].touches && w[i].colour[0] > .65f && w[i].colour[1] > .65f && w[i].colour[2] > w[i].colour[0];      /* of the older games' grounds only snow and ice are like that */
    }
    return n;
}
static drive_bang g_bang[32]; static int g_nbangs, g_looked; static drive_blow g_blow[32]; static int g_nblows;
int drive_blows(drive_blow *b, int most) { const int n = g_nblows < most ? g_nblows : most; memcpy(b, g_blow, (size_t)n * sizeof *b), g_nblows = 0; return n; }
float drive_calm(int car) { return g_calm[car]; }
float drive_clear(int car, int what) { return g_clear[car][what == BANG_CAR]; }
void drive_banged(int what, int kind, const float at[3], float hard)
{
    drive_bang *b = &g_bang[g_nbangs];
    if (what < BANG_KICK && g_nblows < 32) g_blow[g_nblows].what = what, g_blow[g_nblows].car = g_car, g_blow[g_nblows].other = what == BANG_CAR ? kind - 1 : -1, g_blow[g_nblows++].hard = hard;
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
    loose_car a = {0}, b; float d[3][3], at[3], hard, all[3]; int k;
    if (!drive_others || g_me->drive == &drive_wr2 || g_me->safe > 0) return;
    g_me->drive->body(&a), b = a;
    if (!drive_others->bump(&b, at, &hard)) return;
    for (k = 0; k < 3; k++) d[0][k] = b.pos[k] - a.pos[k], d[1][k] = b.vel[k] - a.vel[k], d[2][k] = b.spin[k] - a.spin[k];
    {   /* the middle of what it hit is not known: where its box is struck by a blow from there */
        float l = 0, t = 1e9f, x[3]; int i;
        for (i = 0; i < 3; i++) for (x[i] = 0, k = 0; k < 3; k++) x[i] -= a.axis[i][k] * d[1][k];
        for (l = sqrtf(x[0] * x[0] + x[2] * x[2]), i = 0; i < 3 && l > 1e-3f; i += 2) if (fabsf(x[i]) > 1e-3f * l) t = fminf(t, (x[i] > 0 ? a.hi[i] : -a.lo[i]) * l / fabsf(x[i]));
        if (l > 1e-3f) for (k = 0; k < 3; k++) for (at[k] = b.pos[k] + a.axis[1][k] * 4, i = 0; i < 3; i += 2) at[k] += a.axis[i][k] * x[i] / l * fminf(t, 30);
    }
    for (k = 0; k < 3; k++) all[k] = d[1][k] * 2.5f;         /* in N.I.C.E. 2 the whole change counts, and push takes .4 of it */
    g_me->drive->push(d[0], d[1], d[2], at, all), drive_banged(BANG_CAR, 0, at, hard);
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
            for (b = was[n], wr2_box_to(&b, &c[n]), k = 0; k < 3; k++) move[k] = b.pos[k] - was[n].pos[k], vel[k] = b.vel[k] - was[n].vel[k], spin[k] = b.spin[k] - was[n].spin[k], blow[k] = g_all[n ? i : me].drive == &drive_nice2 ? vel[k] * 2.5f : vel[k] / 4;
            drive_who(n ? i : me), g_me->drive->push(move, vel, spin, at, hard > 1 ? blow : none);
        }
        drive_who(me), drive_banged(BANG_CAR, i + 1, at, hard);
    }
    drive_who(me);
}
/* In a loop gravity acts along the car's way only (2560 units/s2 of N.I.C.E. 1, whose road is twice as big here as its physics has it), and the road keeps the car
 * whatever way up it is; upside down below 80 km/h it lets go. Over a gap a car faster than 54 km/h is carried so far that it lands just behind it. */
#define LOOP_G    4.69f
#define LOOP_FALL 22.2f
int drive_rides; float drive_road_up[3];
int drive_spared(void) { return g_help.n && g_me->spared > 0; }
static void ride(const drive_input *in)
{
    static const float none[3]; const wr2_node *a; loose_car b = {0}; drive_pose p; float d[3], dv[3] = {0}, turn[3] = {0}, g, air, away = 0, high = 0, v, ahead, mg; int at = g_me->spot.at, k, on = 0, zone, before = 0;
    drive_rides = 0;
    if (!g_help.n || at < 0 || at >= g_help.n) return;
    memset(&p, 0, sizeof p), g_me->drive->body(&b), g_me->drive->look(&p), a = &g_track.node[at], zone = g_help.zone[at], v = sqrtf(dot(b.vel, b.vel)), ahead = dot(b.vel, b.axis[2]);
    for (k = 0; k < 4; k++) on += p.touching >> k & 1;
    for (k = 0; k < 3; k++) d[k] = b.pos[k] - a->pos[k], away += d[k] * d[k], high += d[k] * a->m[3 * k + 1];
    if (zone == HELP_LOOP || zone == HELP_JUMP) g_me->spared = 6; else if (g_me->spared > 0) g_me->spared -= 1.f / DRIVE_RATE;
    {   const wr2_damage *h = g_me->drive->damage ? g_me->drive->damage(-1) : NULL;
        if (!h || !h->dead || g_me->spared <= 0) g_me->wrecked = 0; else if (g_me->spared = 6, (g_me->wrecked += 1.f / DRIVE_RATE) > 2) { again(at); return; }
    }
    /* what the physics itself pulls it down with */
    mg = g_me->spell.gravity > 0 ? g_me->spell.gravity : 1;
    if (g_me->drive == &drive_wr2) air = 9.81f * mg * (g_me->spell.gravity > 0 && !g_me->spell.doubled ? 1 : 1 + fmaxf(0, fminf(1, (b.vel[1] + 14) * .25f))), g = on ? 9.81f * mg : air;
    else air = 9.81f * 1.8f, g = (9.81f * on + air * (4 - on)) / 4;
    if (zone == HELP_LOOP) {
        float push = 0, U[3], R[3], F[3], from[3], to[3], x = dot(b.axis[1], g_me->spot.m[1]); ground_hit h;
        /* the road leans up to 38 degrees against the axes of its points: what counts is the road under the car */
        for (k = 0; k < 3; k++) U[k] = g_me->spot.m[1][k], F[k] = g_me->spot.m[2][k], from[k] = b.pos[k] + b.axis[1][k] * 15, to[k] = b.pos[k] - b.axis[1][k] * 60;
        if (x > .3f && ground_ray(g_ground, from, to, &h) && h.object < 0 && fabsf(x = dot(h.normal, g_me->spot.m[1])) > .6f) for (high = h.t * 75 - 15, k = 0; k < 3; k++) U[k] = x > 0 ? h.normal[k] : -h.normal[k];
        for (x = dot(F, U), k = 0; k < 3; k++) F[k] -= U[k] * x;
        for (unit(F), k = 0; k < 3; k++) R[k] = U[(k + 1) % 3] * F[(k + 2) % 3] - U[(k + 2) % 3] * F[(k + 1) % 3];
        if (away > 200 * 200) { for (k = 0; k < g_help.n && ZONE(at) == HELP_LOOP; k++) at--; again(((at - 80) % g_help.n + g_help.n) % g_help.n); return; }
        if (on && g_me->self && ahead < LOOP_FALL * 1.3f) push = LOOP_FALL * 1.3f - ahead;
        else if (!g_me->self && in && in->pedal > .3f && fabsf(high) < 30 && ahead >= 0 && ahead < LOOP_FALL * 1.5f) push = fminf(40.f / DRIVE_RATE, LOOP_FALL * 1.5f - ahead);
        if ((b.axis[1][1] >= 0 || v + push >= LOOP_FALL) && (on || fabsf(high) <= 30)) for (k = 0; k < 3; k++) dv[k] = ((k == 1 ? g : 0) - LOOP_G * b.axis[2][1] * b.axis[2][k] - g * b.axis[1][k]) / DRIVE_RATE;
        for (k = 0; k < 3; k++) dv[k] += push * b.axis[2][k];
        /* the loop is made of a few flat pieces, at whose edges a car would be thrown off: it turns with the smooth road and is held down to it */
        if (dot(dv, dv) > 0 && fabsf(high) < 60) {
            const wr2_node *q = &g_track.node[at + 1]; const float way = fmaxf(10, q->along - a->along) / 10, along = dot(b.vel, F), off = high - 3, lift = dot(b.vel, U); float w[3], t[3], f[3];
            if (dot(b.axis[1], U) > .5f) drive_rides = 1, memcpy(drive_road_up, U, 12);
            for (k = 0; k < 3; k++) f[k] = (q->m[3 * k + 2] - a->m[3 * k + 2]) / way * along;
            for (k = 0; k < 3; k++) { const int y = (k + 1) % 3, z = (k + 2) % 3; t[k] = F[y] * f[z] - F[z] * f[y], w[k] = b.axis[1][y] * U[z] - b.axis[1][z] * U[y]; }
            for (k = 0; k < 3; k++) f[k] = b.spin[k] - t[k];
            for (away = dot(f, U), k = 0; k < 3; k++) turn[k] = (90 * w[k] - 16 * (f[k] - away * U[k])) / DRIVE_RATE;
            {   /* nor over the side: a computer driver stays near the middle, the player is only stopped before the edge */
                const float aside = dot(d, R), edge = g_me->self ? 30.f : 75.f, out = aside - fmaxf(-edge, fminf(edge, aside)), slip = dot(b.vel, R), yaw = dot(b.axis[2], R);
                if (out || g_me->self) for (k = 0; k < 3; k++) dv[k] -= R[k] * fmaxf(-.6f, fminf(.6f, (out * .6f + slip * 3) / DRIVE_RATE)), turn[k] -= U[k] * (12 * yaw + 5 * away) / DRIVE_RATE;
            }
            if (off > 0) for (k = 0; k < 3; k++) dv[k] -= U[k] * fminf(1.5f, (off * 4 + fmaxf(-10, lift) * 12) / DRIVE_RATE);
        }
    } else if (zone == HELP_JUMP) {
        const float *q = g_track.node[((g_help.land[at] - 2) % g_help.n + g_help.n) % g_help.n].pos; float way = 0, u = 0, t, need = .55f * air;
        if (b.pos[1] < a->pos[1] - 40) { put_at(past(g_help.land[at])); return; }
        for (k = 0; k < 3; k += 2) way += (q[k] - b.pos[k]) * a->m[3 * k + 2] / 10, u += b.vel[k] * a->m[3 * k + 2];
        if (way >= 2 && u >= 15) t = way / u, need = fmaxf(-.5f * air, fminf(need, -2 * ((q[1] + 8 - b.pos[1]) / 10 - b.vel[1] * t) / (t * t)));
        if (!on) dv[1] = (air - need) / DRIVE_RATE;
    } else {
        float low = a->pos[1];
        for (k = 1; k <= 12; k++) low = fminf(low, g_track.node[(at + k) % g_help.n].pos[1]);
        if (away > 1365.f * 1365 || (b.pos[1] < low - 150 && !on)) { again(at); return; }
        for (k = 1; k <= 60 && ZONE(at + k) != HELP_JUMP && !before; k++) before = ZONE(at + k) == HELP_LOOP;
        if (!on && before && b.vel[1] > -3 && d[1] > -10) dv[1] = -3 * air / DRIVE_RATE;       /* a crest before a loop does not throw it */
    }
    if (g_me->self && !on && zone != HELP_LOOP) {        /* ours: a computer driver that still turned a little when it took off came down sideways. It turns back along the road while it flies */
        const float *R = g_me->spot.m[0], *U = g_me->spot.m[1]; int near_ = zone == HELP_JUMP;
        for (k = 1; k <= 40 && !near_; k++) near_ = ZONE(at - k) == HELP_JUMP;
        if (near_) for (away = 6 * dot(b.axis[2], R) + 5 * dot(b.spin, U), k = 0; k < 3; k++) turn[k] -= U[k] * away / DRIVE_RATE;
    }
    if (dot(dv, dv) > 0 || dot(turn, turn) > 0) g_me->drive->push(none, dv, turn, b.pos, none);
}
#define NICE2_FALLS 1.8f
static void swim(int touching)
{
    static const float none[3]; loose_car a = {0}, b; float dv[3], spin[3], fall; const wr2_damage *h = g_me->drive->damage ? g_me->drive->damage(-1) : NULL; int k;
    if (!g_water || (!g_lively && water_painted(g_water))) { g_me->touches = 0; return; }
    g_me->drive->body(&a), b = a, fall = 9.81f * g_me->spell.gravity;
    if (g_me->drive != &drive_nice2 && g_me->spell.doubled && !touching && a.vel[1] > -14) fall *= 1 + fminf(1, (a.vel[1] + 14) * .25f);           /* as in physics.c */
    if (g_me->drive == &drive_nice2) { for (fall = k = 0; k < 4; k++) fall += 9.81f / 4 * (touching >> k & 1 ? 1 : NICE2_FALLS); }       /* there each wheel in the air falls faster: the game's "gravity" */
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
/* ---- a car of another computer */
void drive_foreign(int on) { if (g_me->far.on && !on) g_me->drive->wants(NULL, 1); g_me->far.on = on; }
void drive_tell(drive_state *s)
{
    drive_pose p; loose_car b = {0}; const wr2_damage *h = g_me->drive->damage ? g_me->drive->damage(-1) : NULL; int i;
    memset(s, 0, sizeof *s), drive_look(&p), g_me->drive->body(&b), g_me->drive->wants(s, 0);
    memcpy(s->pos, p.pos, 12), memcpy(s->axis, p.axis, sizeof s->axis), memcpy(s->vel, b.vel, 12), memcpy(s->spin, b.spin, 12);
    s->safe = g_me->safe, s->resets = g_me->resets, s->laps = g_me->spot.laps, s->along = g_me->spot.along / 10;
    if (h && h->on) { s->dead = h->dead, s->burst = h->burst, s->part[0] = h->motor, s->part[1] = h->gearbox, s->part[2] = h->springs, s->part[3] = h->body, s->part[4] = h->brakes; for (i = 0; i < 4; i++) s->tyre[i] = h->tyre[i]; }
}
/* t s later: straight on with the speed it had, turning as it turned */
static void later(drive_state *s, float t)
{
    int i, k;
    for (k = 0; k < 3; k++) s->pos[k] += s->vel[k] * 10 * t;
    for (i = 0; i < 3; i++) { const float *a = s->axis[i], *w = s->spin; const float d[3] = {w[1] * a[2] - w[2] * a[1], w[2] * a[0] - w[0] * a[2], w[0] * a[1] - w[1] * a[0]}; for (k = 0; k < 3; k++) s->axis[i][k] += d[k] * t; }
    for (i = 2; i > 0; i--) { float x; unit(s->axis[2]), x = dot(s->axis[1], s->axis[2]); for (k = 0; k < 3; k++) s->axis[1][k] -= x * s->axis[2][k]; unit(s->axis[1]); }
    for (k = 0; k < 3; k++) s->axis[0][k] = s->axis[1][(k + 1) % 3] * s->axis[2][(k + 2) % 3] - s->axis[1][(k + 2) % 3] * s->axis[2][(k + 1) % 3];
}
static void parts_told(void)                             /* its own computer says what is broken: here only the dents are found out */
{
    wr2_damage *h = g_me->drive->damage ? (wr2_damage *)g_me->drive->damage(-1) : NULL; const drive_state *s = &g_me->far.s; int i;
    if (!h || !h->on || !g_me->far.news) return;
    h->motor = s->part[0], h->gearbox = s->part[1], h->springs = s->part[2], h->body = s->part[3], h->brakes = s->part[4], h->burst = s->burst;
    for (i = 0; i < 4; i++) h->tyre[i] = s->tyre[i];
    wr2_damage_sum(h), h->dead = s->dead;
}
void drive_told(const drive_state *s, float age)
{
    const int first = !g_me->far.news, before = g_me->far.s.resets; float way; drive_state q = *s;
    later(&q, fmaxf(0, fminf(.25f, age))), g_me->far.s = q, g_me->far.news = 1, g_me->far.age = 0, g_me->safe = s->safe, g_me->drive->wants(&q, 1), parts_told();
    if (first || s->resets != before) g_me->far.dead = 1;          /* it was put somewhere else: go there at once */
    if (!g_track.n || g_me->spot.at < 0) return;
    way = (s->laps - g_me->spot.laps) * g_track.length + s->along * 10 - g_me->spot.along, g_me->spot.laps += (int)floorf(way / g_track.length + .5f);
}
/* a part of the way in each step: nothing is seen of it. Only what is far off, or was put back, jumps */
static void drawn(drive_pose *p)
{
    drive_state *s = &g_me->far.s; loose_car b = {0}; float move[3], vel[3], spin[3], axis[3][3], l = 0, x; static const float none[3]; int i, k, jumps;
    if (!g_me->far.news) return;
    if ((g_me->far.age += 1.f / DRIVE_RATE) > .3f) {     /* silence: it lets the gas go, later it stops */
        drive_state q = *s; q.wants.gas = 0, q.wants.boost = 0, q.wants.brake = g_me->far.age > 1.5f ? .6f : 0, g_me->drive->wants(&q, 1);
        return;
    }
    g_me->drive->body(&b), later(s, 1.f / DRIVE_RATE);
    for (k = 0; k < 3; k++) move[k] = s->pos[k] - p->pos[k], l += move[k] * move[k], vel[k] = s->vel[k] - b.vel[k], spin[k] = s->spin[k] - b.spin[k];
    jumps = g_me->far.dead || l > 60 * 60, x = jumps ? 1 : .18f, g_me->far.dead = 0;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) axis[i][k] = p->axis[i][k] + (s->axis[i][k] - p->axis[i][k]) * x;
    for (unit(axis[2]), l = dot(axis[1], axis[2]), k = 0; k < 3; k++) axis[1][k] -= l * axis[2][k];
    for (unit(axis[1]), k = 0; k < 3; k++) axis[0][k] = axis[1][(k + 1) % 3] * axis[2][(k + 2) % 3] - axis[1][(k + 2) % 3] * axis[2][(k + 1) % 3];
    for (k = 0; k < 3; k++) move[k] *= x, vel[k] *= jumps ? 1 : .3f, spin[k] *= jumps ? 1 : .3f;
    g_me->drive->push(move, none, none, b.pos, none), g_me->drive->turn(axis), g_me->drive->push(none, vel, spin, b.pos, none);
    if (jumps) { g_me->resets++; if (g_track.n && g_me->spot.at >= 0) { const float *q = g_track.node[g_me->spot.at].pos, d[3] = {s->pos[0] - q[0], s->pos[1] - q[1], s->pos[2] - q[2]}; if (dot(d, d) > 1500.f * 1500) g_me->spot.at = -1; } }
}
void drive_step(const drive_input *in, drive_pose *p)
{
    static const drive_input none; drive_input wet; loose_car was = {0}; int blows = -1, i, thing = 0; float up; g_quiet[g_car] = fmaxf(0, g_quiet[g_car] - 1.f / DRIVE_RATE), g_calm[g_car] = fminf(1e4f, g_calm[g_car] + 1.f / DRIVE_RATE), g_clear[g_car][0] = fminf(1e4f, g_clear[g_car][0] + 1.f / DRIVE_RATE), g_clear[g_car][1] = fminf(1e4f, g_clear[g_car][1] + 1.f / DRIVE_RATE); const int self = g_me->self && g_track.n;
    if (g_me->drive->ghost) { int inside = g_me->drive->ghost(g_me->safe > 0); if (g_me->safe > 0 && g_me->safe < 1) inside |= stranger_near(); if (g_me->safe > 0) { g_me->safe = fmaxf(0, g_me->safe - 1.f / DRIVE_RATE); if (inside && g_me->safe < 1) g_me->safe += 1; } }
    else g_me->safe = fmaxf(0, g_me->safe - 1.f / DRIVE_RATE);
    refill(), look_up(), tyres();
    if (g_me->far.on) {                                  /* no driver of ours, and nothing here puts it back */
        const int ok = g_me->drive->step(NULL);
        if (!ok && g_me->far.news) { float m[3][3]; memcpy(m, g_me->far.s.axis, sizeof m), g_me->drive->place(g_me->far.s.pos, m), g_me->far.dead = 1; }
        meet_strangers(), meet_cars(), meet_things(), zones(), parts_told(), drive_look(p), swim(p->touching), drive_look(p), drawn(p), drive_look(p), find();
        return;
    }
    if (self) think();
    { const wr2_damage *h = g_lively && g_me->drive->damage ? g_me->drive->damage(-1) : NULL; if (h && h->on) g_me->drive->body(&was), blows = h->blows; }
    if (g_lively && !self && in && g_me->swim.in && g_me->swim.under > .35f && g_me->swim.used < 24) wet = *in, wet.pedal = fminf(0, wet.pedal), wet.nitro = 0, in = &wet;      /* the engine has drowned; once the car has sunk to the bottom of a ford it may crawl out, as in the original */
    if (!self && in && in->aid && in->pedal > -1 && g_track.n && g_me->spot.at >= 0 && g_me->drive->aid) {      /* on the road and the right way only */
        drive_spot q; drive_pose now;
        g_me->drive->look(&now);
        if (drive_where(g_car, &q) && now.axis[2][0] * q.ahead[0] + now.axis[2][2] * q.ahead[2] > .3f && g_me->spot.offset > g_me->spot.left - 50 && g_me->spot.offset < g_me->spot.right + 50) g_me->drive->aid(&g_me->rival, &g_track, &g_me->spot, in->aid > 1);
    }
    if (!g_me->drive->step(self ? NULL : in ? in : &none)) { drive_back(), drive_look(p); return; }
    hold(), hexed(), ride(self ? NULL : in), meet_strangers(), meet_cars(), meet_things(); if (blows >= 0) lively(blows, &was); zones(), drive_look(p), swim(p->touching), drive_look(p), find(), up = p->axis[1][1];
    if (g_lively && g_me->drowned > 2.5f) { if (self) g_me->rival.reset = 1; else { drive_back(), drive_look(p); return; } }       /* fetched out */
    if (self) { g_me->below = p->touching && !g_help.n && ((fell_short() && gap_near(g_me->spot.at)) || (p->pace < 3 && g_me->go && g_track.n && gap_at(g_me->spot.at))) ? g_me->below + 1.f / DRIVE_RATE : 0; if (g_me->below > 1) g_me->below = 0, g_me->rival.reset = 1; }
    if (self && (g_me->rival.reset || p->pos[1] < -4000)) {  /* back to the ideal line where it is */
        float at[3], f[3]; const wr2_rival keep = g_me->rival;
        if (g_help.n && g_me->spot.at >= 0) { again(g_me->spot.at), drive_look(p); return; }
        if (behind_gap()) { drive_look(p); return; }
        wr2_track_put(&g_track, g_track.node[further(g_me->spot.at & ~1)].along, 1e9f, at, f), drive_place(at, f), g_me->safe = SAFE, g_me->rival = keep, g_me->rival.reset = 0, drive_look(p);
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
