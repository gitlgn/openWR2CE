/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drives a car of N.I.C.E. 2 with opennice's physics on the ground of World Racing 2.
 * The files beside this one come from opennice (engine/), which works on the addresses of the original program; here they get one block of
 * memory that is empty but for the car. This file sets the car up (from opennice's world.c), turns the wishes of the driver into
 * pedals (controls.c) and answers the physics' questions about the ground, which there were questions about the track. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../nice1/nice1.h"
#include "../guests.h"
#include "physics.h"
#include "../drive.h"
#include "../n1race.h"
#include "../nice2.h"

#define LOW        0x468000u                             /* addresses of the original that are in use */
#define HIGH       0x542000u
#define TYPE       0x541000u                             /* the car's data, 512 bytes */
#define ROAD_POINT 0x541200u                             /* the only point of a track there is: where the car is put */
#define POLYS      0x541300u                             /* what the last wheels touched: 16 of 76 bytes, "polygons" for the physics */
#define ROAD_BASE  0x4b2fb0u
#define HEAT       0xa0 /* of the engine, 0 .. 1 */
#define CAR        CARS
#define TIME       0x4d4048u
#define SURFACES   0x4d4050u                             /* 24 bytes each: dust 3, bump, grip, drag */

uint8_t *n2_base;                                        /* address a is n2_base + a */
static const ground *g_ground;
/* each car has a world of its own, of which it is the only car */
static struct { uint8_t *memory; int point, poly, kind[4]; ground_hit touch; float turn[4], rolls[4] /* rad/s, in the last step: whoever asks, and however often */, lo[3], hi[3]; int by /* gears by hand in the step before */; float favour, tank /* nitro, 0 .. 1 */; int burns, hot, foreign /* another computer drives it */, gear, hand; struct { float steer /* rad */, gas, brake; int boost; } self; wr2_damage hurt; float told[6] /* its parts as the physics had them last */; char folder[400], engine[80], horn[80]; float tuned; int turbine /* a Hellcat of N.I.C.E. 1: ours, not that game's */; n1_turbo turbo; } g_all[DRIVE_CARS + 1 /* for trying out */], *g_me = g_all;
#define g_memory g_me->memory
#define g_point  g_me->point
#define g_poly   g_me->poly
#define g_kind   g_me->kind
#define g_touch  g_me->touch
#define g_turn   g_me->turn
#define g_by     g_me->by
#define g_lo     g_me->lo
#define g_hi     g_me->hi
static void who(int car) { g_me = &g_all[car], n2_base = g_memory ? (uint8_t *)((uintptr_t)g_memory - LOW) : NULL; }
static void leave(void) { free(g_memory), memset(g_me, 0, sizeof *g_me), n2_base = NULL; }

/* ---- what the physics tells the rest of the original: nobody listens yet */
uint32_t n2_fx(uint32_t fn, int n, const uint32_t *a) { (void)fn, (void)n, (void)a; return 0; }
void n2_fx_impact(const double pos[3], double vol) { const float at[3] = {(float)pos[0], (float)pos[1], (float)pos[2]}; drive_banged(BANG_WALL, 0, at, 3.5f + 30 * (float)fmin(1, vol)); }
void n2_fx_car_hit(uint32_t car, uint32_t o, double dv1, double dv2) { (void)car, (void)o, (void)dv1, (void)dv2; }
void n2_fx_item_hit(uint32_t car, int w, const double pos[3]) { (void)car, (void)w, (void)pos; }
void n2_fx_item_effect(uint32_t v) { (void)v; }
void n2_fx_skid(int slot) { (void)slot; }
void n2_fx_particle(uint32_t p) { (void)p; }
void n2_fx_force_feedback(double x, double y, double lc4) { (void)x, (void)y, (void)lc4; }

/* ---- what breaks: that game's own rules (docs/formats.md, "Damage of N.I.C.E. 2's cars"). Its physics wears the parts and feels it; they are shown to the
 * rest of the program as if the car were one of World Racing 2, so that dents, smoke, lamps, display and pits serve both */
static int g_breaks = 1; void drive_nice2_breaks(int on) { g_breaks = on; }
static const int part_of[6] = {0x145 /* engine */, 0x146 /* tyres */, 0x147 /* brakes */, 0x149 /* body */, 0x14c /* springs */, 0x14d /* gearbox */};
static void parts_in(void)                               /* what others did to it since the last step: pits, water, a repair */
{
    const uint32_t car = CAR; const wr2_damage *h = &g_me->hurt; const float now[6] = {h->motor, fminf(fminf(h->tyre[0], h->tyre[1]), fminf(h->tyre[2], h->tyre[3])), h->brakes, h->body, h->springs, h->gearbox}; int i;
    if (!h->on) { for (i = 0x145; i <= 0x150; i++) SET(i, 0.0); return; }
    for (i = 0; i < 6; i++) if (now[i] != g_me->told[i]) SET(part_of[i], now[i] * .01f);
    SETU(FLAGS, h->burst ? U(FLAGS) | 0x18000u : U(FLAGS) & ~0x18000u);
}
static void parts_out(void)                              /* 0x421a03: tyres burst at 100 %; engine, body or gearbox at 100 % = out of the race */
{
    const uint32_t car = CAR; wr2_damage *h = &g_me->hurt; int i;
    if (!h->on) return;
    for (i = 0; i < 6; i++) { if (!(D(part_of[i]) < 1)) SET(part_of[i], 1.0); g_me->told[i] = (float)D(part_of[i]) * 100; }
    h->motor = g_me->told[0], h->brakes = g_me->told[2], h->body = g_me->told[3], h->springs = g_me->told[4], h->gearbox = g_me->told[5], h->heat = fminf(1, (float)D(HEAT)), h->time += 1.f / DRIVE_RATE;
    for (i = 0; i < 4; i++) h->tyre[i] = g_me->told[1];
    wr2_damage_sum(h);
    if (h->body >= 100 || h->gearbox >= 100) h->dead = 1;
}
static void blow(const double at[3] /* dm, world, from its place */, const double dv[3] /* m/s */)      /* for its looks */
{
    const uint32_t car = CAR; wr2_damage *h = &g_me->hurt; wr2_blow *b; const double hard = sqrt(dv[0] * dv[0] + dv[1] * dv[1] + dv[2] * dv[2]); double along = 0, v[3]; int i, k;
    if (!h->on || !(hard > 4) || !(hard < 1e4)) return;
    for (k = 0; k < 3; k++) along += D(VEL + k) * dv[k] / hard;
    for (k = 0; k < 3; k++) v[k] = D(VEL + k) - along * dv[k] / hard;
    for (b = &h->blow[h->blows++ % WR2_BLOWS], b->hard = (float)hard * 10, i = 0; i < 3; i++) for (b->at[i] = b->dir[i] = b->along[i] = 0, k = 0; k < 3; k++) b->at[i] += (float)(D(ROT + 3 * k + i) * at[k]), b->dir[i] += (float)(D(ROT + 3 * k + i) * dv[k] / hard), b->along[i] += (float)(D(ROT + 3 * k + i) * v[k]);
}
void n2_car_damage(uint32_t car, double wx, double wy, double wz, double fx, double fy, double fz) { const double at[3] = {wx, wy, wz}, dv[3] = {fx, fy, fz}; if (car == CAR) blow(at, dv); }
static void struck(double hard)                          /* the first part of 0x439a30, for blows that do not come from its own physics */
{
    static const int idx[5] = {0x145, 0x14c, 0x147, 0x146, 0x14d}, most[5] = {30, 50, 10, 10, 40}; const uint32_t car = CAR; const double x = hard * hard / 100 * .003 / (1 + .2 * n2_i16(0x4c5b7eu)); int i;
    if (!g_me->hurt.on || !(hard > 4) || !(hard < 1e4)) return;
    for (SET(0x149, D(0x149) + x), i = 0; i < 5; i++) SET(idx[i], D(idx[i]) + x * (n2_rand() % most[i] * .01));
    parts_out(), g_me->hurt.time -= 1.f / DRIVE_RATE;
}
static const wr2_damage *damage(int set)
{
    if (set >= 0) wr2_damage_new(&g_me->hurt, set && g_breaks, 0, 1), memset(g_me->told, 0, sizeof g_me->told);
    if (set >= 0 && g_memory) { const uint32_t car = CAR; int i; for (i = 0x145; i <= 0x150; i++) SET(i, 0.0); if (g_me->hurt.on) n2_put_u32(SEED, 1 + 1000 * (uint32_t)(g_me - g_all)); }
    return &g_me->hurt;
}

/* ---- the ground */
void n2_contacts(uint32_t car, n2_c *c) { (void)c; SETU(0x3a, 0), SETU(0x3b, 0), g_point = 0; }
static int strikes(const float a[3], const float b[3], ground_hit *h)          /* ground_ray; without a ground a plain at height 0 */
{
    if (g_ground) return ground_ray(g_ground, a, b, h);
    memset(h, 0, sizeof *h), h->object = -1, h->normal[1] = 1, h->kind = GROUND_ROAD;
    return a[1] >= 0 && b[1] < 0 && (h->t = a[1] / (a[1] - b[1]), 1);
}
static void axes(uint32_t car, float r[3], float u[3], float f[3])
{
    int k;
    for (k = 0; k < 3; k++) { r[k] = (float)D(ROT + 3 * k); if (u) u[k] = (float)D(ROT + 3 * k + 1); if (f) f[k] = (float)D(ROT + 3 * k + 2); }
}
/* mode 0: from the middle of the car to one of the six points of its body; else along a wheel's spring, downwards */
int n2_terrain_ray(const double a[3], const double b[3], double out[3], int road, int mode)
{
    static const float part[3] = {1, .5f, 0}; float from[3], to[3], shift[3], right[3], x, l; ground_hit h; int k, i, tries, found = 0; uint32_t q;
    (void)road;
    n2_put_u32(0x4a730c, 0xffffffffu), n2_put_u32(0x4a7288, 0), n2_put_f64(0x4a72f8, 0), n2_put_f64(0x4a7300, 0), n2_put_f64(0x4a72f0, 0);
    if (mode == 0) {
        i = g_point++, axes(CAR, right, NULL, NULL);
        for (x = 0, k = 0; k < 3; k++) x += right[k] * (float)(b[k] - n2_f32(CAR + 4u * (POS + k)));
        for (tries = 0; tries < (i < 4 ? 3 : 1) && !found; tries++) {     /* between its corners a post would slip through: also there, but only for what stands upright */
            for (k = 0; k < 3; k++) shift[k] = right[k] * x * (1 - part[tries]), from[k] = (float)a[k], to[k] = (float)b[k] - shift[k];
            found = strikes(from, to, &h) && (!tries || fabsf(h.normal[1]) < .5f);
        }
        if (!found) return -1;
        g_touch = h;
        for (k = 0; k < 3; k++) out[k] = F(from[k] + (to[k] - from[k]) * h.t + shift[k]);
    } else {
        for (l = 0, k = 0; k < 3; k++) from[k] = (float)a[k], to[k] = (float)b[k], l += (to[k] - from[k]) * (to[k] - from[k]);
        for (l = sqrtf(l), tries = 0; tries < 4 && !found; tries++) {
            if (!strikes(from, to, &h)) return -1;
            for (x = 0, k = 0; k < 3; k++) x -= h.normal[k] * (to[k] - from[k]) / l, out[k] = F(from[k] + (to[k] - from[k]) * h.t);
            if (x > .25f) found = 1;                     /* a wall beside the wheel is nothing to stand on */
            else for (k = 0; k < 3; k++) from[k] = (float)out[k] + (to[k] - from[k]) / l * .05f;
        }
        if (!found) return -1;
    }
    n2_put_f32(0x4a7310, h.normal[0]), n2_put_f32(0x4a7318, h.normal[1]), n2_put_f32(0x4a7314, h.normal[2]);
    g_poly = (g_poly + 1) & 15, q = POLYS + 76u * (uint32_t)g_poly, n2_put_i16(q + 2, (int16_t)h.kind);
    for (k = 0; k < 3; k++) n2_put_f32(q + 0x10 + 4u * (uint32_t)k, h.normal[k]);
    return g_poly;
}

/* ---- the car's text file: as the original reads it */
static double parse_float(const char *s)
{
    int neg = *s == '-'; double v = 0, div = 0;
    for (s += neg; *s; s++)
        if (*s == '.') div = 1;
        else if (*s >= '0' && *s <= '9') { int d = *s - '0'; if (div == 0) v = F(F(v * 10.0) + d); else div = F(div * 10.0), v = F(d / div + v); }
    return neg ? F(-v) : v;
}
static char *text_line(char **t)                         /* the next line, without quotes; empty ones and remarks are skipped */
{
    char *s = *t, *start, *o;
    for (;;) {
        for (start = o = s; *s && *s != '\r' && *s != '\n'; s++) if (*s != '"') *o++ = *s;
        if (!*s && o == start) return *t = s, NULL;
        if (*s) s++;
        if (*s == '\n') s++;
        *o = 0;
        if (*start && *start != ';') return *t = s, start;
    }
}
static char *token(char **t)
{
    char *s = *t, *c;
    if (!s) return NULL;
    if ((c = strchr(s, ','))) *c = 0, *t = c + 1;
    else { *t = NULL; if (!*s) return NULL; }
    return s;
}
static int put_floats(const char *offs, char **l)
{
    char *t, *e;
    while (*offs) {
        uint32_t a = TYPE + (uint32_t)strtoul(offs, &e, 16);
        if (!(t = token(l))) return 0;
        if (*e == 'h') n2_put_i16(a, (int16_t)n2_ftol(parse_float(t))); else if (*e != 's') n2_put_f32(a, parse_float(t));
        for (offs = e + (*e == 's' || *e == 'h'); *offs == ' '; offs++) ;
    }
    return 1;
}
static int car_type(char *text)
{
    static const struct { const char *name, *offs; } sect[] = {
        {"REIF", "8c 90 94 98 9c b0s a0 a4 a8 ac"}, {"GRIP", "124 128 130 12c 134 138"}, {"BREM", "1d0 1d4"}, {"SOUN", "1d8"}, {"VCAM", "1dc 1e0 1ec 1f0 1e4 1e8"}, {"REFU", "1fah 1f8h 1fch"}};
    char *l = text_line(&text), *t, sec[8]; unsigned k; int seen = 0;
    if (!l || *l != '!') return 0;
    n2_put_i16(TYPE + 0x1f8, 100), n2_put_i16(TYPE + 0x1fa, 10), n2_put_i16(TYPE + 0x1fc, 10);
    while ((l = text_line(&text))) {
        if (*l != '#' || strlen(l) != 5) break;
        memcpy(sec, l + 1, 5);
        if (!(l = text_line(&text))) break;
        if (!strcmp(sec, "NMKU")) { for (k = 0; k < 16; k++) n2_put_u32(TYPE + 0xbc + 4 * k, 0); for (k = 0; k < 16 && (t = token(&l)); k++) n2_put_f32(TYPE + 0xbc + 4 * k, parse_float(t)); seen |= 1; }        /* torque */
        else if (!strcmp(sec, "GETR")) {                 /* most rpm, gears, a ratio for reverse, none and each gear */
            int g;
            if (!(t = token(&l))) return 0;
            n2_put_f32(TYPE + 0x11c, parse_float(t));
            if (!(t = token(&l)) || (g = n2_ftol(parse_float(t))) < 1 || g > 6) return 0;
            n2_put_u32(TYPE + 0x120, (uint32_t)g);
            for (k = 0; (int)k < g + 2; k++) { if (!(t = token(&l))) return 0; n2_put_f32(TYPE + 0xfc + 4 * k, parse_float(t)); }
            seen |= 2;
        } else for (k = 0; k < sizeof sect / sizeof *sect; k++) if (!strcmp(sect[k].name, sec)) { if (!put_floats(sect[k].offs, &l)) return 0; seen |= 4 << k; }
    }
    return (seen & 15) == 15 && n2_f32(TYPE + 0x9c) > 0 && n2_f32(TYPE + 0x134) > 0 && n2_f32(TYPE + 0x11c) > 0;
}
/* 0x424c50 and 0x4253c0, the car as it comes from the dealer */
static void set_up(const float lo[3], const float hi[3])
{
    const uint32_t C = CAR, T = TYPE; uint32_t j; double k, most = 0;
#define PUT(o, v) n2_put_f32(C + (o), v)
#define GET(o)    n2_f32(T + (o))
    memcpy(g_lo, lo, 12), memcpy(g_hi, hi, 12), g_lo[1] = lo[1] + 1.5f;      /* the box may reach down to the road */
    for (j = 0; j < 9; j++) PUT(0xf0 + 4 * j, j % 4 ? 0.0 : 1.0);
    PUT(0x4dc, 1.0), n2_put_u32(C + 0x24c, n2_u32(T + 0x134));
    PUT(0x188, GET(0x128) * n2_f32(0x4ab848)), PUT(0x264, GET(0x1d0)), PUT(0x254, GET(0x12c)), PUT(0x258, GET(0x130)), PUT(0x268, GET(0x1d4));
    n2_put_i16(C + 0x222, n2_i16(T + 0x120)), n2_put_u32(C + 0x23c, n2_u32(T + 0x11c)), PUT(0x224, 1000.0), PUT(0x1a8, 1.0), PUT(0x90, 1.0), PUT(0x94, 1.0);
    for (j = 0; j < 8; j++) PUT(0x378 + 12 * j, j % 4 < 2 ? hi[0] : lo[0]), PUT(0x37c + 12 * j, j < 4 ? lo[1] : hi[1]), PUT(0x380 + 12 * j, j % 4 == 0 || j % 4 == 3 ? hi[2] : lo[2]);
    PUT(0x6c, hi[0]), PUT(0x70, lo[2]), PUT(0x74, hi[2]);
    /* the six points of the body that can hit something: corners in the height of the bumpers, two on the roof */
    PUT(0x450, lo[0]), PUT(0x454, 0.0), PUT(0x458, hi[2]), PUT(0x45c, hi[0]), PUT(0x460, 0.0), PUT(0x464, hi[2]);
    PUT(0x468, lo[0]), PUT(0x46c, 0.0), PUT(0x470, lo[2]), PUT(0x474, hi[0]), PUT(0x478, 0.0), PUT(0x47c, lo[2]);
    PUT(0x480, lo[0]), PUT(0x484, hi[1]), PUT(0x488, -4.0), PUT(0x48c, hi[0]), PUT(0x490, hi[1]), PUT(0x494, -4.0);
    PUT(0x2b4, 40.0), PUT(0x26c, GET(0x1d8));
    PUT(0x13c, 0.0), PUT(0x138, GET(0x8c)), PUT(0x140, GET(0x94)), PUT(0x148, 0.0), PUT(0x144, GET(0x90)), PUT(0x14c, GET(0x98));
    PUT(0x168, GET(0xa0)), PUT(0x16c, GET(0xa4)), PUT(0x180, GET(0xa8)), PUT(0x150, GET(0xac));
    PUT(0x78, GET(0x1dc)), PUT(0x7c, GET(0x1e0)), PUT(0x88, GET(0x1ec)), PUT(0x8c, GET(0x1f0)), PUT(0x80, GET(0x1e4)), PUT(0x84, GET(0x1e8));
    PUT(0x18c, GET(0x9c)), PUT(0x170, GET(0x138));
    for (j = 0; j < 8; j++) PUT(0x200 + 4 * j, GET(0xfc + 4 * j));
    k = F(n2_i16(T + 0x1f8) * 0.01);
    for (j = 0; j < 16; j++) { double v = F(k * GET(0xbc + 4 * j)); PUT(0x1c0 + 4 * j, v); if (v > most) most = v; }
    PUT(0x25c, most * 1.5), PUT(0x260, 2.0 * (20160.0 / (most + 50.0)));
    PUT(0x184, F(GET(0x124) * n2_f32(0x4ab848))), PUT(0x404, sqrt(n2_f32(C + 0x184)));
#undef PUT
#undef GET
}

/* N.I.C.E. 2's own numbers for asphalt, dirt, sand, grass (TXExtra.txt of its tracks); dust from which slip on, how much, more with slip; then bump, grip, drag */
static const float g_surface[GROUND_KINDS][6] = {{80, 0, .4f, 0, 1, 0}, {0, 8, 1.5f, .15f, .85f, .01f}, {0, 5, 2.5f, .1f, .75f, .05f}, {0, 3, 2, .1f, .7f, .3f}, {80, 0, .4f, 0, .9f, 0}};
static int start(const ground *g, const char *game, const char *code, char *why, int nwhy)
{
    float lo[3], hi[3]; char *t; int i, ok; uint32_t k;
    leave(), g_memory = calloc(HIGH - LOW, 1), g_ground = g;
    if (!g_memory) { snprintf(why, nwhy, "no memory"); return 0; }
    n2_base = (uint8_t *)((uintptr_t)g_memory - LOW);
    if (!(t = nice2_drive_text(game, code, lo, hi))) { snprintf(why, nwhy, "no data of the car %s for driving", code); return 0; }
    ok = car_type(t), free(t);
    if (!ok) { snprintf(why, nwhy, "%s.txt lacks something needed for driving", code); return 0; }
    n2_put_u32(ROAD_BASE, ROAD_POINT), n2_put_u32(0x4b2e70, 1), n2_put_u32(0x4b2d90, POLYS), n2_put_f32(0x4af530, 1e6);
    for (k = 0; k < 9; k++) n2_put_f32(ROAD_POINT + 0xc + 4 * k, k % 4 ? 0 : 1);
    n2_put_f32(0x4c5afc, 6.28318530717958647692), n2_put_f32(0x4ab8a8, 1.8) /* what falls freely falls faster, as there */, n2_put_f32(0x4ab848, 1.0);
    n2_put_u32(0x4d3e3c, 0x10100) /* gears by itself, brake = reverse */, n2_put_u32(SEED, 1), n2_put_f32(G_DT, 1.0 / DRIVE_RATE), n2_put_f32(0x4d4650, 1.0 / DRIVE_RATE);
    for (i = 0; i < GROUND_KINDS; i++) { for (k = 0; k < 6; k++) n2_put_f32(SURFACES + 24u * i + 4 * k, g_surface[i][k]); n2_put_i16(0x534330u + 52u * i + 0xe, 1); }
    n2_put_u32(CAR_COUNT, 1), n2_put_u32(N2_PLAYER, 0), n2_put_u32(0x4af498, 0);
    set_up(lo, hi);
    {   /* what it sounds like: its own files, #SOUN = the revs they were taken at. N.I.C.E. 1 has one engine for all, played with 5.1 Hz for each rev a minute */
        for (i = nice1_cars() - 1; i >= 0 && strcmp(nice1_car(i), code); i--) ;
        const char *guest = guest_sound(code, g_me->engine, g_me->horn);
        snprintf(g_me->folder, sizeof g_me->folder, "%s", guest ? guest : i >= 0 ? nice1_folder() : game), g_me->tuned = i >= 0 ? 22050 / 5.1f : (float)n2_f32(TYPE + 0x1d8);
        g_me->turbine = !strcmp(code, "N1Hellcat"), g_me->turbo = (n1_turbo){0, 1, 0, 0};
        if (guest) ; else if (i >= 0) strcpy(g_me->engine, "SOUNDS/MOTOR2"), strcpy(g_me->horn, "SOUNDS/HUPE"); else snprintf(g_me->engine, sizeof g_me->engine, "Autos/%.40s/Motor", code), snprintf(g_me->horn, sizeof g_me->horn, "Autos/%.40s/Hupe", code);
    }
    return 1;
}

/* 0x4253c0 with the levels of the original's garage, as opennice has it (engine/world.c) */
static void parts(const int p[5], const float by[4])     /* by: engine, tyres, brakes, springs */
{
    const uint32_t C = CAR, T = TYPE; double k, most = 0; int j;
    if (!g_memory) return;
    for (j = 0; j < 5; j++) n2_put_i16(0x4c5b76u + 2 * (uint32_t)j, (int16_t)p[j]);        /* the body's is read when something hits it */
    n2_put_f32(C + 0x188, n2_f32(T + 0x128) * n2_f32(0x4ab848) / by[3]);
    for (j = 0; j < 3; j++) { static const int to[3] = {0x264, 0x254, 0x258}, from[3] = {0x1d0, 0x12c, 0x130}; n2_put_f32(C + to[j], n2_f32(T + from[j]) * by[1]); }
    n2_put_f32(C + 0x268, by[2] * n2_f32(T + 0x1d4));
    k = F(n2_i16(T + 0x1f8) * 0.01);
    for (j = 0; j < 16; j++) { const double v = F(k * by[0] * n2_f32(T + 0xbc + 4 * j)); n2_put_f32(C + 0x1c0 + 4 * j, v); if (v > most) most = v; }
    n2_put_f32(C + 0x25c, most * 1.5), n2_put_f32(C + 0x260, 2.0 * (20160.0 / (most + 50.0)));
    n2_put_f32(C + 0x184, F(n2_f32(T + 0x124) * F(by[1] * n2_f32(0x4ab848)))), n2_put_f32(C + 0x404, sqrt(n2_f32(C + 0x184)));
}
void drive_nice2_parts(const int part[5])
{
    static const float table[12] = {1.0f, 1.08f, 1.12f, 1.16f, 1.18f, 1.2f, 1.0f, 1.2f, 1.3f, 1.4f, 1.45f, 1.5f}; int j, p[5];
    for (j = 0; j < 5; j++) p[j] = part[j] < 0 ? 0 : part[j] > 5 ? 5 : part[j];
    parts(p, (const float[4]){table[p[0]], table[p[1]], table[p[2]], table[6 + p[3]]});
}
void drive_nice2_times(const float by[5]) { const int body = (int)((by[4] - 1) / .2f + .5f); parts((const int[5]){0, 0, 0, 0, body < 0 ? 0 : body > 5 ? 5 : body}, by); }
static void tune(const setup *s)                         /* as 0x4253c0 does it, with its limits */
{
    const uint32_t C = CAR; uint32_t j; const float ratio = setup_times(s, SET_GEARS);
    if (setup_plain(s)) return;
    for (j = 0; j < 8; j++) n2_put_f32(C + 0x200 + 4 * j, n2_f32(C + 0x200 + 4 * j) * ratio);
    n2_put_f32(C + 0x150, n2_f32(C + 0x150) * setup_times(s, SET_SPRINGS)), n2_put_f32(C + 0x180, n2_f32(C + 0x180) * setup_times(s, SET_DAMPERS));
}
static void place(const float at[3], float m[3][3])
{
    int k, i; uint32_t car = CAR;
    for (k = 0; k < 3; k++) { n2_put_f32(ROAD_POINT + 4u * k, at[k]); for (i = 0; i < 3; i++) n2_put_f32(ROAD_POINT + 0xc + 4u * (3 * k + i), m[i][k]); }
    n2_grid_place(CAR, 0), SET(HEAT, 0.0), g_me->hot = 0;
    SET(0xb, 0.0), SETU(FLAGS, 0), n2_put_i16(CAR + 0x220, 0), n2_put_i16(CAR + 0x3d8, -1), n2_put_u32(CAR + 0x228, 0), n2_put_u32(CAR + 0x22c, 0);
    n2_put_i16(CAR + 0x220, 1);
}

/* 0x428340 without items: steering answers less the faster the car, the brake becomes reverse at a stand */
static void pedals(const drive_input *in)
{
    const uint32_t car = CAR; double c, s, q, w, x = fmax(-1, fmin(1, in->steer)), p = fmax(-1, fmin(1, in->pedal)); int turn = n2_i16(car + 0x3d8);
    c = F((((D(VEL + 2) * D(ROT + 8) + D(VEL + 1) * D(ROT + 5)) + D(VEL) * D(ROT + 2)) + 1.0) / -10.0), c = fmax(0, fmin(2, c));
    s = (D(VEL) * D(VEL) + D(VEL + 1) * D(VEL + 1)) + D(VEL + 2) * D(VEL + 2), q = F(sqrt(s) / 30.0), w = F(x * x), w = x < 0 ? -w : w;
    s = F(F(x * 0.3 + w * 0.6) * F(1.0 / (q * q + 1.0)) / (3.0 - c)), s *= F((n2_f32(car + 0x140) - n2_f32(car + 0x14c)) / 25.775);
    n2_put_f32(car + 0x174, fmax(-0.8, fmin(0.8, s)));
    n2_put_f32(car + 0x2b8, 0.5), n2_put_f32(car + 0x2c0, in->handbrake ? -0.5 : 0.5);
    {   /* gears by hand, that game's rule; not one that would tear the engine apart: ours */
        const int by = in->by_hand, gear = n2_i16(car + 0x220), next = gear + in->shift;
        n2_put_u32(0x4d3e3c, by ? 0x10000 : 0x10100);
        if (g_by && !by && gear < 1 && turn != 1) n2_put_i16(car + 0x220, 1);
        if (by && in->shift && next >= -1 && next <= n2_i16(car + 0x222) && (!(D(0x14d) >= 0.9) || !gear) && !(next == -1 && D(VEL) * D(ROT + 2) + D(VEL + 1) * D(ROT + 5) + D(VEL + 2) * D(ROT + 8) > 5)) n2_put_i16(car + 0x220, (int16_t)next), n2_put_f32(car + 0x274, 0.5f), n2_put_u32(car + 0x244, 0), turn = 0;
        if ((g_by = by) == 2) turn = 0;
    }
    if (in->by_hand == 2) ;
    else if (p < 0 && turn == -1 && n2_i16(car + 0x220) != -1) turn = 1, n2_put_i16(car + 0x220, -1);
    if (in->by_hand == 2) ;
    else if (p == 0 && !(D(0x8e) >= 0.5)) { if (turn == 1) n2_put_i16(car + 0x220, 1); turn = -1; }
    else if (turn == -1) turn = 0;
    n2_put_i16(car + 0x3d8, (int16_t)turn);
    if (turn == 1) p = -p;
    if (p > 0) p = fmin(1, F(fmax(0, p - 0.1) * 1.2)), n2_put_f32(car + 0x228, p * p), n2_put_u32(car + 0x22c, 0);
    else p = fmin(1, F(fmax(0, -p - 0.1) * 1.5)), n2_put_f32(car + 0x22c, p * p), n2_put_u32(car + 0x228, 0);
}

/* the physics knows no mass; that of an ordinary car */
static void as_body(loose_car *b)
{
    const uint32_t car = CAR; int i, k;
    axes(car, b->axis[0], b->axis[1], b->axis[2]), b->mass = 1200, b->inertia[0] = 1800, b->inertia[1] = 2000, b->inertia[2] = 500;
    memcpy(b->lo, g_lo, 12), memcpy(b->hi, g_hi, 12);
    for (k = 0; k < 3; k++) for (b->pos[k] = (float)D(POS + k), b->vel[k] = (float)D(VEL + k), b->spin[k] = 0, i = 0; i < 3; i++) b->spin[k] += b->axis[i][k] * (float)D(0x48 + i) * (i == 2 ? -1 : 1);
    memcpy(b->from, b->pos, 12);
}
/* the computer drives: the driver of World Racing 2 (rival.c) is shown a car of that game that goes like this one, and its wishes become pedals.
 * Ours: against each other N.I.C.E. 2's cars had drivers of their own, who know only its tracks */
static void favour(float grip) { g_me->favour = grip; }
static void think(wr2_rival *r, const wr2_track *t, const wr2_other *other, int n, int me, int go)
{
    const uint32_t car = CAR; static wr2_phys c; loose_car b = {0}; float w[3], arm; int i, k, behind = 0;
    memset(&c, 0, sizeof c), as_body(&b);
    c.mass = b.mass, c.grip = 1, c.drag = .8f, c.radius[0] = c.radius[1] = (float)D(WHEEL_RADIUS), c.slip[0] = .06f, c.slip_less[0] = 100, c.gear = n2_i16(car + 0x220), c.touching = (int)(U(FLAGS) & 15);
    for (k = 0; k < 3; k++) { c.pos[k] = b.pos[k], c.vel[k] = b.vel[k]; for (i = 0; i < 3; i++) c.m[k][i] = b.axis[i][k]; }
    for (i = 0; i < 3; i++) for (c.spin[i] = 0, k = 0; k < 3; k++) c.spin[i] += b.axis[i][k] * b.spin[k] * (i == 2 ? -1 : 1);
    for (arm = (g_hi[2] - 8) * .1f, k = 0; k < 3; k++) w[k] = b.axis[2][k] * arm;
    for (i = 0; i < 4; i++) {
        c.load[i] = c.mass * 9.81f / 4, c.wheel[i] = (float)D(0x8e) / (c.radius[0] * .1f), memcpy(c.wheel_vel[i], c.vel, 12);
        if (i < 2) for (k = 0; k < 3; k++) c.wheel_vel[i][k] += b.spin[(k + 1) % 3] * w[(k + 2) % 3] - b.spin[(k + 2) % 3] * w[(k + 1) % 3];
    }
    r->tyre = 1.8f /* measured: with it they lap about as fast as World Racing 2's cars of the same class; they hold that much */ * drive_holds(NULL, 1, 1, 0), wr2_rival_think(r, &c, t, other, n, me, go, 1.f / DRIVE_RATE);
    for (i = 0; i < n; i++) behind += i != me && !other[i].stranger && other[i].spot->laps * t->length + other[i].spot->along < other[me].spot->laps * t->length + other[me].spot->along;
    c.nitro = g_me->tank, c.hurt.heat = (float)D(HEAT);
    if (go) wr2_rival_boost(r, &c, behind, 1.f / DRIVE_RATE);
    if (g_me->turbine && !drive_n1old) c.boost = go && r->turbine;
    g_me->self.boost = c.boost, g_me->self.steer = c.want_steer, g_me->self.gas = c.gas, g_me->self.brake = go ? c.brake : 1;
}
static void pedals_self(void)
{
    const uint32_t car = CAR;
    n2_put_u32(0x4d3e3c, 0x10100), n2_put_f32(car + 0x174, fmaxf(-.6f, fminf(.6f, g_me->self.steer))), n2_put_f32(car + 0x2b8, 0.5), n2_put_f32(car + 0x2c0, 0.5);
    if (g_me->foreign) n2_put_u32(0x4d3e3c, 0x10000), n2_put_f32(car + 0x2c0, g_me->hand ? -0.5 : 0.5); else if (n2_i16(car + 0x220) < 1) n2_put_i16(car + 0x220, 1);
    n2_put_i16(car + 0x3d8, 0), n2_put_f32(car + 0x228, g_me->self.gas), n2_put_f32(car + 0x22c, g_me->self.brake);
}

/* nitro. N.I.C.E. 2's own ("launch control", car +0x2b8 < 0): three times the engine's and the clutch's force, all of the gas; it heats the engine (+0x280) and
 * may last as long as that stands it, above 0.8 it breaks. Ours: it takes from a tank as in World Racing 2, 13 s a filling, so that a race's rules hold for
 * the cars of both games; and if nothing can break it stops at 0.8 and waits for 0.5,
 * where that game's own drivers begin again; those here always do */
static float *nitro(void) { return &g_me->tank; }
static void burn(int want, int self)
{
    const uint32_t car = CAR; const float heat = (float)D(HEAT);
    g_me->hot = (self || !g_me->hurt.on) && (heat > .8f || (g_me->hot && heat > .5f));
    if ((g_me->burns = want && g_me->tank > 0 && !g_me->hot)) g_me->tank = fmaxf(0, g_me->tank - .075f / DRIVE_RATE);
    n2_put_f32(car + 0x2b8, g_me->burns ? -0.5 : 0.5);
}
static void look(drive_pose *p)
{
    const uint32_t car = CAR; int i, k;
    p->turbine = g_me->turbine && !drive_n1old, p->nitro = p->turbine ? g_me->turbo.spool / 8 : g_me->tank, p->boost = g_me->burns, p->hot = g_me->hot, axes(car, p->axis[0], p->axis[1], p->axis[2]);
    for (k = 0; k < 3; k++) p->pos[k] = (float)D(POS + k), p->speed += (float)D(VEL + k) * p->axis[2][k];
    for (i = 0; i < 4; i++) p->spring[i] = (float)(D(0x55 + i) + D(WHEEL_RADIUS)), p->turn[i] = g_turn[i], p->kind[i] = g_kind[i];
    p->steer = (float)D(0x5f), p->rpm = (float)D(RPM), p->gear = n2_i16(car + 0x220), p->touching = U(FLAGS) & 15, p->scraping = (U(FLAGS) & 0x800) != 0, p->pace = (float)D(0x8e), p->object = g_touch.object, p->mat = g_touch.mat;
}
/* its table of surfaces is one for all wheels: the wet takes from it what it takes under the four of them on average */
static void wetted(void)
{
    const uint32_t car = CAR; float r[3], f[3], at[3], x[2] = {0}, pace = 0; int i, k;
    axes(car, r, NULL, f);
    for (k = 0; k < 3; k++) pace += (float)D(VEL + k) * (float)D(VEL + k);
    for (pace = sqrtf(pace), i = 0; i < 4; i++) { for (k = 0; k < 3; k++) at[k] = (float)D(POS + k) + r[k] * (i & 1 ? 7 : -7) + f[k] * (i & 2 ? -13 : 13); x[0] += .25f * drive_holds(at, 1, 1, pace), x[1] += .25f * drive_holds(at, 0, 1, pace); }
    for (i = 0; i < GROUND_KINDS; i++) n2_put_f32(SURFACES + 24u * i + 16, g_surface[i][4] * x[i != GROUND_ROAD]);
}
static int step(const drive_input *in)
{
    const uint32_t car = CAR; float before[4]; int i, k, bad = 0;
    for (i = 0; i < 4; i++) before[i] = (float)D(0x64 + i);
    parts_in(), wetted();
    const int turbine = g_me->turbine && !drive_n1old, was = g_me->turbo.on;
    if (turbine) {                           /* N.I.C.E. 1's: what another computer reckons is told only whether it drives */
        if (!in && g_me->foreign) g_me->turbo.on = g_me->self.boost, g_me->turbo.spool = g_me->turbo.on ? 8 : 0;
        else n1_turbo_step(&g_me->turbo, in ? in->nitro : g_me->self.boost, in != NULL, 1.f / DRIVE_RATE);
        if (g_me->hurt.dead) g_me->turbo.on = 0;
        if (was && !g_me->turbo.on) n2_put_i16(car + 0x220, (int16_t)(n2_i16(car + 0x222) < 5 ? n2_i16(car + 0x222) : 5));      /* as there: it goes on in fifth */
        if (was != g_me->turbo.on) printf("turbine: car %d %s at %.0f km/h\n", (int)(g_me - g_all), g_me->turbo.on ? "drives" : "off", D(0x8e) * 3.6);
    }
    if (in) pedals(in); else pedals_self();
    if (turbine) {
        g_me->burns = g_me->turbo.on, n2_put_f32(car + 0x2b8, 0.5);
        if (g_me->turbo.on) n2_put_u32(0x4d3e3c, 0x10000), n2_put_i16(car + 0x220, 0), n2_put_i16(car + 0x3d8, 0), n2_put_f32(car + 0x228, 0), n2_put_f32(car + 0x174, n2_f32(car + 0x174) * N1_TURBO_STEER);
    } else burn((in ? in->nitro : g_me->self.boost) && !g_me->hurt.dead, !in);
    if (g_me->hurt.dead) n2_put_f32(car + 0x228, 0.0);
    if (drive_hexed) {                       /* that game's weapons: oil, nitro and the motor manager are in its physics */
        const drive_hex *h = drive_hexed;
        if (h->grip < 1) SET(0x6f, .01);
        n2_put_f32(car + 0x174, (h->dead ? (float)D(0x5f) : n2_f32(car + 0x174)) * (h->dead ? 1 : h->steer)), n2_put_f32(car + 0x228, h->dead || (h->limit > 0 && D(0x8e) > h->limit) ? 0 : h->forced ? 1 : n2_f32(car + 0x228) * h->gas), n2_put_f32(car + 0x22c, n2_f32(car + 0x22c) * h->brake);
        if (h->forced) SET(0x141, .01);
    }
    SET(0xaf, 0.0);                          /* that clock would put the car onto the track again: done below */
    n2_put_f32(TIME, F(n2_f32(TIME) + 1.0 / DRIVE_RATE));
    if (n2_f32(TIME) > 3600) n2_put_f32(TIME, 0);
    n2_physics_step(CAR, 1.f / DRIVE_RATE), parts_out();
    if (turbine && g_me->turbo.on && U(FLAGS) & 15) {        /* its thrust, along the car while it has a wheel down */
        float r[3], f[3], v = 0; axes(car, r, NULL, f);
        for (i = 0; i < 3; i++) v += f[i] * (float)D(VEL + i);
        for (i = 0; i < 3; i++) SET(VEL + i, D(VEL + i) + f[i] * n1_turbo_push(v) / DRIVE_RATE);
    }
    for (i = 0; i < 3; i++) if (!(fabs(D(POS + i)) < 1e5) || !(fabs(D(VEL + i)) < 1e3) || !(fabs(D(0x48 + i)) < 1e3)) bad = 1;
    for (i = 0; i < 9; i++) if (!(fabs(D(ROT + i)) < 1.1)) bad = 1;
    if (bad || D(POS + 1) < -4000) return 0;             /* out of the world */
    for (i = 0; i < 4; i++) {
        double turn = 0, d = D(0x64 + i) - before[i]; int slot = I4(0xc2 + 4 * i);
        for (k = 0; k < 3; k++) turn += D(VEL + k) * D(ROT + 2 + 3 * k);
        turn = i > 1 && U(FLAGS) & 0x400 ? D(0x69) : turn, turn *= 10.0 / DRIVE_RATE / D(WHEEL_RADIUS);
        g_me->rolls[i] = (float)(d + 6.28318530717958647692 * floor((turn - d) / 6.28318530717958647692 + .5)) * DRIVE_RATE, g_turn[i] += g_me->rolls[i] / DRIVE_RATE;          /* the physics keeps it below one turn */
        g_kind[i] = U(FLAGS) & 1u << i ? n2_i16(POLYS + 76u * (uint32_t)(slot & 15) + 2) : -1;
    }
    for (i = 0; i < 4; i++) if (fabsf(g_turn[i]) > 6e3f) g_turn[i] = fmodf(g_turn[i], 6.2831853f);
    return 1;
}
static void push(const float move[3], const float vel[3], const float spin[3], const float at[3], const float hard[3])
{
    const uint32_t car = CAR; float a[3][3]; int i, k; double x;
    for (axes(car, a[0], a[1], a[2]), k = 0; k < 3; k++) SET(POS + k, D(POS + k) + move[k]), SET(VEL + k, D(VEL + k) + vel[k]);
    for (i = 0; i < 3; i++) { for (x = 0, k = 0; k < 3; k++) x += a[i][k] * spin[k]; SET(0x48 + i, D(0x48 + i) + x * (i == 2 ? -1 : 1)); }
    {   /* the same share of it as for World Racing 2's cars: 4 of 10 */
        const double from[3] = {at[0] - D(POS), at[1] - D(POS + 1), at[2] - D(POS + 2)}, dv[3] = {hard[0] * .4, hard[1] * .4, hard[2] * .4};
        blow(from, dv), struck(sqrt(dv[0] * dv[0] + dv[1] * dv[1] + dv[2] * dv[2]));
    }
}
/* sound, like: engines of World Racing 2, for those who want them */
static void noise(drive_noise *q)
{
    static const int as[5] = {0, 2, 2, 1, 0} /* GROUND_ -> as a surface sounds */, like[4] = {10, 10, 2, 2}; const uint32_t car = CAR; float r[3], u[3], f[3], side = 0, along; int i, k;
    for (axes(car, r, u, f), k = 0; k < 3; k++) q->pos[k] = (float)D(POS + k), q->vel[k] = (float)D(VEL + k), side += q->vel[k] * r[k];
    q->pace = (float)D(0x8e), q->revs = (float)D(RPM), q->top = (float)n2_f32(TYPE + 0x11c), q->sample_revs = 1000, q->gas = (float)n2_f32(car + 0x228), q->load = q->gas, q->brake = (float)n2_f32(car + 0x22c), q->loud = 1, q->gear = n2_i16(car + 0x220), q->runs = !g_me->hurt.dead, q->burst = g_me->hurt.burst != 0, q->grip = 1, q->boost = g_me->burns, q->turbine = g_me->turbine && !drive_n1old && g_me->turbo.on, memcpy(q->sound, like, sizeof like);
    q->folder = g_me->folder, q->engine = g_me->engine, q->horn = g_me->horn, q->tuned = g_me->tuned, q->drags = n2_f32(car + 0x25c) > 0 && strncmp(q->engine, "SOUNDS", 6) /* unknown to N.I.C.E. 1 */ ? fmaxf(0, fminf(1, (float)(-D(TORQUE_OUT) * 5 / n2_f32(car + 0x25c)))) : 0;
    along = q->pace > 3 ? asinf(fminf(1, fabsf(side) / q->pace)) * 57.3f : 0, along = fmaxf(0, fminf(1, (along - 8) / 14));
    for (i = 0; i < 4; i++) q->ground[i] = g_kind[i] < 0 || g_kind[i] > 4 ? -1 : as[g_kind[i]], q->slide[i] = q->ground[i] < 0 ? 0 : along, q->weight[i] = q->ground[i] < 0 ? 0 : .25f;
}
/* its own marks and dust are not in use: the same rules as for the cars of World Racing 2, from what is known of the wheels */
static int wheels(drive_wheel w[4], drive_scrape s[4])
{
    const uint32_t car = CAR; float a[3][3], pos[3], vel[3]; int i, k; drive_noise q;
    (void)s, noise(&q), axes(car, a[0], a[1], a[2]);
    for (k = 0; k < 3; k++) pos[k] = (float)D(POS + k), vel[k] = (float)D(VEL + k);
    for (i = 0; i < 4; i++) {
        drive_wheel *o = &w[i]; const float steer = i < 2 ? (float)D(0x5f) : 0, r = (float)D(WHEEL_RADIUS), x = i & 1 ? g_hi[0] - 1 : g_lo[0] + 1, z = i < 2 ? g_hi[2] - 8 : g_lo[2] + 8; float from[3], to[3], l, turned = g_me->rolls[i]; ground_hit h;
        if (g_kind[i] < 0) continue;
        for (k = 0; k < 3; k++) from[k] = pos[k] + a[0][k] * x + a[2][k] * z + a[1][k] * r * 2, to[k] = from[k] - a[1][k] * r * 4;
        if (!ground_ray(g_ground, from, to, &h) || h.object >= 0) continue;
        for (k = 0; k < 3; k++) o->at[k] = from[k] + (to[k] - from[k]) * h.t, o->normal[k] = h.normal[k], o->ahead[k] = a[2][k] * cosf(steer) + a[0][k] * sinf(steer);
        for (l = o->ahead[0] * h.normal[0] + o->ahead[1] * h.normal[1] + o->ahead[2] * h.normal[2], k = 0; k < 3; k++) o->ahead[k] -= l * h.normal[k];
        o->side[0] = o->normal[1] * o->ahead[2] - o->normal[2] * o->ahead[1], o->side[1] = o->normal[2] * o->ahead[0] - o->normal[0] * o->ahead[2], o->side[2] = o->normal[0] * o->ahead[1] - o->normal[1] * o->ahead[0];
        for (k = 0; k < 3; k++) o->slip[0] += vel[k] * o->side[k], o->slip[1] += vel[k] * o->ahead[k];
        o->slip[1] -= turned * r * .1f, o->touches = 1, o->surface = h.surface, o->tex = h.tex, o->width = 2, o->slide = fmaxf(q.slide[i], fmaxf(0, fminf(1, (fabsf(o->slip[1]) - 3) / 5))), o->spins = o->slide > .8f, o->burst = g_me->hurt.burst >> i & 1;
    }
    return 0;
}
static void wants(drive_state *s, int set)
{
    const uint32_t car = CAR;
    if (!s) { g_me->foreign = 0; return; }
    if (!set) { s->wants.steer = n2_f32(car + 0x174), s->wants.gas = n2_f32(car + 0x228), s->wants.brake = n2_f32(car + 0x22c), s->wants.hand = n2_f32(car + 0x2c0) < 0, s->wants.boost = g_me->burns, s->wants.gear = n2_i16(car + 0x220), s->wants.nitro = g_me->tank; return; }
    g_me->foreign = 1, g_me->self.steer = s->wants.steer, g_me->self.gas = s->wants.gas, g_me->self.brake = s->wants.brake, g_me->self.boost = s->wants.boost, g_me->hand = s->wants.hand, g_me->tank = s->wants.nitro;
    { const int most = n2_i16(car + 0x222), gear = s->wants.gear < -1 ? -1 : s->wants.gear > most ? most : s->wants.gear; if (n2_i16(car + 0x220) != gear) n2_put_i16(car + 0x220, (int16_t)gear); }
}
static void turn(const float axis[3][3]) { const uint32_t car = CAR; int i, k; for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) SET(ROT + 3 * k + i, axis[i][k]); }
const drive_physics drive_nice2 = {.wants = wants, .turn = turn, .wheels = wheels, .start = start, .place = place, .step = step, .look = look, .body = as_body, .push = push, .noise = noise, .who = who, .leave = leave, .favour = favour, .think = think, .damage = damage, .nitro = nitro, .tune = tune};
static double D8E(uint32_t car) { return D(0x8e); }      /* its pace */
/* s; 0 = the car cannot be read */
float drive_nice2_to_100(const char *game, const char *code)
{
    static const float at[3]; float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, s = 0; char why[300]; const ground *was = g_ground; const int me = (int)(g_me - g_all); drive_input in = {0};
    who(DRIVE_CARS);
    if (start(NULL, game, code, why, sizeof why)) for (place(at, m), in.pedal = 1; s < 30; s += 1.f / DRIVE_RATE) if (!step(&in) || D8E(CAR) >= 100 / 3.6) break;
    leave(), g_ground = was, who(me);
    return s > .5f && s < 30 ? s : s < 1 ? 0 : 30;
}
