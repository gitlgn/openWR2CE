/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the tables of World Racing 2 (FrontEnd/WR2.ds, docs/formats.md). */
#ifndef WR2TABLE_H
#define WR2TABLE_H
#include <math.h>
#include <stdint.h>
#include <string.h>
static inline int i32(const uint8_t *p) { int v; memcpy(&v, p, 4); return v; }
static inline int u16(const uint8_t *p) { return p[0] | p[1] << 8; }

/* ---- the tables: marks of four or eight letters, each with its value behind it */
typedef struct { const uint8_t *b; int n; } span;
static inline int mark(span s, int from, const char *what, int size) { for (; from <= s.n - size; from++) if (s.b[from] == (uint8_t)what[0] && !memcmp(s.b + from, what, size)) return from; return -1; }
static inline int label(span s, int from, span *name)           /* "VALb", length, text; the place behind it */
{
    int a = mark(s, from, "VALb", 4), k;
    if (a < 0 || a + 8 > s.n || (k = i32(s.b + a + 4)) < 0 || k > s.n - a - 8) return -1;
    name->b = s.b + a + 8, name->n = k;
    return a + 8 + k;
}
static inline int is(span a, const char *b) { return a.n == (int)strlen(b) && !memcmp(a.b, b, a.n); }
/* the thing of this name that begins with a mark, up to the next such mark */
static inline int piece(span s, const char *kind, const char *name, span *out)
{
    int a = mark(s, 0, kind, 8), e, next; span l;
    for (; a >= 0; a = next) {
        next = mark(s, a + 8, kind, 8);
        if ((e = label(s, a, &l)) >= 0 && is(l, name)) { out->b = s.b + e, out->n = (next < 0 ? s.n : next) - e; return 1; }
    }
    return 0;
}
/* cell of a column: 1 = whole number, 2 = with a point, 16 = text */
static inline int cell(span table, const char *column, int row, float *f, span *text)
{
    span c; int p, k; float v;
    if (row < 0 || !piece(table, "NDCOVAEn", column, &c) || (p = mark(c, 0, "VASC", 4)) < 0 || p + 8 > c.n || (k = i32(c.b + p + 4)) < 0 || k > c.n - p - 8) return 0;
    if ((p += 8 + k) < c.n && k && !c.b[p]) p++;
    for (; p + 5 <= c.n; row--) {
        k = c.b[p] == 16 ? i32(c.b + p + 1) : 0;
        if ((c.b[p] != 1 && c.b[p] != 2 && c.b[p] != 16) || k < 0 || k > c.n - p - 5) return 0;
        if (!row) {
            if (c.b[p] == 16) { if (!text) return 0; text->b = c.b + p + 5, text->n = k; return 1; }
            if (!f) return 0;
            if (c.b[p] == 1) *f = (float)i32(c.b + p + 1); else { memcpy(&v, c.b + p + 1, 4); if (!(fabsf(v) < 1e9f)) return 0; *f = v; }
            return 1;
        }
        p += 5 + k;
        if (k && p < c.n && !c.b[p]) p++;
    }
    return 0;
}
static inline int row_of(span table, const char *column, float value) { int i; float f; for (i = 0; i < 4096 && cell(table, column, i, &f, NULL); i++) if (f == value) return i; return -1; }
static inline void utf8(char *to, int size, span s) { int i, n = 0; for (i = 0; i < s.n && s.b[i] && n + 3 < size; i++) if (s.b[i] < 128) to[n++] = (char)s.b[i]; else to[n++] = (char)(0xc0 | s.b[i] >> 6), to[n++] = (char)(0x80 | (s.b[i] & 63)); to[n] = 0; }
/* a whole column at once: texts and numbers as they come; how many */
static inline int cells(span table, const char *name, span *text, float *f, int room)
{
    span c; int p, k, n = 0; float v;
    if (!piece(table, "NDCOVAEn", name, &c) || (p = mark(c, 0, "VASC", 4)) < 0 || p + 8 > c.n || (k = i32(c.b + p + 4)) < 0 || k > c.n - p - 8) return 0;
    if ((p += 8 + k) < c.n && k && !c.b[p]) p++;
    for (; p + 5 <= c.n && n < room; n++) {
        k = c.b[p] == 16 ? i32(c.b + p + 1) : 0;
        if ((c.b[p] != 1 && c.b[p] != 2 && c.b[p] != 16) || k < 0 || k > c.n - p - 5) break;
        if (text) text[n].b = c.b + p + 5, text[n].n = k;
        if (f) { if (c.b[p] == 1) v = (float)i32(c.b + p + 1); else if (c.b[p] == 2) memcpy(&v, c.b + p + 1, 4); else v = 0; f[n] = fabsf(v) < 1e9f ? v : 0; }
        p += 5 + k;
        if (k && p < c.n && !c.b[p]) p++;
    }
    return n;
}
#endif
