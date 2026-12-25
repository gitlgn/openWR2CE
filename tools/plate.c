/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/plate.c against the installed game and against files that are missing or damaged.
 * gcc -Wall -Isrc tools/plate.c src/plate.c src/wr2.c -lm;  plate <game> [folder for the 12 plates as .bmp] */
#define _CRT_SECURE_NO_WARNINGS
#include "plate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define make_dir(p) _mkdir(p)
#define remove_dir(p) _rmdir(p)
#define own_number() _getpid()
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(p) mkdir(p, 0700)
#define remove_dir(p) rmdir(p)
#define own_number() getpid()
#endif

static int bad, checks;
static void check(int ok, const char *what) { checks++; if (!ok) printf("FAULT: %s\n", what), bad++; }

static void put(const char *path, const uint8_t *b, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(b, 1, (size_t)n, f) != (size_t)n) check(0, "cannot write a file for the test");
    if (f) fclose(f);
}
static void bmp(const char *path, const wr2_picture *p)
{
    uint8_t h[54] = {'B', 'M'}; FILE *f = fopen(path, "wb"); const int n = p->w * p->h * 4; int y, k, v[5][2] = {{2, 54 + n}, {10, 54}, {14, 40}, {18, p->w}, {22, -p->h}};
    if (!f) { check(0, "cannot write the .bmp"); return; }
    for (y = 0; y < 5; y++) for (k = 0; k < 4; k++) h[v[y][0] + k] = (uint8_t)((unsigned)v[y][1] >> 8 * k);
    h[26] = 1, h[28] = 32;
    fwrite(h, 1, 54, f), fwrite(p->data[0], 1, (size_t)n, f), fclose(f);
}
static int differ(const wr2_picture *a, const wr2_picture *b, int box[4])        /* pixels of level 0 that differ, and around them */
{
    int i, n = 0;
    box[0] = box[1] = 1 << 30, box[2] = box[3] = -1;
    for (i = 0; i < a->w * a->h; i++) if (memcmp(a->data[0] + 4 * i, b->data[0] + 4 * i, 4)) {
        const int x = i % a->w, y = i / a->w;
        n++;
        if (x < box[0]) box[0] = x;
        if (y < box[1]) box[1] = y;
        if (x > box[2]) box[2] = x;
        if (y > box[3]) box[3] = y;
    }
    return n;
}
static int whole(const wr2_picture *p)
{
    int i, w = 256, h = 64, ok = p->w == 256 && p->h == 64 && p->kind == 4 && p->levels == 9;
    for (i = 0; ok && i < 9; i++, w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1) ok = p->data[i] && p->size[i] == w * h * 4;
    return ok;
}
static int cleaned(const char *in, const char *want)
{
    char t[64] = {0};
    snprintf(t, sizeof t, "%s", in), plate_clean(t, sizeof t);
    if (strcmp(t, want)) printf("  clean: got \"%s\", wanted \"%s\"\n", t, want);
    return !strcmp(t, want);
}
/* columns of the font with ink, counted on their own: how many runs */
static int runs(const wr2_picture *f)
{
    int x, y, n = 0, in = 0;
    for (x = 0; x < f->w; x++) {
        for (y = 0; y < f->h && !f->data[0][(y * f->w + x) * 4 + 3]; y++) ;
        n += y < f->h && !in, in = y < f->h;
    }
    return n;
}

int main(int argc, char **argv)
{
    static const char us[] = "011100110111";
    wr2_picture p, q, plain; char path[900], t[200]; int i, k, box[4];
    if (argc < 2) { printf("plate <game> [out folder]\n"); return 2; }

    snprintf(path, sizeof path, "%s/stdstuff/platefont1.TGA", argv[1]);
    if (!wr2_load_tga(path, &p)) { printf("FAULT: no %s\n", path); return 1; }
    printf("font %dx%d, %d runs of ink\n", p.w, p.h, runs(&p));
    check(p.h == 32 && runs(&p) == 59, "the font has 59 glyphs, 32 high");
    wr2_free_picture(&p);

    for (i = 1; i <= PLATES; i++) {
        snprintf(path, sizeof path, "%s/stdstuff/Plate%02d.tga", argv[1], i);
        check(wr2_load_tga(path, &plain), "plate file loads");
        check(plate_make(argv[1], i, "OPENWR2", &p) && whole(&p), "plate is made, 256x64 with 9 sizes");
        check(plate_american(i) == us[i - 1] - '0', "table of American plates");
        if (p.levels && plain.levels) {
            k = differ(&p, &plain, box);
            printf("plate %2d %s  text in x %3d..%3d, y %2d..%2d (%d pixels)\n", i, plate_american(i) ? "us" : "eu", box[0], box[2], box[1], box[3], k);
            check(k > 200, "the text shows");
            check(memcmp(p.data[3], plain.data[3], (size_t)p.size[3]) != 0, "the smaller sizes have the text too");
            check(plate_make(argv[1], i, "", &q) && !differ(&q, &plain, box), "empty text leaves the plate as it is");
            wr2_free_picture(&q);
            check(plate_make(argv[1], i, NULL, &q) && !differ(&q, &plain, box), "no text leaves the plate as it is");
            wr2_free_picture(&q);
            check(plate_make(argv[1], i, "WWWWWWWWWWW", &q) && whole(&q), "the widest text");
            if (q.levels) {
                differ(&q, &plain, box);
                printf("          11 x W in x %3d..%3d\n", box[0], box[2]);
                check(box[2] - box[0] > 100 && box[2] - box[0] < 165, "the widest text is squeezed into the field");
            }
            wr2_free_picture(&q);
        }
        if (argc > 2 && p.levels) snprintf(path, sizeof path, "%s/plate%02d.bmp", argv[2], i), bmp(path, &p);
        wr2_free_picture(&p), wr2_free_picture(&plain);
    }
    check(!plate_american(0) && !plate_american(13) && !plate_american(-5), "unknown ids are European");
    memset(&p, 7, sizeof p);
    check(!plate_make(argv[1], 0, "A", &p) && !p.levels && !plate_make(argv[1], 13, "A", &p) && !plate_make(argv[1], -1, "A", &p), "unknown ids are refused");

    check(cleaned("openwr2", "OPENWR2"), "upper case");
    check(cleaned("Gr\xc3\xbc\xc3\x9f" "e", "GRUESSE"), "umlauts from UTF-8");
    check(cleaned("\xc4\xd6\xdc", "AEOEUE"), "umlauts from Latin-1");
    check(cleaned("caf\xc3\xa9 {~}", "CAFE ???"), "marks and unknown signs");
    check(cleaned("a\n\r\x01\tb", "A B"), "control characters");
    check(cleaned("abcdefghijklmnop", "ABCDEFGHIJK"), "at most 11");
    check(cleaned("abcdefghij\xc3\xa4", "ABCDEFGHIJA"), "cut inside a written-out umlaut");
    check(cleaned("\xe2\x80\xa6\x85", "[["), "the three dots");
    check(cleaned("\xc3", "A"), "half a character of UTF-8: read as Latin-1");
    memcpy(t, "\xc4\xc4\xc4", 4), plate_clean(t, 4);
    check(!strcmp(t, "AEA"), "grows no further than the buffer");
    t[0] = 'x', t[1] = 0, plate_clean(t, 1), check(!t[0], "a buffer of one");
    plate_clean(t, 0), plate_clean(NULL, 5);
    {   char *e = malloc(3);                             /* no 0 at the end: nothing behind the buffer is read */
        if (e) e[0] = 'a', e[1] = 'b', e[2] = (char)0xe2, plate_clean(e, 3), check(!strcmp(e, "AB"), "a buffer without a 0"), free(e);
    }
    srand(1);
    for (i = 0; i < 3000; i++) {                         /* any bytes at all */
        const int n = rand() % 80; int ok;
        for (k = 0; k < n; k++) t[k] = (char)(1 + rand() % 255);
        t[n] = 0;
        ok = plate_make(argv[1], 1 + i % PLATES, t, &p) && whole(&p);
        wr2_free_picture(&p), plate_clean(t, sizeof t);
        for (k = 0; t[k]; k++) ok &= t[k] >= ' ' && t[k] <= '[';
        if (!ok || k > PLATE_CHARS) { check(0, "odd bytes"); break; }
    }
    {   char *e = malloc(100000);
        if (e) memset(e, 'W', 99999), e[99999] = 0, check(plate_make(argv[1], 1, e, &p), "a very long text"), wr2_free_picture(&p), free(e);
    }

    {   /* damaged copies, in a folder of their own */
        const char *tmp = getenv(
#ifdef _WIN32
            "TEMP"
#else
            "TMPDIR"
#endif
        );
        char dir[400], stuff[430], font[470], plate[470]; uint8_t *fb, *pb, *c; int fn = 0, pn = 0;
        snprintf(dir, sizeof dir, "%s/plate-test-%d", tmp ? tmp : "/tmp", (int)own_number()), snprintf(stuff, sizeof stuff, "%s/stdstuff", dir);
        snprintf(font, sizeof font, "%s/platefont1.TGA", stuff), snprintf(plate, sizeof plate, "%s/Plate01.tga", stuff);
        snprintf(path, sizeof path, "%s/stdstuff/platefont1.TGA", argv[1]), fb = wr2_load_file(path, &fn);
        snprintf(path, sizeof path, "%s/stdstuff/Plate01.tga", argv[1]), pb = wr2_load_file(path, &pn);
        make_dir(dir), make_dir(stuff);
        check(!plate_make(dir, 1, "A", &p) && !p.levels, "no files at all");
        check(!plate_make("", 1, "A", &p), "no game folder");
        if (fb && pb && (c = malloc((size_t)(fn > pn ? fn : pn)))) {
            put(font, fb, fn);
            check(!plate_make(dir, 1, "A", &p) && !p.levels, "plate missing");
            put(plate, pb, pn);
            check(plate_make(dir, 1, "A", &p), "the copies work"), wr2_free_picture(&p);
            for (k = 0; k < 2; k++) {                    /* cut off at many places */
                const uint8_t *b = k ? pb : fb; const int n = k ? pn : fn; const int cuts[] = {0, 1, 10, 17, 18, 19, 100, n / 4, n / 2, n - 1000, n - 27, n - 1};
                for (i = 0; i < 12; i++) if (cuts[i] >= 0 && cuts[i] < n) {
                    int ok;
                    put(k ? plate : font, b, cuts[i]);
                    ok = plate_make(dir, 1, "OPENWR2", &p);
                    /* a .tga may end in a footer that nothing needs: then the whole picture is still there */
                    if (ok && cuts[i] < 18 + b[0] + (b[12] | b[13] << 8) * (b[14] | b[15] << 8) * (b[16] / 8)) check(0, k ? "truncated plate taken" : "truncated font taken");
                    wr2_free_picture(&p);
                }
                put(k ? plate : font, b, n);
                for (i = 0; i < 400; i++) {              /* a damaged head, or one byte somewhere */
                    memcpy(c, b, (size_t)n), c[i < 300 ? rand() % 18 : rand() % n] = (uint8_t)rand();
                    put(k ? plate : font, c, n);
                    if (plate_make(dir, 1, "OPENWR2", &p) && !whole(&p)) check(0, "damaged file gives a half picture");
                    wr2_free_picture(&p);
                }
                put(k ? plate : font, b, n);
            }
            memcpy(c, fb, (size_t)fn), memset(c + 18 + c[0], 0, (size_t)(fn - 18 - c[0])), put(font, c, fn);
            check(!plate_make(dir, 1, "A", &p) && !p.levels, "a font without glyphs");
            put(plate, fb, fn), put(font, fb, fn);
            check(!plate_make(dir, 1, "A", &p) && !p.levels, "a plate of the wrong size");
            free(c);
        } else check(0, "cannot read the originals");
        free(fb), free(pb), remove(font), remove(plate), remove_dir(stuff), remove_dir(dir);
    }
    printf("%d checks, %d faults\n", checks, bad);
    return bad != 0;
}
