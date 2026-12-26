/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drops a car onto guard rails and low walls, many times and in every direction, without a picture: does it get off again?
 *   railtest <World Racing 2> <N.I.C.E. 2> <scenery> <drops> <car, @car> [-v]
 * It falls from a little above the rail with some speed, then tries forwards and backwards. Hanging = less than 3 m in 12 s. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/drive.h"
static unsigned g_seed = 7; static float any(void) { g_seed = g_seed * 1103515245u + 12345u; return (g_seed >> 16 & 32767) / 32768.f; }
int main(int argc, char **argv)
{
    static wr2_scenery s; char why[300] = ""; ground *g; const drive_physics *d; int drops, n = 0, hang = 0, back = 0, wild = 0, tries, i, k, loud, *rail, nr = 0;
    if (argc < 6) return printf("see the head of railtest.c\n"), 2;
    loud = argc > 6, drops = atoi(argv[4]), d = argv[5][0] == '@' ? &drive_wr2 : &drive_nice2;
    if (!wr2_load_scenery(argv[1], argv[3], 1, &s, why, sizeof why) || !(g = ground_make(&s)) || !drive_start(g, argv[5][0] == '@' ? argv[1] : argv[2], argv[5], why, sizeof why)) return printf("%s\n", why), 1;
    rail = malloc((size_t)s.npolys * sizeof *rail + 1);
    for (i = 0; i < s.nparts; i++) { const char *t = s.tex[s.mat[s.part[i].mat].tex[0]]; if (strstr(t, "LEITPL") || strstr(t, "GEL") || strstr(t, "MAU")) for (k = s.part[i].poly; k < s.part[i].poly + s.part[i].npoly; k++) rail[nr++] = k; }
    for (tries = 0; nr && n < drops && tries < drops * 200; tries++) {
        const uint32_t *x = s.index + 3 * (size_t)rail[(int)(any() * nr) % nr]; const float *p[3]; float top[3], to[3], f[3], at[3], v[3], none[3] = {0}, turn = any() * 6.2831853f, start[3], far = 0, high = -1e9f, low; ground_hit h; drive_input in = {0}; drive_pose o; int bad = 0, resets;
        for (k = 0; k < 3; k++) p[k] = s.vert[x[k]].pos;
        for (i = 0, k = 1; k < 3; k++) if (p[k][1] > p[i][1]) i = k;
        memcpy(top, p[i], 12), memcpy(to, top, 12), to[0] += any() * 12 - 6, to[2] += any() * 12 - 6;
        memcpy(at, to, 12), at[1] = top[1] + 30, to[1] = top[1] - 25;
        if (!ground_ray(g, at, to, &h) || h.normal[1] < .8f || (low = at[1] + h.t * (to[1] - at[1])) > top[1] - 4 || low < top[1] - 14) continue;       /* a rail of 0.4 to 1.4 m over even ground */
        for (k = 0; k < 3; k++) at[k] += h.t * (to[k] - at[k]);
        f[0] = sinf(turn), f[1] = 0, f[2] = cosf(turn), drive_place(at, f), memset(&o, 0, sizeof o), drive_look(&o), resets = o.resets;
        for (k = 0; k < 3; k++) v[k] = f[k] * any() * 15, to[k] = k == 1 ? top[1] - low + 6 : 0;
        v[1] = -2, d->push(to, v, none, at, none), n++;
        for (i = 0; i < 60 * 14; i++) {
            in.pedal = i < 120 ? 0.f : i < 380 ? 1.f : i < 420 ? 0.f : i < 640 ? -1.f : i < 680 ? 0.f : 1.f, in.steer = i < 640 ? 0.f : .6f;
            drive_step(&in, &o), high = fmaxf(high, o.pos[1]), bad |= o.pace > 70;
            if (i == 119) memcpy(start, o.pos, 12);
            if (i >= 120) far = fmaxf(far, sqrtf((o.pos[0] - start[0]) * (o.pos[0] - start[0]) + (o.pos[2] - start[2]) * (o.pos[2] - start[2])));
            if (o.resets != resets) break;
        }
        bad |= high > top[1] + 60;
        if (o.resets != resets) back++; else if (far < 30) hang++;
        wild += bad;
        if (loud && (bad || (far < 30 && o.resets == resets))) printf("   %s at %.0f %.0f %.0f turn %.2f: %.1f m, ends %.1f over the rail's top, up %.2f, wheels %x scraping %d on %s\n", bad ? "wild" : "hangs", at[0], at[1], at[2], turn, far / 10, o.pos[1] - top[1], o.axis[1][1], o.touching, o.scraping, o.object >= 0 ? s.kind[s.obj[o.object].kind] : o.mat >= 0 ? s.tex[s.mat[o.mat].tex[0]] : "-");
    }
    printf("%-10s %-10s %4d drops: hangs %3d, put back %3d, wild %d\n", argv[3], argv[5], n, hang, back, wild);
    return 0;
}
