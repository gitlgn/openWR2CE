/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - do the cars of World Racing 2 reach what the game's list says? Full throttle on flat asphalt, without a picture.
 *   wr2speed <World Racing 2> <slider 0 .. 1> <traction control 0, 1> <car> [car ..]
 * One line for each car. With the slider at 0 most match the list; the original program reaches the same as this. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/wr2drive/physics.h"
void car_free(car *c) { (void)c; }                       /* of nice2.c, not needed here */
static int flat(void *who, int wheel, const float a[3], const float b[3], wr2_touch *t)
{
    float k; int i; (void)who, (void)wheel;
    if (!(a[1] > 0 && b[1] <= 0)) return 0;
    for (k = a[1] / (a[1] - b[1]), i = 0; i < 3; i++) t->point[i] = a[i] + (b[i] - a[i]) * k, t->normal[i] = i == 1;
    t->grip = 1, t->roll = 0;
    return 1;
}
int main(int argc, char **argv)
{
    static const float r[3] = {1, 0, 0}, u[3] = {0, 1, 0}, f[3] = {0, 0, 1}; int i, k, bad = 0;
    if (argc < 5) return printf("see the head of wr2speed.c\n"), 2;
    for (i = 4; i < argc; i++) {
        wr2_car_data d; wr2_phys c; char why[300]; float to100 = 0, top = 0, v = 0, spun = 0, start[3] = {0}; int w;
        if (!wr2_car_facts(argv[1], argv[i], &d, why, sizeof why)) { printf("%s: %s\n", argv[i], why), bad++; continue; }
        wr2_phys_setup(&c, &d, (float)atof(argv[2])), c.traction = atoi(argv[3]);
        start[1] = (d.radius[0] + d.radius[1]) / 2 - d.wheel_y, wr2_phys_stand(&c, start, r, u, f);
        for (k = 0; k < 60; k++) wr2_phys_driver(&c, 0, 0, 0, 0), wr2_phys_step(&c, 1 / 60.f, flat, NULL, NULL);      /* onto its springs */
        for (k = 0; k < 60 * 180; k++) {
            wr2_phys_driver(&c, 0, 1, 0, 0), wr2_phys_step(&c, 1 / 60.f, flat, NULL, NULL), v = 3.6f * c.vel[2];
            if (!to100 && v >= 100) to100 = (k + 1) / 60.f;
            if (!to100) spun += (c.slips[0] | c.slips[1] | c.slips[2] | c.slips[3]) != 0;
            if (v > top) top = v;
            for (w = 0; w < 4; w++) c.last[w][0] -= c.pos[0], c.last[w][2] -= c.pos[2];
            c.pos[0] = c.pos[2] = 0;                     /* the road has no end */
        }
        printf("%-12s top %3.0f list %3.0f | 0-100 %5.2f list %5.2f | drive %d %4.0f kg | wheels spun %.1f s | gear %d of %d at %5.0f of %5.0f rpm\n", argv[i], top, d.top_speed, to100, d.to_100, d.drive, d.mass, spun / 60, c.gear, d.gears, c.revs, c.top_revs);
    }
    return bad != 0;
}
