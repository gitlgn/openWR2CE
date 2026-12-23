/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drives by itself, without a picture: does the physics hold on every track and with every car?
 *   drivetest <World Racing 2> <N.I.C.E. 2> <scenery> <seconds> <track, 0 = all> <car, @car = of World Racing 2> [car ..] [-v]
 * FAST=1 in the environment: things to knock over are not there. EASE=0..1 in the environment: World Racing 2's slider. One line for each drive: how far along the track, speeds, how often put back, and what does not look right. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/drive.h"

int main(int argc, char **argv)
{
    static wr2_scenery s; char why[300] = ""; ground *g; loose *l = NULL; loose_count q = {0}; int seconds, only, t, c, loud = 0, i, k, bad = 0; clock_t c0 = clock();
    if (argc < 7) return printf("see the head of drivetest.c\n"), 2;
    if (!strcmp(argv[argc - 1], "-v")) loud = 1, argc--;
    seconds = atoi(argv[4]), only = atoi(argv[5]);
    if (!wr2_load_scenery(argv[1], argv[3], 1, &s, why, sizeof why) ) return printf("%s\n", why), 1;
    printf("%s loaded %.0f ms", argv[3], (clock() - c0) * 1e3 / CLOCKS_PER_SEC), c0 = clock();
    if (!(g = ground_make(&s))) return printf("no ground\n"), 1;
    printf(", ground %.0f ms\n", (clock() - c0) * 1e3 / CLOCKS_PER_SEC);
    if (!getenv("FAST") && !(l = loose_make(&s))) return printf("no memory\n"), 1;
    drive_loose(l);
    if (getenv("EASE")) drive_ease((float)atof(getenv("EASE")));
    for (c = 6; c < argc; c++) for (t = only ? only : 1; t <= (only ? only : 32); t++) {
        int n, steps, back = 0, air = 0, scrape = 0, deep = 0, on[GROUND_KINDS + 1] = {0}, stand = 0, was, passed = 0; float far = 0, fast = 0, sum = 0; drive_pose p, o; drive_input in = {0}; drive_pilot d; float f[3]; double ms;
        wr2_node *node = wr2_load_track(&s, 1, t, &n);
        if (!node) continue;
        if (!drive_start(g, argv[c][0] == '@' ? argv[1] : argv[2], argv[c], why, sizeof why)) { printf("%-10s %s\n", argv[c], why), free(node), bad++; break; }
        for (k = 0; k < 3; k++) f[k] = node[2 % n].pos[k] - node[0].pos[k];
        drive_place(node[0].pos, f), drive_look(&p), drive_pilot_start(&d, node, n, &p), was = d.at, back = p.resets, c0 = clock();
        for (steps = 0; steps < seconds * DRIVE_RATE; steps++) {
            float a[3], b[3], x = 0; ground_hit h; int before = p.resets;
            o = p, drive_pilot_think(&d, &p, &in), drive_step(&in, &p);
            if (p.resets != before) { if (loud) printf("   put back at %.1f s, was at %.0f %.0f %.0f, %.0f m/s\n", steps / (float)DRIVE_RATE, o.pos[0], o.pos[1], o.pos[2], o.speed); k = p.resets, drive_pilot_start(&d, node, n, &p), was = d.at; }
            if (loud && d.backs == 2 * DRIVE_RATE - 1) printf("   stuck at %.1f s, node %d, %.0f %.0f %.0f, wheels %x%s: %s\n", steps / (float)DRIVE_RATE, d.at, p.pos[0], p.pos[1], p.pos[2], p.touching, p.scraping ? " scraping" : "", p.object >= 0 ? s.kind[s.obj[p.object].kind] : p.mat >= 0 && s.mat[p.mat].tex[0] < s.ntex ? s.tex[s.mat[p.mat].tex[0]] : "?");
            for (; was != d.at; was = (was + 1) % n) passed++;
            if (p.scraping && !o.scraping && loud && p.speed > 5) printf("   touched at %.1f s, node %d, %.0f %.0f %.0f, %.0f m/s, now %.0f, wheels %x: %s\n", steps / (float)DRIVE_RATE, d.at, p.pos[0], p.pos[1], p.pos[2], o.speed, p.speed, p.touching, p.object >= 0 ? s.kind[s.obj[p.object].kind] : p.mat >= 0 && s.mat[p.mat].tex[0] < s.ntex ? s.tex[s.mat[p.mat].tex[0]] : "?");
            for (k = 0; k < 3; k++) x += (p.pos[k] - o.pos[k]) * (p.pos[k] - o.pos[k]), a[k] = p.pos[k] + 12 * p.axis[1][k], b[k] = p.pos[k] - 60 * p.axis[1][k];
            if (p.resets == before) far += sqrtf(x);
            deep += ground_ray(g, a, b, &h) && h.t * 72 < 9;
            air += !p.touching, scrape += p.scraping, fast = fmaxf(fast, p.speed), sum += p.speed, stand += fabsf(p.speed) < 1;
            for (i = 0; i < 4; i++) on[p.kind[i] < 0 ? GROUND_KINDS : p.kind[i]]++;
            if (loud && steps % (5 * DRIVE_RATE) == 0) printf("   %3d s node %4d/%d at %.0f %.0f %.0f %5.1f m/s gear %d rpm %4.0f steer %.2f pedal %.1f wheels %x kinds %d %d %d %d%s\n", steps / DRIVE_RATE, d.at, n, p.pos[0], p.pos[1], p.pos[2], p.speed, p.gear, p.rpm, in.steer, in.pedal, p.touching, p.kind[0], p.kind[1], p.kind[2], p.kind[3], p.scraping ? " scraping" : "");
        }
        if (l) loose_look(l, g, &q);
        ms = (clock() - c0) * 1e3 / CLOCKS_PER_SEC;
        printf("%-10s track %2d: %4d of %4d points, %5.0f m, mean %3.0f max %3.0f km/h, stuck %d, put back %d, stands %3.0f s, air %4.1f s, scrapes %4.1f s, too deep %d, road %2.0f %% dirt %.0f sand %.0f grass %.0f thing %.0f, %.0f us a step, moved %d of %d, %d still, lowest %.1f\n", argv[c], t, passed, n, far / 10, sum / steps * 3.6, fast * 3.6, d.hits, p.resets - back, stand / 60., air / 60., scrape / 60., deep,
               on[0] * 25. / steps, on[1] * 25. / steps, on[2] * 25. / steps, on[3] * 25. / steps, on[4] * 25. / steps, ms * 1000 / steps, q.moved, q.n, q.awake, q.lowest);
        fflush(stdout), free(node);
    }
    loose_free(l), ground_free(g);
    return bad != 0;
}
