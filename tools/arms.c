/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of src/arms.c: gcc -Isrc tools/arms.c src/arms.c src/ground.c src/loose.c src/world.c src/n2track.c src/wr2.c src/armlook.c src/nice2.c src/finer.c src/plate.c src/nice1/nice1.c src/alps4.c src/nice1/n1track.c src/nice1/n1car.c -lm
 * With two arguments, the folders of N.I.C.E. 2 and N.I.C.E. 1 ("" = not there): every weapon's model of them is read (armlook.c).
 * Then N.I.C.E. 1's two (arms_n1) and weapons loaded one by one (arms_load). Each weapon against a car that stands ahead (or drives over what lies there), then ten minutes of a wild crowd, twice: finite, and the same both times. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "armlook.h"
#include <stdlib.h>
#define DT (1.f / DRIVE_RATE)
static arms_body b[ARMS_BODIES]; static int failed, g_n1;
static void put(int i, float x, float z, float speed)
{
    memset(&b[i], 0, sizeof b[i]), b[i].there = 1, b[i].pos[0] = x, b[i].pos[2] = z, b[i].axis[0][0] = b[i].axis[1][1] = b[i].axis[2][2] = 1, b[i].vel[2] = speed;
    b[i].hi[0] = 9, b[i].hi[1] = 13, b[i].hi[2] = 22, b[i].lo[0] = -9, b[i].lo[2] = -22, b[i].mass = 1300, b[i].tank = 1;
}
static float wild(unsigned *d) { *d ^= *d << 13, *d ^= *d >> 17, *d ^= *d << 5; return (*d >> 8) / 8388608.f - 1; }
static double crowd(int *hits)
{
    unsigned dice = 12345; double sum = 0; int t, i, k, n; const arms_hit *h; const arms_news *q; static arms_shot s[ARMS_SHOTS]; arms_view v;
    arms_stop(), arms_start(NULL, 8, 5, 1, 1), memset(b, 0, sizeof b), *hits = 0; if (g_n1) arms_n1(1, 99);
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
#define CHECK(c, ...) do { const int ok = (c); printf(__VA_ARGS__); puts(ok ? "" : "   WRONG"); if (!ok) failed++; } while (0)
static void fresh(int n1, int cars) { arms_stop(), arms_start(NULL, cars, 0, 0, 0); if (n1) arms_n1(1, 7); memset(b, 0, sizeof b); }
static void nice1(void)
{
    int t, i, n, hits, slid = 0, last = 0, taken; const arms_hit *h; arms_view v; arms_body a[2]; static arms_shot s[ARMS_SHOTS];
    fresh(1, 2), arms_give(0, ARM_BALLS), arms_look(0, &v);
    CHECK(v.arm == ARM_BALLS && v.count == 5 && v.deflector >= 5 && v.deflector <= 10, "bearings: %d loads, deflector %d", v.count, v.deflector);
    for (t = 0; t < 25 * DRIVE_RATE; t++) { put(0, 0, 0, 20), put(1, 30, t < DRIVE_RATE ? -500 : -70, 20), arms_fire(0, t == 0, 0), arms_step(b, 2, 20 + t * DT, 3000, DT); if (arms_spell(1) && arms_spell(1)->grip < .3f) slid++, last = t; }
    arms_look(0, &v);
    CHECK(v.count == 4 && slid * DT > 18.5f && last * DT < 21.5f, "a load: a car 30 dm aside on it slides until %.1f s, grip .25", last * DT);
    fresh(1, 2), arms_give(0, ARM_BALLS);
    for (slid = 0, t = 0; t < DRIVE_RATE; t++) put(0, 0, 0, 20), put(1, 90, -70, 20), arms_fire(0, t == 0, 0), arms_step(b, 2, 20 + t * DT, 3000, DT), slid += arms_spell(1) != NULL;
    CHECK(!slid, "90 dm aside of it: nothing");
    fresh(1, 2), arms_give(0, ARM_COUNTER), put(0, 0, 0, 20), arms_fire(0, 0, 1), arms_step(b, 2, 20, 3000, DT), arms_look(0, &v), i = v.arm, put(0, 0, 0, 20), arms_fire(0, 0, 1), arms_step(b, 2, 20, 3000, DT), arms_look(0, &v);
    CHECK(i == ARM_BALLS && v.arm == ARM_GATLING, "chosen after the last weapon, then the first again; the deflector never");
    fresh(0, 2), arms_give(0, ARM_BALLS), arms_look(0, &v);
    CHECK(v.arm != ARM_BALLS && !v.deflector, "without the switch there is neither");
    fresh(1, 2), arms_self(1, 1);
    for (n = 0, t = 0; t < 15 * DRIVE_RATE; t++) { put(0, 0, -100, 20), put(1, 0, 0, 20), b[0].along = -10, b[1].along = 0, arms_step(b, 2, 20 + t * DT, 0, DT); if (arms_shots(s, ARMS_SHOTS) > 0) for (i = arms_shots(s, ARMS_SHOTS); i--; ) n |= s[i].kind == ARM_BALLS; }
    CHECK(n, "a computer driver drops them on one close behind");
    /* a blow from the side at 108 km/h */
    for (i = 0; i < 4; i++) {                            /* 0 alone, 1 head on, 2 another car near, 3 without the switch */
        fresh(i != 3, 2), put(0, 0, 0, 30), put(1, 0, i == 2 ? 50 : 900, 30), arms_step(b, 2, 20, 3000, DT);
        put(0, 0, 5, i == 1 ? 8 : 26), put(1, 0, i == 2 ? 55 : 905, 30); if (i != 1) b[0].vel[0] = -6;
        memcpy(a, b, sizeof a), arms_step(b, 2, 20 + DT, 3000, DT);
        for (hits = 0, n = arms_hits(&h); n--; ) if (h[n].what == ARM_DEFLECTOR) { const float x = a[0].vel[0] + h[n].dv[0], z = a[0].vel[2] + h[n].dv[2]; hits++; if (!i) CHECK(fabsf(sqrtf(x * x + z * z) - 27.6f) < .1f && h[n].hurt == 0, "turned along the barrier: %.1f %.1f m/s", x, z); }
        CHECK(hits == !i, "%s: %d deflections", i == 0 ? "a blow from the side" : i == 1 ? "head on" : i == 2 ? "a car near" : "no switch", hits);
    }
    fresh(1, 1), arms_look(0, &v), taken = v.deflector;
    for (hits = 0, t = 0; t < 40 * DRIVE_RATE; t++) { const int now = t % (2 * DRIVE_RATE) == 10; put(0, 0, 0, now ? 26 : 30); if (now) b[0].vel[0] = -6; arms_step(b, 1, 20 + t * DT, 3000, DT); for (n = arms_hits(&h); n--; ) hits += h[n].what == ARM_DEFLECTOR; }
    arms_look(0, &v);
    CHECK(hits == taken && !v.deflector, "it takes %d hits, then no more (%d turned)", taken, hits);
}
static void loaded(void)
{
    int k, t, i, n, fired[ARMS_ALL] = {0}, other = 0, same = 1; int give[ARMS_ALL], left[ARMS_ALL]; const arms_news *q; const arms_hit *h; arms_view v;
    fresh(1, 2), arms_left(0, left);
    CHECK(left[ARM_GATLING] == 200 && left[ARM_MINE] == 10 && left[ARM_NIGHT] == 0, "never loaded: the full load");
    for (k = 0; k < ARMS_ALL; k++) give[k] = -1;
    arms_load(0, give), arms_load(1, give), arms_self(1, 1);
    for (t = 0; t < 60 * DRIVE_RATE; t++) { put(0, 0, 0, 30), put(1, 0, 200, 30), arms_fire(0, t & 16, !(t & 63)), arms_step(b, 2, 20 + t * DT, 3000, DT); other += arms_hits(&h); for (n = arms_told(&q); n--; ) other += q[n].what == ARMS_FIRE; }
    arms_look(0, &v), arms_left(0, left);
    for (k = 0; k < ARMS_ALL; k++) same &= left[k] == -1;
    CHECK(!other && same && !v.count && !v.full && !v.deflector, "nothing loaded: fire, turn and computer do nothing");
    give[ARM_GRENADE] = 2, give[ARM_OIL] = 0, give[ARM_MISSILE] = 7;
    fresh(0, 8), arms_load(0, give), arms_load(3, give);
    arms_left(0, left), arms_look(0, &v);
    CHECK(!memcmp(left, give, sizeof give) && v.arm == ARM_MISSILE && v.count == 7, "left = loaded; the first that is there is in the hands");
    for (i = 1; i < 8; i++) if (i != 3) arms_load(i, give);
    for (i = 1; i < 8; i++) arms_self(i, 1);
    for (t = 0; t < 300 * DRIVE_RATE; t++) { for (i = 0; i < 8; i++) put(i, (i % 3) * 20.f, i * 150.f, 25), b[i].along = i * 15.f; arms_fire(0, !(t & 63), !(t & 1023)), arms_step(b, 8, 20 + t * DT, 3000, DT); for (n = arms_told(&q); n--; ) if (q[n].what == ARMS_FIRE) fired[q[n].kind]++; }
    for (other = 0, k = 0; k < ARMS_ALL; k++) if (k != ARM_GRENADE && k != ARM_MISSILE) other += fired[k];
    arms_left(0, left);
    CHECK(!other && fired[ARM_GRENADE] && fired[ARM_GRENADE] <= 16 && fired[ARM_MISSILE] && fired[ARM_MISSILE] <= 56 && left[ARM_GRENADE] >= 0 && left[ARM_GRENADE] < 2, "eight with grenades and missiles only use those: %d grenades, %d missiles", fired[ARM_GRENADE], fired[ARM_MISSILE]);
    for (k = 0; k < ARMS_ALL; k++) give[k] = -1;
    give[ARM_BALLS] = 3, give[ARM_DEFLECTOR] = 2;
    fresh(0, 2), arms_load(0, give), arms_left(0, left), arms_look(0, &v);
    CHECK(!memcmp(left, give, sizeof give) && v.arm == ARM_BALLS && v.count == 3 && v.deflector == 2, "bearings and deflector loaded without arms_n1: there");
    for (other = 0, t = 0; t < 40 * DRIVE_RATE; t++) { const int now = t % (2 * DRIVE_RATE) == 10; put(0, 0, 0, now ? 26 : 30); if (now) b[0].vel[0] = -6; put(1, 500, -900, 30); arms_fire(0, t == 30, 1 * !(t & 511)), arms_step(b, 2, 20 + t * DT, 3000, DT); for (n = arms_hits(&h); n--; ) other += h[n].what == ARM_DEFLECTOR; for (n = arms_told(&q); n--; ) fired[ARM_BALLS] += q[n].what == ARMS_FIRE && q[n].kind == ARM_BALLS; }
    arms_left(0, left), arms_look(0, &v);
    CHECK(other == 2 && left[ARM_DEFLECTOR] == 0 && left[ARM_BALLS] == 2 && left[ARM_GATLING] == -1 && v.arm == ARM_BALLS, "they work: %d hits turned, %d deflector hits and %d bearing loads left", other, left[ARM_DEFLECTOR], left[ARM_BALLS]);
}
/* the models as the originals have them: all corners finite, all parts inside the mesh and their pictures there */
static void looks(const char *nice2, const char *nice1)
{
    static car c; int k, old, i, j, got = 0, bad = 0;
    for (old = 0; old < 2; old++) for (k = 0; k < ARMLOOK_ALL; k++) {
        if (!armlook_model(nice2, nice1, old, k, &c)) continue;
        for (got++, i = 0; i < c.mesh[0].nverts; i++) for (j = 0; j < 3; j++) bad += !isfinite(c.mesh[0].vert[i].pos[j]) || !isfinite(c.mesh[0].vert[i].normal[j]) || fabsf(c.mesh[0].vert[i].pos[j]) > 200;
        for (i = 0; i < c.mesh[0].nparts; i++) bad += c.mesh[0].part[i].first + c.mesh[0].part[i].count > c.mesh[0].nverts || c.mesh[0].part[i].picture >= c.npictures;
        printf("old %d weapon %d: %d corners, %d parts, %d pictures\n", old, k, c.mesh[0].nverts, c.mesh[0].nparts, c.npictures);
        car_free(&c), memset(&c, 0, sizeof c);
    }
    CHECK(!bad, "models: %d of %d read, %d things wrong in them", got, 2 * ARMLOOK_ALL, bad);
}
static void repair(void)                                 /* the repair set, by both games' rules */
{
    static const struct { float hurt; int flat, old; const char *what; } as[5] = {{60, 1, 1, "N1, 60 %, a flat tyre"}, {10, 0, 1, "N1, 10 %"}, {10, 1, 1, "N1, 10 %, a flat tyre"}, {60, 0, 0, "N2, 60 %, no flat tyre"}, {60, 1, 0, "N2, a flat tyre"}};
    static const float heals[5] = {20, 0, 10, 0, 0}, ends[5] = {5, 0, 2.5f, 0, 7}; int c, t, n, i; const arms_hit *h; arms_view v;
    for (c = 0; c < 5; c++) {
        float hurt = as[c].hurt, healed = 0, done = 0; int flat = as[c].flat;
        fresh(0, 1), arms_give(0, ARM_REPAIR);
        for (t = 0; t < 8 * DRIVE_RATE; t++) {
            put(0, 0, 0, 20), b[0].hurt = hurt, b[0].flat = flat, b[0].old = as[c].old, arms_fire(0, t == 0, 0), arms_step(b, 1, 20 + t * DT, 3000, DT);
            for (n = arms_hits(&h), i = 0; i < n; i++) { if (h[i].heal > 0) healed += h[i].heal, hurt = fmaxf(0, hurt - h[i].heal); if (h[i].mends) done = t * DT, flat = 0; }
        }
        arms_look(0, &v);
        CHECK(fabsf(healed - heals[c]) < .5f && fabsf(done - ends[c]) < .1f && flat == (as[c].flat && !ends[c]) && v.count == (ends[c] ? 4 : 5), "%s: %.1f %% off, tyres after %.2f s, %d loads left", as[c].what, healed, done, v.count);
    }
    fresh(0, 2), arms_self(1, 1), arms_give(1, ARM_REPAIR);
    for (n = 0, t = 0; t < 50 * DRIVE_RATE; t++) { put(0, 0, 500, 20), put(1, 0, 0, 20), b[1].hurt = 80, b[1].old = 1, arms_step(b, 2, 20 + t * DT, 3000, DT); if (t % DRIVE_RATE == 0) { arms_left(1, (int[ARMS_ALL]){0}); } }
    { int left[ARMS_ALL]; arms_left(1, left); CHECK(left[ARM_REPAIR] == 2, "a computer driver at 80 %% takes one every 20 s: %d of 5 left after 50 s", left[ARM_REPAIR]); }
}
int main(int argc, char **argv)
{
    int a, t, n, i, h1, h2; const arms_hit *h; const arms_news *q; double x, y;
    if (argc > 2) looks(argv[1], argv[2]);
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
    nice1(), loaded(), repair();
    g_n1 = 1, x = crowd(&h1), y = crowd(&h2);
    CHECK(x == y && h1 == h2 && isfinite(x) && h1 > 0, "the crowd again with N.I.C.E. 1's two: %d hits, the same twice", h1);
    printf("%d failed\n", failed);
    return failed != 0;
}
