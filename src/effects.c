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
#define GLOWS 1536                                       /* 6 a lamp */
#define BOARDS 8190
#define SPRAYS 2000
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

typedef struct { float pos[3], vel[3] /* dm/s */, size, grow, life, age, turn, turning; uint8_t colour[3]; } puff;
typedef struct { float pos[3], vel[3] /* dm/s */, size, life; uint8_t colour[3], stone; } spark;
typedef struct { float pos[3], vel[3], corner[3][3], life; uint8_t colour[3]; } bit;
typedef struct { float at[4][3] /* left, right at its start; left, right at its end */; uint8_t colour[4][4]; } mark;
typedef struct { int on /* 1 = has begun, 2 = has a direction */, last /* its newest piece, counted without end */; float at[3], ahead[3], normal[3], edge[2][3], now[2][3]; uint8_t colour[4], end[4]; } track;
typedef struct { track track[4]; float hot[4] /* s, 0 .. 4 */, dust[4], stone[4] /* pieces still to come */, was[4][3], spark, bit, smoke /* s until the engine's next */; int touched; } wheels;
static puff g_puff[PUFFS]; static spark g_spark[SPARKS]; static bit g_bit[BITS]; static mark g_mark[MARKS]; static int g_npuffs, g_nsparks, g_nbits, g_nmarks;
typedef struct { float size, to /* the nitro flame, 0 .. 1 */, pop, pop_to /* the one at a change of gear */; } exhaust;
static exhaust g_exhaust[DRIVE_CARS];
static wheels g_wheels[DRIVE_CARS]; static effect_corner g_out[EFFECT_CORNERS], g_flame[FLAMES]; static int g_nflame, g_nglow; static effect_corner g_glow[GLOWS], g_board[BOARDS]; static int g_nboard; static uint32_t g_chance = 1;
typedef struct { float pos[3], vel[3] /* dm/s */, size, grow /* dm/s */, life, age, strong; int drop; } spray;
static spray g_spray[SPRAYS]; static int g_nsprays, g_wait; static struct { float mist[4], drops[4], ring[4]; } g_wet[DRIVE_CARS];

static float chance(void) { g_chance = g_chance * 1664525u + 1013904223u; return (float)(g_chance >> 16) / 65536; }
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static uint8_t byte(float x) { return (uint8_t)(limit(x, 0, 1) * 255 + .5f); }

void effects_clear(void) { memset(g_exhaust, 0, sizeof g_exhaust), memset(g_wheels, 0, sizeof g_wheels), g_nsprays = g_npuffs = g_nsparks = g_nbits = g_nmarks = g_nflame = 0; }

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
    b->life = .5f;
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
    const weather *w = weather_now(); float way[3], fast, go[3], at[3], v[3], pool, part, far_; int k;
    if (w->wet <= .02f || !o->hard) return;
    for (k = 0; k < 3; k++) way[k] = o->at[k] - was[k];
    fast = sqrtf(dot(way, way)) / dt * .1f;              /* m/s */
    if (fast < 2 || fast > 150) return;
    for (k = 0; k < 3; k++) go[k] = way[k] / (fast * 10 * dt);
    pool = o->normal[1] > .98f ? weather_puddle(o->at[0], o->at[2]) : 0, far_ = car ? .6f : 1;
    for (g_wet[car].mist[i] += dt * w->wet * limit((fast - 4) / 26, 0, 1.4f) * 46 * far_ * (1 + pool); g_wet[car].mist[i] >= 1; g_wet[car].mist[i]--) {        /* a plume behind it, drawn along by the car */
        const float s = chance() * 2 - 1, up = .5f + 1.6f * chance(), f = .25f + .3f * chance();
        for (part = chance(), k = 0; k < 3; k++) at[k] = was[k] + way[k] * part + o->normal[k] * (.5f + chance()) + o->side[k] * s * .8f, v[k] = go[k] * fast * f + o->normal[k] * up * (1 + fast * .035f) + o->side[k] * s * (.5f + fast * .03f);
        add_spray(at, v, 1.1f + chance(), 6 + fast * .16f, .45f + .5f * chance(), (.10f + .10f * chance()) * limit(fast / 25, .3f, 1.2f) * (.5f + .5f * w->wet), 0);
    }
    for (g_wet[car].drops[i] += dt * limit(fast, 0, 45) * (w->wet * 1.2f + pool * 22) * far_; g_wet[car].drops[i] >= 1; g_wet[car].drops[i]--) {               /* out of a puddle to both sides, a flat sheet that tears */
        const float s = chance() < .5f ? -1.f : 1.f, out = (pool > .1f ? .16f + .20f * chance() : .06f * chance()) * fast, up = (.05f + .12f * chance()) * fast + .8f, f = (.15f + .5f * chance()) * fast;
        for (part = chance(), k = 0; k < 3; k++) at[k] = was[k] + way[k] * part + o->side[k] * s * o->width * .5f + o->normal[k] * .3f, v[k] = o->side[k] * s * out + o->normal[k] * up + go[k] * f;
        { const float big = chance(); add_spray(at, v, .035f + .09f * big * big * (1 + pool), 0, .35f + .45f * chance(), .35f + .25f * chance(), 1); }
        if (pool > .15f && chance() < .28f) add_spray(at, v, .9f + .8f * chance(), 9 + fast * .15f, .3f + .3f * chance(), .30f * pool + .08f, 0);
    }
    if (pool > .1f && (g_wet[car].ring[i] -= dt) <= 0) weather_ring(o->at[0], o->at[2], pool * limit(fast / 12, .25f, 1)), g_wet[car].ring[i] = .10f;
}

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
        if (o->hard && o->slide > .5f && weather_now()->wet < .3f) strength = fminf(.7f, (o->slide - .4f) * 1.6666f);
        if (strength > .65f && o->spins) {               /* the tyre smokes */
            q->hot[i] = fminf(4, q->hot[i] + dt);
            add_puff(o->at, NULL, .5f * (.8f + (1.5f + 3 * chance()) * o->width * .5f), 2 * q->hot[i], q->hot[i] * .25f * (2 + 6 * chance()), .847f, .847f, .847f);
        } else q->hot[i] = fmaxf(0, q->hot[i] - dt);
        { float half_[3]; if (!o->hard && o->soft) for (strength = .25f, colour = half_, k = 0; k < 3; k++) half_[k] = o->colour[k] / 2; draw_mark(&q->track[i], o, strength, colour); }
        throw_water(car, i, q->was[i], o, dt);
        fast = hypotf(o->slip[0], o->slip[1]);
        if (o->dust > 0 && fast > 0 && weather_now()->wet < .5f) {                   /* the more it slides over the ground, the more of it flies; rolling raises none */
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
    if (h->motor <= 90 || (q->smoke -= dt) > 0) return;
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
        b->vel[1] -= (b->vel[1] > 0 ? 98.1f : 49.05f) * dt;
        for (k = 0; k < 3; k++) b->vel[k] *= slow, b->pos[k] += b->vel[k] * dt;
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
static float toward(float x, float to, float up, float down) { return x < to ? fminf(to, x + up) : fmaxf(to, x - down); }
void effects_exhaust(int car, int nitro, float revs, int shift, float dt)
{
    exhaust *e = &g_exhaust[car];
    if (!nitro) e->to = 0; else if (e->to == 0) e->to = 1;
    if (e->size != e->to) { const int up = e->size < e->to; e->size = toward(e->size, e->to, 2 * dt, 4 * dt); if (e->size == e->to && e->to > 0) e->to = (up ? .75f : .875f) + .125f * chance(); }          /* there: it flickers on */
    if (shift && revs >= .5f) e->pop_to = fminf(revs, 1);
    if (e->pop < e->pop_to) { e->pop += 8 * dt; if (e->pop >= e->pop_to) e->pop = e->pop_to, e->pop_to = 0; }
    else e->pop = fmaxf(0, e->pop - 16 * dt);
}
void effects_flame(int car, const wr2_mesh *m, const float size[2], const float at[3][4], const float eye[3])
{
    const float how[2] = {g_exhaust[car].size, g_exhaust[car].pop}; int part, i, k, r;
    for (part = 0; part < 2 && part < m->nparts; part++) {
        const float longs = how[part] * size[1], wide = fminf(longs, size[0]); const wr2_mesh_part *q = &m->part[part];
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
    first[EFFECT_KINDS] = n, g_nflame = g_nglow = g_nboard = 0;
    return g_out;
}
/* the most there can be: */
typedef char enough[(MARKS + 32 + SPARKS + PUFFS + SPRAYS) * 6 + BITS * 3 + FLAMES + GLOWS + BOARDS <= EFFECT_CORNERS ? 1 : -1];
