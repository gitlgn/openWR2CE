/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see effects.h. Numbers as in the original unless it says own. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "effects.h"
#include "weather.h"
#define PUFFS 2048
#define SPARKS 1024
#define BITS 700
#define MARKS 4096
#define FLAMES 6000
#define GLOWS 9000                                       /* 6 a lamp */
#define BOARDS 8190
#define SHOTS 2400                                       /* 24 a shot */
#define SPRAYS 2000
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

typedef struct { float pos[3], vel[3] /* dm/s */, size, grow, life, age, turn, turning; uint8_t colour[3]; } puff;
typedef struct { float pos[3], vel[3] /* dm/s */, size, life; uint8_t colour[3], stone; } spark;
typedef struct { float pos[3], vel[3], corner[3][3], life; uint8_t colour[3], leaf; } bit;
typedef struct { float at[4][3] /* left, right at its start; left, right at its end */; uint8_t colour[4][4]; } mark;
typedef struct { int on /* 1 = has begun, 2 = has a direction */, last /* its newest piece, counted without end */; float at[3], ahead[3], normal[3], edge[2][3], now[2][3]; uint8_t colour[4], end[4]; } track;
typedef struct { track track[4]; float hot[4] /* s, 0 .. 4 */, dust[4], stone[4] /* pieces still to come */, was[4][3], spark, bit, smoke /* s until the engine's next */; int touched; } wheels;
static puff g_puff[PUFFS]; static spark g_spark[SPARKS]; static bit g_bit[BITS]; static mark g_mark[MARKS]; static int g_npuffs, g_nsparks, g_nbits, g_nmarks;
typedef struct { float size, to /* the nitro flame, 0 .. 1 */, pop, pop_to /* the one at a change of gear */; } exhaust;
static exhaust g_exhaust[DRIVE_CARS];
static wheels g_wheels[DRIVE_CARS]; static effect_corner g_out[EFFECT_CORNERS], g_flame[FLAMES]; static int g_nflame, g_nglow; static effect_corner g_glow[GLOWS], g_board[BOARDS]; static int g_nboard; static uint32_t g_chance = 1;
typedef struct { float pos[3], vel[3] /* dm/s */, size, grow /* dm/s */, life, age, strong; int drop; } spray;
static spray g_spray[SPRAYS]; static int g_nsprays, g_wait; static struct { float mist[4], drops[4], ring[4]; } g_wet[DRIVE_CARS];

#define BURNERS EFFECT_BURNERS
typedef struct { float pos[3], vel[3] /* dm/s */, size, grow /* dm/s */, life, age, strong, heat, rise /* dm/s */; uint8_t colour[3], shape; } billow;
#define BILLOWS 1100
static billow g_billow[BILLOWS]; static int g_nbillows, g_rich; static struct { float burnt /* s, 0 = not on fire */, flame, smoke, at[3]; int dead; } g_burn[BURNERS]; static float g_dirt[DRIVE_CARS], g_snowed[DRIVE_CARS], g_bubble, g_flash /* a ball of fire just now */, g_flash_at[3];

static float chance(void) { g_chance = g_chance * 1664525u + 1013904223u; return (float)(g_chance >> 16) / 65536; }
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static uint8_t byte(float x) { return (uint8_t)(limit(x, 0, 1) * 255 + .5f); }

void effects_clear(void) { memset(g_exhaust, 0, sizeof g_exhaust), memset(g_wheels, 0, sizeof g_wheels), g_nbillows = g_nsprays = g_npuffs = g_nsparks = g_nbits = g_nmarks = g_nflame = 0, memset(g_burn, 0, sizeof g_burn), memset(g_dirt, 0, sizeof g_dirt), memset(g_snowed, 0, sizeof g_snowed), g_flash = 0; }

static void add_puff(const float *at, const float *vel /* m/s */, float size, float grow, float life, float r, float g, float b)
{
    puff *p; int k;
    if (g_npuffs == PUFFS) return;
    for (p = &g_puff[g_npuffs++], k = 0; k < 3; k++) p->pos[k] = at[k], p->vel[k] = vel ? vel[k] * 10 : 0;
    p->size = fminf(size, 15), p->grow = fminf(grow, 15), p->life = limit(life, .05f, 15), p->age = 0, p->turn = (chance() * 2 - 1) * 6.2831853f, p->turning = (chance() * 2 - 1) * .62831853f;
    p->colour[0] = byte(r), p->colour[1] = byte(g), p->colour[2] = byte(b);
}
static void add_bit(const float *at, const float *vel, const float *colour)
{
    bit *b; int i, k;
    if (g_nbits == BITS) return;
    for (b = &g_bit[g_nbits++], k = 0; k < 3; k++) for (b->pos[k] = at[k], b->vel[k] = vel[k] * 10, b->colour[k] = byte(colour[k]), i = 0; i < 3; i++) b->corner[i][k] = chance() - .5f;
    b->life = .5f, b->leaf = 0;
}
static void add_spark(const float *at, const float *vel, float size, float life, const float *colour, int stone)
{
    spark *s; int k;
    if (g_nsparks == SPARKS) return;
    for (s = &g_spark[g_nsparks++], k = 0; k < 3; k++) s->pos[k] = at[k], s->vel[k] = vel[k] * 10, s->colour[k] = byte(colour[k]);
    s->size = size, s->life = life, s->stone = (uint8_t)stone;
}

/* ---- water. As in the original the tyres throw spray in the rain and leave no marks and no smoke on hard ground; how it looks, and all about puddles, is our own */
static void add_spray(const float *at, const float *vel /* m/s */, float size, float grow, float life, float strong, int drop)
{
    spray *s = g_nsprays < SPRAYS ? &g_spray[g_nsprays++] : &g_spray[g_wait++ % SPRAYS]; int k;
    for (k = 0; k < 3; k++) s->pos[k] = at[k], s->vel[k] = vel[k] * 10;
    s->size = size, s->grow = grow, s->life = life, s->age = 0, s->strong = strong, s->drop = drop;
}
static void throw_water(int car, int i, const float *was, const drive_wheel *o, float dt)
{
    const weather *w = weather_now(); float way[3], fast, go[3], at[3], v[3], pool, part, far_; const float lies = w->wet + w->white * (o->hard ? .8f : 1.2f); int k;
    if (lies <= .02f || (!o->hard && w->white <= .02f)) return;
    for (k = 0; k < 3; k++) way[k] = o->at[k] - was[k];
    fast = sqrtf(dot(way, way)) / dt * .1f;              /* m/s */
    if (fast < 2 || fast > 150) return;
    for (k = 0; k < 3; k++) go[k] = way[k] / (fast * 10 * dt);
    pool = o->hard && o->normal[1] > .98f ? weather_puddle(o->at[0], o->at[2]) : 0, far_ = car ? .6f : 1;
    for (g_wet[car].mist[i] += dt * lies * limit((fast - 4) / 26, 0, 1.4f) * 46 * far_ * (1 + pool); g_wet[car].mist[i] >= 1; g_wet[car].mist[i]--) {        /* a plume behind it, drawn along by the car */
        const float s = chance() * 2 - 1, up = .5f + 1.6f * chance(), f = .25f + .3f * chance();
        for (part = chance(), k = 0; k < 3; k++) at[k] = was[k] + way[k] * part + o->normal[k] * (.5f + chance()) + o->side[k] * s * .8f, v[k] = go[k] * fast * f + o->normal[k] * up * (1 + fast * .035f) + o->side[k] * s * (.5f + fast * .03f);
        add_spray(at, v, 1.1f + chance(), 6 + fast * .16f, .45f + .5f * chance(), (.10f + .10f * chance()) * limit(fast / 25, .3f, 1.2f) * (.5f + .5f * lies), 0);
    }
    if (!o->hard) return;
    for (g_wet[car].drops[i] += dt * limit(fast, 0, 45) * (w->wet * 1.2f + pool * 22) * far_; g_wet[car].drops[i] >= 1; g_wet[car].drops[i]--) {               /* out of a puddle to both sides, a flat sheet that tears */
        const float s = chance() < .5f ? -1.f : 1.f, out = (pool > .1f ? .16f + .20f * chance() : .06f * chance()) * fast, up = (.05f + .12f * chance()) * fast + .8f, f = (.15f + .5f * chance()) * fast;
        for (part = chance(), k = 0; k < 3; k++) at[k] = was[k] + way[k] * part + o->side[k] * s * o->width * .5f + o->normal[k] * .3f, v[k] = o->side[k] * s * out + o->normal[k] * up + go[k] * f;
        { const float big = chance(); add_spray(at, v, .035f + .09f * big * big * (1 + pool), 0, .35f + .45f * chance(), .35f + .25f * chance(), 1); }
        if (pool > .15f && chance() < .28f) add_spray(at, v, .9f + .8f * chance(), 9 + fast * .15f, .3f + .3f * chance(), .30f * pool + .08f, 0);
    }
    if (pool > .1f && (g_wet[car].ring[i] -= dt) <= 0) weather_ring(o->at[0], o->at[2], pool * limit(fast / 12, .25f, 1)), g_wet[car].ring[i] = .10f;
}

/* ---- dense smoke, dust, steam and fire: our own, in the original there are only the light puffs above */
void effects_rich(int on) { g_rich = on; if (!on) g_nbillows = 0, g_flash = 0; }
static void add_billow(const float *at, const float *vel /* m/s */, float size, float grow, float life, float strong, float heat, float rise, const float *colour)
{
    billow *b; int k;
    if (!g_rich || g_nbillows == BILLOWS) return;
    for (b = &g_billow[g_nbillows++], k = 0; k < 3; k++) b->pos[k] = at[k], b->vel[k] = vel ? vel[k] * 10 : 0, b->colour[k] = byte(colour[k]);
    b->size = size, b->grow = grow, b->life = life, b->age = 0, b->strong = strong, b->heat = heat, b->rise = rise, b->shape = (uint8_t)(chance() * 32);
}
static void around(const float *at, float r, float *p) { int k; for (k = 0; k < 3; k++) p[k] = at[k] + (chance() + chance() - 1) * r; }
static const float g_soot[3] = {.13f, .12f, .115f}, g_steam[3] = {.86f, .87f, .88f};
void effects_crash(int car, const float at[3], const float vel[3], float hard, const float dust[3])
{
    static const float glow[3] = {1, .627f, .251f}; float p[3], v[3]; int i, k; const float much = limit((hard - 3) / 14, 0, 1.4f), far_ = car ? .6f : 1;
    if (!g_rich || much <= 0) return;
    for (i = (int)(12 + 90 * much * far_); i > 0; i--) {     /* a shower of sparks, most of them forward */
        for (around(at, 3, p), k = 0; k < 3; k++) v[k] = vel[k] * (.2f + .7f * chance()) + (chance() + chance() - 1) * (4 + 9 * much) + (k == 1) * 4 * chance();
        add_spark(p, v, .5f + .3f * chance(), .4f + .7f * chance(), glow, 0);
    }
    for (i = (int)(3 + 9 * much * far_); i > 0; i--) {       /* what was on the car and on the road */
        for (around(at, 7, p), k = 0; k < 3; k++) v[k] = vel[k] * .35f * chance() + (chance() - .5f) * 5 + (k == 1) * 1.2f;
        add_billow(p, v, 3 + 3 * chance(), 9 + 12 * much * chance(), 1.1f + 1.4f * chance(), .20f + .22f * much, 0, 3, dust);
    }
}
static void blast(const float *at, const float *vel)
{
    float p[3], v[3]; int i, k; static const float glow[3] = {1, .55f, .2f};
    for (i = 0; i < 34; i++) {
        for (around(at, 6, p), k = 0; k < 3; k++) v[k] = vel[k] * .7f + (chance() + chance() - 1) * 9 + (k == 1) * (2 + 5 * chance());
        add_billow(p, v, 4 + 4 * chance(), 16 + 14 * chance(), .8f + 1.5f * chance(), .75f, 1, 26, g_soot);
    }
    for (i = 0; i < 120; i++) { for (k = 0; k < 3; k++) v[k] = vel[k] * .6f + (chance() + chance() - 1) * 17 + (k == 1) * 9 * chance(); add_spark(at, v, .8f, .6f + 1.1f * chance(), glow, 0); }
    g_flash = 1, memcpy(g_flash_at, at, 12);
}
void effects_blast(const float at[3], const float vel[3])
{
    float p[3], v[3]; int i, k;
    if (g_rich) { blast(at, vel); return; }
    for (i = 0; i < 40; i++) { static const float glow[3] = {1, .55f, .2f}; for (k = 0; k < 3; k++) v[k] = vel[k] * .6f + (chance() + chance() - 1) * 14 + (k == 1) * 6 * chance(); add_spark(at, v, .8f, .5f + chance(), glow, 0); }
    for (i = 0; i < 12; i++) { const float x = .15f + .2f * chance(); around(at, 8, p), add_puff(p, NULL, 8, 12, 1.5f, x, x, x); }
}
void effects_zap(const float at[3], float wide, int n)
{
    static const float blue[3] = {.45f, .7f, 1}; float p[3], v[3]; int k;
    while (n-- > 0) { for (around(at, wide, p), k = 0; k < 3; k++) v[k] = (chance() + chance() - 1) * 6; add_spark(p, v, .5f, .15f + .3f * chance(), blue, 0); }
}
void effects_trail(const float at[3], const float back[3], int smokes)
{
    static const float grey[3] = {.62f, .61f, .60f}, glow[3] = {1, .6f, .25f}; float v[3]; int k;
    for (k = 0; k < 3; k++) v[k] = back[k] + (chance() - .5f) * 2;
    add_spark(at, v, .7f, .12f, glow, 0);
    if (!smokes) return;
    if (g_rich) add_billow(at, NULL, 1.2f, 7, 1.1f + .5f * chance(), .30f, 0, 4, grey); else add_puff(at, NULL, 1.5f, 5, .8f, .6f, .6f, .6f);
}
void effects_burn(int car, const float at[3], const float vel[3], const wr2_damage *h, int wet, float dt)
{
    const float bad = h ? limit((h->motor - 72) / 28, 0, 1) : 0, fast = sqrtf(dot(vel, vel)); const int dead = h && h->dead; float p[3], v[3], fire; int k;
    memcpy(g_burn[car].at, at, 12);
    if (!dead) g_burn[car].burnt = 0; else if (!g_burn[car].dead && !wet) blast(at, vel), g_burn[car].burnt = .01f;
    g_burn[car].dead = dead;
    if (!g_rich || (bad <= 0 && !dead)) return;
    if (g_burn[car].burnt > 0) g_burn[car].burnt = wet ? 0 : g_burn[car].burnt + dt;
    fire = g_burn[car].burnt > 0 ? limit(g_burn[car].burnt * .8f, .35f, 1) * limit((45 - g_burn[car].burnt) / 12, 0, 1) : 0;       /* it burns itself out */
    for (g_burn[car].flame += dt * 42 * fire * (car ? .7f : 1); g_burn[car].flame >= 1; g_burn[car].flame--) {
        for (around(at, 5.5f, p), p[1] = at[1] - 1 + 2 * chance(), k = 0; k < 3; k++) v[k] = vel[k] * .8f + (chance() - .5f) * 1.5f;
        add_billow(p, v, 1.8f + 1.8f * chance(), 3, .35f + .45f * chance(), .85f, .55f + .4f * chance(), 34 + 20 * chance(), g_soot);
    }
    for (g_burn[car].smoke += dt * (dead ? 6 + 9 * fire : bad * 20) * (1 + fast * .09f) * (car ? .7f : 1); g_burn[car].smoke >= 1; g_burn[car].smoke--) {        /* first steam, then soot */
        const float s = dead ? 1 : bad * bad; float tone[3];
        for (around(at, 3.5f, p), p[1] = at[1] + (fire > 0 ? 6 : 1), k = 0; k < 3; k++) v[k] = vel[k] * (.35f + .5f * chance()) + (chance() - .5f) * 1.2f, tone[k] = g_steam[k] + (g_soot[k] - g_steam[k]) * s;
        add_billow(p, v, 2.2f + 2 * chance(), 6 + 7 * chance() + fast * .1f, 1.8f + (dead ? 3.2f : 1.4f) * chance(), (dead ? .50f : .12f + .35f * bad) * (.7f + .5f * chance()), 0, wet ? 14 : 22 + 12 * fire, tone);
    }
}
void effects_splash(const float at[3], const float vel[3], float hard, float size)
{
    const float much = limit(hard / 14, .1f, 1.8f); float v[3], p[3]; int i, k;
    if (!g_rich) return;
    for (i = (int)(70 + 420 * much * limit(size / 20, .1f, 1)); i > 0; i--) {     /* a crown that leans the way it went */
        const float a = 6.2831853f * chance(), out = (.35f + .65f * chance()), r = size * (.35f + .35f * chance()), up = hard * (.25f + .75f * chance() * chance()); const float d[2] = {sinf(a), cosf(a)}, big = chance();
        p[0] = at[0] + d[0] * r, p[1] = at[1] + .3f, p[2] = at[2] + d[1] * r, v[0] = d[0] * out * (1.5f + hard * .32f) + vel[0] * .30f, v[1] = 1 + up * .8f, v[2] = d[1] * out * (1.5f + hard * .32f) + vel[2] * .30f;
        add_spray(p, v, .06f + .16f * big * big, 0, .5f + v[1] * .16f, .45f + .35f * chance(), 1);
        if (i % 12 == 0) { for (k = 0; k < 3; k++) v[k] *= .7f; add_spray(p, v, 1.5f + 2 * chance(), 10 + 8 * much, .4f + .6f * chance(), .10f + .10f * chance(), 0); }
    }
    for (i = (int)(9 + 14 * much); i > 0; i--) {         /* white water: torn columns that go up and fall back */
        static const float foam[3] = {.80f, .86f, .88f}; const float a = 6.2831853f * chance(), r = size * (.2f + .45f * chance());
        p[0] = at[0] + sinf(a) * r, p[1] = at[1] + .5f, p[2] = at[2] + cosf(a) * r, v[0] = sinf(a) * (1 + hard * .16f) + vel[0] * .25f, v[1] = 1 + hard * .45f * (.3f + chance()), v[2] = cosf(a) * (1 + hard * .16f) + vel[2] * .25f;
        add_billow(p, v, 2.5f + 3 * chance(), 7 + 7 * much, .5f + .55f * chance(), .42f, 0, -14, foam);
    }
}
void effects_hull(const float (*line)[2], int n, float level, const float middle[3], const float vel[3], float hard, float dt)
{
    static float left; float p[3], v[3], round = 0; int i;
    if (!g_rich || n < 2 || hard < .3f) return;
    for (i = 0; i < n; i++) round += hypotf(line[(i + 1) % n][0] - line[i][0], line[(i + 1) % n][1] - line[i][1]);
    for (left += fminf(round * hard / 16 * dt * 6, 60); left >= 1; left--) {          /* six times as many as there, but smaller */
        const int a = (int)(chance() * n) % n, b = (a + 1) % n; const float t = chance(), high = (.25f + chance()) * (1 + .25f * sqrtf(hard)), big = chance();
        p[0] = line[a][0] + (line[b][0] - line[a][0]) * t, p[1] = level + .1f, p[2] = line[a][1] + (line[b][1] - line[a][1]) * t;
        v[0] = (p[0] - middle[0]) * .1f * (.75f + .5f * chance()) + vel[0] * .5f, v[1] = high * 1.5f, v[2] = (p[2] - middle[2]) * .1f * (.75f + .5f * chance()) + vel[2] * .5f;
        add_spray(p, v, .05f + .1f * big * big, 0, .3f + .3f * chance(), .55f, 1);
        if (chance() < .22f) add_spray(p, v, 1 + chance(), 9, .4f + .4f * chance(), .22f, 0);
    }
}
void effects_bubbles(const float at[3], float much, float dt)
{
    float p[3], v[3];
    if (!g_rich) return;
    for (g_bubble += dt * 26 * much; g_bubble >= 1; g_bubble--) {
        p[0] = at[0] + (chance() + chance() - 1) * 11, p[1] = at[1] + .2f, p[2] = at[2] + (chance() + chance() - 1) * 11, v[0] = chance() - .5f, v[1] = .8f + 1.2f * chance(), v[2] = chance() - .5f;
        add_spray(p, v, .08f + .1f * chance(), 0, .25f + .2f * chance(), .6f, 1), add_spray(p, v, .8f + chance(), 5, .5f, .22f, 0);
    }
}
void effects_leaves(const float at[3], float size, int n, int bare)
{
    float p[3], v[3], tone[3]; int i, k;
    while (n-- > 0 && g_nbits < BITS) {
        const float l = .6f + .7f * chance(), dry = chance();
        around(at, size, p), v[0] = (chance() - .5f) * 3, v[1] = bare ? 1 + 4 * chance() : (chance() - .6f) * 2, v[2] = (chance() - .5f) * 3;
        tone[0] = (bare ? .50f : .20f + .22f * dry) * l, tone[1] = (bare ? .38f : .30f + .06f * dry) * l, tone[2] = (bare ? .24f : .10f) * l;
        add_bit(p, v, tone), g_bit[g_nbits - 1].life = bare ? .7f + .5f * chance() : 1.2f + 1.6f * chance();
        for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) g_bit[g_nbits - 1].corner[i][k] *= bare ? .7f : .9f;
        g_bit[g_nbits - 1].leaf = !bare;
    }
}
static int g_jet; static struct { float at[3], colour[3]; } g_jetlight[16]; static int g_njetlights;
int effects_lights(effect_light *o, int most)
{
    static uint32_t t; int i, k, n = 0, j; struct { float at[3]; int n; } c[4] = {{{0}, 0}}; const float now = (float)(t++ % 100000) * .13f;
    for (i = 0; i < g_njetlights && n < most; i++) memcpy(o[n].at, g_jetlight[i].at, 12), memcpy(o[n].colour, g_jetlight[i].colour, 12), o[n++].reach = 110;
    if (!g_rich) return n;
    if (g_flash > .02f && n < most) { const float f = g_flash * g_flash * 900; o[n].reach = 700, o[n].colour[0] = f, o[n].colour[1] = f * .5f, o[n].colour[2] = f * .16f, memcpy(o[n].at, g_flash_at, 12), o[n++].at[1] += 8; }
    for (i = 0; i < BURNERS && n < most; i++) if (g_burn[i].burnt > 0 && g_burn[i].burnt < 45) {
        const float f = limit((45 - g_burn[i].burnt) / 12, 0, 1) * 60 * (.75f + .16f * sinf(now * 1.9f + i) + .13f * sinf(now * 4.3f + i * 2)); o[n].reach = 330, o[n].colour[0] = f, o[n].colour[1] = f * .42f, o[n].colour[2] = f * .11f, memcpy(o[n].at, g_burn[i].at, 12), o[n++].at[1] += 9;
    }
    for (i = 0; i < g_nsparks; i++) if (!g_spark[i].stone) {         /* up to four swarms of sparks */
        for (j = 0; j < 4 && c[j].n; j++) { const float d[3] = {g_spark[i].pos[0] - c[j].at[0] / c[j].n, g_spark[i].pos[1] - c[j].at[1] / c[j].n, g_spark[i].pos[2] - c[j].at[2] / c[j].n}; if (dot(d, d) < 900) break; }
        if (j < 4) for (c[j].n++, k = 0; k < 3; k++) c[j].at[k] += g_spark[i].pos[k];
    }
    for (j = 0; j < 4 && n < most; j++) if (c[j].n > 5) { const float f = fminf(c[j].n * .35f, 22); for (k = 0; k < 3; k++) o[n].at[k] = c[j].at[k] / c[j].n; o[n].at[1] += 2, o[n].reach = 170, o[n].colour[0] = f, o[n].colour[1] = f * .55f, o[n++].colour[2] = f * .2f; }
    return n;
}
void effects_soil(int car, float much) { much = limit(much, 0, 1), g_snowed[car] = much * weather_now()->white, g_dirt[car] = much - g_snowed[car]; }
float effects_snowed(int car) { return g_snowed[car]; }
float effects_dirt(int car) { return g_dirt[car]; }
void effects_wash(int car, float much) { g_dirt[car] = limit(g_dirt[car] - much, 0, 1), g_snowed[car] = limit(g_snowed[car] - much, 0, 1); }

int effects_spray(const float at[3])
{
    int i, n = 0;
    for (i = 0; i < g_nsprays; i++) { const spray *s = &g_spray[i]; const float d[3] = {s->pos[0] - at[0], s->pos[1] - at[1], s->pos[2] - at[2]}, r = s->size + s->grow * s->age + 3; n += dot(d, d) < r * r; }
    return n;
}

/* ---- tyres */
static void new_mark(track *t, const float *at, const float *normal, const float *ahead, float half, const uint8_t *colour)
{
    mark *m; float a[3]; int k;
    cross(normal, ahead, a);
    if (t->on == 1) for (t->on = 2, k = 0; k < 3; k++) t->edge[0][k] = t->at[k] - a[k] * half, t->edge[1][k] = t->at[k] + a[k] * half;
    m = &g_mark[g_nmarks % MARKS], t->last = g_nmarks++;
    if (g_nmarks >= 2 * MARKS) g_nmarks -= MARKS;        /* only its remainder and whether the ring is full count */
    memcpy(m->at, t->edge, 24), memcpy(m->colour[0], t->end, 4), memcpy(m->colour[1], t->end, 4), memcpy(m->colour[2], colour, 4), memcpy(m->colour[3], colour, 4);
    for (k = 0; k < 3; k++) m->at[2][k] = t->edge[0][k] = at[k] - a[k] * half, m->at[3][k] = t->edge[1][k] = at[k] + a[k] * half;
    memcpy(t->end, colour, 4), memcpy(t->at, at, 12), memcpy(t->ahead, ahead, 12), memcpy(t->normal, normal, 12);
}
static void draw_mark(track *t, const drive_wheel *w, float strength, const float *colour)
{
    float at[3], d[3], a[3], l, half = w->width * .5f * 1.067f; uint8_t c[4]; int k;
    if (strength <= 0) {
        if (t->on == 2) { mark *m = &g_mark[t->last % MARKS]; if (!memcmp(m->at[2], t->edge, 24)) m->colour[2][3] = m->colour[3][3] = 0; }      /* it fades out, if it is still there */
        t->on = 0;
        return;
    }
    for (k = 0; k < 3; k++) at[k] = w->at[k] + w->normal[k] * .1f, d[k] = at[k] - t->at[k], c[k] = byte(colour[k]);
    c[3] = byte(strength);
    if (t->on && dot(d, d) > 1600) t->on = 0;            /* own: it was put somewhere else */
    if (!t->on) { t->on = 1, memcpy(t->at, at, 12), memcpy(t->normal, w->normal, 12), memset(t->ahead, 0, 12), memcpy(t->end, c, 4), t->end[3] = 0; return; }
    for (l = dot(d, w->normal), k = 0; k < 3; k++) a[k] = d[k] - l * w->normal[k];
    if ((l = sqrtf(dot(a, a))) < 1) return;
    for (k = 0; k < 3; k++) a[k] /= l;
    if (l >= 8 || t->on == 1 || dot(a, t->ahead) < .95f || dot(w->normal, t->normal) < .98f) { new_mark(t, at, w->normal, a, half, c), memcpy(t->now, t->edge, 24); return; }
    for (cross(w->normal, a, d), k = 0; k < 3; k++) t->now[0][k] = at[k] - d[k] * half, t->now[1][k] = at[k] + d[k] * half;
}
void effects_wheels(int car, const drive_wheel w[4], float dt)
{
    static const float black[3]; wheels *q = &g_wheels[car]; int i, k;
    for (i = 0; i < 4; i++) {
        const drive_wheel *o = &w[i]; float strength = 0, fast, half = o->width / 2; const float *colour = black;
        if (!o->touches) { q->touched &= ~(1 << i), q->hot[i] = fmaxf(0, q->hot[i] - dt), draw_mark(&q->track[i], o, 0, black); continue; }
        if (!(q->touched >> i & 1)) memcpy(q->was[i], o->at, 12), q->touched |= 1 << i;
        if (o->hard && o->slide > .5f && weather_now()->wet + weather_now()->white < .3f) strength = fminf(.7f, (o->slide - .4f) * 1.6666f);
        if (strength > .65f && o->spins) {               /* the tyre smokes */
            q->hot[i] = fminf(4, q->hot[i] + dt);
            add_puff(o->at, NULL, .5f * (.8f + (1.5f + 3 * chance()) * o->width * .5f), 2 * q->hot[i], q->hot[i] * .25f * (2 + 6 * chance()), .847f, .847f, .847f);
        } else q->hot[i] = fmaxf(0, q->hot[i] - dt);
        { float half_[3]; if (!o->hard && o->soft) for (strength = .25f, colour = half_, k = 0; k < 3; k++) half_[k] = o->colour[k] / 2; if (weather_now()->white > .3f) { static const float pressed[3] = {.36f, .38f, .42f}; strength = (o->hard ? .34f : .28f) * weather_now()->white, colour = pressed; }      /* every wheel leaves its track in the snow */
            draw_mark(&q->track[i], o, strength, colour); }
        throw_water(car, i, q->was[i], o, dt);
        fast = hypotf(o->slip[0], o->slip[1]);
        {   /* dirt: the more there is, the slower it grows (the original's rule). Ours: rolling over soft or stony ground is enough, most of it after two minutes there but never more than a quarter, which is patches and streaks with the paint between them (owner's word: no car covered all over), and a clean road takes it off again, half in two or three minutes */
            const float d[3] = {o->at[0] - q->was[i][0], o->at[1] - q->was[i][1], o->at[2] - q->was[i][2]}, roll = fminf(60, sqrtf(dot(d, d)) * .1f / dt), clean = fmaxf(0, 1 - sqrtf(g_dirt[car] / .25f));
            if (o->dirty > 0) g_dirt[car] = limit(g_dirt[car] + (roll * .00005f + fminf(fast, 30) * .00012f) * o->dirty * clean * (1 - .9f * fmaxf(weather_now()->white, (float)o->snow)) /* frozen and covered */ * dt, 0, 1);
            else g_dirt[car] -= g_dirt[car] * fminf(roll / 30, 1) * .0012f * dt;
            {   /* snow sticks to the back and the sides, quicker beside the road; most of it after a minute or so. Where none lies it melts, in the rain sooner */
                const weather *w = weather_now(); const float s = g_snowed[car], white = fmaxf(w->white, o->snow ? .9f : 0);
                g_snowed[car] = limit(s + dt * (white > .3f ? roll / 30 * white * (o->snow ? .024f /* such stretches are short */ : o->hard ? .007f : .012f) * (1 - s) : -.006f - .02f * w->rain), 0, 1);
            }
            if (o->hard && weather_now()->rain > 0) effects_wash(car, .0015f * weather_now()->rain * dt);
        }
        if (o->dust > 0 && fast > 0 && weather_now()->wet + weather_now()->white < .5f) {                   /* the more it slides over the ground, the more of it flies; rolling raises none */
            for (q->dust[i] += fminf(8, fast * o->dust * 3 * dt); q->dust[i] >= 1; q->dust[i]--) {
                const float part = chance(), s = (o->slip[0] + (chance() * 2 - 1) * .4f * fast) * .5f, u = chance() * fast * .025f, f = (o->slip[1] - chance() * .1f * fast) * .5f; float at[3], v[3];
                for (k = 0; k < 3; k++) at[k] = q->was[i][k] + (o->at[k] - q->was[i][k]) * part, v[k] = s * o->side[k] + u * o->normal[k] + f * o->ahead[k];
                add_puff(at, v, (.5f + chance()) * (half + 1), 4, .5f + 1.5f * chance(), o->colour[0] + chance() * .059f, o->colour[1] + chance() * .059f, o->colour[2] + chance() * .059f);
            }
        }
        if (o->stones && fast * .5f > 1) {
            for (q->stone[i] += fminf(4, fast * 5 * dt); q->stone[i] >= 1; q->stone[i]--) {
                const float out = (.3f * chance() - .15f) * fast * .5f, u = (.1f + .15f * chance()) * fast * .5f, x = chance() * 2 - 1, z = chance() - .5f; float at[3], v[3];
                for (k = 0; k < 3; k++) at[k] = o->at[k] + x * o->side[k] + z * o->ahead[k] + .3f * o->normal[k], v[k] = (o->slip[0] * o->side[k] + o->slip[1] * o->ahead[k]) * .5f + out * o->side[k] + u * o->normal[k];
                add_spark(at, v, .4f + .2f * chance(), 1, o->colour, 1);
            }
        }
        memcpy(q->was[i], o->at, 12);
    }
}

/* ---- the body */
static void scatter(const drive_scrape *s, float fast, float *at, float *v)      /* one piece from where it touches */
{
    const float wide = (fast + 10) * .5f, high = (fast * .1f + 10) * .5f; float r[3], n, m; int k;
    for (k = 0; k < 3; k++) r[k] = (chance() + chance() - 1) * 2.5f, v[k] = (chance() + chance() - (k == 1 ? .247f : 1)) * .5f * (k == 1 ? high : wide);
    for (n = dot(r, s->normal), m = dot(v, s->normal) * (.5f + .5f * chance()), k = 0; k < 3; k++) at[k] = s->at[k] + r[k] - n * s->normal[k], v[k] += s->along[k] - m * s->normal[k];
}
void effects_scrape(int car, const drive_scrape *s, const float paint[3], float dt)
{
    static const float glow[3] = {1, .627f, .251f}; wheels *q = &g_wheels[car]; const float fast = sqrtf(dot(s->along, s->along)), much = fabsf(dot(s->hard, s->normal)) * fast; float at[3], v[3]; int i;
    if (much <= .01f || fast < .5f) return;
    for (q->spark += fminf(much, 1000) * dt, i = 0; q->spark >= 1 && i < 100; q->spark--, i++) scatter(s, fast, at, v), add_spark(at, v, .75f, .768f + .511f * chance(), glow, 0);
    for (q->bit += fminf(much, 1000) * .5f * dt, i = 0; q->bit >= 1 && i < 25; q->bit--, i++) scatter(s, fast, at, v), add_bit(at, v, paint);
    q->spark = fminf(q->spark, 1), q->bit = fminf(q->bit, 1);
}
void effects_engine(int car, const float at[3], const wr2_damage *h, float dt)
{
    wheels *q = &g_wheels[car]; const float bad = h->motor * .005f + .2f;
    if (g_rich || h->motor <= 90 || (q->smoke -= dt) > 0) return;
    q->smoke = fmaxf(.02f, 2 * (1 - h->motor * .01f) + chance() * .4f - .2f);
    add_puff(at, NULL, bad * .5f * (.8f + 2.5f * (1.5f + 3 * chance())), 3 * h->bad_motor, bad * (.5f + 2 * chance()), .847f, .847f, .847f);
}
void effects_shards(const float at[3], const float axis[3][3], const float half[3], const float vel[3], const float colour[3], int n)
{
    int k; float p[3], v[3], a, b, c, l, tone[3];
    while (n-- > 0) {
        a = 2 * chance() - 1, b = 2 * chance() - 1, c = 2 * chance() - 1, l = .6f + .6f * chance();
        for (k = 0; k < 3; k++) p[k] = at[k] + axis[0][k] * a * half[0] + axis[1][k] * b * half[1] + axis[2][k] * c * half[2], v[k] = vel[k] * (.55f + .5f * chance()) + (axis[0][k] * a + axis[2][k] * c) * 2.5f + (chance() - .5f) * 3 + (k == 1) * 2.5f * chance(), tone[k] = fminf(1, colour[k] * l);
        add_bit(p, v, tone), g_bit[g_nbits - 1].life = .7f + .5f * chance();
        for (k = 0; k < 9; k++) g_bit[g_nbits - 1].corner[k / 3][k % 3] *= .55f;
    }
}
void effects_burst(const float at[3], const float side[3], const float ahead[3], float speed)
{
    static const float black[3] = {.05f, .05f, .05f}; int i, k; float v[3];
    for (i = 0; i < 10; i++) { const float s = 8 + 4 * chance(), u = 1 + 2.5f * chance(), f = (.75f + .5f * chance()) * speed; for (k = 0; k < 3; k++) v[k] = side[k] * s + (k == 1) * u + ahead[k] * f; add_bit(at, v, black); }
    add_puff(at, NULL, .5f * (.8f + 2.5f * (1.5f + 3 * chance())), 5, 1 + 4 * chance(), .847f, .847f, .847f);
}
void effects_step(float dt)
{
    int i, k; const float slow = powf(.1f, dt), *wind = weather_now()->wind, blow = weather_now()->force * 80;
    for (i = 0; i < g_nsprays; i++) {
        spray *s = &g_spray[i];
        if ((s->age += dt) >= s->life) { *s = g_spray[--g_nsprays], i--; continue; }
        if (s->drop) s->vel[1] -= 98.1f * dt;
        else { const float a = 1 - expf(-dt * 3.2f); s->vel[0] += (wind[0] * blow - s->vel[0]) * a, s->vel[1] += (-6 - s->vel[1]) * a, s->vel[2] += (wind[1] * blow - s->vel[2]) * a; }
        for (k = 0; k < 3; k++) s->pos[k] += s->vel[k] * dt;
    }
    for (g_flash = fmaxf(0, g_flash - dt * 2.2f), i = 0; i < g_nbillows; i++) {
        billow *b = &g_billow[i]; const float a = 1 - expf(-dt * 2.6f);
        if ((b->age += dt) >= b->life) { *b = g_billow[--g_nbillows], i--; continue; }
        b->vel[0] += (wind[0] * blow - b->vel[0]) * a, b->vel[1] += (b->rise - b->vel[1]) * a, b->vel[2] += (wind[1] * blow - b->vel[2]) * a;
        for (k = 0; k < 3; k++) b->pos[k] += b->vel[k] * dt;
    }
    for (i = 0; i < g_npuffs; i++) if ((g_puff[i].age += dt) >= g_puff[i].life) g_puff[i--] = g_puff[--g_npuffs];
    for (i = 0; i < g_nsparks; i++) {
        spark *s = &g_spark[i];
        if ((s->life -= dt) <= 0) { *s = g_spark[--g_nsparks], i--; continue; }
        s->vel[1] -= (s->stone || s->vel[1] > 0 ? 98.1f : 49.05f) * dt;
        for (k = 0; k < 3; k++) s->vel[k] *= s->stone ? 1 : slow, s->pos[k] += s->vel[k] * dt;
    }
    for (i = 0; i < g_nbits; i++) {
        bit *b = &g_bit[i];
        if ((b->life -= dt) <= 0) { *b = g_bit[--g_nbits], i--; continue; }
        if (b->leaf) b->vel[0] += (wind[0] * blow * .5f + sinf(b->life * 9 + b->corner[0][0] * 40) * 9 - b->vel[0]) * 3 * dt, b->vel[1] += (-14 - b->vel[1]) * 3 * dt, b->vel[2] += (wind[1] * blow * .5f + cosf(b->life * 8 + b->corner[0][0] * 40) * 9 - b->vel[2]) * 3 * dt;
        else b->vel[1] -= (b->vel[1] > 0 ? 98.1f : 49.05f) * dt;
        for (k = 0; k < 3; k++) b->vel[k] *= b->leaf ? 1 : slow, b->pos[k] += b->vel[k] * dt;
    }
}

/* ---- to be seen */
typedef struct { float far; int i; } order; static order g_order[PUFFS];
static int by_far(const void *a, const void *b) { const float x = ((const order *)a)->far, y = ((const order *)b)->far; return (x < y) - (x > y); }
static int quad(effect_corner *o, const float p[4][3], const uint8_t c[4][4])            /* left, right, left, right */
{
    static const int as[6] = {0, 1, 2, 2, 1, 3}; int i;
    for (i = 0; i < 6; i++) memcpy(o[i].pos, p[as[i]], 12), o[i].uv[0] = (float)(as[i] & 1), o[i].uv[1] = (float)(as[i] >> 1), memcpy(o[i].colour, c[as[i]], 4);
    return 6;
}
void effects_lamp(const float at[3], const float ahead[3], float size, const uint8_t colour[4], float level, const float eye[3], const float right[3], const float up[3], float tan_y)
{
    float d[3], fwd[3], p[4][3], depth, l, pull, big, seen; uint8_t c[4][4]; int i, k;
    for (cross(right, up, fwd), k = 0; k < 3; k++) d[k] = at[k] - eye[k];
    depth = dot(d, fwd), l = sqrtf(dot(d, d));
    if (g_nglow + 6 > GLOWS || depth < 1 / tan_y || (seen = -dot(d, ahead) / l) <= 0 || size <= 0 || level <= 0) return;
    pull = depth > 1 / tan_y + 20 ? 10 / depth : .5f - .5f / tan_y / depth, big = fmaxf(1, sqrtf(depth * .009f * tan_y));           /* towards the eye, out of the body; far away it grows and pales */
    size *= big * (1 - pull);
    for (i = 0; i < 4; i++) for (k = 0; k < 3; k++) p[i][k] = at[k] - d[k] * pull + right[k] * (i & 1 ? size : -size) + up[k] * (i & 2 ? size : -size), c[i][k] = colour[k], c[i][3] = byte(colour[3] / 255.f * level * seen / sqrtf(big));
    g_nglow += quad(g_glow + g_nglow, (const float (*)[3])p, (const uint8_t (*)[4])c);
}
void effects_board(const wr2_mesh *m, const float at[3][4], const uint8_t colour[4])
{
    int part, i, k, r;
    for (part = 0; part < m->nparts; part++) for (i = 0; g_nboard + m->part[part].count <= BOARDS && i < m->part[part].count; i++) {
        effect_corner *o = &g_board[g_nboard + i]; const float *p = m->vert[m->index[m->part[part].first + i]].pos;
        for (memset(o, 0, sizeof *o), memcpy(o->colour, colour, 4), r = 0; r < 3; r++) for (o->pos[r] = at[r][3], k = 0; k < 3; k++) o->pos[r] += at[r][k] * p[k];
        if (i == m->part[part].count - 1) { g_nboard += i + 1; break; }
    }
}
void effects_strip(const float p[4][3], const float along[2], const uint8_t colour[2][4])
{
    static const int turn[6] = {0, 1, 2, 2, 1, 3}; int i; const float whole = 3 * floorf(along[0] / 3);
    if (g_nboard + 6 > BOARDS) return;
    for (i = 0; i < 6; i++) { effect_corner *o = &g_board[g_nboard++]; const int j = turn[i]; memcpy(o->pos, p[j], 12), memcpy(o->colour, colour[j >> 1], 4), o->uv[0] = 4.f + (j & 1), o->uv[1] = (along[j >> 1] - whole) / 3; }      /* uv from 4 on: the shaders draw arrowheads, one in 3 m */
}
static effect_corner g_shot[SHOTS]; static int g_nshot;
void effects_shot(const wr2_mesh_vertex *v, int n, const float at[3][4], float level)
{
    int i, k, r;
    for (i = 0; g_nshot + n <= SHOTS && i < n; i++) {
        effect_corner *o = &g_shot[g_nshot + i];
        for (memset(o, 0, sizeof *o), memset(o->colour, 255, 3), o->colour[3] = byte(level), memcpy(o->uv, v[i].uv, 8), r = 0; r < 3; r++) for (o->pos[r] = at[r][3], k = 0; k < 3; k++) o->pos[r] += at[r][k] * v[i].pos[k];
    }
    if (i == n) g_nshot += n;
}
static float toward(float x, float to, float up, float down) { return x < to ? fminf(to, x + up) : fmaxf(to, x - down); }
void effects_exhaust(int car, int nitro, float revs, int shift, float dt)
{
    exhaust *e = &g_exhaust[car];
    if (!nitro) e->to = 0; else if (e->to == 0) e->to = 1;
    if (e->size != e->to) { const int up = e->size < e->to; e->size = toward(e->size, e->to, 2 * dt, 4 * dt); if (e->size == e->to && e->to > 0) e->to = (up ? .75f : .875f) + .125f * chance(); }          /* there: it flickers on */
    if (shift && revs >= (g_jet == 2 ? .75f : .5f)) e->pop_to = fminf(revs, 1);
    if (e->pop < e->pop_to) { e->pop += 8 * dt; if (e->pop >= e->pop_to) e->pop = e->pop_to, e->pop_to = 0; }
    else e->pop = fmaxf(0, e->pop - 16 * dt);
}
void effects_jet(int style) { g_jet = style, g_njetlights = 0; }
/* ours, for the modern look: a ribbon along the pipe's direction that turns to the eye, and a disc at its mouth for when one looks into it. The shader paints it: uv.x = 4 * (style + 3 if it is the disc) + 0 .. 1 along, uv.y = -1 .. 1 across; r how strong, g which one, b 1 = the pop of a gear change */
static void jet(const float size[2], const float at[3][4], const float eye[3], float power, int pop, int seed)
{
    static const float LONG[4] = {0, 14, 4.2f, 8}, WIDE[4] = {0, 1.5f, 1.05f, .9f}, LIGHT[4][3] = {{0}, {7, 2.2f, .4f}, {3.6f, 1.7f, .6f}, {1.4f, 2.2f, 6}}; static const int as[6] = {0, 1, 2, 2, 1, 3};
    const int turbine = size[1] > 10, look = turbine && g_jet == 2 ? 1 : g_jet;      /* a turbine's fills its nozzle and is as in N.I.C.E. 1's film, unless blue was chosen; size: the nozzle's radius and the flame's length */
    const float big = .6f + .2f * size[0], l = turbine ? size[1] * (.6f + .4f * power) : (pop ? g_jet == 2 ? 2.3f : 3.2f : LONG[g_jet]) * big * (.45f + .55f * power), w = turbine ? size[0] * 1.7f : (pop ? g_jet == 2 ? 1 : 1.3f : WIDE[g_jet]) * big; float d[3], v[3], side[3], a[3], b[3], n; int i, k, disc;
    if (power < .02f || (turbine && pop) || g_nflame + 18 > FLAMES) return;
    for (k = 0; k < 3; k++) d[k] = at[k][2], v[k] = eye[k] - at[k][3];
    for (n = 1 / sqrtf(dot(v, v) + 1e-6f), k = 0; k < 3; k++) v[k] *= n;
    cross(d, v, side), n = sqrtf(dot(side, side)); if (n < 1e-3f) side[0] = 1, n = 1;
    for (k = 0; k < 3; k++) side[k] /= n;
    { const float up[3] = {0, 1, 0}; cross(up, v, a), n = sqrtf(dot(a, a)) + 1e-6f; for (k = 0; k < 3; k++) a[k] /= n; } cross(v, a, b);
    for (disc = 0; disc < 2 + turbine; disc++) for (i = 0; i < 6; i++) {      /* the third: the nozzle's mouth itself glows */
        effect_corner *o = &g_flame[g_nflame++]; const float u = (float)(as[i] >> 1), s = as[i] & 1 ? 1.f : -1.f;
        for (k = 0; k < 3; k++) o->pos[k] = at[k][3] + (disc == 2 ? (at[k][0] * s + at[k][1] * (u * 2 - 1)) * size[0] * 1.9f + d[k] * .15f : disc ? (a[k] * s + b[k] * (u * 2 - 1)) * w * 1.7f + v[k] * .6f + d[k] * .4f : d[k] * u * l + side[k] * s * w);
        o->uv[0] = 4.f * (look + 3 * (disc > 0)) + .001f + u * .998f, o->uv[1] = s, o->colour[0] = (uint8_t)(255 * fminf(power, 1)), o->colour[1] = (uint8_t)(seed * 37), o->colour[2] = pop ? 255 : 0, o->colour[3] = 255;
    }
    if (g_njetlights < 16 && dot(v, v) > 0) {
        for (i = 0; i < g_njetlights; i++) { const float e[3] = {g_jetlight[i].at[0] - at[0][3], g_jetlight[i].at[1] - at[1][3], g_jetlight[i].at[2] - at[2][3]}; if (dot(e, e) < 400) return; }      /* one for all pipes of a car */
        for (i = g_njetlights++, k = 0; k < 3; k++) g_jetlight[i].at[k] = at[k][3] + d[k] * fminf(l * .4f, 5), g_jetlight[i].colour[k] = (pop ? LIGHT[1][k] * (g_jet == 2 ? .08f : .5f) : LIGHT[look][k] * (turbine ? 2 : 1)) * power;
    }
}
void effects_flame(int car, const wr2_mesh *m, const float size[2], const float at[3][4], const float eye[3])
{
    const float how[2] = {g_exhaust[car].size, g_exhaust[car].pop}; int part, i, k, r;
    if (g_jet) { if (size[1] > 0) { const int seed = (int)(fabsf(size[0]) * 3) + g_nflame / 12; jet(size, at, eye, how[0], 0, seed); if (how[1] > how[0]) jet(size, at, eye, how[1], 1, seed); } return; }
    for (part = 0; part < 2 && part < m->nparts; part++) {
        const float longs = how[part] * size[1], wide = fminf(longs, size[1] > 10 ? size[0] * 2.4f : size[0]); const wr2_mesh_part *q = &m->part[part];
        if (longs <= 0 || wide <= 0 || g_nflame + q->count > FLAMES) continue;
        for (i = 0; i < q->count; i++) {
            effect_corner *o = &g_flame[g_nflame++]; const wr2_mesh_vertex *v = &m->vert[m->index[q->first + i]]; const float p[3] = {v->pos[0] * wide, v->pos[1] * wide, v->pos[2] * longs}, l[3] = {v->normal[0] / wide, v->normal[1] / wide, v->normal[2] / longs}; float n[3], d[3];
            memset(o, 0, sizeof *o), memcpy(o->uv, v->uv, 8);
            for (r = 0; r < 3; r++) for (o->pos[r] = at[r][3], n[r] = 0, k = 0; k < 3; k++) o->pos[r] += at[r][k] * p[k], n[r] += at[r][k] * l[k];
            for (k = 0; k < 3; k++) d[k] = eye[k] - o->pos[k], o->colour[k] = 255;
            o->colour[3] = byte(dot(n, d) / sqrtf(fmaxf(1e-9f, dot(n, n) * dot(d, d))));          /* clear at its rim */
        }
    }
}
const effect_corner *effects_show(const float eye[3], const float right[3], const float up[3], float rest, int first[EFFECT_KINDS + 1])
{
    int n = 0, i, j, k, m; float p[4][3], d[3], ahead[3]; uint8_t c[4][4]; const int marks = g_nmarks < MARKS ? g_nmarks : MARKS;
    cross(right, up, ahead);
    first[EFFECT_MARK] = 0;
    for (i = 0; i < marks; i++) {
        for (k = 0; k < 3; k++) d[k] = g_mark[i].at[2][k] - eye[k];
        if (dot(d, d) < 2500.f * 2500 && dot(d, ahead) > -20) n += quad(g_out + n, (const float (*)[3])g_mark[i].at, (const uint8_t (*)[4])g_mark[i].colour);
    }
    for (i = 0; i < DRIVE_CARS; i++) for (j = 0; j < 4; j++) {           /* the piece under the wheel is not finished yet */
        const track *t = &g_wheels[i].track[j];
        if (t->on != 2) continue;
        for (memcpy(p, t->edge, 24), memcpy(p + 2, t->now, 24), k = 0; k < 4; k++) memcpy(c[k], t->end, 4);
        n += quad(g_out + n, (const float (*)[3])p, (const uint8_t (*)[4])c);
    }
    first[EFFECT_BIT] = n;
    for (i = 0; i < g_nbits; i++) for (j = 0; j < 3; j++) {
        effect_corner *o = &g_out[n++]; const bit *b = &g_bit[i];
        for (memset(o, 0, sizeof *o), k = 0; k < 3; k++) o->pos[k] = b->pos[k] + b->vel[k] * rest + b->corner[j][k], o->colour[k] = b->colour[k];
        o->colour[3] = 255;
    }
    for (m = EFFECT_STONE; ; m = EFFECT_SPARK) {
        first[m] = n;
        for (i = 0; i < g_nsparks; i++) {
            const spark *s = &g_spark[i]; float a[3], b[3], l, x; 
            if ((s->stone != 0) != (m == EFFECT_STONE)) continue;
            for (k = 0; k < 3; k++) d[k] = s->pos[k] + s->vel[k] * rest, a[k] = right[k], b[k] = up[k];
            l = x = s->size * .5f;
            if (!s->stone) {                             /* the original draws eight dots over 2 dm of its way; here one that is drawn out */
                const float r = dot(s->vel, right), u = dot(s->vel, up), w = hypotf(r, u), v = sqrtf(dot(s->vel, s->vel));
                if (w > 1) { for (k = 0; k < 3; k++) b[k] = (right[k] * r + up[k] * u) / w, a[k] = (right[k] * u - up[k] * r) / w; l += w / v; }
            }
            for (j = 0; j < 4; j++) for (k = 0; k < 3; k++) p[j][k] = d[k] + (j & 1 ? x : -x) * a[k] + (j & 2 ? -l : l) * b[k];
            for (j = 0; j < 4; j++) memcpy(c[j], s->colour, 3), c[j][3] = byte(s->stone ? s->life * 4 : s->life * 1000 / 256);
            n += quad(g_out + n, (const float (*)[3])p, (const uint8_t (*)[4])c);
        }
        if (m == EFFECT_SPARK) break;
        first[EFFECT_SMOKE] = n;
        for (j = i = 0; i < g_npuffs; i++) {             /* the farthest first */
            const puff *q = &g_puff[i]; const float t = logf(1 + 5 * fmaxf(0, q->age + rest)) / 5;
            for (k = 0; k < 3; k++) d[k] = q->pos[k] + q->vel[k] * t - eye[k];
            g_order[j].i = i, g_order[j++].far = dot(d, ahead);
        }
        qsort(g_order, (size_t)j, sizeof *g_order, by_far);
        for (i = 0; i < j && g_order[i].far > 20; i++) {
            const puff *q = &g_puff[g_order[i].i]; const float age = fmaxf(0, q->age + rest), f = age / q->life, t = logf(1 + 5 * age) / 5, size = (sqrtf(fminf(f, 1)) * q->grow + 1) * q->size, turn = q->turn + q->turning * age, x = cosf(turn) * size, y = sinf(turn) * size; int h;
            if (f >= 1) continue;
            for (k = 0; k < 3; k++) d[k] = q->pos[k] + q->vel[k] * t + (k == 1) * .666f * size;
            for (h = 0; h < 4; h++) { const float s = h & 1 ? 1.f : -1.f, u = h & 2 ? -1.f : 1.f; for (k = 0; k < 3; k++) p[h][k] = d[k] + (s * x - u * y) * right[k] + (s * y + u * x) * up[k]; memcpy(c[h], q->colour, 3), c[h][3] = byte(.66f * (1 - f * f) * limit((g_order[i].far - 20) * .1f, 0, 1)); }
            n += quad(g_out + n, (const float (*)[3])p, (const uint8_t (*)[4])c);
        }
    }
    first[EFFECT_FLAME] = n;
    for (i = 0; i < g_nflame && n < EFFECT_CORNERS; i++) g_out[n++] = g_flame[i];
    for (first[EFFECT_GLOW] = n, i = 0; i < g_nglow && n < EFFECT_CORNERS; i++) g_out[n++] = g_glow[i];
    for (first[EFFECT_BOARD] = n, i = 0; i < g_nboard && n < EFFECT_CORNERS; i++) g_out[n++] = g_board[i];
    for (first[EFFECT_WATER] = n, i = 0; i < g_nsprays && n + 6 <= EFFECT_CORNERS; i++) {
        const spray *s = &g_spray[i]; const float f = s->age / s->life, big = s->size + s->grow * s->age; float a[3], b[3], far_, l = big;
        for (k = 0; k < 3; k++) d[k] = s->pos[k] + s->vel[k] * rest - eye[k], a[k] = right[k], b[k] = up[k];
        if ((far_ = dot(d, ahead)) < 4 || far_ > 3000 || f >= 1) continue;
        if (s->drop) { const float r = dot(s->vel, right), u = dot(s->vel, up), w = hypotf(r, u); if (w > 1) for (l += w * .010f, k = 0; k < 3; k++) b[k] = (right[k] * r + up[k] * u) / w, a[k] = (right[k] * u - up[k] * r) / w; }
        for (j = 0; j < 4; j++) for (c[j][0] = (uint8_t)(i * 37), c[j][1] = c[j][2] = 0, c[j][3] = byte(s->strong * (1 - f * f)), k = 0; k < 3; k++) p[j][k] = eye[k] + d[k] + (j & 1 ? big : -big) * a[k] + (j & 2 ? -l : l) * b[k];
        n += quad(g_out + n, (const float (*)[3])p, (const uint8_t (*)[4])c);
        if (s->drop) for (j = 1; j <= 6; j++) g_out[n - j].uv[1] -= 1;
    }
    for (first[EFFECT_BILLOW] = n, j = i = 0; i < g_nbillows; i++) {
        const billow *b = &g_billow[i];
        for (k = 0; k < 3; k++) d[k] = b->pos[k] + b->vel[k] * rest - eye[k];
        if (b->age + rest >= 0) g_order[j].i = i, g_order[j++].far = dot(d, ahead);
    }
    for (qsort(g_order, (size_t)j, sizeof *g_order, by_far), m = 0; m < j && g_order[m].far > 4; m++) {
        const billow *b = &g_billow[g_order[m].i]; const float age = b->age + rest, f = limit(age / b->life, 0, 1), big = b->size + b->grow * age, turn = b->shape * .7f + age * (b->shape & 1 ? .25f : -.25f), x = cosf(turn) * big, y = sinf(turn) * big, cover = b->strong * fminf(1, f * 9) * (1 - f) * (b->heat > 0 ? 1 : 1 + .6f * f); const int heat = (int)(31 * limit(b->heat * (1 - f * (b->life > .8f ? 2.4f : 1.1f)), 0, 1) + .5f);
        for (i = 0; i < 4; i++) { const float s = i & 1 ? 1.f : -1.f, u = i & 2 ? -1.f : 1.f; for (k = 0; k < 3; k++) p[i][k] = b->pos[k] + b->vel[k] * rest + (s * x - u * y) * right[k] + (s * y + u * x) * up[k]; memcpy(c[i], b->colour, 3), c[i][3] = byte(cover); }
        n += quad(g_out + n, (const float (*)[3])p, (const uint8_t (*)[4])c);
        for (i = 1; i <= 6; i++) g_out[n - i].uv[0] += 2.f * b->shape, g_out[n - i].uv[1] += 2.f * heat;
    }
    for (first[EFFECT_SHOT] = n, i = 0; i < g_nshot && n < EFFECT_CORNERS; i++) g_out[n++] = g_shot[i];
    first[EFFECT_KINDS] = n, g_nflame = g_nglow = g_nboard = g_nshot = 0;
    return g_out;
}
/* the most there can be: */
typedef char enough[(MARKS + 32 + SPARKS + PUFFS + SPRAYS + BILLOWS) * 6 + BITS * 3 + FLAMES + GLOWS + BOARDS + SHOTS <= EFFECT_CORNERS ? 1 : -1];
