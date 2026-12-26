/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of src/n2pits.c on every track of a N.I.C.E. 2 folder, all four ways:
 * cc -Isrc -o n2pits tools/n2pits.c src/n2pits.c src/n2track.c src/alps4.c src/wr2.c -lm
 * n2pits <game folder>                      all tracks
 * n2pits <game folder> fuzz <level> <rounds>  with files cut short and bytes changed (build with -fsanitize=address,undefined) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "drive.h"
#include "alps4.h"
#include "n2pits.h"
#include "n2road.h"
static unsigned g_dice = 1; static int g_spoil;
static unsigned roll(void) { g_dice ^= g_dice << 13, g_dice ^= g_dice >> 17, g_dice ^= g_dice << 5; return g_dice; }
static uint8_t *spoiled(const char *game, const char *path, size_t *size)
{
    uint8_t *b = alps4_read(game, path, size); size_t i, n;
    if (!b || !g_spoil || strstr(path, "Strecken")) return b;
    if (!(roll() & 3)) *size = *size ? roll() % *size : 0, b[*size] = 0;
    for (n = roll() % 64, i = 0; i < n && *size; i++) b[roll() % (*size < 4096 || roll() & 1 ? *size : 16)] = (uint8_t)roll();
    return b;
}
int main(int argc, char **argv)
{
    static n2track_entry list[64]; int n, i, t, faults = 0, with = 0;
    if (argc < 2) return printf("usage: n2pits <game folder> [fuzz <level> <rounds>]\n"), 2;
    if (argc > 4 && !strcmp(argv[2], "fuzz")) {
        long rounds = atol(argv[4]), k, zones = 0;
        n2track_read = spoiled, g_spoil = 1;
        for (k = 0; k < rounds; k++) { n2pit_lane l; int m; float sign[3]; wr2_zone *z = n2pits_zones(argv[1], argv[3], 1 + (int)(k % 4), &m, &l, sign); zones += m, free(z), n2pits_read(argv[1], argv[3], 1 + (int)(k % 4), &l); }
        printf("%ld rounds over damaged files of %s: %ld zones, nothing broke\nall fine\n", rounds, argv[3], zones);
        return 0;
    }
    n2track_read = alps4_read, n = n2track_list(argv[1], list, 64);
    for (i = 0; i < n; i++) for (t = 1; t <= 4; t++) {
        n2road r; n2pit_lane l; wr2_zone *z; int m, k, j, in = 0, asked = 0, off = 0; float sign[3] = {0};
        if (!n2road_load(argv[1], list[i].level, t, &r)) { printf("%s %d: no road   WRONG\n", list[i].level, t), faults++; continue; }
        z = n2pits_zones(argv[1], list[i].level, t, &m, &l, sign);
        if (!z) { printf("%-10s %d: no pit lane\n", list[i].level, t), free(r.p); continue; }
        /* the road points inside the stretch, moved to the middle of the lane, must be in a zone, those far from it not */
        for (k = 0; k < r.n; k++) {
            float at[3], d = fmodf(r.p[k].dist - l.stop[0], r.lap), len = fmodf(l.stop[1] - l.stop[0], r.lap); int c, hit = 0;
            if (d < 0) d += r.lap;
            if (len < 0) len += r.lap;
            for (c = 0; c < 3; c++) at[c] = r.p[k].pos[c] + r.p[k].right[c] * (l.left + l.right) / 2 + r.p[k].up[c] * 2;
            for (j = 0; j < m; j++) hit |= wr2_in_zone(&z[j], at);
            if (d > 20 && d < len - 20) asked++, in += hit;
            else if (d > len + 100 && d < r.lap - 100 && hit) off++;
        }
        with++;
        printf("%-10s %d: %2d zones, %3.0f m long, %4.1f m wide from %+5.1f, %d of %d points in%s\n", list[i].level, t, m, fmodf(l.stop[1] - l.stop[0] + r.lap, r.lap) / 10, (l.right - l.left) / 10, l.left / 10, in, asked,
            in < asked || off ? "   WRONG" : "");
        faults += in < asked || off;
        free(z), free(r.p);
    }
    {   float p[6] = {100, 80, 20, 100, 31, 0}; int k, tyres = 0; for (k = 0; k < 600; k++) tyres |= n2pits_mend(p, (k + 1) / 60.f, 1 / 60.f);
        const int ok = fabsf(p[0] - 55.75f) < .5f && p[2] == 20 && p[3] > p[0] && p[5] == 0 && tyres && !n2pits_mend(p, 1, 1 / 60.f);
        printf("ten seconds standing: engine 100 -> %.1f %%, body -> %.1f, brakes stay %.0f%s\n", p[0], p[3], p[2], ok ? "" : "   WRONG"), faults += !ok; }
    printf("%d tracks, %d of the %d ways have a pit lane\n", n, with, 4 * n);
    if (faults) printf("%d faults\n", faults); else puts("all fine");
    return faults != 0;
}
