/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see plate.h */
#define _CRT_SECURE_NO_WARNINGS
#include "plate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GLYPHS 59               /* '!' .. '[' in the order of ASCII; the last one is drawn as "..." */
enum { WIDE = 256, HIGH = 64, LINE = 32, SPACE = 8 };

/* where the text goes on each plate: left edge, top and width of the field it is centred in */
static const uint8_t field[PLATES][3] = {
    {58, 17, 158}, {69, 13, 118}, {69, 20, 118}, {69, 20, 118}, {46, 17, 165}, {58, 17, 158},
    {70, 16, 117}, {70, 18, 115}, {58, 17, 158}, {69, 19, 118}, {69, 14, 118}, {69, 18, 118}};

int plate_american(int id)
{
    static const uint8_t us[PLATES] = {0, 1, 1, 1, 0, 0, 1, 1, 0, 1, 1, 1};
    return id >= 1 && id <= PLATES ? us[id - 1] : 0;
}

/* The font has capitals, digits and punctuation up to '[' only. Letters with marks lose them, umlauts are written
 * out as on German signs, the rest shows as '?' like in the original. */
static const char *spell(unsigned c)
{
    static const struct { unsigned from, to; const char *as; } t[] = {
        {0xc4, 0xc4, "AE"}, {0xd6, 0xd6, "OE"}, {0xdc, 0xdc, "UE"}, {0xdf, 0xdf, "SS"}, {0xe4, 0xe4, "AE"}, {0xf6, 0xf6, "OE"}, {0xfc, 0xfc, "UE"}, {0x1e9e, 0x1e9e, "SS"},
        {0xc0, 0xc5, "A"}, {0xc6, 0xc6, "AE"}, {0xc7, 0xc7, "C"}, {0xc8, 0xcb, "E"}, {0xcc, 0xcf, "I"}, {0xd0, 0xd0, "D"}, {0xd1, 0xd1, "N"}, {0xd2, 0xd5, "O"}, {0xd8, 0xd8, "O"}, {0xd9, 0xdb, "U"}, {0xdd, 0xdd, "Y"},
        {0xe0, 0xe5, "A"}, {0xe6, 0xe6, "AE"}, {0xe7, 0xe7, "C"}, {0xe8, 0xeb, "E"}, {0xec, 0xef, "I"}, {0xf0, 0xf0, "D"}, {0xf1, 0xf1, "N"}, {0xf2, 0xf5, "O"}, {0xf8, 0xf8, "O"}, {0xf9, 0xfb, "U"}, {0xfd, 0xfd, "Y"}, {0xff, 0xff, "Y"},
        {0x104, 0x105, "A"}, {0x106, 0x10d, "C"}, {0x10e, 0x111, "D"}, {0x112, 0x11b, "E"}, {0x141, 0x142, "L"}, {0x143, 0x148, "N"}, {0x150, 0x151, "O"}, {0x152, 0x153, "OE"}, {0x158, 0x159, "R"},
        {0x15a, 0x161, "S"}, {0x162, 0x165, "T"}, {0x16e, 0x171, "U"}, {0x179, 0x17e, "Z"},
        {0x2013, 0x2014, "-"}, {0x2018, 0x2019, "'"}, {0x201c, 0x201e, "\""}, {0x2026, 0x2026, "["}, {0x85, 0x85, "["}, {0xa0, 0xa0, " "}};
    size_t i;
    for (i = 0; i < sizeof t / sizeof *t; i++) if (c >= t[i].from && c <= t[i].to) return t[i].as;
    return "?";
}
/* one character from UTF-8; a byte that is none is taken as Latin-1. Never reads at or behind end. */
static unsigned next(const uint8_t **s, const uint8_t *end)
{
    const uint8_t *p = *s; const unsigned c = *p++; unsigned v = 0; int i, more = c >= 0xc2 && c <= 0xdf ? 1 : c >= 0xe0 && c <= 0xef ? 2 : c >= 0xf0 && c <= 0xf4 ? 3 : 0;
    if (more && more <= end - p) {
        for (v = c & (0x3f >> more), i = 0; i < more && (p[i] & 0xc0) == 0x80; i++) v = v << 6 | (p[i] & 0x3f);
        if (i == more) { *s = p + more; return v; }
    }
    *s = p;
    return c;
}
void plate_clean(char *text, int size)
{
    char out[PLATE_CHARS + 1]; const uint8_t *s = (const uint8_t *)text, *end; int n = 0, most;
    if (!text || size <= 0) return;
    for (end = s; end - s < size && *end; end++) ;
    most = size - 1 < PLATE_CHARS ? size - 1 : PLATE_CHARS;
    while (s < end && n < most) {
        const unsigned c = next(&s, end);
        if (c < 0x20 || c == 0x7f) { if (c == '\t') out[n++] = ' '; }          /* line ends and such are not typed text */
        else if (c < 0x7f) out[n++] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c <= '[' ? c : '?');
        else { const char *a = spell(c); while (*a && n < most) out[n++] = *a++; }
    }
    memcpy(text, out, (size_t)n), text[n] = 0;
}

/* The font has no cells: each run of columns with any ink is the next glyph. 1 = all were found. */
static int cut(const wr2_picture *f, int at[GLYPHS], int wide[GLYPHS])
{
    int g, x = 0, y;
    for (g = 0; g < GLYPHS; g++) {
        for (at[g] = -1; x < f->w; x++) {
            for (y = 0; y < f->h && !f->data[0][((size_t)y * f->w + x) * 4 + 3]; y++) ;
            if (y < f->h) { if (at[g] < 0) at[g] = x; }
            else if (at[g] >= 0) break;
        }
        if (at[g] < 0) return 0;
        wide[g] = x - at[g];
    }
    return 1;
}

int plate_make(const char *game, int id, const char *text, wr2_picture *p)
{
    char path[600], t[4 * PLATE_CHARS + 8] = {0}; uint8_t line[LINE][WIDE] = {{0}}; wr2_picture f; int at[GLYPHS], wide[GLYPHS], len = 0, i, x, y, k, w, shown, left;
    if (!p) return 0;
    memset(p, 0, sizeof *p);
    if (!game || id < 1 || id > PLATES || strlen(game) > sizeof path - 32) return 0;
    for (i = 0; text && i < (int)sizeof t - 1 && text[i]; i++) t[i] = text[i];
    plate_clean(t, sizeof t);
    snprintf(path, sizeof path, "%s/stdstuff/platefont1.TGA", game);
    if (!wr2_load_tga(path, &f)) return 0;
    if (f.h != LINE || !cut(&f, at, wide)) { wr2_free_picture(&f); return 0; }

    for (i = 0; t[i]; i++) {                             /* the line, as long as it takes */
        const int g = t[i] - '!';
        w = t[i] == ' ' ? SPACE : wide[g];
        if (w > WIDE - len) break;
        if (t[i] != ' ') for (y = 0; y < LINE; y++) for (x = 0; x < w; x++) line[y][len + x] = f.data[0][((size_t)y * f.w + at[g] + x) * 4 + 3];
        len += w;
    }
    wr2_free_picture(&f);

    snprintf(path, sizeof path, "%s/stdstuff/Plate%02d.tga", game, id);
    if (!wr2_load_tga(path, p)) return 0;
    if (p->w != WIDE || p->h != HIGH) { wr2_free_picture(p); return 0; }
    w = field[id - 1][2], shown = len < w ? len : w, left = field[id - 1][0] + (w - shown) / 2;        /* too long: squeezed into the field */
    for (y = 0; len && y < LINE; y++) for (x = 0; x < shown; x++) {
        uint8_t *q = p->data[0] + ((size_t)(field[id - 1][1] + y) * WIDE + left + x) * 4;
        int ink = line[y][x];
        if (len > w) {                                   /* linear between the two columns beside the sample */
            int s = (int)(((2ll * x + 1) * len * 128) / w) - 128, a, b;
            if (s < 0) s = 0;
            a = s >> 8, b = a + 1 < len ? a + 1 : a, ink = (line[y][a] * (256 - (s & 255)) + line[y][b] * (s & 255) + 128) >> 8;
        }
        if (ink) for (k = 0; k < 3; k++) q[k] = (uint8_t)(q[k] * (255 - ink) >> 8);          /* towards black */
    }
    for (i = 1; i < p->levels; i++) free(p->data[i]), p->data[i] = NULL, p->size[i] = 0;    /* the smaller sizes again, with the text */
    p->levels = 1, wr2_smaller(p);
    if (p->levels != 9) { wr2_free_picture(p); return 0; }
    return 1;
}
