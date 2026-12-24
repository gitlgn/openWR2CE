/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drives a car into one of every kind of thing that gives way, without a picture.
 *   loosetest <World Racing 2> <N.I.C.E. 2> <scenery> <car, @car> <m/s> [-v]
 * One line for each kind: weight, speed of the car before, what it lost against the same drive without the thing, how far it tipped, how far the thing went, when all was still, what looks wrong. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/drive.h"
int main(int argc, char **argv)
{
    static wr2_scenery s; char why[300] = ""; ground *g; const drive_physics *d; int kind, i, k, j, loud, bad = 0, done = 0, missed = 0; float want;
    if (argc < 6) return printf("see the head of loosetest.c\n"), 2;
    loud = argc > 6, want = (float)atof(argv[5]), d = argv[4][0] == '@' ? &drive_wr2 : &drive_nice2;
    if (!wr2_load_scenery(argv[1], argv[3], 1, &s, why, sizeof why) || !(g = ground_make(&s)) || !drive_start(g, argv[4][0] == '@' ? argv[1] : argv[2], argv[4], why, sizeof why)) return printf("%s\n", why), 1;
    for (kind = 0; kind < s.nkinds; kind++) if (loose_kind(&s, kind)) for (k = 0, i = 0; i < s.nobjs && !k; i++) if (s.obj[i].kind == kind) for (j = 0; j < 8 && !k; j++) {
        const float turn = j * .7853982f; float a[3], b[3], f[3] = {sinf(turn), 0, cosf(turn)}, at[3], was[3], dv[3], none[3] = {0}, now = 0, away = 0, high = 0, alone[60][2], lost = 0, tips = 0; int first = -1; ground_hit h; int steps, still = -1; drive_input in = {0}; drive_pose p; loose *l; loose_count c; wr2_object *o = &s.obj[i], keep;
        for (int q = 0; q < 3; q++) at[q] = o->pos[q] - f[q] * 70, a[q] = o->pos[q] - f[q] * 70, b[q] = o->pos[q] + f[q] * 5, was[q] = o->pos[q];
        a[1] += 6, b[1] += 6;
        if (ground_ray(g, a, b, &h)) continue;           /* something stands between */
        drive_loose(NULL), drive_place(at, f), memset(&p, 0, sizeof p);
        for (steps = 0; steps < 20; steps++) drive_step(&in, &p);
        if (fabsf(p.pos[1] - o->pos[1]) > 4 || p.touching != 15 || p.axis[1][1] < .97f) continue;
        k = 1;
        for (int q = 0; q < 3; q++) dv[q] = p.axis[2][q] * want;
        for (d->push(none, dv, none, p.pos, none), steps = 0; steps < 60; steps++) drive_step(&in, &p), alone[steps][0] = p.speed, alone[steps][1] = p.axis[1][1];     /* the same without the thing */
        for (drive_place(at, f), steps = 0; steps < 20; steps++) drive_step(&in, &p);
        l = loose_make(&s), drive_loose(l);
        d->push(none, dv, none, p.pos, none), memcpy(&keep, o, sizeof keep);
        for (steps = 0; steps < 60 * 15; steps++) {
            drive_step(&in, &p), loose_look(l, g, &c), high = fmaxf(high, c.fastest);
            if (c.moved && first < 0) first = steps;
            if (first >= 0 && steps < 60 && steps == first + 6) lost = alone[steps][0] - p.speed;
            if (steps < 60) tips = fmaxf(tips, alone[steps][1] - p.axis[1][1]);
            if (!c.moved) now = p.speed;
            loose_show(l, 1), away = sqrtf((o->pos[0] - was[0]) * (o->pos[0] - was[0]) + (o->pos[1] - was[1]) * (o->pos[1] - was[1]) + (o->pos[2] - was[2]) * (o->pos[2] - was[2]));
            if (loud && steps % 20 == 0) printf("   %.1f s car %.1f m/s up %.2f, thing %.1f %.1f %.1f up %.2f fastest %.1f awake %d\n", steps / 60.f, p.speed, p.axis[1][1], o->pos[0] - was[0], o->pos[1] - was[1], o->pos[2] - was[2], o->m[4], c.fastest, c.awake);
            if (c.awake && c.fastest > .4f) still = -1; else if (still < 0 && c.moved) still = steps;
        }
        if (!c.moved) { missed++; if (loud) printf("%-24s not met\n", s.kind[kind]); }
        else {
            int odd = high > want * 1.9f + 6 || c.lowest < -.5f || c.lowest > 90 || still < 0 || tips > .3f || (c.moved == 1 && lost > 2 + want * 1.5f * s.prop[kind][2] / (s.prop[kind][2] + 1200.f));
            done++, bad += odd, printf("%-10s %-24s %5d kg: car %4.1f, lost %4.1f m/s, tips %.2f, fastest %4.1f, thing went %5.1f m, %d moved, still after %4.1f s, lowest %.1f%s\n", argv[3], s.kind[kind], s.prop[kind][2], now, lost, tips, high, away / 10, c.moved, still / 60.f, c.lowest, odd ? "  ODD" : "");
        }
        drive_loose(NULL), loose_free(l), memcpy(o, &keep, sizeof keep);
    }
    printf("%s %s %.0f m/s: %d kinds met, %d missed, %d odd\n", argv[3], argv[4], want, done, missed, bad);
    return 0;
}
