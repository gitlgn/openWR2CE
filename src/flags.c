/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see flags.h. A flag is a function: place on the cloth (x 0 .. 1.4 to the right, y 0 .. 1 down) to colour. */
#include "flags.h"
#include <math.h>
#include <string.h>

#define W 1.4f                                           /* the cloth's width, its height is 1 */
enum { WHITE = 0xf4f4f4, RED = 0xd01c28, BLACK = 0x101014, YELLOW = 0xf8d020 };

static int star(float x, float y, float r, float in, int points)      /* one point up; in: the inner corners' radius, a part of r */
{
    const float step = 6.2831853f / points, d = sqrtf(x * x + y * y); float a = fabsf(remainderf(atan2f(x, -y), step)), px, py, qx, qy;
    if (d >= r) return 0;
    px = d * cosf(a), py = d * sinf(a), qx = r * in * cosf(step / 2), qy = r * in * sinf(step / 2);
    return (px - r) * qy - py * (qx - r) < 0;
}
static int inside(const float (*p)[2], int n, float x, float y)
{
    int i, j, in = 0;
    for (i = 0, j = n - 1; i < n; j = i++) if ((p[i][1] > y) != (p[j][1] > y) && x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    return in;
}
static int cross(float x, float y, float thick, float reach) { x = fabsf(x), y = fabsf(y); return (x < thick && y < reach) || (y < thick && x < reach); }
static int bars(float at, int a, int b, int c) { return at < 1 / 3.f ? a : at < 2 / 3.f ? b : c; }

static int austria(float x, float y) { (void)x; return bars(y, RED, WHITE, RED); }
static int belgium(float x, float y) { (void)y; return bars(x / W, BLACK, YELLOW, 0xe03038); }
static int france(float x, float y) { (void)y; return bars(x / W, 0x1c3c94, WHITE, RED); }
static int russia(float x, float y) { (void)x; return bars(y, WHITE, 0x1c44a8, RED); }
static int swiss(float x, float y) { return cross(x - W / 2, y - .5f, .1f, .32f) ? WHITE : RED; }
static int scotland(float x, float y) { return fabsf(fabsf(x - W / 2) - fabsf(y - .5f) * W) < .11f ? WHITE : 0x1464b8; }
static int greece(float x, float y)
{
    const int blue = 0x1c64b4;
    if (x < 5 / 9.f && y < 5 / 9.f) return fabsf(x - 5 / 18.f) < 1 / 18.f || fabsf(y - 5 / 18.f) < 1 / 18.f ? WHITE : blue;
    return (int)(y * 9) & 1 ? WHITE : blue;
}
static int malta(float x, float y)
{
    const float a = x - .24f, b = y - .22f;
    if (cross(a, b, .035f, .12f) || a * a + b * b < .0032f) return a * a + b * b < .0012f ? 0xc8c8d0 : 0x9098a4;
    return x < W / 2 ? WHITE : RED;
}
static int china(float x, float y)
{
    static const float s[4][2] = {{.60f, .14f}, {.70f, .24f}, {.70f, .38f}, {.60f, .48f}}; int i;
    if (star(x - .33f, y - .30f, .19f, .382f, 5)) return 0xffde00;
    for (i = 0; i < 4; i++) {                            /* each with a point to the big one */
        const float a = x - s[i][0], b = y - s[i][1], u = .33f - s[i][0], v = .30f - s[i][1], l = sqrtf(u * u + v * v);
        if (star((a * -v + b * u) / l, -(a * u + b * v) / l, .062f, .382f, 5)) return 0xffde00;
    }
    return 0xd8201c;
}
static int canada(float x, float y)
{
    static const float half[][2] = {{0, -.36f}, {.065f, -.235f}, {.125f, -.265f}, {.095f, -.075f}, {.185f, -.165f}, {.205f, -.115f}, {.30f, -.13f}, {.268f, -.035f}, {.315f, .005f}, {.165f, .125f}, {.18f, .185f}, {.018f, .165f}, {.022f, .34f}, {0, .34f}};
    if (fabsf(x - W / 2) > W / 4) return RED;
    return inside(half, sizeof half / sizeof *half, fabsf(x - W / 2), y - .5f) ? RED : WHITE;
}
static int jack(float x, float y)                        /* the Union Jack, 0 .. 1.4 by 0 .. 1 */
{
    const float a = x - W / 2, b = y - .5f, n = sqrtf(1 + W * W), d = (a - b * W) / n, e = (a + b * W) / n; const int left = a < 0;
    if (fabsf(a) < .1f || fabsf(b) < .1f) return RED;
    if (fabsf(a) < .167f || fabsf(b) < .167f) return WHITE;
    if ((left ? -d : d) > -.067f && (left ? -d : d) < 0 && (a < 0) == (b < 0)) return RED;
    if ((left ? -e : e) > 0 && (left ? -e : e) < .067f && (a < 0) != (b < 0)) return RED;
    return fabsf(d) < .1f || fabsf(e) < .1f ? WHITE : 0x14286c;
}
static int australia(float x, float y)
{
    static const float s[5][3] = {{1.05f, .17f, .07f}, {.90f, .43f, .07f}, {1.19f, .37f, .07f}, {1.05f, .82f, .07f}, {1.115f, .53f, .04f}}; int i;
    if (x < W / 2 && y < .5f) return jack(x * 2, y * 2);
    if (star(x - W / 4, y - .75f, .15f, .45f, 7)) return WHITE;
    for (i = 0; i < 5; i++) if (star(x - s[i][0], y - s[i][1], s[i][2], .45f, i < 4 ? 7 : 5)) return WHITE;
    return 0x14286c;
}
static int mexico(float x, float y)                      /* the eagle only as far as one sees it at this size */
{
    static const float bird[][2] = {{-.03f, -.17f}, {.03f, -.19f}, {.075f, -.16f}, {.04f, -.14f}, {.05f, -.08f}, {.15f, -.13f}, {.13f, .0f}, {.06f, .06f}, {.03f, .1f}, {-.05f, .1f}, {-.13f, .06f}, {-.15f, -.08f}, {-.06f, -.06f}};
    const float a = x - W / 2, b = y - .5f, d = sqrtf(a * a + b * b);
    if (inside(bird, sizeof bird / sizeof *bird, a, b)) return b > .03f ? 0x8c5c24 : 0x6c4418;
    if (d > .155f && d < .19f && b > .02f) return 0x3c7c34;
    return bars(x / W, 0x0c6c48, WHITE, 0xc81c30);
}
static int chicago(float x, float y)                     /* the city's */
{
    int i;
    for (i = 0; i < 4; i++) if (star(x - (.25f + .3f * i), y - .5f, .125f, .5f, 6)) return RED;
    return (y > .15f && y < .32f) || (y > .68f && y < .85f) ? 0x78bce8 : WHITE;
}
static int arizona(float x, float y)                     /* the state's, for the desert with the cacti */
{
    if (star(x - W / 2, y - .5f, .27f, .382f, 5)) return 0xc87028;
    if (y >= .5f) return 0x18306c;
    return (int)(atan2f(.5f - y, x - W / 2) / 3.1415927f * 13) & 1 ? 0xfcc828 : 0xc02030;
}
static int arctic(float x, float y)                      /* ours: nobody's land, a snow crystal */
{
    const float a = x - W / 2, b = y - .5f, d = sqrtf(a * a + b * b), t = remainderf(atan2f(b, a) - 1.5707963f, 1.0471976f), u = d * cosf(t), v = fabsf(d * sinf(t)); int i;
    if (u < .38f && v < .018f) return WHITE;
    for (i = 0; i < 2; i++) if (fabsf((u - (.16f + .11f * i)) - v * .6f) < .02f && v < .1f - .02f * i) return WHITE;
    return y < .5f ? 0x5ca4dc : 0x3c80c0;
}
static int scifi(float x, float y)                       /* ours: a planet with its ring among stars */
{
    static const float s[][2] = {{.28f, .22f}, {.42f, .70f}, {.36f, .46f}, {1.08f, .20f}, {1.14f, .56f}, {.98f, .80f}, {.56f, .16f}, {.60f, .86f}, {1.0f, .38f}, {.22f, .6f}};
    const float a = x - W / 2, b = y - .5f, u = a * .94f - b * .34f, v = (a * .34f + b * .94f) * 3.6f, ring = sqrtf(u * u + v * v), d = sqrtf(a * a + b * b); int i;
    if (ring > .33f && ring < .43f && (v > 0 || d > .22f)) return ring > .385f ? 0x58d0d8 : 0xa8f0f0;
    if (d < .22f) return a + b > .12f ? 0xa04cac : fabsf(b + a * .35f + .06f) < .03f ? 0xe8a0e0 : 0xd878d4;
    for (i = 0; i < (int)(sizeof s / sizeof *s); i++) if (star(x - s[i][0], y - s[i][1], i % 3 ? .022f : .038f, .4f, 4)) return WHITE;
    return 0x28246c;
}
static int finish(float x, float y) { return ((int)(x * 5) + (int)(y * 5)) & 1 ? BLACK : WHITE; }

static const struct { const char *land; int (*at)(float x, float y); } FLAG[] = {
    {"Austral", australia}, {"AustKang", australia}, {"Austria", austria}, {"Korsika", france}, {"Belgien", belgium}, {"Kanada", canada}, {"N1Maya", mexico}, {"N1Arctic", arctic}, {"N1Chicago", chicago},
    {"N1Cactus", arizona}, {"N1China", china}, {"N1Greece", greece}, {"N1SciFi", scifi}, {"N1Scotland", scotland}, {"N1Swiss", swiss}, {"N1Moscow", russia}, {"N1Malta", malta}, {"N1Bonus", finish}};

int flag_draw(const char *land, uint8_t *out)
{
    enum { FINE = 3 }; int i, x, y, k;
    for (i = 0; i < (int)(sizeof FLAG / sizeof *FLAG) && strcmp(FLAG[i].land, land); i++) ;
    if (i == (int)(sizeof FLAG / sizeof *FLAG)) return 0;
    for (y = 0; out && y < FLAG_SIZE; y++) for (x = 0; x < FLAG_SIZE; x++, out += 4) {
        float sum[3] = {0}, seen = 0; int n = 0;
        for (k = 0; k < FINE * FINE; k++) {              /* as the original's: a round piece of cloth between two waving edges, two folds of light, darker and thinner to the sides */
            const float px = ((x + (k % FINE + .5f) / FINE) / FLAG_SIZE - .5f) * 2, py = ((y + (k / FINE + .5f) / FINE) / FLAG_SIZE - .5f) * 2;
            const float wave = .022f * cosf(px * 9.5f + 1), cx = (px + .65f) / 1.3f * W, cy = (py - wave + .47f) / .94f, r = px * px + py * py;
            if (r > .4225f || cy < 0 || cy >= 1) continue;
            const float in = sqrtf(1 - r / .4225f), shade = (.78f + .12f * cosf((px + .42f) * 8.2f)) * (.55f + .45f * (in < .5f ? in * 2 : 1)), shine = .07f * (1 + cosf((px + .42f) * 8.2f)); const int c = FLAG[i].at(cx < 0 ? 0 : cx >= W ? W - .0001f : cx, cy);
            int j; for (j = 0; j < 3; j++) sum[j] += (c >> 8 * j & 255) * shade + 255 * shine;
            n++, seen += in < .5f ? .3f + 1.4f * in : 1;
        }
        const float whole = seen / (FINE * FINE);
        for (k = 0; k < 3; k++) { const float c = n ? sum[k] / n : 0; out[k] = (uint8_t)(c > 255 ? 255 : c); }
        out[3] = (uint8_t)(whole * 160);
    }
    return 1;
}
