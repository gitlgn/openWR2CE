/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see alps4.h. From opennice (game/alps4.c), same licence: what is changed here has to be changed there too.
 * Road, ground, houses and light are the original's. From here: the way back, racing line, trees, cows, spectators, rails with posts, boards,
 * the start's arch, pit lane, tunnels, sounds, land below and between the roads. Always the same, replays need that.
 * Other than there: everything becomes faces of the file (there posts, boards, arch and land are put into the loaded level, only to be seen; here
 * they are solid like all faces) and stands behind the original's own faces; no curve hints and no sorting along the road, as nothing here asks
 * for them: the ranges of faces and things of a road point (+56 .. +67) are only right for what the original has. */
#define _CRT_SECURE_NO_WARNINGS
#include "alps4.h"
#include "n2track.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

enum { ROAD = 1300, OBJECTS = 960, KINDS = 20, KERB = 72, MOST = 65535 };
static const int tunnel[3][2] = {{403, 532}, {645, 690}, {1198, 1238}};           /* not marked in the original */
static const float pit[3] = {66, 88, 180}, pit_way[6] = {29315, 29385, 29395, 29530, 29545, 29625}, round_way = 43508.8f;
/* pictures that are not in the level's list, but in those of the other three: rail, boards, arch */
static const char *const more_tex[3] = {"LEITPL", "LEINKRAM", "START"};
/* Road point: +0 position, +12 racing line, +16 distance, +20 matrix whose columns are right, up, forward, +56 ranges */
enum { RX = 20, RZ = 44, FX = 28, FZ = 52 };

static uint32_t u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static float f32(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
static void putf(uint8_t *p, float v) { memcpy(p, &v, 4); }
static uint32_t g_dice;
static float dice(void) { g_dice = g_dice * 1664525u + 1013904223u; return (float)(g_dice >> 8) / 16777216.0f; }
static float clamp(float v, float lo, float hi) { return !(v >= lo) ? lo : v > hi ? hi : v; }      /* not a number: lo */
static uint8_t *raw_file(const char *game, const char *ending, size_t *size)
{
    char path[40];
    snprintf(path, sizeof path, "Austria/austria4.%.3s", ending), *size = 0;
    return n2track_read_game(game, path, size);
}

/* ---- the parts of an LVL ---- */
typedef struct { uint32_t nv, nf, nr, no, ns, shade; uint8_t *vert, *face, *road, *object, *shadow, *end; } parts;
static int part(parts *p, uint8_t *b, size_t n)
{
    size_t need;
    if (!b || n < 12) return 0;
    p->nv = u16(b), p->nf = u16(b + 2), p->nr = u16(b + 4), p->no = u16(b + 6), p->ns = u16(b + 8), p->shade = u16(b + 10);
    need = 12 + 16 * (size_t)p->nv + 48 * (size_t)p->nf + 76 * (size_t)p->nr + 56 * (size_t)p->no + 2 * (size_t)p->ns + (p->shade ? 2 * (size_t)p->nr : 0);
    if (p->nr != ROAD || !p->nv || !p->nf || need > n) return 0;
    p->vert = b + 12, p->face = p->vert + 16 * (size_t)p->nv, p->road = p->face + 48 * (size_t)p->nf, p->object = p->road + 76 * ROAD;
    p->shadow = p->object + 56 * (size_t)p->no, p->end = p->shadow + 2 * (size_t)p->ns;
    return 1;
}
/* the file this was made for: its last points lie beyond the start line */
static int raw_part(parts *p, uint8_t *b, size_t n)
{
    return part(p, b, n) && f32(p->road + 76 * (ROAD - 20) + 8) < -300 && f32(p->road + 76 * (ROAD - 20) + 8) > -900 && f32(p->road + 76 * (ROAD - 1) + 8) > 0;
}
static uint8_t *point(const parts *p, int i) { return p->road + 76 * ((i % ROAD + ROAD) % ROAD); }
static const uint8_t *vertex(const parts *p, const uint8_t *face, int k) { return p->vert + 16 * (size_t)(u16(face + 24 + 6 * k) % p->nv); }
static int corners(const uint8_t *face) { const int n = (int)u16(face + 20); return n == 3 || n == 4 ? n : 0; }

/* ---- the way back, as the other tracks' twins have it: the racing line keeps its number ---- */
static void turn_around(const parts *p)
{
    uint8_t *old = malloc(78 * ROAD), *shade = p->shade ? p->end : NULL; float dist = 0; int i, k;
    if (!old) return;
    memcpy(old, p->road, 76 * ROAD);
    if (shade) memcpy(old + 76 * ROAD, shade, 2 * ROAD);
    for (i = 0; i < ROAD; i++) {
        const int from = (ROAD - i) % ROAD; uint8_t *r = p->road + 76 * i; float f[14], was[3];
        memcpy(r, old + 76 * from, 76), memcpy(f, r, sizeof f);
        if (i) memcpy(was, r - 76, 12), dist += sqrtf((f[0] - was[0]) * (f[0] - was[0]) + (f[1] - was[1]) * (f[1] - was[1]) + (f[2] - was[2]) * (f[2] - was[2]));
        f[4] = dist;
        for (k = 0; k < 9; k++) f[5 + k] = k % 3 == 1 ? f[5 + k] : -f[5 + k];       /* right and forward turn round, up stays */
        memcpy(r, f, sizeof f);
        if (shade) memcpy(shade + 2 * i, old + 76 * ROAD + 2 * from, 2);
    }
    free(old);
}

/* The last four points lie beyond the start line, on the first ones' road: the last twenty are spread anew up to it. */
static void close_round(const parts *p)
{
    enum { FROM = ROAD - 20 };
    uint8_t old[20 * 76]; float a[3], dist; int i, k, j;
    memcpy(old, p->road + 76 * FROM, sizeof old), memcpy(a, old, 12), dist = f32(old + 16);
    for (i = 1; i < 20; i++) {
        uint8_t *r = p->road + 76 * (FROM + i); float at[3];
        for (k = 0; k < 3; k++) at[k] = a[k] * (1 - (float)i / 20);
        for (j = 0; j < 19 && f32(old + 76 * (j + 1) + 8) < at[2]; j++) ;
        memcpy(r, at, 12), putf(r + 16, dist + sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) * (float)i / 20);
        for (k = 0; k < 4; k++)                          /* of the old points before and behind */
            memcpy(r + 56 + 2 * k, old + 76 * (k & 1 ? i > 15 ? 19 : j + 2 > 19 ? 19 : j + 2 : j > 0 ? j - 1 : 0) + 56 + 2 * k, 2);
    }
}

static int in_tunnel(int i, int more) { int k; for (k = 0; k < 3; k++) if (i >= tunnel[k][0] - more && i < tunnel[k][1] + more) return 1; return 0; }
static void racing_line(const parts *p)                  /* a springy rod between the kerbs: bends as little as it can */
{
    static const float w[5] = {1, -4, 6, -4, 1};
    static float at[ROAD][2], right[ROAD][2], off[ROAD]; int i, k, round, step;
    for (i = 0; i < ROAD; i++) { const uint8_t *r = point(p, i); at[i][0] = f32(r), at[i][1] = f32(r + 8), right[i][0] = f32(r + RX), right[i][1] = f32(r + RZ), off[i] = 0; }
    for (step = 16; step; step /= 2) for (round = 0; round < 400; round++) for (i = 0; i < ROAD; i++) {
        const float most = in_tunnel(i, 4) ? 26.0f : 40.0f; float pull = 0;
        for (k = 0; k < 5; k++) {
            const int j = (i + (k - 2) * step + ROAD) % ROAD;
            pull += w[k] * ((at[j][0] + off[j] * right[j][0]) * right[i][0] + (at[j][1] + off[j] * right[j][1]) * right[i][1]);
        }
        off[i] = clamp(off[i] - pull * 0.12f, -most, most);
    }
    for (i = 0; i < ROAD; i++) putf(p->road + 76 * i + 12, off[i]);
}

/* ---- what stands beside the road ---- */
static const char kind[KINDS][16] = {"&aust_tanne1_s", "&aust_tanne2_s", "&aust_tanne4_s", "&baum1n",              /* the original's list */
                                     "&aust_baum2_s", "&bush_s1", "&bush_s2", "&aust_baum4", "&baum5n", "&baum6n", "&baum7n", "&aust_rind",
                                     "zusch1", "zusch2", "zusch3", "zusch4", "zusch5", "zusch6", "zusch7", "&aust_tanne3_s"};
typedef struct { float pos[3], light; int snow; } spot;
typedef struct { int8_t sort[256]; const parts *p; } ground; /* per texture: 1 snow, 2 grass, 0 anything else, -1 seen through */

static int sort_of(const char *name)
{
    static const char *const thin[] = {"TANNE", "TANNE2", "ZAUN", "BAUM21", "BAUM26", "BAUM13", "BALKON"}; int i;
    for (i = 0; i < 7; i++) if (!_stricmp(name, thin[i])) return -1;
    return !_stricmp(name, "SCHNEE") ? 1 : !_stricmp(name, "GRAS") || !_stricmp(name, "GRAS1") ? 2 : 0;
}
/* the shares of three corners in the place x, z; 0 = not in the triangle */
static int inside(const float *a, const float *b, const float *c, float x, float z, float s[3])
{
    const float d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
    if (!(fabsf(d) > 0.01f)) return 0;
    s[0] = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / d, s[1] = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / d, s[2] = 1 - s[0] - s[1];
    return !(s[0] < 0 || s[1] < 0 || s[0] + s[1] > 1);
}
static void corner_of(const parts *p, const uint8_t *f, int k, float v[4]) { const uint8_t *q = vertex(p, f, k); memcpy(v, q + 4, 12), v[3] = (float)(int16_t)u16(q); }

static int fall(const ground *g, int at, float x, float z, spot *s)                 /* the topmost face there; 0 = nothing one can stand on */
{
    const parts *p = g->p; uint32_t lo = p->nf, hi = 0, i; int k, sort = 0, j; float top = -1e9f;
    s->light = 0;
    for (k = -5; k <= 5; k++) {
        const uint8_t *r = point(p, at + k);
        if (at + k < 0 || at + k >= ROAD) continue;
        lo = u16(r + 60) < lo ? u16(r + 60) : lo, hi = u16(r + 62) > hi ? u16(r + 62) : hi;
    }
    for (i = lo; i <= hi && i < p->nf; i++) {
        const uint8_t *f = p->face + 48 * (size_t)i; const int n = corners(f), what = g->sort[u16(f + 2) & 255]; float v[4][4], q[3];
        if (!n || what < 0) continue;
        for (j = 0; j < n; j++) corner_of(p, f, j, v[j]);
        for (j = 2; j < n; j++) if (inside(v[0], v[j - 1], v[j], x, z, q)) {
            const float y = q[0] * v[0][1] + q[1] * v[j - 1][1] + q[2] * v[j][1];
            if (y > top) top = y, sort = what, s->light = q[0] * v[0][3] + q[1] * v[j - 1][3] + q[2] * v[j][3];
        }
    }
    s->pos[0] = x, s->pos[1] = top, s->pos[2] = z, s->snow = sort == 1;
    return sort;
}

typedef struct { uint8_t *object, *shadow; uint32_t no, ns; int verts[KINDS]; ground g; } planting;
static int plant(planting *t, int at, int side, float away, int what, float size, float steep, float wide)
{
    static const float around[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    const uint8_t *r = point(t->g.p, at); uint8_t *w = t->object + 56 * (size_t)t->no; const int n = t->verts[what]; spot s, e; int i;
    float x = f32(r) + f32(r + RX) * away * side, z = f32(r + 8) + f32(r + RZ) * away * side, o[13] = {0}, light;
    if (t->no >= OBJECTS || !n || t->ns + (uint32_t)n > MOST || !fall(&t->g, at, x, z, &s)) return 0;
    if (fabsf(s.pos[1] - f32(r + 4)) > 420) return 0;
    if (kind[what][0] == '&' && (strstr(kind[what], "_s") != NULL) != s.snow) return 0;      /* snow on it in the snow only */
    for (i = 0; i < 4; i++) if (!fall(&t->g, at, x + around[i][0] * wide, z + around[i][1] * wide, &e) || fabsf(e.pos[1] - s.pos[1]) > steep * wide) return 0;
    for (i = 0; i < ROAD; i++) {                         /* no road near, neither this one nor another bend of it */
        const uint8_t *q = point(t->g.p, i); const float dx = f32(q) - x, dz = f32(q + 8) - z, dy = f32(q + 4) - s.pos[1];
        if (dx * dx + dz * dz < (away < 80 ? (away - 5) * (away - 5) : 76.0f * 76) && dy > -400 && dy < 200) return 0;
    }
    for (i = 0; i < (int)t->no; i++) {
        const uint8_t *q = t->object + 56 * i; const float dx = f32(q) - x, dz = f32(q + 8) - z, room = u16(q + 54) == 0xffff ? 60 : wide * 0.9f;
        if (dx * dx + dz * dz < room * room) return 0;
    }
    o[0] = x, o[1] = s.pos[1] - (kind[what][0] == '&' ? 60 * size * steep * 0.1f : 0), o[2] = z, o[3] = size, o[4] = o[8] = o[12] = 1;
    if (kind[what][0] != '&') {                          /* spectators look at the road: their third column points away from it; and up or down the road */
        const float d = sqrtf(f32(r + RX) * f32(r + RX) + f32(r + RZ) * f32(r + RZ)), turn = atan2f(side * f32(r + RX) / d, side * f32(r + RZ) / d) + (dice() - 0.5f) * 1.5f;
        o[12] = o[4] = cosf(turn), o[6] = sinf(turn), o[10] = -o[6];
    }
    memcpy(w, o, sizeof o), put16(w + 52, t->ns), put16(w + 54, (uint32_t)what);
    light = clamp(s.light * 0.72f + 38, 64, 256);
    for (i = 0; i < n; i++, t->ns++) put16(t->shadow + 2 * (size_t)t->ns, (uint32_t)light);
    t->no++;
    return 1;
}

static void plants(planting *t)
{
    static const struct { int what, part; float small_, big; } snow[7] = {{2, 53, 0.45f, 1.0f}, {1, 18, 0.4f, 0.75f}, {0, 12, 0.4f, 0.75f}, {19, 2, 0.4f, 0.6f}, {4, 3, 0.4f, 0.6f}, {5, 7, 0.3f, 0.6f}, {6, 5, 0.4f, 0.7f}},
        green[5] = {{7, 34, 0.35f, 0.9f}, {3, 20, 0.35f, 0.8f}, {8, 14, 0.28f, 0.6f}, {9, 18, 0.28f, 0.55f}, {10, 14, 0.35f, 0.55f}};
    static const int crowd[4][2] = {{2, 52}, {1268, 1299}, {886, 897}, {908, 922}}, herd[5] = {742, 800, 868, 948, 1050};
    int i, k, side, n;
    /* each throw in a statement of its own: the order within one is the compiler's */
    g_dice = 4;
    for (k = 0; k < 4; k++) for (i = crowd[k][0]; i < crowd[k][1]; i += 2) for (side = -1; side <= 1; side += 2) if (dice() < 0.62f) {      /* at the start, in the village and by the petrol station */
        const float size = 0.14f + 0.03f * dice(); const int who = 12 + (int)(dice() * 6.99f); const float away = KERB - 4 + 16 * dice();
        plant(t, i, side, away, who, size, 0.7f, 9);
    }
    for (k = 0; k < 5; k++) for (side = -1; side <= 1; side += 2) for (i = n = 0; i < 24 && n < 5; i++) {
        const float size = 0.34f + 0.1f * dice(), away = 120 + 170 * dice(); const int at = herd[k] + (int)(dice() * 14);
        n += plant(t, at, side, away, 11, size, 0.25f, 14);
    }
    for (i = 0; i < ROAD; i++) for (side = -1; side <= 1; side += 2) {
        const float s = (float)i / 23 + side * 5, dense = 0.5f + 0.5f * sinf(s) * sinf(s * 0.37f + 1);         /* woods and clearings */
        int tries = dice() < 0.45f * dense ? 2 : dice() < 0.4f;
        while (tries--) {
            const float u = dice(), away = 82 + 300 * u * sqrtf(u); float pick = dice() * 100, size; int low, w;
            for (w = 0; w < 6 && (pick -= (float)snow[w].part) >= 0; w++) ;
            size = snow[w].small_ + (snow[w].big - snow[w].small_) * dice(), low = snow[w].what == 5 || snow[w].what == 6;
            if (plant(t, i, side, away, snow[w].what, size, 0.8f, low ? 18.0f : 30.0f)) continue;
            for (pick = dice() * 100, w = 0; w < 4 && (pick -= (float)green[w].part) >= 0; w++) ;
            size = green[w].small_ + (green[w].big - green[w].small_) * dice();
            plant(t, i, side, away, green[w].what, size, 0.8f, 30);
        }
    }
}

/* ---- faces of our own, behind the original's ---- */
typedef struct { uint8_t *vert, *face; uint32_t v0, f0 /* the original's */, nv, nf; } build;
static int room(const build *b, uint32_t nv, uint32_t nf) { return b->v0 + b->nv + nv <= MOST && b->f0 + b->nf + nf <= MOST; }
static uint32_t add_vertex(build *b, const float pos[3], float light)
{
    uint8_t *o = b->vert + 16 * (size_t)b->nv;
    put16(o, (uint32_t)(int)clamp(light, -32768, 32767)), put16(o + 2, 0), memcpy(o + 4, pos, 12);
    return b->v0 + b->nv++;
}
static uint32_t texel(float v) { return (uint32_t)(int)clamp(floorf(v * 4096 - 7.5f), -32768, 32767); }
static void add_face(build *b, int tex, int flags, int a, const float normal[3], int n, const uint32_t *vert, const float uv[][2])
{
    uint8_t *o = b->face + 48 * (size_t)b->nf++; int k;
    memset(o, 0, 48), put16(o, (uint32_t)flags), put16(o + 2, (uint32_t)tex), put16(o + 4, 0xffff), o[6] = (uint8_t)a, memcpy(o + 8, normal, 12), put16(o + 20, (uint32_t)n);
    for (k = 0; k < n; k++) put16(o + 24 + 6 * k, vert[k]), put16(o + 26 + 6 * k, texel(uv[k][0])), put16(o + 28 + 6 * k, texel(uv[k][1]));
}
static void quad(build *b, const float at[4][3], const float uv[4][2], int tex, int flags, int bright, float light, const float *only)       /* from both sides; only: from this one */
{
    float e[3], f[3], n[3], d; uint32_t v[4]; int k, s;
    if (!room(b, 4, 2)) return;
    for (k = 0; k < 3; k++) e[k] = at[1][k] - at[0][k], f[k] = at[2][k] - at[0][k];
    n[0] = e[1] * f[2] - e[2] * f[1], n[1] = e[2] * f[0] - e[0] * f[2], n[2] = e[0] * f[1] - e[1] * f[0], d = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!(d > 0 && d < 1e9f)) return;
    for (k = 0; k < 4; k++) v[k] = add_vertex(b, at[k], light);
    if (only) { add_face(b, tex, flags, bright, only, 4, v, uv); return; }
    for (s = 1; s >= -1; s -= 2) { float to[3]; for (k = 0; k < 3; k++) to[k] = s * n[k] / d; add_face(b, tex, flags, bright, to, 4, v, uv); }
}
static void beside(const uint8_t *r, float away, float y, float *out) { out[0] = f32(r) + f32(r + RX) * away, out[1] = y, out[2] = f32(r + 8) + f32(r + RZ) * away; }

static float turning(const parts *p, int i)              /* degrees a point, over five; > 0: towards column 0 */
{
    float sum = 0; int k;
    for (k = -2; k <= 2; k++) { const uint8_t *q = point(p, i + k), *s = point(p, i + k + 1); sum += asinf(clamp(f32(s + FX) * f32(q + RX) + f32(s + FZ) * f32(q + RZ), -1, 1)) * 57.29578f / 5; }
    return sum;
}
static int height(const parts *p, float x, float y, float z, float *out, float *light)            /* of the ground nearest to y */
{
    uint32_t i; int j, found = 0;
    for (i = 0; i < p->nf; i++) {
        const uint8_t *f = p->face + 48 * (size_t)i; const int n = u16(f) & 0x2000 ? 0 : corners(f); float a[4], b[4], c[4], q[3], h;
        if (!n) continue;
        corner_of(p, f, 0, a);
        if (!(fabsf(a[0] - x) + fabsf(a[2] - z) <= 700)) continue;
        for (j = 2; j < n; j++) {
            corner_of(p, f, j - 1, b), corner_of(p, f, j, c);
            if (!inside(a, b, c, x, z, q)) continue;
            h = q[0] * a[1] + q[1] * b[1] + q[2] * c[1];
            if (!found || fabsf(h - y) < fabsf(*out - y)) *out = h, *light = q[0] * a[3] + q[1] * b[3] + q[2] * c[3], found = 1;
        }
    }
    return found;
}

/* Guard rails on the outer side of the curves, 1.9 to 5 above the road as on the other tracks, since the bumpers are 4 above it; behind each
 * one's beginning a post; boards behind them, whose arrows point to the inner side */
static void rails(build *b, const ground *g, const int tex[3])
{
    static const float whole[4][2] = {{0, 0}, {0.996f, 0}, {0.996f, 0.12f}, {0, 0.12f}}, post[4][2] = {{0.1f, 0.02f}, {0.12f, 0.02f}, {0.12f, 0.1f}, {0.1f, 0.1f}},
        arrow[4][2] = {{0.473f, 0.34f}, {0.629f, 0.34f}, {0.629f, 0.203f}, {0.473f, 0.203f}}, leg[4][2] = {{0.72f, 0.81f}, {0.73f, 0.81f}, {0.73f, 0.82f}, {0.72f, 0.82f}};
    static float h[ROAD], light[ROAD]; static int8_t side[ROAD];       /* of the rail from here to the next point, 0 = none */
    const parts *p = g->p; int i, k, n, e;
    memset(side, 0, sizeof side);
    for (i = 0; i < ROAD; i += n + 1) {
        float angle = 0, most = 0, bend = turning(p, i); const int sign = bend > 0 ? 1 : -1; int last = 0;
        for (n = 0; n < 120 && i + n < ROAD && (bend = turning(p, i + n) * sign) > 0.8f; n++) angle += bend, most = fmaxf(most, bend);
        if (angle < 50 || most < 2.4f) continue;
        for (e = -3; e <= n + 3; e++) {
            const int at = (i + e + ROAD) % ROAD; const uint8_t *r = point(p, at); spot road, s; int ok;
            fall(g, at, f32(r) - sign * 50 * f32(r + RX), f32(r + 8) - sign * 50 * f32(r + RZ), &road);       /* no ground at all: far below */
            fall(g, at, f32(r) - sign * 63 * f32(r + RX), f32(r + 8) - sign * 63 * f32(r + RZ), &s);
            /* on a bank it would pass above the bumpers, in a ditch below */
            ok = !in_tunnel(at, 3) && !(at > 894 && at < 910) && fabsf(road.pos[1] - f32(r + 4)) < 9 && s.pos[1] - road.pos[1] > -5 && s.pos[1] - road.pos[1] < 3;
            if (ok) h[at] = road.pos[1] + clamp(s.pos[1] - road.pos[1], -0.6f, 1.1f), light[at] = s.light;
            if (ok && last && at) side[at - 1] = (int8_t)-sign;
            last = ok;
        }
        for (e = 0; e < n; e += 2) {
            const int at = (i + e) % ROAD; const uint8_t *r = point(p, at); const float out = (float)-sign; float q[3], c[4][3], y, l;
            beside(r, out * 63, 0, q);
            if (in_tunnel(at, 3) || (at > 894 && at < 910) || !height(p, q[0], f32(r + 4), q[2], &y, &l) || !(y - f32(r + 4) > -5 && y - f32(r + 4) < 9)) continue;
            y += 6.4f;
            beside(r, out * 66, y + 7.4f, c[0]), beside(r, out * 75, y + 7.4f, c[1]), beside(r, out * 75, y, c[2]), beside(r, out * 66, y, c[3]);
            quad(b, c, arrow, tex[1], 0x20, 204, fmaxf(l, 128), NULL);
            beside(r, out * 70, y, c[0]), beside(r, out * 71, y, c[1]), beside(r, out * 71, y - 9, c[2]), beside(r, out * 70, y - 9, c[3]);
            quad(b, c, leg, tex[1], 0x20, 204, l * 0.7f, NULL);
        }
    }
    for (i = 0; i + 1 < ROAD; i++) if (side[i]) {
        const uint8_t *r = point(p, i), *s = point(p, i + 1); const float away = side[i] * 63.0f; float c[4][3], g4[4][3], nx, nz, l;
        beside(r, away, h[i] + 5, c[0]), beside(s, away, h[i + 1] + 5, c[1]), beside(s, away, h[i + 1] + 1.9f, c[2]), beside(r, away, h[i] + 1.9f, c[3]);
        quad(b, c, whole, tex[0], 0x120, 255, (light[i] + light[i + 1]) * 0.45f, NULL);
        nx = c[1][2] - c[0][2], nz = c[0][0] - c[1][0], l = sqrtf(nx * nx + nz * nz);
        if (!(l > 0)) continue;
        if (nx * (f32(r) - c[0][0]) + nz * (f32(r + 8) - c[0][2]) > 0) l = -l;        /* away from the road */
        for (k = 0; k < 4; k++) {
            const float off = k == 1 || k == 2 ? 1.4f : 0.2f;
            g4[k][0] = c[0][0] + nx / l * off, g4[k][1] = c[0][1] - (k < 2 ? 1.0f : 10.0f), g4[k][2] = c[0][2] + nz / l * off;
        }
        quad(b, g4, post, tex[0], 0x120, 204, light[i] * 0.54f, NULL);
    }
}

static void arch(build *to, const char *game, const parts *p, int tex)       /* that of the first track, from its own files */
{
    size_t size = 0, nt = 0, end; uint8_t *b = n2track_read_game(game, "Austria/austria1.LVL", &size), *t = n2track_read_game(game, "Austria/austria1.TXI", &nt); uint32_t f, which = 256; int k, n; parts q = {0};
    if (b && t && size > 12) {
        q.nv = u16(b), q.nf = u16(b + 2), q.vert = b + 12, end = 12 + 16 * (size_t)q.nv + 48 * (size_t)q.nf;
        for (f = 0; f < 256 && 32 * ((size_t)f + 1) <= nt; f++) if (!_strnicmp((char *)t + 32 * f, "START", 6)) which = f;
        if (q.nv && end + 76 <= size) for (q.face = q.vert + 16 * (size_t)q.nv, q.road = b + end, f = 0; f < q.nf; f++) {
            const uint8_t *s = q.face + 48 * (size_t)f; float c[4][3], uv[4][2], normal[3];
            if (u16(s + 2) != which || u16(s + 20) != 4 || !(u16(s) & 0x20)) continue;
            for (k = 0; k < 4; k++) {
                const uint8_t *v = vertex(&q, s, k);
                for (n = 0; n < 3; n++) c[k][n] = f32(v + 4 + 4 * n) - f32(q.road + 4 * n) + f32(p->road + 4 * n);
                uv[k][0] = ((int16_t)u16(s + 26 + 6 * k) + 8) / 4096.0f, uv[k][1] = ((int16_t)u16(s + 28 + 6 * k) + 8) / 4096.0f;
            }
            memcpy(normal, s + 8, 12);
            quad(to, c, uv, tex, (int)(u16(s) & ~1u), 204, 256, normal);         /* the original has each side of its own */
        }
    }
    free(b), free(t);
}

/* ---- land below and between the roads ---- */
/* The unfinished mesh ends beside the road, so that the mountain road hangs in the air when seen from the valley. A grid lies
 * a little below the mesh where there is one, and stretches like a cloth between those places. sort: with -1 for what is seen through.
 * A file has room for 65535 faces: beyond the outermost place with a mesh only every 4th line of the grid is used (opennice uses all) */
static void land(build *to, const parts *p, const int8_t *sort, int ntex, const int tex[4] /* snow, grass, rock in the snow, rock */)
{
    enum { CELL = 64, MARGIN = 1800, KNOWN = 1, SORTED = 2, BORDER = 4 };
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}, *h = NULL, *snow = NULL; uint8_t *known = NULL; uint32_t i, all, first; int k, j, x, z, w, d, round, *line[2] = {NULL, NULL}, lines[2] = {0, 0}, from[2] = {1 << 20, 1 << 20}, to_[2] = {0, 0};
    for (i = 0; i < ROAD; i++) for (k = 0; k < 2; k++) lo[k] = fminf(lo[k], f32(point(p, (int)i) + 8 * k)), hi[k] = fmaxf(hi[k], f32(point(p, (int)i) + 8 * k));
    if (!(hi[0] - lo[0] >= 0 && hi[0] - lo[0] <= 20000 && hi[1] - lo[1] >= 0 && hi[1] - lo[1] <= 20000)) return;
    for (k = 0; k < 4; k++) if (tex[k] < 0) return;
    lo[0] -= MARGIN, lo[1] -= MARGIN, w = (int)((hi[0] - lo[0] + MARGIN) / CELL) + 1, d = (int)((hi[1] - lo[1] + MARGIN) / CELL) + 1, all = (uint32_t)(w * d);
    h = malloc(sizeof *h * all), snow = calloc(all, sizeof *snow), known = calloc(all, 1), line[0] = malloc(sizeof(int) * (size_t)w), line[1] = malloc(sizeof(int) * (size_t)d);
    if (!h || !snow || !known || !line[0] || !line[1]) goto done;
    for (i = 0; i < all; i++) h[i] = 1e9f;
    for (i = 0; i < p->nf; i++) {                        /* the lowest the mesh has within a cell round each node */
        const uint8_t *f = p->face + 48 * (size_t)i; const int n4 = corners(f), t0 = (int)u16(f + 2), s = u16(f) & 0x20 && t0 < ntex ? sort[t0] : 0; float v[4][4];
        if (s < 0) continue;
        for (j = 0; j < n4; j++) corner_of(p, f, j, v[j]);
        for (j = 2; j < n4; j++) {
            const float *a = v[0], *b = v[j - 1], *c = v[j]; int n, u, t;
            const float size = fmaxf(fmaxf(fabsf(a[0] - b[0]) + fabsf(a[2] - b[2]), fabsf(a[0] - c[0]) + fabsf(a[2] - c[2])), fabsf(c[0] - b[0]) + fabsf(c[2] - b[2]));
            for (k = 0; k < 3 && fabsf(a[k]) < 1e6f && fabsf(b[k]) < 1e6f && fabsf(c[k]) < 1e6f; k++) ;
            if (k < 3 || !(size < 4000)) continue;
            for (n = (int)(size / 24) + 1, u = 0; u <= n; u++) for (t = 0; t <= n - u; t++) {
                const float m = (float)u / n, q = (float)t / n, r = 1 - m - q; float at[3];
                for (k = 0; k < 3; k++) at[k] = m * a[k] + q * b[k] + r * c[k];
                x = (int)((at[0] - lo[0]) / CELL), z = (int)((at[2] - lo[1]) / CELL);
                for (k = 0; k < 4; k++) {
                    const int nx = x + (k & 1), nz = z + (k >> 1), e = nz * w + nx;
                    if (nx < 1 || nz < 1 || nx >= w - 1 || nz >= d - 1) continue;
                    h[e] = fminf(h[e], at[1] - 14);
                    if (s && !(known[e] & SORTED)) known[e] |= SORTED, snow[e] = s == 1 ? 1.0f : 0.0f;
                    known[e] |= KNOWN;
                }
            }
        }
    }
    for (i = 0; i < all; i++) {
        const int at[2] = {(int)i % w, (int)i / w};
        if (!known[i]) h[i] = -300; else for (k = 0; k < 2; k++) from[k] = at[k] - 1 < from[k] ? at[k] - 1 : from[k], to_[k] = at[k] + 1 > to_[k] ? at[k] + 1 : to_[k];
    }
    for (k = 0; k < 2; k++) for (j = 0; j < (k ? d : w); j++) if (j % 4 == 0 || j == (k ? d : w) - 1 || (j >= from[k] && j <= to_[k])) line[k][lines[k]++] = j;
    if (!room(to, (uint32_t)(lines[0] * lines[1]), (uint32_t)(2 * (lines[0] - 1) * (lines[1] - 1)))) goto done;
    for (z = 0; z < d; z++) for (x = 0; x < w; x++) if (!x || !z || x == w - 1 || z == d - 1) h[z * w + x] = -700, known[z * w + x] |= BORDER, snow[z * w + x] = 0.4f;
    for (round = 0; round < 700; round++) for (z = 1; z < d - 1; z++) for (x = 1; x < w - 1; x++) {
        const int e = z * w + x;
        if (!known[e]) h[e] += 1.85f * ((h[e - 1] + h[e + 1] + h[e - w] + h[e + w]) * 0.25f - h[e]);
        if (!(known[e] & SORTED) && round < 300) snow[e] += 1.7f * ((snow[e - 1] + snow[e + 1] + snow[e - w] + snow[e + w]) * 0.25f - snow[e]);
    }
    for (g_dice = 9, i = 0; i < all; i++) if (!known[i]) h[i] -= 22 * dice();         /* not smooth as a cloth */
    for (first = to->v0 + to->nv, j = 0; j < lines[1]; j++) for (k = 0; k < lines[0]; k++) {
        const int x1 = line[0][k], z1 = line[1][j], e = z1 * w + x1; const float nx = h[x1 ? e - 1 : e] - h[x1 < w - 1 ? e + 1 : e], nz = h[z1 ? e - w : e] - h[z1 < d - 1 ? e + w : e], n = sqrtf(nx * nx + nz * nz + 4 * CELL * CELL);
        const float at[3] = {lo[0] + (float)(x1 * CELL), h[e], lo[1] + (float)(z1 * CELL)};
        add_vertex(to, at, clamp(160 - 140 * nx / n + 110 * 2 * CELL / n - 70 * nz / n, 51.2f, 332.8f));       /* measured on the original's faces */
    }
    for (z = 0; z < lines[1] - 1; z++) for (x = 0; x < lines[0] - 1; x++) for (j = 0; j < 2; j++) {          /* two triangles: a quad over a steep corner faces two ways, and one picture on it got stretched */
        static const int cx[2][3] = {{0, 0, 1}, {0, 1, 1}}, cz[2][3] = {{0, 1, 1}, {0, 1, 0}};
        const int here = line[1][z] * w + line[0][x]; const float white = snow[here] + (h[here] > 250 ? 0.3f : 0); float q[3][3], e1[3], e2[3], nr[3], n, uv[3][2]; uint32_t v[3]; int side;
        for (k = 0; k < 3; k++) { const int lx = x + cx[j][k], lz = z + cz[j][k], gx = line[0][lx], gz = line[1][lz]; v[k] = first + (uint32_t)(lz * lines[0] + lx), q[k][0] = lo[0] + (float)(gx * CELL), q[k][1] = h[gz * w + gx], q[k][2] = lo[1] + (float)(gz * CELL); }
        for (k = 0; k < 3; k++) e1[k] = q[1][k] - q[0][k], e2[k] = q[2][k] - q[0][k];
        nr[0] = e1[1] * e2[2] - e1[2] * e2[1], nr[1] = e1[2] * e2[0] - e1[0] * e2[2], nr[2] = e1[0] * e2[1] - e1[1] * e2[0];
        n = sqrtf(nr[0] * nr[0] + nr[1] * nr[1] + nr[2] * nr[2]) * (nr[1] < 0 ? -1 : 1);
        for (k = 0; k < 3; k++) nr[k] /= n;
        side = nr[1] > 0.62f ? 0 : fabsf(nr[0]) > fabsf(nr[2]) ? 1 : 2;
        for (k = 0; k < 3; k++) uv[k][0] = (side == 1 ? q[k][2] : q[k][0]) * 0.0068f, uv[k][1] = (side ? q[k][1] : q[k][2]) * 0.0068f;         /* the picture from above, on a slope from the side it faces */
        for (k = 0; k < 2; k++) {                        /* the file has room for 8 pictures to each side of 0 only */
            const float mid = floorf((fminf(uv[0][k], fminf(uv[1][k], uv[2][k])) + fmaxf(uv[0][k], fmaxf(uv[1][k], uv[2][k]))) / 2);
            uv[0][k] -= mid, uv[1][k] -= mid, uv[2][k] -= mid;
        }
        add_face(to, nr[1] < 0.62f ? (white > 0.5f ? tex[2] : tex[3]) : white > 0.5f ? tex[0] : tex[1], 0x120, 204, nr, 3, v, uv);
    }
done:
    free(h), free(snow), free(known), free(line[0]), free(line[1]);
}

/* ---- the files ---- */
/* TXI: the original's list and what of ours is not in it; at: where ours are */
static uint8_t *pictures(const char *game, size_t *size, int at[3], int *count)
{
    size_t n; uint8_t *b = raw_file(game, "TXI", &n), *o = b ? calloc(n + 32 * 4 + 1, 1) : NULL; int i, k, names = 0;
    if (!o) { free(b); return NULL; }
    while (names < 253 && 32 * ((size_t)names + 1) <= n && b[32 * names]) memcpy(o + 32 * names, b + 32 * names, 31), names++;
    for (*count = names, k = 0; k < 3; k++) {
        for (i = 0; i < names && _stricmp((char *)o + 32 * i, more_tex[k]); i++) ;
        if (i == names) strcpy((char *)o + 32 * names++, more_tex[k]);
        at[k] = i;
    }
    free(b), *size = 32 * ((size_t)names + 1);
    return o;
}
static int mesh_corners(const char *game, const char *name)            /* 0 = not there */
{
    char path[64]; size_t n = 0; uint8_t *b; int v = 0;
    snprintf(path, sizeof path, "Austria/Objects/%s.OIF", name);
    if ((b = n2track_read_game(game, path, &n)) && n >= 36 && !memcmp(b, "FORM", 4) && !memcmp(b + 8, "3DOBHEAD", 8)) v = b[22] << 8 | b[23];
    if (n < 36 + 16 * (size_t)v || v >= 60) v = 0;
    free(b);
    return v;
}

static uint8_t *level(const char *game, int back, size_t *size)
{
    static const char *const lands[4] = {"SCHNEE", "GRAS", "BERG2", "FELS1"};
    size_t n, nt, at; uint8_t *raw = raw_file(game, "LVL", &n), *names = NULL, *out = NULL; parts p, q; planting t = {0}; build b = {0}; int i, k, own[3], count = 0, tex[4] = {-1, -1, -1, -1};
    if (!raw_part(&p, raw, n) || p.no > OBJECTS || !(names = pictures(game, &nt, own, &count))) goto done;
    for (i = 0; i < count; i++) for (t.g.sort[i] = (int8_t)sort_of((char *)names + 32 * i), k = 0; k < 4; k++) if (!_stricmp((char *)names + 32 * i, lands[k])) tex[k] = i;
    close_round(&p), t.g.p = &p;
    t.object = calloc(OBJECTS, 56), t.shadow = calloc(MOST + 1, 2), b.vert = malloc(16 * (size_t)MOST), b.face = malloc(48 * (size_t)MOST), b.v0 = p.nv, b.f0 = p.nf;
    if (!t.object || !t.shadow || !b.vert || !b.face) goto done;
    t.no = p.no, t.ns = p.ns, memcpy(t.object, p.object, 56 * (size_t)p.no), memcpy(t.shadow, p.shadow, 2 * (size_t)p.ns);
    for (i = 0; i < KINDS; i++) t.verts[i] = mesh_corners(game, kind[i] + (kind[i][0] == '&'));
    plants(&t), rails(&b, &t.g, own), arch(&b, game, &p, own[2]), land(&b, &p, t.g.sort, count, tex), racing_line(&p);
    *size = 12 + 16 * (size_t)(p.nv + b.nv) + 48 * (size_t)(p.nf + b.nf) + 76 * ROAD + 56 * (size_t)t.no + 2 * (size_t)t.ns + (p.shade ? 2 * ROAD : 0);
    if (!(out = malloc(*size + 1))) goto done;
    out[*size] = 0, memcpy(out, raw, 12), put16(out, p.nv + b.nv), put16(out + 2, p.nf + b.nf), put16(out + 6, t.no), put16(out + 8, t.ns), at = 12;
#define ADD(from, bytes) memcpy(out + at, from, bytes), at += (bytes)
    ADD(p.vert, 16 * (size_t)p.nv), ADD(b.vert, 16 * (size_t)b.nv), ADD(p.face, 48 * (size_t)p.nf), ADD(b.face, 48 * (size_t)b.nf), ADD(p.road, 76 * ROAD), ADD(t.object, 56 * (size_t)t.no), ADD(t.shadow, 2 * (size_t)t.ns);
    if (p.shade) ADD(p.end, 2 * ROAD);
#undef ADD
    if (back && part(&q, out, *size)) turn_around(&q);
done:
    free(raw), free(names), free(t.object), free(t.shadow), free(b.vert), free(b.face);
    return out;
}

static uint8_t *sounds(const char *game, int back, size_t *size)           /* SND: the original's is empty. Wind outside, the tunnels' echo, birds and a farm */
{
    enum { POINTS = 14, ZONES = 7 };
    static const short bird[4] = {1, 7, 8, 7};           /* lines of Sounds.txt */
    size_t n; uint8_t *b = raw_file(game, "LVL", &n), *out = calloc(1, 8 + 20 * POINTS + 8 * ZONES + 1); parts q; int i, k, np = 0, nz = 0, from = 0;
    if (!out || !raw_part(&q, b, n)) { free(b), free(out); return NULL; }
    for (i = 0; i < POINTS; i++) {
        const int at = 40 + i * (ROAD - 60) / POINTS; float p[3]; const int s[4] = {220, 22, 999, bird[i & 3]};
        if (in_tunnel(at, 20)) continue;
        memcpy(p, point(&q, at), 12), p[0] += i & 1 ? 90.0f : -90.0f, p[1] += 60, memcpy(out + 8 + 20 * np, p, 12);
        for (k = 0; k < 4; k++) put16(out + 8 + 20 * np + 12 + 2 * k, (uint32_t)s[k]);
        np++;
    }
    for (k = 0; k < ZONES; k++) {                        /* open, tunnel, open ... */
        const int in = k & 1, to = k / 2 < 3 ? tunnel[k / 2][in] : ROAD; uint8_t *z = out + 8 + 20 * np + 8 * nz++;
        put16(z, (uint32_t)(back ? (to == ROAD ? 0 : ROAD - to + 1) : from)), put16(z + 2, (uint32_t)(back ? ROAD - 1 - from : to - 1)), put16(z + 4, (uint32_t)(in ? -1 : 10));
        from = to;
    }
    put16(out, (uint32_t)np), put16(out + 2, (uint32_t)nz), *size = 8 + 20 * (size_t)np + 8 * (size_t)nz, free(b);
    return out;
}
static uint8_t *texts(int back, size_t *size)            /* TXT: pit lane (the petrol station) and tunnels */
{
    char *b = malloc(256); int k, n, w[6];
    if (!b) return NULL;
    for (k = 0; k < 6; k++) w[k] = (int)(back ? round_way - pit_way[5 - k] : pit_way[k]);
    n = snprintf(b, 256, "#TANK\r\n%d,%d,%d\r\n%d,%d,%d,%d,%d,%d\r\n#TUNN\r\n", (int)(back ? -pit[2] : pit[0]), (int)(back ? -pit[1] : pit[1]), (int)(back ? -pit[0] : pit[2]), w[0], w[1], w[2], w[3], w[4], w[5]);
    for (k = 0; k < 3; k++) n += snprintf(b + n, 256 - (size_t)n, "%d,%d\r\n", back ? ROAD - tunnel[2 - k][1] + 1 : tunnel[k][0], back ? ROAD - tunnel[2 - k][0] + 1 : tunnel[k][1]);
    *size = (size_t)n;
    return (uint8_t *)b;
}

/* the last level made: a track asks for its file three times (ground, pit lane, sounds) */
static struct { char game[600]; int back; uint8_t *b; size_t n; } g_last;
static char g_has[600];                                  /* the folder known to hold the level */
void alps4_forget(void) { free(g_last.b), memset(&g_last, 0, sizeof g_last), g_has[0] = 0; }
static int there(const char *game)
{
    size_t n; uint8_t *b; parts p; int ok;
    if (!*game || strlen(game) >= sizeof g_has) return 0;
    if (!strcmp(g_has, game)) return 1;
    b = raw_file(game, "LVL", &n), ok = raw_part(&p, b, n), free(b);
    if (ok) strcpy(g_has, game);
    return ok;
}
static uint8_t *kept(const char *game, int back, size_t *size)
{
    uint8_t *o;
    if (!g_last.b || g_last.back != back || strcmp(g_last.game, game)) {
        free(g_last.b), g_last.b = level(game, back, &g_last.n), g_last.back = back, snprintf(g_last.game, sizeof g_last.game, "%s", game);
        if (!g_last.b) return NULL;
    }
    if ((o = malloc(g_last.n + 1))) memcpy(o, g_last.b, g_last.n + 1), *size = g_last.n;
    return o;
}

/* one line more at the end of Austria's group, named after the one before it */
static uint8_t *list(const char *game, const char *path, size_t *size)
{
    size_t n = 0, at, l, end = 0; char *b = (char *)n2track_read_game(game, path, &n), *o, title[64] = "Alpine Grand Prix IV", line[96]; int in = 0, more;
    if (!b) return NULL;
    *size = n;
    for (at = 0; at < n; at += l + strspn(b + at + l, "\r\n")) {
        const char *s = b + at, *name; l = strcspn(s, "\r\n");
        if (!l && !strspn(s, "\r\n")) break;             /* a 0 in the file */
        if (*s == '#') { in = l >= 8 && !_strnicmp(s + 1, "Austria", 7) && (l == 8 || strchr(" \t,", s[8])); continue; }
        if (!in || !l || *s == ';') continue;
        if (!_strnicmp(s, "Austria4", 8)) return (uint8_t *)b;          /* somebody has done it already */
        end = at + l, name = memchr(s, ',', l);
        if (name && l - (size_t)(name + 1 - s) < 60 && l > 11 && !memcmp(s + l - 4, " III", 4)) snprintf(title, sizeof title, "%.*sIV", (int)(s + l - 3 - (name + 1)), name + 1);
    }
    if (!end || !there(game)) return (uint8_t *)b;
    more = snprintf(line, sizeof line, "\r\nAustria4,%s", title);
    if (!(o = malloc(n + (size_t)more + 1))) return (uint8_t *)b;
    memcpy(o, b, end), memcpy(o + end, line, (size_t)more), memcpy(o + end + more, b + end, n - end + 1), *size = n + (size_t)more, free(b);
    return (uint8_t *)o;
}

uint8_t *alps4_read(const char *game, const char *path, size_t *size)
{
    const char *name, *ending; int back;
    if (!_stricmp(path, "Strecken.txt")) return list(game, path, size);
    if (strlen(path) != 20 || _strnicmp(path, "Austria/", 8)) return n2track_read_game(game, path, size);
    name = path + 8, ending = path + 17, back = (*name | 32) == 'r';
    if (_strnicmp(name + 1, "ustria4.", 8) || (!back && (*name | 32) != 'a') || !there(game)) return n2track_read_game(game, path, size);
    if (!_stricmp(ending, "lvl")) return kept(game, back, size);
    if (!_stricmp(ending, "snd")) return sounds(game, back, size);
    if (!_stricmp(ending, "txt")) return texts(back, size);
    if (!_stricmp(ending, "txi")) { int at[3], count; return pictures(game, size, at, &count); }
    if (!_stricmp(ending, "obi")) {
        uint8_t *b = calloc(32 * (KINDS + 1) + 1, 1); int i;
        for (i = 0; b && i < KINDS; i++) memcpy(b + 32 * i, kind[i], 16);
        if (b) *size = 32 * (KINDS + 1);
        return b;
    }
    return raw_file(game, ending, size);
}
