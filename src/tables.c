/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads nice_2.dat of N.I.C.E. 2, only its tables are kept; see tables.h. From opennice (game/tables.c, its counterpart there is
 * tools/std_menus.py). Every count and offset is checked against the file's size. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tables.h"
#include "wr2.h"                                          /* wr2_load_file: UTF-8 paths, either spelling */

#define TABLES 40
#define COLUMNS 60
#define MOST_ROWS 65536
#define MOST_UNPACKED (32u << 20)
typedef struct { char name[40]; int at, size, type; } column;
typedef struct { char name[32]; int nrows, rowsize, ncol; size_t nimage; column col[COLUMNS]; const uint8_t *image; } table;

static table g_table[TABLES];
static int g_ntable;
static uint8_t *g_kept;

static uint32_t u16(const uint8_t *b) { return b[0] | b[1] << 8; }
static uint32_t u32(const uint8_t *b) { return u16(b) | (uint32_t)u16(b + 2) << 16; }

static uint8_t *unlzw(const uint8_t *s, size_t n, size_t *size)          /* the original's 0x492460 */
{
    static uint16_t prefix[0x4000];
    static uint8_t suffix[0x4000], stack[0x4004];
    size_t room = 1 << 22, have = 0, pos = 0;
    uint8_t *out = malloc(room);
    uint32_t buf = 0;
    int bits = 0, width = 9, most = 0x1ff, next = 0x102, prev = -1, first = 0;
    memset(prefix, 0, sizeof prefix), memset(suffix, 0, sizeof suffix);
    while (out && pos < n + 8) {
        int code, c, k = 0;
        for (; bits <= 24; bits += 8) buf |= (uint32_t)(pos < n ? s[pos] : 0xff) << (24 - bits), pos++;
        code = (int)(buf >> (32 - width)), buf <<= width, bits -= width;
        if (code == 0x101) { *size = have; return out; }
        if (have + 0x4004 > room) {
            uint8_t *more = room < MOST_UNPACKED ? realloc(out, room *= 2) : NULL;
            if (!more) break;
            out = more;
        }
        if (prev < 0) {                                   /* the first one after a reset is a plain byte */
            if (code > 0xff) break;
            out[have++] = (uint8_t)code, prev = first = code;
            continue;
        }
        if (code == 0x100) { width = 9, most = 0x1ff, next = 0x102, prev = -1; continue; }
        c = code;
        if (code > next) break;                           /* damaged */
        if (code == next) stack[k++] = (uint8_t)first, c = prev;
        while (c > 0xff && k < 0x4000) stack[k++] = suffix[c], c = prefix[c];
        stack[k++] = (uint8_t)c, first = c;
        while (k) out[have++] = stack[--k];
        if (next <= most && next < 0x4000) {
            prefix[next] = (uint16_t)prev, suffix[next] = (uint8_t)first, next++;
            if (next == most && width < 14) width++, most = (1 << width) - 1;
        }
        prev = code;
    }
    free(out);
    return NULL;
}

static void word(char *out, size_t size, const uint8_t *t)                /* a string of the file: u16 length and bytes */
{
    size_t n = u16(t);
    if (n > size - 1) n = size - 1;
    memcpy(out, t + 2, n), out[n] = 0;
}

static int parse(const uint8_t *d, size_t n)
{
    static const char tag[] = "\x0e" "DLE-Project v3";
    const uint8_t *end, *p, **text = NULL, *q;
    uint32_t names, strings, bytes, i, all;
    struct { int table, image; } blob[160];
    int nblob = 0, good = 0, k2;
    if (n < 35 || memcmp(d, tag, 15)) return 0;
    end = d + n, p = d + 15;
    names = u32(p + 8), strings = u32(p + 12), bytes = u32(p + 16), p += 20;
    if (names > 100000 || strings > 1000000) return 0;
    all = names + strings;
    if ((text = malloc(sizeof *text * ((size_t)all + 1))) == NULL) return 0;
    for (i = 0; i < all; i++) {
        if (end - p < 2 || (size_t)(end - p - 2) < u16(p)) goto out;
        text[i] = p, p += 2 + u16(p);
    }
    if ((size_t)(end - p) < bytes) goto out;
    for (q = p + bytes; q - p >= 6; p += 6) {
        uint32_t k = u16(p), v = u32(p + 2);
        char key[40], val[40];
        table *t = g_ntable ? &g_table[g_ntable - 1] : NULL;
        if (k >= names || v >= strings) goto out;
        word(key, sizeof key, text[k]);
        if (strncmp(key, "tbl.", 4) && strncmp(key, "prop.", 5) && strcmp(key, "(blob)")) continue;
        word(val, sizeof val, text[names + v]);
        if (!strcmp(key, "tbl.Name")) {
            if (g_ntable == TABLES) goto out;
            t = &g_table[g_ntable++], memset(t, 0, sizeof *t);
            snprintf(t->name, sizeof t->name, "%.31s", val);
        } else if (!t) continue;
        else if (!strcmp(key, "tbl.m_nRecords")) t->nrows = atoi(val);
        else if (!strcmp(key, "tbl.m_nRecordSize")) t->rowsize = atoi(val);
        else if (!strcmp(key, "prop.m_sName")) {
            if (t->ncol == COLUMNS) goto out;
            snprintf(t->col[t->ncol++].name, sizeof t->col[0].name, "%s", val);
        } else if (t->ncol && !strncmp(key, "prop.", 5)) {
            column *c = &t->col[t->ncol - 1];
            *(strstr(key, "Offset") ? &c->at : strstr(key, "Size") ? &c->size : &c->type) = atoi(val);
        } else if (!strcmp(key, "(blob)")) {
            if (nblob == 160 || !g_ntable) goto out;
            blob[nblob].table = g_ntable - 1, blob[nblob++].image = !strcmp(val, "tbl.m_Image");
        }
    }
    for (p = q, i = 0; (int)i + 1 < nblob; i += 2) {      /* pairs: name, size */
        uint32_t size;
        table *t = &g_table[blob[i].table];
        if (end - p < 4 || (size = u32(p)) > (size_t)(end - p - 4)) goto out;
        if (blob[i].image) t->image = p + 4, t->nimage = size;
        p += 4 + size;
    }
    for (k2 = 0; k2 < g_ntable; k2++) {                   /* no more rows than the table's picture holds */
        table *t = &g_table[k2];
        if (t->rowsize < 1 || t->rowsize > 65536 || t->nrows < 0 || !t->image) t->nrows = 0, t->rowsize = 0;
        else if ((size_t)t->nrows > t->nimage / (size_t)t->rowsize) t->nrows = (int)(t->nimage / (size_t)t->rowsize);
        if (t->nrows > MOST_ROWS) t->nrows = MOST_ROWS;
    }
    good = g_ntable > 0;
out:
    free((void *)text);
    return good;
}

void tables_free(void) { free(g_kept), g_kept = NULL, g_ntable = 0; }

int tables_load(const char *dir)
{
    char path[600];
    int n = 0;
    size_t size = 0;
    uint8_t *raw;
    tables_free();
    snprintf(path, sizeof path, "%s/nice_2.dat", dir);
    if ((raw = wr2_load_file(path, &n)) == NULL) return 0;
    if (n > 15 && !memcmp(raw, "\x0e" "DLE-Project v4", 15)) g_kept = unlzw(raw + 15, (size_t)n - 15, &size), free(raw);
    else g_kept = raw, size = (size_t)n;
    if (!g_kept || !parse(g_kept, size)) tables_free();
    return g_ntable > 0;
}

static const table *find(const char *name)
{
    int i;
    for (i = 0; i < g_ntable; i++) if (!strcmp(g_table[i].name, name)) return &g_table[i];
    return NULL;
}
int table_rows(const char *name) { const table *t = find(name); return t ? t->nrows : 0; }

/* the file is Windows-1252; a character that does not fit any more is left out whole */
static void utf8(char *out, int size, const uint8_t *s, int n)
{
    static const uint16_t high[32] = {0x20ac, '?', 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, '?', 0x17d, '?',
                                      '?', 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, '?', 0x17e, 0x178};
    int i, o = 0;
    for (i = 0; i < n && s[i]; i++) {
        unsigned c = s[i] >= 0x80 && s[i] < 0xa0 ? high[s[i] - 0x80] : s[i];
        int need = c < 0x80 ? 1 : c < 0x800 ? 2 : 3;
        if (o + need >= size) break;
        if (need == 1) out[o++] = (char)c;
        else if (need == 2) out[o++] = (char)(0xc0 | c >> 6), out[o++] = (char)(0x80 | (c & 63));
        else out[o++] = (char)(0xe0 | c >> 12), out[o++] = (char)(0x80 | (c >> 6 & 63)), out[o++] = (char)(0x80 | (c & 63));
    }
    out[o] = 0;
}

static const uint8_t *cell(const table *t, int row, const char *col, int *len)    /* NULL = not there */
{
    int i;
    for (i = 0; t && row >= 0 && row < t->nrows && i < t->ncol; i++)
        if (!strcmp(t->col[i].name, col)) {
            const column *c = &t->col[i];
            const size_t at = (size_t)row * (size_t)t->rowsize + (size_t)(c->at < 0 ? 0 : c->at);
            if (c->type != 10 || c->at < 0 || c->size < 0 || c->size > 65536 || at > t->nimage || (size_t)c->size > t->nimage - at) return NULL;
            return *len = c->size, t->image + at;
        }
    return NULL;
}

void table_text(const char *name, int row, const char *col, char *out, int size)
{
    int len = 0;
    const uint8_t *s;
    if (size <= 0) return;
    out[0] = 0;
    if (!(s = cell(find(name), row, col, &len))) return;
    utf8(out, size, s, len);
    if (out[0] == '|' && strcmp(name, "GERMAN")) {        /* |n|: row n of the language table */
        char n[12];
        snprintf(n, sizeof n, "%d", atoi(out + 1));
        table_text("GERMAN", table_find("GERMAN", "Index", n), "AusgabeText", out, size);
    }
}

double table_number(const char *name, int row, const char *col)
{
    char s[40], *c;
    double v;
    table_text(name, row, col, s, sizeof s);
    if ((c = strchr(s, ',')) != NULL) *c = '.';
    v = strtod(s, NULL);
    return v >= -1e9 && v <= 1e9 ? v : 0;                 /* not a number is left out by this, too */
}

static int same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if ((*a >= 'a' && *a <= 'z' ? *a - 32 : *a) != (*b >= 'a' && *b <= 'z' ? *b - 32 : *b)) return 0;
    return *a == *b;
}

int table_find(const char *name, const char *col, const char *value)
{
    char s[80];
    int i, n = table_rows(name);
    for (i = 0; i < n; i++) {
        table_text(name, i, col, s, sizeof s);
        if (same(s, value)) return i;
    }
    return -1;
}
