/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/art.c: the pictures the careers of the older games show are read and put together; then the puzzle of N.I.C.E. 1
 * with its files cut and changed (under the sanitizers that is what matters). Writes into the folder given, which it may fill with copies.
 *   art <N.I.C.E. 2> <N.I.C.E. 1> <folder to write into> [damage rounds]
 * build: gcc -Isrc tools/art.c src/art.c src/skin.c src/wr2.c -lm */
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
#include "../src/art.h"
#include "../src/wr2.h"

static int g_bad;
#define CHECK(c) ((void)((c) || (g_bad++, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c))))
static sheet_pic pic(int how, int game, const char *a, const char *b)
{
    sheet_pic p; memset(&p, 0, sizeof p), p.how = how, p.game = game;
    snprintf(p.file[0], sizeof p.file[0], "%s", a), snprintf(p.file[1], sizeof p.file[1], "%s", b);
    return p;
}
static int shows(sheet_pic p)                            /* 1 = it is there and no larger than asked */
{
    int w = 0, h = 0; unsigned char *b = art_picture(&p, 200, 180, &w, &h); const int ok = b && w > 0 && h > 0 && w <= 200 && h <= 180;
    free(b);
    return ok;
}
static void copy(const char *from, const char *to, const char *name, int damage)
{
    char path[900]; int n = 0, i; unsigned char *b; FILE *f;
    snprintf(path, sizeof path, "%s/%s", from, name);
    if (!(b = wr2_load_file(path, &n))) return;
    if (damage == 1 && n) n = rand() % n;                /* cut */
    if (damage == 2) for (i = 0; i < 2000 && n; i++) b[((unsigned)rand() * 32768u + (unsigned)rand()) % (unsigned)n] = (unsigned char)rand();
    if (damage == 3 && n > 18) for (i = 0; i < 4; i++) b[rand() % 18] = (unsigned char)rand();      /* the header */
    snprintf(path, sizeof path, "%s/%s", to, name);
    if ((f = fopen(path, "wb"))) { fwrite(b, 1, (size_t)n, f), fclose(f); }
    free(b);
}
int main(int argc, char **argv)
{
    static const char *const league[3] = {"P/I_PTEILE.TGA", "P/M_PTEILE.TGA", "P/H_PTEILE.TGA"};
    char name[64], dir[600]; int i, n, rounds = argc > 4 ? atoi(argv[4]) : 0; sheet_pic p;
    if (argc < 4) return fprintf(stderr, "art <N.I.C.E. 2> <N.I.C.E. 1> <out> [damage rounds]\n"), 2;
    art_folders(argv[1], argv[2]);
    for (i = 1; i <= 29; i++) snprintf(name, sizeof name, "MSchaft/Fahrer_g/Portra%02d.tga", i), CHECK(shows(pic(PIC_FIT, 2, name, "")));
    { char o[64], u[64]; for (i = 1; i <= 29; i++) { snprintf(o, sizeof o, "Gegner/gru_foto/gegn%02d_o.tga", i), snprintf(u, sizeof u, "Gegner/gru_foto/gegn%02d_u.tga", i); CHECK(shows(pic(PIC_CUT, 2, o, u))); } }
    for (i = 1; i <= 20; i++) snprintf(name, sizeof name, "P/FACE_%02d.TGA", i), CHECK(shows(pic(PIC_FIT, 1, name, "")));
    p = pic(PIC_COLUMN, 1, "", "P/FACE_01.TGA"), CHECK(shows(p));
    p = pic(PIC_COLUMN, 1, "", ""), CHECK(!shows(p));
    for (i = 0; i < 3; i++) for (n = 0; n <= 63; n += 21) p = pic(PIC_PUZZLE, 1, "P/P_RUECKS.TGA", league[i]), p.n = n, p.seed = 7, CHECK(shows(p));
    CHECK(!shows(pic(PIC_FIT, 1, "P/nothing.TGA", ""))), CHECK(!shows(pic(PIC_FIT, 0, "P/FACE_01.TGA", ""))), CHECK(!art_there(2, "Sponsor/none.tga"));
    mkdir(argv[3], 0755), snprintf(dir, sizeof dir, "%s/P", argv[3]), mkdir(dir, 0755);
    for (srand(1), i = 0; i < rounds; i++) {
        const int what = i % 3, how = 1 + i % 4 % 3;
        copy(argv[2], argv[3], "niceaio.exe", what == 0 ? how : 0), copy(argv[2], argv[3], "P/P_RUECKS.TGA", what == 1 ? how : 0), copy(argv[2], argv[3], "P/I_PTEILE.TGA", what == 2 ? how : 0);
        art_folders("", argv[3]), p = pic(PIC_PUZZLE, 1, "P/P_RUECKS.TGA", league[0]), p.n = 63, shows(p);
    }
    if (g_bad) printf("%d faults\n", g_bad); else printf("all fine\n");
    return g_bad != 0;
}
