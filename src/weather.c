/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see weather.h */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "weather.h"

static weather g_w = {{.8f, .6f}, .3f}; static int g_rain; static float g_time; static int g_ring;
typedef struct { float x, y, r, vx, vy, left /* way until it leaves the next small one behind */, age; int runs; } drop;
static drop g_drop[WEATHER_DROPS]; static weather_drop g_out[WEATHER_DROPS]; static int g_ndrops, g_wait; static float g_more, g_wide = 1.78f;
static uint32_t g_dice = 88172645u;
static float chance(void) { g_dice ^= g_dice << 13, g_dice ^= g_dice >> 17, g_dice ^= g_dice << 5; return (float)(g_dice >> 8) / 16777216.f; }
static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float smooth(float a, float b, float x) { x = limit((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

static const float g_falls[WEATHER_RAINS] = {0, .4f, 1};
void weather_set(int rain, int at_once)
{
    g_rain = rain < 0 ? 0 : rain >= WEATHER_RAINS ? WEATHER_RAINS - 1 : rain;
    if (at_once) g_w.rain = g_falls[g_rain], g_w.wet = g_rain ? .6f + .4f * g_w.rain : 0;
}
const weather *weather_now(void) { return &g_w; }
void weather_step(float dt)
{
    const float want = g_falls[g_rain], wet = g_rain ? .6f + .4f * want : 0; float a; int i;
    if (!(dt > 0)) return;
    g_time += dt;
    g_w.rain += limit(want - g_w.rain, -dt / 6, dt / 6), g_w.wet += limit(wet - g_w.wet, -dt / 90, dt / 12);            /* it dries much more slowly */
    a = .64f + .35f * sinf(g_time * .021f) + .2f * sinf(g_time * .047f + 1), g_w.wind[0] = cosf(a), g_w.wind[1] = sinf(a);
    g_w.force = limit(.28f + .5f * g_w.rain + (.10f + .10f * g_w.rain) * sinf(g_time * .13f) + .06f * sinf(g_time * .41f + 2), .08f, 1);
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
float weather_puddle(float x, float z)
{
    const float n = noise(x / 85, z / 85) * .66f + noise(x / 27 + 7, z / 27 + 3) * .34f, from = .80f - .13f * g_w.wet;
    return g_w.wet < .3f ? 0 : smooth(from, from + .10f, n);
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
void weather_wipe(void) { g_ndrops = 0, g_more = 0; }
void weather_splash(int n) { for (; n > 0; n--) add(chance() * g_wide, chance(), size() * 1.25f); }
void weather_glass(float dt, float wide, float speed, float ahead, float side, int open)
{
    const float air = limit(speed, 0, 90) / 26; int i, j;
    if (!(dt > 0)) return;
    dt = limit(dt, 0, .1f), g_wide = wide;
    if (open && g_w.rain > 0) for (g_more += dt * g_w.rain * (28 + 3.2f * limit(speed, 0, 60)) * wide; g_more >= 1; g_more--) add(chance() * wide, chance(), size());
    for (i = 0; i < g_ndrops; i++) {
        drop *d = &g_drop[i]; const float out = d->x / wide * 2 - 1; float ax, ay, pull, hold, v, l;
        /* a pane that leans back: weight draws down, the air stream up and outwards; braking pushes it down, throttle up, a bend to the outside */
        ax = -side * .9f + out * air * air * 5, ay = -7 + air * air * 9 + ahead * .8f;
        l = sqrtf(ax * ax + ay * ay) + 1e-3f, pull = l * d->r * d->r * 1e4f, hold = d->runs ? 1.4f : 3.6f, d->age += dt;
        if (pull > hold) {
            v = limit((pull - hold * .5f) * .055f, .02f, 2.2f), d->runs = 1;
            { const float w = sinf(d->y * 60 + d->x * 45 + d->r * 9000) * .35f; d->vx += ((ax - ay * w) / l * v - d->vx) * limit(dt * 9, 0, 1), d->vy += ((ay + ax * w) / l * v - d->vy) * limit(dt * 9, 0, 1); }
            d->x += d->vx * dt, d->y += d->vy * dt, d->left -= hypotf(d->vx, d->vy) * dt;
            if (d->left <= 0) { const float r = d->r; d->left = r * (1.4f + 2 * chance()); if (r > .003f) { add(d->x - d->vx * r * 1.5f / v + (chance() - .5f) * r * .5f, d->y - d->vy * r * 1.5f / v, r * (.22f + .2f * chance())), d = &g_drop[i], d->r = r * .985f; } }
        } else d->runs = 0, d->vx = d->vy = 0, d->r -= dt * d->r * (.015f + .05f * air);                 /* it dries and is blown thin */
        if (d->r < .0011f || d->x < -.03f || d->x > wide + .03f || d->y < -.03f || d->y > 1.03f) { *d = g_drop[--g_ndrops], i--; continue; }
    }
    for (i = 0; i < g_ndrops; i++) if (g_drop[i].runs || g_drop[i].r > .006f) for (j = 0; j < g_ndrops; j++) {
        drop *a = &g_drop[i]; const drop *b = &g_drop[j]; const float x = a->x - b->x, y = a->y - b->y, near_ = (a->r + b->r) * .8f;
        if (i == j || b->r > a->r || x * x + y * y > near_ * near_ || (a->runs && b->age < .25f && b->r < a->r * .5f)) continue;
        a->r = fminf(cbrtf(a->r * a->r * a->r + b->r * b->r * b->r), .017f), g_drop[j] = g_drop[--g_ndrops];
        if (i == g_ndrops) i = j;
        j--;
    }
}
int weather_drops(const weather_drop **o)
{
    int i;
    for (i = 0; i < g_ndrops; i++) g_out[i].x = g_drop[i].x, g_out[i].y = g_drop[i].y, g_out[i].r = g_drop[i].r, g_out[i].dx = g_drop[i].vx, g_out[i].dy = g_drop[i].vy;
    *o = g_out;
    return g_ndrops;
}
