/* SPDX-License-Identifier: GPL-3.0-or-later
 * Reads all cars of src/guests.c, drives each to 100 km/h, and prints a line for each; likewise the second cars with the same body (wr2_car_twins).
 * gcc -O2 -Isrc tools/guests.c src/guests.c src/wr2car.c src/wr2streets.c src/plate.c src/wr2.c src/nice2.c src/finer.c src/drive.c ... -lm (all of driving);  guests <World Racing 2> [N.I.C.E. 2] */
#include "guests.h"
#include "nice2.h"
#include "wr2car.h"
#include "drive.h"
#include <stdio.h>
#include <stdlib.h>
int main(int n, char **v)
{
    int i, k, bad = 0; char why[300], twin[16][32], title[64]; const char *nice2 = n > 2 ? v[2] : "";
    if (n < 2) return 1;
    guests_use(v[1]);
    for (i = 0, n = guests(nice2); i < n; i++) {
        car c; float lo[3], hi[3], s; char *t, engine[80], horn[80]; int corners = 0, none = 0;
        if (!nice2_name(nice2, guest(i), title, sizeof title) || !nice2_load_car(nice2, guest(i), 0, &c, why, sizeof why)) { printf("%s: %s\n", guest(i), why), bad++; continue; }
        if (!(t = nice2_drive_text(nice2, guest(i), lo, hi))) { printf("%s: no text\n", guest(i)), bad++; continue; }
        for (k = 0; k < c.nmeshes; k++) corners += c.mesh[k].nverts;
        for (k = 0; k < c.mesh[0].nparts; k++) none += c.mesh[0].part[k].picture < 0;
        s = drive_nice2_to_100(nice2, guest(i)), bad += !(s > 1) || !guest_sound(guest(i), engine, horn) || lo[0] > -4 || hi[0] < 4;
        printf("%-14s %-22s %s %4.1f s, %5d corners, %d parts (%d plain), %d pictures, %d lamps, %.0f x %.0f x %.0f dm, %s\n", guest(i), title, guest_lost(guest(i)) ? "lost  " : "street", s, corners, c.mesh[0].nparts, none, c.npictures, c.nspots, hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], engine);
        free(t), car_free(&c);
    }
    for (i = 0, k = wr2_car_twins(v[1], twin, 16); i < k; i++) {
        wr2_car_data a, b; car c; char folder[32];
        if (!wr2_car_facts(v[1], wr2_car_folder(twin[i], folder), &a, why, sizeof why) || !wr2_car_facts(v[1], twin[i], &b, why, sizeof why) || !wr2_load_car(v[1], twin[i], 0, &c, why, sizeof why)) { printf("%s: %s\n", twin[i], why), bad++; continue; }
        printf("%-14s %-30s %3.0f km/h, %4.1f s, %4.0f kg; %-30s %3.0f km/h, %4.1f s, %4.0f kg\n", twin[i], b.title, b.top_speed, b.to_100, b.mass, a.title, a.top_speed, a.to_100, a.mass), car_free(&c);
    }
    printf("%d + %d cars, %d faults\n", n, k, bad);
    return bad != 0;
}
