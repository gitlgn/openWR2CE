/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see art.h. The files are those the original pages show: N.I.C.E. 2's TGA in the folders' .SYN archives, N.I.C.E. 1's in P.
 * The puzzle of N.I.C.E. 1: the back (P_RUECKS.TGA), and on it the pieces found so far, cut from the strip X_PTEILE.TGA by a table in the program. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "art.h"
#include "skin.h"
#include "wr2.h"

enum { PIECES = 64, PW = 414, PH = 468 };                /* the puzzle: table records (the first is the "?"), size of the finished picture */
static const char *g_dir[3];
static struct { int game, there; char file[96]; } g_known[256]; static int g_nknown;

void art_folders(const char *nice2, const char *nice1) { g_dir[1] = nice1, g_dir[2] = nice2, g_nknown = 0; }
static unsigned char *read_(int game, const char *file, int *w, int *h) { return (game == 1 || game == 2) && g_dir[game] && g_dir[game][0] && file[0] ? skin_image(g_dir[game], file, w, h) : NULL; }
int art_there(int game, const char *file)
{
    int i, w, h; unsigned char *p;
    for (i = 0; i < g_nknown; i++) if (g_known[i].game == game && !strcmp(g_known[i].file, file)) return g_known[i].there;
    p = read_(game, file, &w, &h);
    if (g_nknown < 256) g_known[g_nknown].game = game, g_known[g_nknown].there = p != NULL, snprintf(g_known[g_nknown++].file, sizeof g_known->file, "%s", file);
    free(p);
    return p != NULL;
}
/* area by area, colours weighed by their alpha */
static unsigned char *smaller(const unsigned char *s, int sw, int sh, int dw, int dh)
{
    unsigned char *d = malloc((size_t)dw * dh * 4); int x, y, i, j, k;
    if (!d) return NULL;
    for (y = 0; y < dh; y++) for (x = 0; x < dw; x++) {
        const int x0 = x * sw / dw, y0 = y * sh / dh; int x1 = (x + 1) * sw / dw, y1 = (y + 1) * sh / dh; unsigned sum[3] = {0}, a = 0, n = 0;
        if (x1 <= x0) x1 = x0 + 1;
        if (y1 <= y0) y1 = y0 + 1;
        for (j = y0; j < y1; j++) for (i = x0; i < x1; i++) { const unsigned char *q = s + ((size_t)j * sw + i) * 4; for (k = 0; k < 3; k++) sum[k] += q[k] * q[3]; a += q[3], n++; }
        for (k = 0; k < 3; k++) d[((size_t)y * dw + x) * 4 + k] = (unsigned char)(a ? sum[k] / a : 0);
        d[((size_t)y * dw + x) * 4 + 3] = (unsigned char)(a / n);
    }
    return d;
}
static void fit(int w, int h, int w_max, int h_max, int *dw, int *dh)
{
    *dw = w, *dh = h;
    if (*dw > w_max) *dh = (int)((long long)*dh * w_max / *dw), *dw = w_max;
    if (*dh > h_max) *dw = (int)((long long)*dw * h_max / *dh), *dh = h_max;
    if (*dw < 1) *dw = 1;
    if (*dh < 1) *dh = 1;
}
/* the table of the pieces: 64 records of where on the picture and how large; in the strip they stand one below the other in this order */
static int word(const unsigned char *p) { return (int)(p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24); }
static int table(int strip_w, int strip_h, int t[PIECES][4])
{
    static const char *const exe[2] = {"niceaio.exe", "nice1.exe"}; char path[700]; unsigned char *b = NULL; int n = 0, i, k, found = 0; size_t at;
    for (i = 0; i < 2 && !b && g_dir[1]; i++) snprintf(path, sizeof path, "%s/%s", g_dir[1], exe[i]), b = wr2_load_file(path, &n);
    for (at = 0; b && !found && at + PIECES * 16 <= (size_t)n; at += 4) {
        long long sum = 0;
        if (word(b + at) || word(b + at + 4)) continue;  /* the first lies in the corner */
        for (i = 0; i < PIECES; i++) {
            int *r = t[i];
            for (k = 0; k < 4; k++) r[k] = word(b + at + i * 16 + k * 4);
            if (r[0] < 0 || r[1] < 0 || r[2] < 1 || r[3] < 1 || r[2] > strip_w || r[0] > PW + 16 - r[2] || r[1] > PH + 16 - r[3]) break;      /* the outer ones stick out, with nothing but the key colour */
            sum += r[3];
        }
        found = i == PIECES && sum == strip_h;
    }
    free(b);
    return found;
}
static unsigned char *puzzle(const sheet_pic *p, int *w, int *h)
{
    int t[PIECES][4], sw, sh, bw, bh, order[PIECES - 1], i, x, y, from = 0; unsigned r = p->seed * 2654435761u + 1;
    unsigned char *back = read_(1, p->file[0], &bw, &bh), *strip = read_(1, p->file[1], &sw, &sh);
    if (!back || !strip || bw != PW || bh != PH || !table(sw, sh, t)) { free(back), free(strip); return NULL; }
    for (i = 0; i < PIECES - 1; i++) order[i] = i + 1;  /* which have been found: ours, an order by lot of the career */
    for (i = PIECES - 2; i > 0; i--) { int j, v; r ^= r << 13, r ^= r >> 17, r ^= r << 5, j = (int)(r % (unsigned)(i + 1)), v = order[i], order[i] = order[j], order[j] = v; }
    for (i = 0; i < PIECES; i++) {
        int found = 0, k;
        for (k = 0; k < PIECES - 1 && k < p->n; k++) found |= order[k] == i;
        if (found) for (y = 0; y < t[i][3]; y++) for (x = 0; x < t[i][2]; x++) {
            const unsigned char *s = strip + ((size_t)(from + y) * sw + x) * 4;
            if ((s[0] >> 3 == 3 && s[1] >> 3 == 20 && s[2] >> 3 == 9) || t[i][0] + x >= PW || t[i][1] + y >= PH) continue;      /* the key colour between the pieces (BGR) */
            { unsigned char *d = back + ((size_t)(t[i][1] + y) * PW + t[i][0] + x) * 4; memcpy(d, s, 3), d[3] = 255; }
        }
        from += t[i][3];
    }
    free(strip);
    *w = PW, *h = PH;
    return back;
}
unsigned char *art_picture(const sheet_pic *p, int w_max, int h_max, int *w, int *h)
{
    unsigned char *whole = NULL, *o; int ww = 0, wh = 0, i, n;
    if (w_max < 1 || h_max < 1) return NULL;
    if (p->how == PIC_PUZZLE) whole = puzzle(p, &ww, &wh);
    else if (p->how == PIC_COLUMN) {                     /* cells of one size, one below the other; "" or a missing one leaves its cell empty */
        const int cw = w_max, ch = h_max / SHEET_FILES; int got = 0;
        if (ch < 1 || !(whole = calloc((size_t)cw * ch * SHEET_FILES, 4))) return NULL;
        for (i = 0; i < SHEET_FILES; i++) {
            int fw, fh, dw, dh, y; unsigned char *f = read_(p->game, p->file[i], &fw, &fh), *s;
            if (!f) continue;
            fit(fw, fh, cw, ch - 1, &dw, &dh);
            if ((s = smaller(f, fw, fh, dw, dh))) { for (y = 0; y < dh; y++) memcpy(whole + (((size_t)i * ch + y) * cw + (cw - dw) / 2) * 4, s + (size_t)y * dw * 4, (size_t)dw * 4); got++; free(s); }
            free(f);
        }
        if (!got) { free(whole); return NULL; }
        *w = cw, *h = ch * SHEET_FILES;
        return whole;
    } else {
        for (n = 0; n < SHEET_FILES && p->file[n][0]; n++) {     /* several: one below the other */
            int fw, fh; unsigned char *f = read_(p->game, p->file[n], &fw, &fh), *more;
            if (!f || (n && fw != ww) || (long long)(wh + fh) * fw > 1 << 22 || !(more = realloc(whole, (size_t)(wh + fh) * fw * 4))) { free(f), free(whole); return NULL; }
            whole = more, memcpy(whole + (size_t)wh * fw * 4, f, (size_t)fw * fh * 4), ww = fw, wh += fh, free(f);
        }
        if (p->how == PIC_CUT && whole) for (i = 0; i < ww * wh; i++) if (whole[4 * i] == 255 && whole[4 * i + 1] == 255 && whole[4 * i + 2] == 255) whole[4 * i + 3] = 0;
    }
    if (!whole) return NULL;
    fit(ww, wh, w_max, h_max, w, h);
    o = smaller(whole, ww, wh, *w, *h), free(whole);
    return o;
}
