/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks the music without a sound card: every piece found is read for a while, then one after the other as in the game.
 * cl /O2 /Ideps\SDL3\include /Isrc tools\music.c deps\SDL3\lib\x64\SDL3.lib    or    gcc -O2 -Isrc tools/music.c -lSDL3 -lm
 * music <game folder> <folder of N.I.C.E. 2 or -> [seconds of each piece] */
#include <math.h>
#include "../src/music.c"
static float hear(int seconds, float *peak)
{
    static float b[2 * 480]; double sum = 0; int i, k;
    for (*peak = 0, k = 0; k < seconds * 100; k++) for (memset(b, 0, sizeof b), music_mix(b, 480, 1), i = 0; i < 960; i++) sum += b[i] * b[i], *peak = fmaxf(*peak, fabsf(b[i]));
    return (float)sqrt(sum / (seconds * 96000.));
}
int main(int argc, char **argv)
{
    int i, k, bad = 0, from[4] = {0}; const int seconds = argc > 3 ? atoi(argv[3]) : 20; float level, peak;
    if (argc < 3) return 2;
    music_find(argv[1], argv[2][0] == '-' ? "" : argv[2]), g_gain = 1;
    for (i = 0; i < g_n; i++) {
        const Uint64 t = SDL_GetTicks();
        for (k = 0; k < 4; k++) from[k] += g_piece[i].from == 1 << k;
        g_which = g_piece[i].from, start(), stop(), g_list[0] = i, g_nlist = 1, g_thread = SDL_CreateThread(player, "music", NULL);
        level = hear(seconds, &peak), stop();
        printf("%-3d from %d  level %.3f peak %.2f  %4d ms\n", i, g_piece[i].from, level, peak, (int)(SDL_GetTicks() - t));
        if (level < .005f) bad++, printf("    silent: %s\n", g_piece[i].path);
    }
    for (g_which = MUSIC_ALL, start(), k = 0; k < 60; k++) if (level = hear(10, &peak), level < .0005f) printf("quiet at %d s\n", k * 10);
    music_close(), printf("World Racing 2 %d, N.I.C.E. 2 %d, N.I.C.E. 1 %d, own %d pieces, %d silent\n", from[0], from[1], from[2], from[3], bad);
    return bad != 0;
}
