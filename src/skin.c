/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see skin.h. The container and packing of N.I.C.E. 2 are those of nice2.c (opennice, docs/formats.md).
 * Ours, not the originals': which picture goes to which page, the widening to 16:9, the veil, the bar of N.I.C.E. 1 (it has none),
 * the colours of N.I.C.E. 1 and which of its sounds click. The fonts' order of letters was read off their pictures.
 * Every size out of a file is checked. */
#define _CRT_SECURE_NO_WARNINGS
#include "skin.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define skin_same _stricmp
#else
#include <strings.h>
#define skin_same strcasecmp
#endif

typedef struct { int w, h; uint8_t *px; } skin_img;      /* BGRA, top down */
static int s_which; static char s_game[520];
static struct { float *s; int n, rate; } s_snd[SKIN_SOUNDS];

/* ---- files */
static uint32_t s_le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned s_le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint8_t *s_unpack(const uint8_t *b, size_t n, size_t *size)
{
    size_t want, at = 0, s = 8, len, dist; uint8_t *o; unsigned flags = 0, mask = 0;
    if (n < 8 || memcmp(b, "!SSM", 4)) { if ((o = malloc(n + 1))) memcpy(o, b, n), o[n] = 0, *size = n; return o; }
    want = s_le32(b + 4);
    if (want > 64u << 20 || !(o = malloc(want + 1))) return NULL;
    for (; at < want; mask >>= 1) {
        if (!mask) { if (s >= n) break; flags = b[s++], mask = 0x80; }
        if (flags & mask) { if (s >= n) break; o[at++] = b[s++]; continue; }
        if (s + 2 > n) break;
        len = (b[s] & 15u) + 3, dist = (b[s] & 0xF0u) << 4 | b[s + 1], s += 2;
        if (!dist || dist > at) break;
        for (; len && at < want; len--, at++) o[at] = o[at - dist];
    }
    if (at < want) { free(o); return NULL; }
    o[want] = 0, *size = want;
    return o;
}
/* "Dir/Dir/name.ext": looked for in Dir/Dir/Dir.SYN first, then as a file of its own, like the game */
static uint8_t *s_file(const char *path, size_t *size)
{
    char full[1000], dir[200]; const char *name = strrchr(path, '/'), *leaf; uint8_t *b, *o = NULL; int n; uint32_t i, count;
    if (name && (size_t)(name - path) < sizeof dir) {
        memcpy(dir, path, (size_t)(name - path)), dir[name - path] = 0, name++, leaf = strrchr(dir, '/'), leaf = leaf ? leaf + 1 : dir;
        snprintf(full, sizeof full, "%s/%s/%s.SYN", s_game, dir, leaf);
        if ((b = wr2_load_file(full, &n))) {
            int found = 0;
            if (n >= 16 && !memcmp(b, "FNYS", 4)) for (i = 0, count = s_le32(b + 4); i < count && 16 + 32 * ((size_t)i + 1) <= (size_t)n && !found; i++) {
                const uint8_t *e = b + 16 + 32 * (size_t)i; char en[25];
                memcpy(en, e, 24), en[24] = 0;
                if (!skin_same(en, name)) { const size_t off = s_le32(e + 24), len = s_le32(e + 28); found = 1; if (off <= (size_t)n && len <= (size_t)n - off) o = s_unpack(b + off, len, size); }
            }
            free(b);
            if (found) return o;
        }
    }
    snprintf(full, sizeof full, "%s/%s", s_game, path);
    if ((b = wr2_load_file(full, &n))) o = s_unpack(b, (size_t)n, size), free(b);
    return o;
}
/* .tga: palette, true colour or grey, not packed. Grey = how solid a white picture is. */
static int s_tga(const char *path, skin_img *g)
{
    size_t n, off, need; uint8_t *b = s_file(path, &n); int w, h, bpp, type, x, y, bytes, pals = 0, palb = 0, solid = 0;
    memset(g, 0, sizeof *g);
    if (!b) return 0;
    if (n < 18) goto bad;
    type = b[2], w = (int)s_le16(b + 12), h = (int)s_le16(b + 14), bpp = b[16], bytes = (bpp + 7) / 8;
    if (b[1] == 1) pals = (int)s_le16(b + 5), palb = (b[7] + 7) / 8;
    if (!w || !h || w > 2048 || h > 16384 || (size_t)w * h > 1u << 22) goto bad;
    if (!(type == 1 && b[1] == 1 && bpp == 8 && (palb == 3 || palb == 4) && pals <= 256) && !(type == 2 && (bpp == 16 || bpp == 24 || bpp == 32)) && !(type == 3 && bpp == 8)) goto bad;
    off = 18u + b[0] + (size_t)pals * palb, need = (size_t)w * h * bytes;
    if (off > n || need > n - off || !(g->px = malloc((size_t)w * h * 4))) goto bad;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        const uint8_t *s = b + off + ((size_t)(b[17] & 0x20 ? y : h - 1 - y) * w + x) * bytes; uint8_t *d = g->px + ((size_t)y * w + x) * 4;
        if (type == 3) { d[0] = d[1] = d[2] = 255, d[3] = s[0]; continue; }
        if (type == 1) { if (s[0] < pals) s = b + 18 + b[0] + s[0] * palb, memcpy(d, s, 3), d[3] = 255; else memset(d, 0, 4); continue; }
        if (bpp == 16) { unsigned v = s_le16(s); int k; for (k = 0; k < 3; k++, v >>= 5) d[k] = (uint8_t)((v & 31) << 3 | (v & 31) >> 2); d[3] = 255; continue; }
        memcpy(d, s, 3), d[3] = bytes == 4 ? s[3] : 255;
        solid |= bytes == 4 && s[3] && s[3] != 255 ? 1 : bytes == 4 && s[3] == 255 ? 2 : 0;
    }
    if (type == 2 && bytes == 4 && !solid) for (x = 0; x < w * h; x++) g->px[4 * x + 3] = 255;      /* no alpha at all */
    g->w = w, g->h = h, free(b);
    return 1;
bad:
    free(b);
    return 0;
}
unsigned char *skin_image(const char *game, const char *path, int *w, int *h)
{
    char was[sizeof s_game]; skin_img g; int ok;
    if (!game || strlen(game) >= sizeof s_game) return NULL;
    memcpy(was, s_game, sizeof was), snprintf(s_game, sizeof s_game, "%s", game);
    ok = s_tga(path, &g), memcpy(s_game, was, sizeof was);
    if (!ok) return NULL;
    *w = g.w, *h = g.h;
    return g.px;
}
static void s_drop(skin_img *g) { free(g->px); memset(g, 0, sizeof *g); }
static void s_keyed(skin_img *g) { int i; for (i = 0; i < g->w * g->h; i++) if (g->px[4 * i] < 8 && g->px[4 * i + 1] < 8 && g->px[4 * i + 2] < 8) g->px[4 * i + 3] = 0; }

/* ---- resampling: Lanczos of three lobes, held between the two nearest source pixels' range a little so that hard edges do not ring */
static float s_lanczos(float x) { if (x < 0) x = -x; if (x < 1e-5f) return 1; if (x >= 3) return 0; x *= 3.14159265f; return 3 * sinf(x) * sinf(x / 3) / (x * x); }
/* one line: sn samples at stride ss (4 channels), from `from` over `span` into dn samples at stride ds */
static void s_line(const float *src, int sn, int ss, float from, float span, float *dst, int dn, int ds, int zero)
{
    const float step = span / dn, f = step > 1 ? step : 1; int i, j, c;
    for (i = 0; i < dn; i++) {
        const float at = from + (i + .5f) * step - .5f; const int lo = (int)ceilf(at - 3 * f), hi = (int)floorf(at + 3 * f); float sum[4] = {0}, all = 0, mn[4], mx[4];
        for (j = lo; j <= hi; j++) {
            const float w = s_lanczos((j - at) / f); const int out = j < 0 || j >= sn, k = j < 0 ? 0 : j >= sn ? sn - 1 : j;
            all += w;
            if (!(out && zero)) for (c = 0; c < 4; c++) sum[c] += w * src[(size_t)k * ss + c];
        }
        const int a = (int)floorf(at - f / 2), e = (int)ceilf(at + f / 2);
        for (c = 0; c < 4; c++) mn[c] = 1e9f, mx[c] = -1e9f;
        for (j = a; j <= e; j++) {
            const int out = j < 0 || j >= sn, k = j < 0 ? 0 : j >= sn ? sn - 1 : j;
            for (c = 0; c < 4; c++) { const float v = out && zero ? 0 : src[(size_t)k * ss + c]; if (v < mn[c]) mn[c] = v; if (v > mx[c]) mx[c] = v; }
        }
        for (c = 0; c < 4; c++) { float v = all ? sum[c] / all : 0; const float room = 6; v = v < mn[c] - room ? mn[c] - room : v > mx[c] + room ? mx[c] + room : v; dst[(size_t)i * ds + c] = v < 0 ? 0 : v > 255 ? 255 : v; }
    }
}
/* the part x0 y0 w h of src into out (dw x dh, BGRA); zero = beyond the edge is nothing, not the edge again. Colours go by their alpha. */
static int s_resample(const skin_img *src, float x0, float y0, float w, float h, uint8_t *out, int dw, int dh, int zero)
{
    float *in = malloc((size_t)src->w * src->h * 4 * sizeof *in), *mid = malloc((size_t)dw * src->h * 4 * sizeof *mid), *col = malloc((size_t)dh * 4 * sizeof *col); int x, y, c;
    if (!in || !mid || !col) { free(in), free(mid), free(col); return 0; }
    for (x = 0; x < src->w * src->h; x++) { const float a = src->px[4 * x + 3] / 255.f; for (c = 0; c < 3; c++) in[4 * x + c] = src->px[4 * x + c] * a; in[4 * x + 3] = src->px[4 * x + 3]; }
    for (y = 0; y < src->h; y++) s_line(in + (size_t)y * src->w * 4, src->w, 4, x0, w, mid + (size_t)y * dw * 4, dw, 4, zero);
    for (x = 0; x < dw; x++) {
        s_line(mid + (size_t)x * 4, src->h, dw * 4, y0, h, col, dh, 4, zero);
        for (y = 0; y < dh; y++) {
            uint8_t *d = out + ((size_t)y * dw + x) * 4; const float a = col[4 * y + 3];
            for (c = 0; c < 3; c++) { const float v = a > .5f ? col[4 * y + c] * 255 / a : 0; d[c] = (uint8_t)(v > 255 ? 255 : v + .5f); }
            d[3] = (uint8_t)(a + .5f);
        }
    }
    free(in), free(mid), free(col);
    return 1;
}
static int s_picture(wr2_picture *p, int w, int h) { memset(p, 0, sizeof *p); if (!(p->data[0] = calloc((size_t)w * h, 4))) return 0; p->w = w, p->h = h, p->kind = 4, p->levels = 1, p->size[0] = w * h * 4; return 1; }

/* ---- backgrounds */
#define ARC "Arcade/Backs/"
static const char *const s_back2[SKIN_PAGES] = {ARC "dummy.tga", ARC "NeuLevel.tga", ARC "viewer.tga", ARC "arcade.TGA", ARC "steuer.tga", ARC "fertig.tga", ARC "Anmeld.tga", ARC "NeuAuto.tga", ARC "Gover.tga", ARC "Optionen.tga", ARC "netwait.tga", ARC "Ranking.tga", ARC "Rergeb.tga", ARC "loading.tga", ARC "Replay.tga", ARC "Start.tga"};
#define L1 "DIV/LOADING1.TGA"
#define L2 "DIV/LOADING2.TGA"
#define L3 "DIV/LOADING3.TGA"
#define CP "PANELS/HELLCAT/HELLCOCK.TGA"
static const char *const s_back1[SKIN_PAGES] = {L1, L3, L2, L3, CP, L1, L3, L2, L1, L2, L3, L1, L2, L1, L3, CP};
const char *skin_source(int page) { return !s_which || page < 0 || page >= SKIN_PAGES ? "" : s_which == SKIN_NICE2 ? s_back2[page] : s_back1[page]; }
/* N.I.C.E. 1's loading pictures carry a slogan in red over a black sky: rows of it are painted black, down to the first row without any */
static void s_wordless(skin_img *g)
{
    int x, y, seen = 0, end = 0;
    for (y = 0; y < g->h / 4; y++) {
        int red = 0;
        for (x = 0; x < g->w; x++) { const uint8_t *p = g->px + ((size_t)y * g->w + x) * 4; red += p[2] > 110 && p[2] > 2 * p[0]; }
        if (red > 3) seen = 1; else if (seen) { end = y; break; }
    }
    for (x = 0; x < g->w && end && end + 6 < g->h; x++) {          /* with the sky just below: the dark of it near by, evened out */
        unsigned sum[3] = {0}, n = 0; int k, c;
        for (k = x - 40; k <= x + 40; k++) if (k >= 0 && k < g->w) { const uint8_t *q = g->px + ((size_t)(end + 6) * g->w + k) * 4; if (q[0] <= 45 && q[1] <= 45 && q[2] <= 45) sum[0] += q[0], sum[1] += q[1], sum[2] += q[2], n++; }
        for (y = 0; y < end + 5; y++) for (c = 0; c < 3; c++) g->px[((size_t)y * g->w + x) * 4 + c] = (uint8_t)(n ? sum[c] / n : 0);
    }
}
/* its cockpit has plain green where the game draws its dials */
static void s_dials(skin_img *g)
{
    int i;
    for (i = 0; i < g->w * g->h; i++) { uint8_t *p = g->px + 4 * (size_t)i; if (p[1] > 60 && p[2] * 2 < p[1] && p[0] * 2 < p[1]) p[0] /= 4, p[1] /= 5, p[2] /= 4; }
}
static int s_words;                                      /* the slogan stays */
static int s_wide_picture(const char *path, wr2_picture *p)
{
    skin_img g, e, whole = {0}; int ok = 0, x, y;
    if (!s_tga(path, &g)) return 0;
    for (x = 0; x < g.w * g.h; x++) g.px[4 * x + 3] = 255;
    if (g.w < 64 || g.h < 64 || !s_picture(p, SKIN_W, SKIN_H)) { s_drop(&g); return 0; }
    if (s_which == SKIN_NICE2)                           /* 4:3 with a frame: a little off top and bottom, a little wider */
        ok = s_resample(&g, 0, g.h * 20 / 480.f, (float)g.w, g.h * 438 / 480.f, p->data[0], SKIN_W, SKIN_H, 0);
    else if (strstr(path, "LOADING")) {                  /* sideways: asphalt and black sky bear repeating */
        const int w2 = g.h * SKIN_W / SKIN_H, side = (w2 - g.w) / 2;
        if (s_words && (whole.px = malloc((size_t)g.w * g.h * 4))) whole.w = g.w, whole.h = g.h, memcpy(whole.px, g.px, (size_t)g.w * g.h * 4);
        s_wordless(&g);      /* the sides are made of it without words */
        if (side >= 0 && g.w >= 40 && side < g.w && (e.px = malloc((size_t)w2 * g.h * 4))) {
            e.w = w2, e.h = g.h;
            for (y = 0; y < g.h; y++) for (x = 0; x < w2; x++) {
                int s = x - side;
                if (s < 0 || s >= g.w) { const int past = s < 0 ? -s - 1 : s - g.w, m = past % 72, in = m < 36 ? m : 71 - m; s = s < 0 ? in : g.w - 1 - in; }     /* a narrow strip to and fro: the cars stay once */
                const float past = x < side ? (side - x) / (float)side : x >= side + g.w ? (x - side - g.w + 1) / (float)side : 0, dark = 1 - (s_words ? 1 : .85f) * (past > 1 ? 1 : past);      /* into the night */
                uint8_t *d = e.px + ((size_t)y * w2 + x) * 4; const uint8_t *q = (past <= 0 && whole.px ? whole.px : g.px) + ((size_t)y * g.w + s) * 4;
                d[0] = (uint8_t)(q[0] * dark), d[1] = (uint8_t)(q[1] * dark), d[2] = (uint8_t)(q[2] * dark), d[3] = 255;
            }
            ok = s_resample(&e, 0, 0, (float)e.w, (float)e.h, p->data[0], SKIN_W, SKIN_H, 0), s_drop(&e);
        }
    } else {                                             /* the cockpit: the bottom 16:9 of it */
        const float h = g.w * (float)SKIN_H / SKIN_W;
        s_dials(&g), ok = s_resample(&g, 0, g.h - h, (float)g.w, h, p->data[0], SKIN_W, SKIN_H, 0);
    }
    s_drop(&g), s_drop(&whole);
    if (!ok) { wr2_free_picture(p); return 0; }
    wr2_smaller(p);
    return 1;
}
int skin_background(int page, wr2_picture *p)
{
    memset(p, 0, sizeof *p);
    if (!s_which || page < 0 || page >= SKIN_PAGES) return 0;
    return s_wide_picture(skin_source(page), p) || s_wide_picture(skin_source(SKIN_MAIN), p);
}
int skin_loading(int which, const char *game, int lot, wr2_picture *p)
{
    static const char *const of[3] = {L1, L2, L3}; const int was = s_which; char kept[sizeof s_game]; int ok;
    memset(p, 0, sizeof *p);
    if ((which != SKIN_NICE2 && which != SKIN_NICE1) || !game || !game[0] || strlen(game) >= sizeof s_game) return 0;
    memcpy(kept, s_game, sizeof kept), snprintf(s_game, sizeof s_game, "%s", game), s_which = which, s_words = 1;
    ok = s_wide_picture(which == SKIN_NICE2 ? s_back2[SKIN_LOADING] : of[(unsigned)lot % 3], p);
    memcpy(s_game, kept, sizeof kept), s_which = was, s_words = 0;
    return ok;
}
int skin_land(const char *land, wr2_picture *p)
{
    char path[120]; const char *q; int k;
    memset(p, 0, sizeof *p);
    if (s_which != SKIN_NICE2 || !land[0] || strlen(land) > 40) return 0;
    for (q = land; *q; q++) if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z'))) return 0;
    for (k = 0; k < 2; k++) { snprintf(path, sizeof path, ARC "Strecken/%s.%s", land, k ? "tga" : "TGA"); if (s_wide_picture(path, p)) return 1; }
    return 0;
}
/* from how bright the picture is, weighted to the middle where the rows are */
float skin_veil(int page)
{
    static float got[SKIN_PAGES]; static int of[SKIN_PAGES]; wr2_picture p; double sum = 0; int x, y, n = 0; float v;
    if (!s_which || page < 0 || page >= SKIN_PAGES) return .5f;
    if (of[page] == s_which) return got[page];
    if (!skin_background(page, &p)) return .5f;
    for (y = SKIN_H / 8; y < SKIN_H * 7 / 8; y += 4) for (x = SKIN_W / 8; x < SKIN_W * 7 / 8; x += 4, n++) { const uint8_t *c = p.data[0] + ((size_t)y * SKIN_W + x) * 4; sum += .11 * c[0] + .59 * c[1] + .3 * c[2]; }
    wr2_free_picture(&p);
    v = 1 - 28 / (float)(sum / n + 1);
    of[page] = s_which;
    return got[page] = v < .2f ? .2f : v > .65f ? .65f : v;
}

/* ---- letters */
static int s_cell2(int c) { return c >= 32 && c <= 127 ? c - 32 : c >= 192 && c <= 255 ? c - 96 : -1; }        /* 160 cells */
static int s_cell1(int c)                                /* 213 cells */
{
    if (c >= 32 && c <= 126) return c - 32;
    if (c >= 130 && c <= 140) return c - 35;
    if (c >= 145 && c <= 156) return c - 39;
    if (c == 159) return 118;
    if (c >= 161 && c <= 174) return c - 42;
    if (c >= 176 && c <= 255) return c - 43;
    return -1;
}
/* the rows and columns of a window that have something in them; 0 = blank */
static int s_box(const skin_img *f, int *x0, int *x1, int *y0, int *y1)
{
    int x, y; *x0 = f->w, *x1 = -1, *y0 = f->h, *y1 = -1;
    for (y = 0; y < f->h; y++) for (x = 0; x < f->w; x++) if (f->px[((size_t)y * f->w + x) * 4 + 3] > 40) { if (x < *x0) *x0 = x; if (x > *x1) *x1 = x; if (y < *y0) *y0 = y; if (y > *y1) *y1 = y; }
    return *x1 >= 0;
}
/* rows `from` .. `to` of a cell. N.I.C.E. 2's accents on capitals reach up into the cell before (and so out of that one's bottom). */
static skin_img s_window(const skin_img *f, int cell, int ch, int c)
{
    const int n2 = s_which == SKIN_NICE2, from = n2 && c >= 192 && c <= 221 ? -3 : 0, to = n2 && c >= 191 && c <= 220 ? ch - 3 : ch; skin_img w;
    w.w = f->w, w.h = to - from, w.px = f->px + (size_t)(cell * ch + from) * f->w * 4;
    return w;
}
static void s_copy_cell(uint8_t *sheet, int c, int s, const uint8_t *from, float grow, int raise)
{
    /* put the glyph `from` (32s x 28s), shrunk by grow around the middle of x, lifted by raise rows of 1x */
    const int w = 32 * s, h = 28 * s; int x, y; uint8_t *to = sheet + (size_t)(c - 32) * w * h * 4;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        const int sx = (int)(x / grow), sy = (int)((y + raise * s - 21 * s * (1 - grow)) / grow);
        if (sx >= 0 && sx < w && sy >= 0 && sy < h) memcpy(to + ((size_t)y * w + x) * 4, from + ((size_t)sy * w + sx) * 4, 4);
    }
}
static int s_measure(const uint8_t *cell, int s)         /* in units of the 32 wide cell */
{
    const int w = 32 * s, h = 28 * s; int x, y, last = 0;
    for (y = 0; y < h; y++) for (x = last; x < w; x++) if (cell[((size_t)y * w + x) * 4 + 3] > 8) last = x + 1;
    return last ? (last + s - 1) / s + 1 : 8;
}
/* a letter the font lacks, made from one it has: to the right of the first, copies of `from` side by side */
static void s_twice(uint8_t *sheet, int c, int s, int from, int times, int step)
{
    const int w = 32 * s, h = 28 * s; int x, y, k; uint8_t *to = sheet + (size_t)(c - 32) * w * h * 4; const uint8_t *f = sheet + (size_t)(from - 32) * w * h * 4;
    for (k = 0; k < times; k++) for (y = 0; y < h; y++) for (x = 0; x + k * step * s < w; x++) { uint8_t *d = to + ((size_t)y * w + x + k * step * s) * 4; const uint8_t *a = f + ((size_t)y * w + x) * 4; if (a[3] > d[3]) memcpy(d, a, 4); }
}
int skin_font(wr2_picture *p, int wide[256], unsigned char has[256], int scale, const wr2_picture *fallback)
{
    skin_img f; const int s = scale == 2 ? 2 : 1, cells = s_which == SKIN_NICE2 ? 160 : 213; int c, ch, x0, x1, y0, y1, cap_top, base; float k;
    memset(p, 0, sizeof *p), memset(wide, 0, 256 * sizeof *wide), memset(has, 0, 256);
    if (!s_which || !s_tga(s_which == SKIN_NICE2 ? "Arcade/Font2.TGA" : "M/FONT24.TGA", &f)) return 0;
    if (f.h % cells || (ch = f.h / cells) < 12 || ch > 64 || f.w > 64) { s_drop(&f); return 0; }
    for (c = 0; c < f.w * f.h; c++) {                    /* the font of N.I.C.E. 1 is grey on black, of a palette */
        uint8_t *q = f.px + 4 * (size_t)c;
        if (s_which == SKIN_NICE1) { const int v = (q[0] + q[1] + q[2]) / 3; q[3] = (uint8_t)(v < 16 ? 0 : v); }
        q[0] = q[1] = q[2] = 255;
    }
    skin_img one = s_window(&f, s_which == SKIN_NICE2 ? s_cell2('H') : s_cell1('H'), ch, 'H');
    if (!s_box(&one, &x0, &x1, &cap_top, &base) || base <= cap_top || !s_picture(p, 32 * s, 224 * 28 * s)) { s_drop(&f); return 0; }
    k = 18.f / (base - cap_top + 1);                     /* World Racing 2's letters: capitals 18 high, standing on row 21 */
    for (c = 33; c < 256; c++) {
        const int cell = s_which == SKIN_NICE2 ? s_cell2(c) : s_cell1(c); float ky = k, kx = k, top, left; uint8_t *to = p->data[0] + (size_t)(c - 32) * 32 * s * 28 * s * 4;
        if (cell < 0 || cell >= cells) continue;
        one = s_window(&f, cell, ch, c);
        if (!s_box(&one, &x0, &x1, &y0, &y1)) continue;
        const int line = s_which == SKIN_NICE2 && c >= 192 && c <= 221 ? base + 3 : base;      /* the window starts higher */
        /* too high for the cell (accents) or too deep: squeezed towards the line it stands on */
        if ((line + 1 - y0) * ky > 22) ky = 22.f / (line + 1 - y0);
        if (y1 > line && (y1 - line) * ky > 6) ky = 6.f / (y1 - line);
        if ((x1 - x0 + 1) * kx > 29) kx = 29.f / (x1 - x0 + 1);
        top = line + 1 - 22 / ky, left = x0 - 1 / kx;    /* row 22 of 28 is the line; a column of room on the left */
        if (!s_resample(&one, left, top, 32 / kx, 28 / ky, to, 32 * s, 28 * s, 1)) continue;
        has[c] = 1;
    }
    /* what N.I.C.E. 2's small font does not have */
    static const struct { uint8_t c, from, times, step; int8_t raise; float grow; } make[] = {{145, '\'', 1, 0, 0, 1}, {146, '\'', 1, 0, 0, 1}, {147, '"', 1, 0, 0, 1}, {148, '"', 1, 0, 0, 1}, {150, '-', 2, 5, 0, 1}, {151, '-', 3, 6, 0, 1}, {133, '.', 3, 6, 0, 1}, {183, '.', 1, 0, 8, 1}, {149, '.', 1, 0, 7, 1}, {176, 'o', 1, 0, 9, .6f}};
    for (c = 0; c < (int)(sizeof make / sizeof *make); c++) {
        const int to = make[c].c, from = make[c].from;
        if (has[to] || !has[from]) continue;
        if (make[c].times > 1) s_twice(p->data[0], to, s, from, make[c].times, make[c].step);
        else s_copy_cell(p->data[0], to, s, p->data[0] + (size_t)(from - 32) * 32 * s * 28 * s * 4, make[c].grow, make[c].raise);
        has[to] = 1;
    }
    if (fallback && fallback->w == 32 && fallback->h == 224 * 28 && fallback->data[0])          /* the rest: the given letters, doubled if need be */
        for (c = 33; c < 256; c++) if (!has[c]) {
            int x, y; uint8_t *to = p->data[0] + (size_t)(c - 32) * 32 * s * 28 * s * 4; const uint8_t *a = fallback->data[0] + (size_t)(c - 32) * 32 * 28 * 4;
            for (y = 0; y < 28 * s; y++) for (x = 0; x < 32 * s; x++) memcpy(to + ((size_t)y * 32 * s + x) * 4, a + ((size_t)(y / s) * 32 + x / s) * 4, 4);
        }
    for (c = 32; c < 256; c++) wide[c] = s_measure(p->data[0] + (size_t)(c - 32) * 32 * s * 28 * s * 4, s);
    has[32] = 1;
    s_drop(&f);
    return 1;
}

/* ---- pieces */
static int s_scaled(const skin_img *g, int k, wr2_picture *p)
{
    if (!s_picture(p, g->w * k, g->h * k)) return 0;
    if (!s_resample(g, 0, 0, (float)g->w, (float)g->h, p->data[0], p->w, p->h, 0)) { wr2_free_picture(p); return 0; }
    wr2_smaller(p);
    return 1;
}
/* N.I.C.E. 1 has no bars: a dark one with an orange line, ours */
static int s_own_bar(wr2_picture *p, int w, int h)
{
    int x, y;
    if (!s_picture(p, w, h)) return 0;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        uint8_t *d = p->data[0] + ((size_t)y * w + x) * 4; const int line = y >= h - 4, slant = x < (h - y) / 3 || x >= w - y / 3;
        const float f = x < 24 ? x / 24.f : x > w - 25 ? (w - 1 - x) / 24.f : 1;
        d[0] = (uint8_t)(line ? 0 : 20), d[1] = (uint8_t)(line ? 110 : 22 + y / 3), d[2] = (uint8_t)(line ? 255 : 60 + y), d[3] = (uint8_t)(slant ? 0 : (line ? 255 : 190) * f);
    }
    wr2_smaller(p);
    return 1;
}
int skin_piece(int what, wr2_picture *p)
{
    static const char *const file[SKIN_PIECES] = {"Balken/small_l2.tga", "Balken/big_ol1.tga", "cursor.tga", "Buttons/ok.TGA", "Buttons/ok_.TGA", "Buttons/cancel.TGA", "Buttons/cancel_.TGA", "Buttons/rennen.TGA", "Buttons/rennen_.TGA", "Buttons/Pf_ru.TGA", "Buttons/Pf_ru_.TGA", "Buttons/Pf_ru.TGA", "Buttons/Pf_ru_.TGA"};
    skin_img g, t; char path[80]; int ok, x, y;
    memset(p, 0, sizeof *p);
    if (!s_which || what < 0 || what >= SKIN_PIECES) return 0;
    if (s_which == SKIN_NICE1) return what == SKIN_BAR ? s_own_bar(p, 590, 44) : what == SKIN_TITLEBAR ? s_own_bar(p, 990, 98) : 0;
    snprintf(path, sizeof path, "Arcade/%s", file[what]);
    if (!s_tga(path, &g)) return 0;
    if (what == SKIN_BAR || what == SKIN_TITLEBAR) s_keyed(&g);
    if (what == SKIN_CURSOR || what == SKIN_OK || what == SKIN_BACK || what == SKIN_GO) s_keyed(&g);
    if (what >= SKIN_LEFT) {                             /* the arrow that points down, turned a quarter */
        if (!(what & 1)) s_keyed(&g);
        t.w = g.h, t.h = g.w;
        if (!(t.px = malloc((size_t)g.w * g.h * 4))) { s_drop(&g); return 0; }
        for (y = 0; y < t.h; y++) for (x = 0; x < t.w; x++) {
            const int right = what >= SKIN_RIGHT, sx = right ? y : g.w - 1 - y, sy = right ? x : g.h - 1 - x;
            memcpy(t.px + ((size_t)y * t.w + x) * 4, g.px + ((size_t)sy * g.w + sx) * 4, 4);
        }
        s_drop(&g), g = t;
    }
    ok = s_scaled(&g, what == SKIN_CURSOR ? 3 : 2, p);
    s_drop(&g);
    return ok;
}
void skin_colour(int what, unsigned char rgb[3])
{   /* N.I.C.E. 2: those of its arcade menu (white, orange under the mouse, grey, the title's cyan); N.I.C.E. 1: ours, after its slogans */
    static const uint8_t c[2][SKIN_COLOURS][3] = {{{255, 255, 255}, {255, 192, 0}, {156, 156, 168}, {0, 255, 255}}, {{235, 235, 235}, {255, 170, 0}, {140, 134, 128}, {255, 90, 0}}};
    memcpy(rgb, c[s_which == SKIN_NICE1][what < 0 || what >= SKIN_COLOURS ? 0 : what], 3);
}

/* ---- sounds: RIFF with plain PCM, mixed down to one channel */
static void s_wav(const char *path, int what)
{
    size_t n, at = 12, len = 0; uint8_t *b = s_file(path, &n); const uint8_t *data = NULL; unsigned ch = 0, bits = 0; uint32_t rate = 0; size_t i, frames;
    if (!b) return;
    if (n < 12 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) goto out;
    while (at + 8 <= n) {
        const size_t l = s_le32(b + at + 4), room = n - at - 8;
        if (!memcmp(b + at, "fmt ", 4) && l >= 16 && room >= 16) { if (s_le16(b + at + 8) != 1) goto out; ch = s_le16(b + at + 10), rate = s_le32(b + at + 12), bits = s_le16(b + at + 22); }
        if (!memcmp(b + at, "data", 4)) data = b + at + 8, len = l < room ? l : room;
        if (l > room) break;
        at += 8 + l + (l & 1);
    }
    if (!data || ch < 1 || ch > 2 || (bits != 8 && bits != 16) || rate < 4000 || rate > 192000) goto out;
    frames = len / (ch * bits / 8);
    if (!frames || frames > 1u << 22 || !(s_snd[what].s = malloc(frames * sizeof(float)))) goto out;
    for (i = 0; i < frames; i++) {
        float v = 0; unsigned k;
        for (k = 0; k < ch; k++) v += bits == 8 ? (data[i * ch + k] - 128) / 128.f : (int16_t)s_le16(data + 2 * (i * ch + k)) / 32768.f;
        s_snd[what].s[i] = v / ch;
    }
    s_snd[what].n = (int)frames, s_snd[what].rate = (int)rate;
out:
    free(b);
}
const float *skin_sound(int what, int *n, int *rate)
{
    if (what < 0 || what >= SKIN_SOUNDS || !s_snd[what].s) { *n = *rate = 0; return NULL; }
    *n = s_snd[what].n, *rate = s_snd[what].rate;
    return s_snd[what].s;
}
void skin_free(void)
{
    int i;
    for (i = 0; i < SKIN_SOUNDS; i++) free(s_snd[i].s);
    memset(s_snd, 0, sizeof s_snd), s_which = 0;
}
int skin_loaded(void) { return s_which; }
int skin_load(int which, const char *nice2, const char *nice1)
{
    static const char *const snd[2][SKIN_SOUNDS] = {{"FE_Sound/Klick.wav", "FE_Sound/Select.wav", "FE_Sound/Cancel.wav", "FE_Sound/Menu.wav"}, {"SOUNDS/TAB.WAV", "SOUNDS/LEER.WAV", "SOUNDS/TAB.WAV", "SOUNDS/TAB.WAV"}};
    const char *game = which == SKIN_NICE2 ? nice2 : which == SKIN_NICE1 ? nice1 : NULL; skin_img g; int i;
    skin_free();
    if (!game || !game[0] || strlen(game) >= sizeof s_game) return 0;
    snprintf(s_game, sizeof s_game, "%s", game), s_which = which;
    if (!s_tga(skin_source(SKIN_MAIN), &g)) { s_which = 0; return 0; }
    s_drop(&g);
    if (!s_tga(which == SKIN_NICE2 ? "Arcade/Font2.TGA" : "M/FONT24.TGA", &g)) { s_which = 0; return 0; }
    s_drop(&g);
    for (i = 0; i < SKIN_SOUNDS; i++) s_wav(snd[which - 1][i], i);
    return 1;
}
