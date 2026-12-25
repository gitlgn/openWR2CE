/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of src/skin.c: what both games give, written as pictures with a mock-up of a menu page; then damaged files.
 *   skin <N.I.C.E. 2> <N.I.C.E. 1> <folder to write into> [damage rounds] [World Racing 2, for the letters a font lacks]
 * build: gcc -Isrc tools/skin.c src/skin.c src/wr2.c -lm */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(a, b) _mkdir(a)
#else
#include <sys/stat.h>
#endif
#include "../src/skin.h"

static int g_bad;
#define CHECK(c) ((void)((c) || (g_bad++, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c))))
static const char *const g_pages[SKIN_PAGES] = {"main", "track", "car", "race", "options", "career", "garage", "dealer", "repair", "tuning", "sponsor", "standings", "result", "loading", "films", "pause"};
static const char *const g_pieces[SKIN_PIECES] = {"bar", "titlebar", "cursor", "ok", "ok_lit", "back", "back_lit", "go", "go_lit", "left", "left_lit", "right", "right_lit"};

static void tga_out(const char *dir, const char *name, const uint8_t *px, int w, int h)
{
    char path[600]; uint8_t head[18] = {0, 0, 2}; FILE *f;
    snprintf(path, sizeof path, "%s/%s.tga", dir, name);
    head[12] = w & 255, head[13] = w >> 8, head[14] = h & 255, head[15] = h >> 8, head[16] = 32, head[17] = 0x28;
    if (!(f = fopen(path, "wb"))) { g_bad++, printf("cannot write %s\n", path); return; }
    fwrite(head, 1, 18, f), fwrite(px, 4, (size_t)w * h, f), fclose(f);
}

/* ---- the mock-up, drawn as menu.c would: its sheet of 848 x 480 units, as high as the picture, in the middle */
static uint8_t *g_m; static int g_mw = 1600, g_mh = 900; static float g_k, g_left;
static void blit(const wr2_picture *p, float x, float y, float w, float h, float u0, float v0, float u1, float v1, const uint8_t *rgb, float solid)
{
    const float x0 = g_left + x * g_k, y0 = y * g_k, x1 = x0 + w * g_k, y1 = y0 + h * g_k; int i, j, c;
    for (j = (int)y0 < 0 ? 0 : (int)y0; j < g_mh && j < y1; j++) for (i = (int)x0 < 0 ? 0 : (int)x0; i < g_mw && i < x1; i++) {
        uint8_t *d = g_m + ((size_t)j * g_mw + i) * 4; float s[4] = {255, 255, 255, 255};
        if (p) {
            float su = (u0 + (i + .5f - x0) / (x1 - x0) * (u1 - u0)) * p->w - .5f, sv = (v0 + (j + .5f - y0) / (y1 - y0) * (v1 - v0)) * p->h - .5f; int a = (int)su, b = (int)sv; const float fx = su - a, fy = sv - b;
            int a1 = a + 1, b1 = b + 1; if (a >= p->w) a = p->w - 1; if (b >= p->h) b = p->h - 1; if (a < 0) a = 0; if (b < 0) b = 0; if (a1 >= p->w) a1 = p->w - 1; if (b1 >= p->h) b1 = p->h - 1;
            for (c = 0; c < 4; c++) s[c] = (p->data[0][((size_t)b * p->w + a) * 4 + c] * (1 - fx) + p->data[0][((size_t)b * p->w + a1) * 4 + c] * fx) * (1 - fy) + (p->data[0][((size_t)b1 * p->w + a) * 4 + c] * (1 - fx) + p->data[0][((size_t)b1 * p->w + a1) * 4 + c] * fx) * fy;
        }
        const float al = s[3] / 255 * solid;
        for (c = 0; c < 3; c++) d[c] = (uint8_t)(d[c] * (1 - al) + s[c] * (rgb ? rgb[2 - c] : 255) / 255 * al);
    }
}
static wr2_picture g_font; static int g_wide[256];
static float width(const char *s) { float w = 0; while (*s) w += g_wide[(unsigned char)*s++]; return w; }
static void say(const char *s, float x, float y, int side, float size, int colour)      /* one byte a letter here: Windows-1252 */
{
    static const uint8_t black[3] = {0, 0, 0}; uint8_t rgb[3]; int pass; const float all = width(s) * size, at = side == 0 ? x : side == 1 ? x - all / 2 : x - all;
    skin_colour(colour, rgb);
    for (pass = 0; pass < 2; pass++) { float place = at; const unsigned char *q; for (q = (const unsigned char *)s; *q; q++) {
        const int c = *q; const float v = (c - 32) / 224.f;
        if (c > 32) blit(&g_font, place + (pass ? 0 : 2 * size), y + (pass ? 0 : 3 * size), (g_wide[c] - 1) * size, 28 * size, 0, v + .5f / (224 * 56), (g_wide[c] - 1) / 32.f, v + 1 / 224.f - .5f / (224 * 56), pass ? rgb : black, pass ? 1 : .63f);
        place += g_wide[c] * size;
    } }
}
static void mock(const char *dir, const char *tag, int page)
{
    static const char *const row[10][2] = {{"Track", "Austria, Alpine Loop"}, {"Car", "H\xE4llcat V2 \x96 \x93Prototype\x94"}, {"Laps", "3"}, {"Opponents", "7"}, {"Strength", "95 %"}, {"Weather", "Regen, 12\xB0"}, {"Light", "Evening"}, {"Traffic", "Stra\xDF" "e & Gr\xFC\xDF" "e"}, {"Money", "12.500 \x80"}, {"Drive!", "gjpqy AVW @#%"}};
    static const uint8_t black[3] = {0, 0, 0};
    wr2_picture bg, bar, title, ok, back, cur, l, r; int i; char name[64];
    g_k = g_mh / 480.f, g_left = (g_mw - 848 * g_k) / 2;
    if (!(g_m = calloc((size_t)g_mw * g_mh, 4))) return;
    CHECK(skin_background(page, &bg));
    if (bg.data[0]) { const float wide = g_mw / g_k, u = wide / 848 > 1 ? 1 : wide / 848; blit(&bg, -g_left / g_k, 0, wide, 480, .5f - u / 2, 0, .5f + u / 2, 1, NULL, 1); }
    blit(NULL, -g_left / g_k, 0, g_mw / g_k, 480, 0, 0, 1, 1, black, skin_veil(page));
    if (skin_piece(SKIN_TITLEBAR, &title)) blit(&title, 174, 34, 500, 50, 0, 0, 1, 1, NULL, .9f);
    say("Single race \xC4\xD6\xDC", 424, 41, 1, 1.3f, SKIN_HEAD);
    skin_piece(SKIN_BAR, &bar), skin_piece(SKIN_LEFT_LIT, &l), skin_piece(SKIN_RIGHT_LIT, &r);
    for (i = 0; i < 10; i++) {
        const float y = 100.f + 29.f * i; const int now = i == 3;
        if (now && bar.data[0]) blit(&bar, 194, y - 1, 460, 30, 0, 0, 1, 1, NULL, 1);
        say(row[i][0], 214, y, 0, .85f, now ? SKIN_CHOSEN : SKIN_TEXT), say(row[i][1], 600, y, 2, .85f, now ? SKIN_CHOSEN : i == 8 ? SKIN_DIM : SKIN_TEXT);
        if (now && l.data[0]) blit(&l, 440, y + 3, 26, 18, 0, 0, 1, 1, NULL, 1), blit(&r, 612, y + 3, 26, 18, 0, 0, 1, 1, NULL, 1);
    }
    if (skin_piece(SKIN_BACK, &back)) blit(&back, 186, 414, 34, 34, 0, 0, 1, 1, NULL, 1);
    if (skin_piece(SKIN_OK, &ok)) blit(&ok, 628, 414, 34, 34, 0, 0, 1, 1, NULL, 1);
    say("Back", 228, 420, 0, .8f, SKIN_TEXT), say("Drive", 620, 420, 2, .8f, SKIN_TEXT);
    if (skin_piece(SKIN_CURSOR, &cur)) blit(&cur, 560, 200, 16, 25, 0, 0, 1, 1, NULL, 1);
    snprintf(name, sizeof name, "mock_%s_%s", tag, g_pages[page]), tga_out(dir, name, g_m, g_mw, g_mh);
    wr2_free_picture(&bg), wr2_free_picture(&bar), wr2_free_picture(&title), wr2_free_picture(&ok), wr2_free_picture(&back), wr2_free_picture(&cur), wr2_free_picture(&l), wr2_free_picture(&r);
    free(g_m);
}

static void show(int which, const char *n2, const char *n1, const char *dir, const wr2_picture *fallback)
{
    const char *tag = which == SKIN_NICE2 ? "n2" : "n1"; char name[64]; int i, k, n, rate; wr2_picture p; unsigned char has[256];
    if (!skin_load(which, n2, n1)) { g_bad++, printf("FAILED %s does not load\n", tag); return; }
    printf("== N.I.C.E. %d\n", which == SKIN_NICE2 ? 2 : 1);
    for (i = 0; i < SKIN_PAGES; i++) {
        const int ok = skin_background(i, &p);
        CHECK(ok && p.w == SKIN_W && p.h == SKIN_H && p.levels > 5);
        printf("%-9s %-36s veil %.2f\n", g_pages[i], skin_source(i), skin_veil(i));
        if (ok) snprintf(name, sizeof name, "%s_%s", tag, g_pages[i]), tga_out(dir, name, p.data[0], p.w, p.h);
        wr2_free_picture(&p);
    }
    k = skin_land("Austria", &p), printf("land Austria: %s\n", k ? "yes" : "none"), CHECK(k == (which == SKIN_NICE2)), wr2_free_picture(&p);
    CHECK(!skin_land("../x", &p)), CHECK(!skin_background(-1, &p)), CHECK(!skin_background(SKIN_PAGES, &p)), CHECK(!skin_piece(SKIN_PIECES, &p));
    CHECK(skin_font(&p, g_wide, has, 1, fallback) && p.w == 32 && p.h == 224 * 28), wr2_free_picture(&p);
    CHECK(skin_font(&g_font, g_wide, has, 2, fallback) && g_font.w == 64 && g_font.h == 224 * 56);
    for (i = 33, n = 0, k = 0; i < 256; i++) n += has[i];
    printf("letters of the game's font: %d of 223; not:", n);
    for (i = 33; i < 256; i++) if (!has[i]) printf(" %d", i);
    printf("\n");
    for (i = 33; i < 127; i++) k += !has[i] || g_wide[i] < 3 || g_wide[i] > 32;
    for (i = 192; i < 256; i++) k += !has[i] || g_wide[i] < 3;
    CHECK(!k);
    {   /* the sheet folded into 16 columns, to look at */
        uint8_t *m = calloc((size_t)1024 * 14 * 56, 4); int c, y;
        if (m) { for (c = 0; c < 224; c++) for (y = 0; y < 56; y++) { int x; for (x = 0; x < 64; x++) { const int a = g_font.data[0][((size_t)(c * 56 + y) * 64 + x) * 4 + 3]; uint8_t *d = m + ((size_t)(c / 16 * 56 + y) * 1024 + c % 16 * 64 + x) * 4; d[0] = d[1] = d[2] = a, d[3] = 255; } } snprintf(name, sizeof name, "%s_font", tag), tga_out(dir, name, m, 1024, 14 * 56), free(m); }
    }
    for (i = 0; i < SKIN_PIECES; i++) {
        const int ok = skin_piece(i, &p);
        CHECK(which == SKIN_NICE2 ? ok : ok == (i <= SKIN_TITLEBAR));
        if (ok) printf("piece %-9s %d x %d\n", g_pieces[i], p.w, p.h), snprintf(name, sizeof name, "%s_piece_%s", tag, g_pieces[i]), tga_out(dir, name, p.data[0], p.w, p.h);
        wr2_free_picture(&p);
    }
    for (i = 0; i < SKIN_SOUNDS; i++) { const float *s = skin_sound(i, &n, &rate); float peak = 0; for (k = 0; k < n; k++) if (s[k] > peak) peak = s[k]; else if (-s[k] > peak) peak = -s[k]; CHECK(s && n > 100 && rate > 8000 && peak <= 1); printf("sound %d: %d samples at %d Hz, peak %.2f\n", i, n, rate, peak); }
    for (i = 0; i < 3; i++) mock(dir, tag, i == 0 ? SKIN_MAIN : i == 1 ? SKIN_CAR : SKIN_RACE);
    mock(dir, tag, SKIN_OPTIONS);
    wr2_free_picture(&g_font), skin_free(), CHECK(!skin_loaded()), CHECK(!skin_sound(0, &n, &rate));
}

/* ---- damaged files: the game's files are copied, one of them spoilt */
static const char *const g_files[2][12] = {{"Arcade/Arcade.SYN", "Arcade/Backs/Backs.SYN", "Arcade/Balken/Balken.SYN", "Arcade/Buttons/Buttons.SYN", "FE_Sound/Klick.wav", "FE_Sound/Select.wav", "FE_Sound/Cancel.wav", "FE_Sound/Menu.wav"},
    {"DIV/LOADING1.TGA", "DIV/LOADING2.TGA", "DIV/LOADING3.TGA", "PANELS/HELLCAT/HELLCOCK.TGA", "M/FONT24.TGA", "SOUNDS/TAB.WAV", "SOUNDS/LEER.WAV"}};
static void folders(const char *root, const char *file)
{
    char path[700]; const char *s;
    mkdir(root, 0755);
    for (s = strchr(file, '/'); s; s = strchr(s + 1, '/')) snprintf(path, sizeof path, "%s/%.*s", root, (int)(s - file), file), mkdir(path, 0755);
}
static void put(const char *root, const char *file, const uint8_t *b, int n) { char path[700]; FILE *f; snprintf(path, sizeof path, "%s/%s", root, file); if ((f = fopen(path, "wb"))) fwrite(b, 1, (size_t)n, f), fclose(f); }
static void damage(int which, const char *game, const char *tmp, int rounds)
{
    char root[600], path[700]; uint8_t *keep[12] = {0}; int size[12] = {0}, nfiles = 0, i, round, loaded = 0, pictures = 0;
    snprintf(root, sizeof root, "%s/damaged%d", tmp, which);
    for (i = 0; i < 12 && g_files[which - 1][i]; i++, nfiles++) {
        snprintf(path, sizeof path, "%s/%s", game, g_files[which - 1][i]), folders(root, g_files[which - 1][i]);
        if (!(keep[i] = wr2_load_file(path, &size[i]))) { printf("FAILED cannot read %s\n", path), g_bad++; return; }
        put(root, g_files[which - 1][i], keep[i], size[i]);
    }
    for (round = 0; round < rounds; round++) {
        const int at = rand() % nfiles, how = round % 4; int n = size[at], k; uint8_t *b = malloc((size_t)n + 1); wr2_picture p; int wide[256], rate; unsigned char has[256];
        if (!b) break;
        memcpy(b, keep[at], (size_t)n);
        if (how == 0) n = rand() % (n + 1);                                       /* cut */
        else if (how == 1) n = rand() % 200;
        if (how >= 2 || round % 8 < 4) for (k = 0; k < 1 + rand() % 30 && n; k++) {
            const int in = how == 2 ? (n < 400 ? n : 400) : n, o = (int)(((unsigned)rand() * 40503u + rand()) % (unsigned)in);    /* 2: in the heads and the lists */
            b[o] = (uint8_t)(rand() % 3 ? rand() : 255);
        }
        put(root, g_files[which - 1][at], b, n), free(b);
        if (skin_load(which, root, root)) {
            loaded++;
            if (skin_font(&p, wide, has, 1 + round % 2, NULL)) wr2_free_picture(&p);
            for (i = 0; i < SKIN_PIECES; i++) if (skin_piece(i, &p)) wr2_free_picture(&p);
            for (i = 0; i < SKIN_SOUNDS; i++) skin_sound(i, &k, &rate);
            if (round % 3 == 0 && skin_background(rand() % SKIN_PAGES, &p)) pictures++, wr2_free_picture(&p);
        }
        skin_free();
        put(root, g_files[which - 1][at], keep[at], size[at]);
    }
    printf("damaged N.I.C.E. %d: %d rounds, %d still loaded, %d backgrounds made\n", which == SKIN_NICE2 ? 2 : 1, rounds, loaded, pictures);
    for (i = 0; i < nfiles; i++) free(keep[i]);
}

int main(int argc, char **argv)
{
    wr2_picture wr2 = {0}; int rounds = argc > 4 ? atoi(argv[4]) : 0; char path[600];
    if (argc < 4) return fprintf(stderr, "skin <N.I.C.E. 2> <N.I.C.E. 1> <out> [damage rounds] [WR2]\n"), 2;
    mkdir(argv[3], 0755);
    if (argc > 5) { snprintf(path, sizeof path, "%s/FrontEnd/Daten/Fonts/Font28.tga", argv[5]); CHECK(wr2_load_tga(path, &wr2)); }
    CHECK(!skin_load(SKIN_NICE2, "", "")), CHECK(!skin_load(3, argv[1], argv[2])), CHECK(!skin_load(SKIN_NICE1, argv[1], "no/such/folder"));
    if (rounds >= 0) show(SKIN_NICE2, argv[1], argv[2], argv[3], wr2.data[0] ? &wr2 : NULL), show(SKIN_NICE1, argv[1], argv[2], argv[3], wr2.data[0] ? &wr2 : NULL);
    if (rounds) { srand(1); damage(SKIN_NICE2, argv[1], argv[3], abs(rounds)), damage(SKIN_NICE1, argv[2], argv[3], abs(rounds)); }
    wr2_free_picture(&wr2);
    if (g_bad) printf("%d faults\n", g_bad); else printf("all fine\n");
    return g_bad != 0;
}
