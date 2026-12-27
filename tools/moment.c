/* SPDX-License-Identifier: GPL-3.0-or-later
 * Checks src/moment.c: gcc -Isrc tools/moment.c src/moment.c -lm && ./a.out */
#include <stdio.h>
#include <string.h>
#include "moment.h"
static int bad;
#define IS(what, x) ((x) ? (void)0 : (void)(bad++, printf("WRONG: %s\n", what)))
static moment m; static float much = 1; static const float dt = 1.f / DRIVE_RATE;
static int run(float s, int great, float hit, int touching, float spin)        /* great and hit in the first step only; what it shows, and when */
{
    int i, k, got = 0;
    for (i = 0; i < s * DRIVE_RATE; i++) { moment_in q = {i ? 0 : great, i ? 0 : much, touching, i ? 0 : hit, spin}; if ((k = moment_step(&m, &q, dt))) got = k * 1000 + i; }
    return got;
}
int main(void)
{
    static drive_pose p[MOMENT_CARS]; const drive_pose *at[MOMENT_CARS]; int i, k;
    moment_clear(&m), k = run(3, MOMENT_JUMP, 0, 15, 0), IS("a jump a second later", k / 1000 == MOMENT_JUMP && k % 1000 >= 58 && k % 1000 <= 61);
    IS("not another one at once", !run(2, MOMENT_DRIFT, 0, 15, 0));
    IS("but after a rest", run(29, 0, 0, 15, 0) == 0 && run(3, MOMENT_TWO, 0, 15, 0) / 1000 == MOMENT_TWO);
    IS("none that is no better", run(31, 0, 0, 15, 0) == 0 && !run(3, MOMENT_JUMP, 0, 15, 0)), much = 2, IS("a better one", run(3, MOMENT_JUMP, 0, 15, 0) / 1000 == MOMENT_JUMP);
    moment_clear(&m), IS("spinning after a blow is not enough", !run(6, 0, 250, 7, 2));
    moment_clear(&m), IS("a blow alone is no crash to see", !run(6, 0, 900, 15, 0));
    moment_clear(&m), IS("rolling over is", run(6, 0, 250, 0, 2) / 1000 == MOMENT_CRASH);
    moment_clear(&m), IS("a soft blow begins nothing", !run(6, 0, 150, 0, 2));
    IS("drifts", !moment_drift(39, 39, 1) && moment_drift(40, 80, 2) && !moment_drift(40, 150, 3) && !moment_drift(50, 0, 0));
    moment_clear(&m), IS("nothing kept", !moment_kept());
    for (i = 0; i < MOMENT_CARS; i++) at[i] = &p[i];
    for (k = 0; k < 1000; k++) { for (i = 0; i < MOMENT_CARS; i++) p[i].pos[0] = (float)k, p[i].resets = 1; moment_keep(at, 5); }
    IS("the last seconds", moment_kept() == MOMENT_KEPT * DRIVE_RATE && moment_pose(moment_kept() - 1, 0)->pos[0] == 999 && moment_pose(0, 4)->pos[0] == 1000 - moment_kept() && moment_pose(0, 5)->resets == 0);
    if (bad) printf("%d wrong\n", bad); else printf("all fine\n");
    return bad;
}
