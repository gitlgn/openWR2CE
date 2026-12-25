/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of src/arms.c: gcc -Isrc tools/arms.c src/arms.c src/ground.c src/wr2.c -lm
 * Each weapon against a car that stands ahead (or drives over what lies there), then ten minutes of a wild crowd, twice: finite, and the same both times. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "arms.h"
#define DT (1.f / DRIVE_RATE)
static arms_body b[ARMS_BODIES]; static int failed;
static void put(int i, float x, float z, float speed)
{
    memset(&b[i], 0, sizeof b[i]), b[i].there = 1, b[i].pos[0] = x, b[i].pos[2] = z, b[i].axis[0][0] = b[i].axis[1][1] = b[i].axis[2][2] = 1, b[i].vel[2] = speed;
    b[i].hi[0] = 9, b[i].hi[1] = 13, b[i].hi[2] = 22, b[i].lo[0] = -9, b[i].lo[2] = -22, b[i].mass = 1300, b[i].tank = 1;
}
static float wild(unsigned *d) { *d ^= *d << 13, *d ^= *d >> 17, *d ^= *d << 5; return (*d >> 8) / 8388608.f - 1; }
static double crowd(int *hits)
{
    unsigned dice = 12345; double sum = 0; int t, i, k, n; const arms_hit *h; const arms_news *q; static arms_shot s[ARMS_SHOTS]; arms_view v;
    arms_stop(), arms_start(NULL, 8, 5, 1, 1), memset(b, 0, sizeof b), *hits = 0;
    for (i = 0; i < 18; i++) put(i, 40.f * (i % 3), 90.f * i, 25 + i % 5);
    for (i = 1; i < 8; i++) arms_self(i, 1);
    for (t = 0; t < 600 * DRIVE_RATE; t++) {
        for (i = 0; i < 18; i++) { b[i].vel[0] = b[i].vel[0] * .98f + .3f * wild(&dice), b[i].vel[2] = 25 + i % 5 + 8 * sinf(t * .002f + i); for (k = 0; k < 3; k++) b[i].pos[k] += b[i].vel[k] * 10 * DT; if (fabsf(b[i].pos[0]) > 150) b[i].vel[0] = b[i].pos[0] > 0 ? -2.f : 2.f; b[i].along = b[i].pos[2] * .1f, b[i].hurt = (float)(t % 6000) / 60; }
        arms_fire(0, wild(&dice) > .5f, wild(&dice) > .97f), arms_step(b, 18, t * DT, 3000, DT);
        for (n = arms_hits(&h), i = 0; i < n; i++) { if (h[i].body < 0 || h[i].body >= 18) failed++, printf("body %d\n", h[i].body); for (++*hits, k = 0; k < 3; k++) sum += h[i].dv[k] + h[i].at[k] * 1e-3; sum += h[i].hurt + h[i].spin + h[i].keeps; }
        arms_told(&q);
        if (t % 60 == 0) for (arms_look(0, &v), n = arms_shots(s, ARMS_SHOTS), i = 0; i < n; i++) for (k = 0; k < 3; k++) sum += s[i].pos[k] * 1e-4 + s[i].axis[2][k];
    }
    return sum;
}
int main(void)
{
    int a, t, n, i, h1, h2; const arms_hit *h; const arms_news *q; double x, y;
    for (a = 0; a < ARMS; a++) {
        const int behind = a == ARM_COUNTER; int hits = 0, spelled = 0, self = 0; float hurt = 0, push = 0, small = 1;
        arms_stop(), arms_start(NULL, 2, 0, 0, 0), memset(b, 0, sizeof b), arms_give(0, a);
        for (t = 0; t < 8 * DRIVE_RATE; t++) {
            put(0, 0, 0, 20), put(1, 0, behind ? -300 : 300, 20), arms_fire(0, t < 30, 0), arms_step(b, 2, 20 + t * DT, 3000, DT);
            for (n = arms_hits(&h), i = 0; i < n; i++) { if (h[i].body == 1) hits++, hurt += h[i].hurt, push += sqrtf(h[i].dv[0] * h[i].dv[0] + h[i].dv[1] * h[i].dv[1] + h[i].dv[2] * h[i].dv[2]); else self++; }
            arms_told(&q), spelled += arms_spell(1) != NULL, self += arms_spell(0) != NULL; if (arms_size(1) < small) small = arms_size(1);
        }
        printf("%2d %-16s other: %3d hits, %5.1f %% hurt, %5.1f m/s, spell %4.1f s, size %.2f; self %4.1f s\n", a, arms_name(a), hits, hurt, push, spelled * DT, small, self * DT);
        if ((a == ARM_GATLING || a == ARM_MISSILE || a == ARM_GRENADE || a == ARM_NAILGUN || a == ARM_BUNGEE) && !hits) failed++, puts("   should have hit");
        if ((a == ARM_EMP || a == ARM_STEERING || a == ARM_BRAKES || a == ARM_MOTOR) && !spelled) failed++, puts("   should have worked");
        if (a == ARM_SHRINK && small > .9f) failed++, puts("   should have shrunk");
    }
    x = crowd(&h1), y = crowd(&h2);
    printf("a crowd for ten minutes: %d hits, sum %.6f and %.6f\n", h1, x, y);
    if (x != y || h1 != h2 || !isfinite(x) || !h1) failed++, puts("   not the same twice, or not finite");
    printf("%d failed\n", failed);
    return failed != 0;
}
