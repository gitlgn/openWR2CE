/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see weather.h */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "weather.h"

static weather g_w = {{.8f, .6f}, .3f}; static float g_time; static int g_ring;
typedef struct { float x, y, r, vx, vy, left /* way until it leaves the next small one behind */, age, white; int runs; } drop;
static drop g_drop[WEATHER_DROPS]; static weather_drop g_out[WEATHER_DROPS]; static int g_ndrops, g_wait; static float g_more, g_flakes, g_wide = 1.78f;
static uint32_t g_dice = 88172645u;
static float chance(void) { g_dice ^= g_dice << 13, g_dice ^= g_dice >> 17, g_dice ^= g_dice << 5; return (float)(g_dice >> 8) / 16777216.f; }
static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float smooth(float a, float b, float x) { x = limit((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

/* ---- how it goes */
static float lot(int seed, int what)                     /* 0 .. 1 */
{
    uint32_t x = (uint32_t)seed * 2654435761u ^ (uint32_t)(what + 1) * 40503u;
    x ^= x >> 16, x *= 0x7feb352du, x ^= x >> 15, x *= 0x846ca68bu, x ^= x >> 16;
    return (float)(x >> 8) / 16777216.f;
}
#define TURNS 80
static float wanted(const float turn[][2], int n, float t) { int i = n - 1; while (i > 0 && t < turn[i][0]) i--; return turn[i][1]; }
static void lay(weather_course *c, int from, int kind, int seed)
{
    static const float falls[3] = {0, .4f, 1}; float turn[TURNS][2] = {{0}}, t = (float)from, rain, wet, cover, snow, fog; int n = 1, i; const int white = kind == WEATHER_SNOW, thick = kind == WEATHER_FOG;
    kind = kind < 0 || kind >= WEATHER_RAINS ? 0 : kind, c->kind = kind, c->seed = seed;
    if (white) turn[0][1] = .8f;
    else if (thick) turn[0][1] = 0;
    else if (kind <= WEATHER_HEAVY) turn[0][1] = falls[kind];
    else if (kind == WEATHER_COMES) t += c->whole * (.25f + .2f * lot(seed, 0)), turn[1][0] = t, turn[1][1] = falls[1], turn[2][0] = t + 20 + 20 * lot(seed, 1), turn[2][1] = falls[2], n = 3;
    else if (kind == WEATHER_CLEARS) turn[0][1] = falls[2], t += c->whole * (.2f + .15f * lot(seed, 0)), turn[1][0] = t, turn[1][1] = falls[1], turn[2][0] = t + 15 + 15 * lot(seed, 1), n = 3;
    else {
        int now = lot(seed, 0) < .6f ? 0 : lot(seed, 1) < .5f ? 1 : 2;
        for (turn[0][1] = falls[now], t += c->whole * (.2f + .25f * lot(seed, 2)); n < TURNS && t < WEATHER_COURSE; n++) {
            now = (now + (lot(seed, 3 * n) < .5f ? 1 : 2)) % 3, turn[n][0] = t, turn[n][1] = falls[now], t += limit(c->whole * (.25f + .35f * lot(seed, 3 * n + 1)), 50, 420);
        }
    }
    if (!from) rain = turn[0][1], c->at[0][0] = rain, c->at[0][1] = white ? 1 : rain > 0 ? .6f + .4f * rain : 0, c->at[0][2] = thick ? 1 : limit(rain * 1.6f, 0, 1), c->at[0][3] = (float)white, c->at[0][4] = (float)thick;
    for (rain = c->at[from][0], wet = c->at[from][1], cover = c->at[from][2], snow = c->at[from][3], fog = c->at[from][4], i = from; i < WEATHER_COURSE; i++) {
        const float want = wanted(turn, n, (float)i), soon = wanted(turn, n, (float)i + 40), slow = i > from + 6 ? 25.f : 6.f; float over;
        rain += limit(want - rain, -1 / slow, 1 / slow), wet += limit((white ? 1 : rain > 0 ? .6f + .4f * rain : 0) - wet, -1 / 90.f, 1 / 12.f), snow += limit((float)white - snow, -1 / 25.f, 1 / 10.f);       /* it dries much more slowly */
        over = thick ? 1 : limit((soon > rain ? soon : rain) * 1.6f, 0, 1), fog += limit((float)thick - fog, -1 / 25.f, 1 / 12.f), cover += limit(over - cover, -1 / 40.f, 1 / 30.f), cover = limit(cover, limit(rain * 1.6f, 0, 1), 1);
        c->at[i + 1][0] = rain, c->at[i + 1][1] = wet, c->at[i + 1][2] = cover, c->at[i + 1][3] = snow, c->at[i + 1][4] = fog;
    }
}
void weather_plan(weather_course *c, int kind, int seed, float whole) { c->whole = limit(whole, 100, 2400), lay(c, 0, kind, seed); }
void weather_at(const weather_course *c, float t, float o[WEATHER_PARTS])
{
    int i, k; float a;
    t = fmodf(t > 0 ? t : 0, 2 * WEATHER_COURSE), t = t > WEATHER_COURSE ? 2 * WEATHER_COURSE - t : t, i = (int)t, i = i >= WEATHER_COURSE ? WEATHER_COURSE - 1 : i, a = t - (float)i;
    for (k = 0; k < WEATHER_PARTS; k++) o[k] = c->at[i][k] + (c->at[i + 1][k] - c->at[i][k]) * a;
}
void weather_turn(weather_course *c, int kind, int seed, float now)
{
    float o[WEATHER_PARTS]; int i;
    if (now >= WEATHER_COURSE - 1) { lay(c, 0, kind, seed); return; }    /* past the hour: at once */
    i = now > 1 ? (int)now : 1, weather_at(c, now, o), memcpy(c->at[i], o, sizeof o), lay(c, i, kind, seed);
}
void weather_set(const float at[WEATHER_PARTS]) { g_w.rain = at[0] * (1 - at[3]), g_w.wet = at[1] * (1 - at[3]), g_w.cover = at[2], g_w.snow = at[0] * at[3], g_w.white = at[1] * at[3], g_w.fog = at[4]; }
void weather_sand(float much) { g_w.sand = much * (1 - g_w.wet) * (1 - g_w.white) * (1 - g_w.rain) * (1 - .8f * g_w.fog); }
const weather *weather_now(void) { return &g_w; }
void weather_step(float dt)
{
    float a, blow; int i;
    if (!(dt > 0)) return;
    g_time += dt, blow = fmaxf(g_w.rain, g_w.cover * .5f);                /* it freshens before the rain comes */
    a = .64f + .35f * sinf(g_time * .021f) + .2f * sinf(g_time * .047f + 1), g_w.wind[0] = cosf(a), g_w.wind[1] = sinf(a);
    g_w.force = limit(.28f + .5f * blow + (.10f + .10f * g_w.rain) * sinf(g_time * .13f) + .06f * sinf(g_time * .41f + 2), .08f, 1);
    g_w.blown += dt * (25 + 110 * g_w.force);
    if (g_w.blown > 60000) g_w.blown -= 60000;           /* the gusts' pattern repeats there, see wind_at() */
    for (i = 0; i < WEATHER_RINGS; i++) if (g_w.ring[i][3] > 0 && (g_w.ring[i][2] += dt) > 3) g_w.ring[i][3] = 0;
}
static uint32_t mixed(uint32_t x) { x ^= x >> 16, x *= 0x7feb352du, x ^= x >> 15, x *= 0x846ca68bu; return x ^ x >> 16; }
static float corner(int x, int z) { return (float)(mixed((uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u) & 65535) / 65535.f; }
static float noise(float x, float z)
{
    const float i = floorf(x), k = floorf(z), u = x - i, v = z - k, a = u * u * (3 - 2 * u), b = v * v * (3 - 2 * v); const int n = (int)i, m = (int)k;
    const float p = corner(n, m) + (corner(n + 1, m) - corner(n, m)) * a, q = corner(n, m + 1) + (corner(n + 1, m + 1) - corner(n, m + 1)) * a;
    return p + (q - p) * b;
}
float weather_ice(float x, float z) { return g_w.white * weather_puddle_in(x, z, 1); }
float weather_puddle(float x, float z) { return weather_puddle_in(x, z, g_w.wet); }
float weather_puddle_in(float x, float z, float wet)
{
    const float n = noise(x / 85, z / 85) * .66f + noise(x / 27 + 7, z / 27 + 3) * .34f, from = .80f - .13f * wet;
    return wet < .3f ? 0 : smooth(from, from + .10f, n);
}
void weather_ring(float x, float z, float strength)
{
    float *r = g_w.ring[g_ring++ % WEATHER_RINGS];
    r[0] = x, r[1] = z, r[2] = 0, r[3] = limit(strength, 0, 1);
}

/* ---- the glass. A drop sticks until what pulls at it is stronger than what holds it; then it runs, takes others with it and leaves small ones behind */
static void add(float x, float y, float r)
{
    drop *d;
    if (g_ndrops == WEATHER_DROPS) { d = &g_drop[g_wait++ % WEATHER_DROPS]; if (d->runs) return; }      /* full: a resting one gives way */
    else d = &g_drop[g_ndrops++];
    memset(d, 0, sizeof *d), d->x = x, d->y = y, d->r = r, d->left = r * 2;
}
static float size(void) { const float a = chance(); return .0022f + .0085f * a * a * a * a + .0018f * chance(); }
void weather_wipe(void) { g_ndrops = 0, g_more = g_flakes = 0; }
void weather_splash(int n) { for (; n > 0; n--) add(chance() * g_wide, chance(), size() * 1.25f); }
void weather_glass(float dt, float wide, float speed, float ahead, float side, int open)
{
    const float air = limit(speed, 0, 90) / 26; int i, j;
    if (!(dt > 0)) return;
    dt = limit(dt, 0, .1f), g_wide = wide;
    if (open && g_w.rain > 0) for (g_more += dt * g_w.rain * (5 + .15f * limit(speed, 0, 60)) * wide; g_more >= 1; g_more--) add(chance() * wide, chance(), size());
    if (open && g_w.snow > 0) for (g_flakes += dt * g_w.snow * (2.5f + .10f * limit(speed, 0, 60)) * wide; g_flakes >= 1; g_flakes--) { const int n = g_ndrops; add(chance() * wide, chance(), .0035f + .0035f * chance()); if (g_ndrops > n) g_drop[n].white = 1; }
    for (i = 0; i < g_ndrops; i++) {
        drop *d = &g_drop[i]; const float out = d->x / wide * 2 - 1; float ax, ay, pull, hold, v, l;
        /* a pane that leans back: weight draws down, the air stream up and outwards; braking pushes it down, throttle up, a bend to the outside */
        if (d->white > 0) {                              /* a flake lies there, melts, and what is left is a small drop; the air stream takes it away sooner */
            d->white -= dt * (.35f + .5f * air * air);
            if (d->white <= 0) d->white = 0, d->r *= .45f;
            continue;
        }
        ax = -side * .9f + out * air * air * 5, ay = -7 + air * air * 9 + ahead * .8f;
        l = sqrtf(ax * ax + ay * ay) + 1e-3f, pull = l * d->r * d->r * 1e4f, hold = d->runs ? 1.4f : 3.6f, d->age += dt;
        if (pull > hold) {
            v = limit((pull - hold * .5f) * .055f, .02f, 2.2f), d->runs = 1;
            { const float w = sinf(d->y * 60 + d->x * 45 + d->r * 9000) * .35f; d->vx += ((ax - ay * w) / l * v - d->vx) * limit(dt * 9, 0, 1), d->vy += ((ay + ax * w) / l * v - d->vy) * limit(dt * 9, 0, 1); }
            d->x += d->vx * dt, d->y += d->vy * dt, d->left -= hypotf(d->vx, d->vy) * dt;
            if (d->left <= 0) { const float r = d->r; d->left = r * (1.4f + 2 * chance()) * (1 + air); if (r > .003f) { add(d->x - d->vx * r * 1.5f / v + (chance() - .5f) * r * .5f, d->y - d->vy * r * 1.5f / v, r * (.22f + .2f * chance())), d = &g_drop[i], d->r = r * .985f; } }
        } else d->runs = 0, d->vx = d->vy = 0, d->r -= dt * d->r * (.08f + .2f * air * air);                /* it dries, and the air stream blows it away: from about 80 km/h on more go than come */
        if (d->r < .0011f || d->x < -.03f || d->x > wide + .03f || d->y < -.03f || d->y > 1.03f) { *d = g_drop[--g_ndrops], i--; continue; }
    }
    for (i = 0; i < g_ndrops; i++) if (g_drop[i].runs || g_drop[i].r > .006f) for (j = 0; j < g_ndrops; j++) {
        drop *a = &g_drop[i]; const drop *b = &g_drop[j]; const float x = a->x - b->x, y = a->y - b->y, near_ = (a->r + b->r) * .8f;
        if (i == j || a->white > 0 || b->white > 0 || b->r > a->r || x * x + y * y > near_ * near_ || (a->runs && b->age < .25f && b->r < a->r * .5f)) continue;
        a->r = fminf(cbrtf(a->r * a->r * a->r + b->r * b->r * b->r), .017f), g_drop[j] = g_drop[--g_ndrops];
        if (i == g_ndrops) i = j;
        j--;
    }
}
int weather_drops(const weather_drop **o)
{
    int i;
    for (i = 0; i < g_ndrops; i++) g_out[i].x = g_drop[i].x, g_out[i].y = g_drop[i].y, g_out[i].r = g_drop[i].r, g_out[i].dx = g_drop[i].vx, g_out[i].dy = g_drop[i].vy, g_out[i].white = g_drop[i].white;
    *o = g_out;
    return g_ndrops;
}
