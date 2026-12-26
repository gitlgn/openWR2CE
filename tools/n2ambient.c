/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of src/n2ambient.c on every track of a N.I.C.E. 2 folder, all four ways:
 * cc -Isrc -o n2ambient tools/n2ambient.c src/n2ambient.c src/n2track.c src/alps4.c src/wr2.c -lm
 * n2ambient <game folder>                        all tracks: what is there, and a drive along the road
 * n2ambient <game folder> fuzz <level> <rounds>  with files cut short and bytes changed (build with -fsanitize=address,undefined) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "alps4.h"
#include "n2ambient.h"
static unsigned g_dice = 1; static int g_spoil;
static unsigned roll(void) { g_dice ^= g_dice << 13, g_dice ^= g_dice >> 17, g_dice ^= g_dice << 5; return g_dice; }
static uint8_t *spoiled(const char *game, const char *path, size_t *size)
{
    uint8_t *b = alps4_read(game, path, size); size_t i, n;
    if (!b || !g_spoil || strstr(path, "Strecken")) return b;
    if (!(roll() % 6)) *size = *size ? roll() % *size : 0, b[*size] = 0;
    for (n = roll() % 24, i = 0; i < n && *size; i++) b[roll() % (*size < 2048 || roll() & 1 ? *size : 64)] = (uint8_t)roll();
    return b;
}
/* along the road, a second at every point, twice: how much was heard, and the same both times. -1 = not finite or out of range */
static double drive(n2ambient *a, int *once, int *loud, int *echoes, float *most)
{
    static n2ambient_heard h[N2AMBIENT_CHANNELS]; static const float right[3] = {1, 0, 0}; double sum = 0; int i, t, k, n, echo;
    a->dice = 2463534242u, memset(a->fade, 0, sizeof a->fade), memset(a->armed, 0, sizeof a->armed);
    *once = *loud = *echoes = 0, *most = 0;
    for (i = 0; i < a->road.n; i++) for (t = 0; t < 10; t++) {
        n = n2ambient_step(a, a->road.p[i].pos, right, .1f, h, N2AMBIENT_CHANNELS, &echo), *echoes += echo;
        for (k = 0; k < n; k++) {
            if (!(h[k].loud >= 0 && h[k].loud <= 1.001f && fabsf(h[k].pan) <= 1.001f && h[k].pitch > 0 && h[k].channel >= 0 && h[k].channel < N2AMBIENT_CHANNELS && h[k].wave >= 0 && h[k].wave < a->nwaves)) return -1;
            sum += h[k].loud + h[k].once * 100;
            *once += h[k].once, *loud += h[k].loud > .05f; if (h[k].loud > *most) *most = h[k].loud;
        }
    }
    return sum;
}
int main(int argc, char **argv)
{
    static n2track_entry list[64]; int n, i, j, t, faults = 0, with = 0;
    if (argc < 2) return printf("usage: n2ambient <game folder> [fuzz <level> <rounds>]\n"), 2;
    if (argc > 4 && !strcmp(argv[2], "fuzz")) {
        long rounds = atol(argv[4]), k, loaded = 0;
        n2track_read = spoiled, g_spoil = 1;
        for (k = 0; k < rounds; k++) { n2ambient *a = n2ambient_load(argv[1], argv[3], 1 + (int)(k % 4)); int once, loud, echoes; float most; if (a) loaded++, drive(a, &once, &loud, &echoes, &most); n2ambient_free(a); }
        printf("%ld rounds over damaged files of %s: %ld times something was left to hear, nothing broke\nall fine\n", rounds, argv[3], loaded);
        return 0;
    }
    n2track_read = alps4_read, n = n2track_list(argv[1], list, 64);
    for (i = 0; i < n; i++) for (t = 1; t <= 4; t++) {
        n2ambient *a = n2ambient_load(argv[1], list[i].level, t); int of[4] = {0}, once, loud, echoes, once2, loud2, echoes2; float most, most2, peak = 0, samples = 0; double x, y;
        if (!a) { printf("%-10s %d: nothing to hear\n", list[i].level, t); continue; }
        for (j = 0; j < a->nsounds; j++) of[a->sound[j].kind]++;
        for (j = 0; j < a->nwaves; j++) { int k; samples += (float)a->wave[j].n / N2AMBIENT_RATE; for (k = 0; k < a->wave[j].n; k++) if (fabsf(a->wave[j].data[k]) > peak) peak = fabsf(a->wave[j].data[k]); }
        x = drive(a, &once, &loud, &echoes, &most), y = drive(a, &once2, &loud2, &echoes2, &most2);
        printf("%-10s %d: %2d places, %2d beds, %2d now and then, %2d tunnels, %2d waves %5.1f s; along the road: %4d started, heard %5d times, loudest %.2f%s\n", list[i].level, t, of[N2A_PLACE], of[N2A_BED], of[N2A_NOW_AND_THEN], of[N2A_ECHO], a->nwaves, samples, once, loud, most,
            x < 0 || x != y || peak > 1 || (!once && !loud) ? "   WRONG" : "");
        faults += x < 0 || x != y || peak > 1 || (!once && !loud), with++;
        n2ambient_free(a);
    }
    printf("%d tracks, %d of the %d ways have sounds\n", n, with, 4 * n);
    if (faults) printf("%d faults\n", faults); else puts("all fine");
    return faults != 0;
}
