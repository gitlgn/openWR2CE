/* SPDX-License-Identifier: GPL-3.0-or-later
 * Reads all cars of World Racing 2 in every paint and prints a line for each.
 * gcc -O2 -Isrc tools/wr2cars.c src/wr2car.c src/wr2.c -lm;  wr2cars <game> <car..> */
#include "wr2car.h"
#include <stdio.h>
#include <stdlib.h>
void car_free(car *c) { int i; for (i = 0; i < c->npictures; i++) wr2_free_picture(&c->picture[i]); for (i = 0; i < c->nmeshes; i++) free(c->mesh[i].vert), free(c->mesh[i].part); c->npictures = c->nmeshes = 0; }
int main(int n, char **v)
{
    int i, k, bad = 0;
    for (i = 2; i < n; i++) {
        car c; wr2_car_data d; char why[300]; int none = 0, paints;
        if (!wr2_car_facts(v[1], v[i], &d, why, sizeof why) || !wr2_load_car(v[1], v[i], 0, &c, why, sizeof why)) { printf("%s: %s\n", v[i], why), bad++; continue; }
        paints = c.npaints;
        for (k = 0; k < c.mesh[0].nparts; k++) none += c.mesh[0].part[k].picture < 0;
        printf("%-18s %-34s %5.0f kg %d gears of %.2f, drive %d, %3.0f km/h, %4.1f s, %6d corners, %d parts (%d plain), %d pictures, %d paints\n", v[i], c.title, d.mass, d.gears, d.gear[0], d.drive, d.top_speed, d.to_100, c.mesh[0].nverts, c.mesh[0].nparts, none, c.npictures, paints);
        for (car_free(&c), k = 1; k < paints; k++) if (wr2_load_car(v[1], v[i], k, &c, why, sizeof why)) car_free(&c); else printf("   paint %d: %s\n", k, why), bad++;
    }
    printf("%d cars, %d faults\n", n - 2, bad);
    return bad != 0;
}
