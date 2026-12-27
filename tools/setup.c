/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - set-ups by lot: do they come back from the file and from a replay's bits, do damaged files do no harm?
 *   setup           build: gcc -Isrc tools/setup.c src/setup.c */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/setup.h"
static int g_bad;
#define CHECK(c) ((void)((c) || (g_bad++, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c))))
static setup any(void) { setup s; int i; for (i = 0; i < SETS; i++) s.at[i] = (signed char)(i == SET_TYRES ? rand() % TYRES : rand() % 11 - 5); return s; }
static int fits(const setup *s) { int i; for (i = 0; i < SETS; i++) if (i == SET_TYRES ? s->at[i] < 0 || s->at[i] >= TYRES : s->at[i] < -SET_MOST || s->at[i] > SET_MOST) return 0; return 1; }
int main(void)
{
    static setup_book a, b; static char t[40000], u[40000]; int round, i, k, n; setup s, q; const setup plain = {{0}};
    for (round = 0; round < 200000; round++) { s = any(), k = setup_bits(&s), CHECK(k > 0 && k < 1 << 27 && setup_from(&q, k) && !memcmp(&s, &q, sizeof s)); setup_from(&q, (int)((unsigned)rand() * 7919u ^ (unsigned)rand())), CHECK(fits(&q)); }
    CHECK(setup_from(&q, 0) && q.at[SET_TYRES] == TYRES_ROAD && q.at[SET_GEARS] == 0), CHECK(setup_plain(&plain));
    for (i = 0; i < SET_TYRES; i++) CHECK(setup_times(&plain, i) == 1 && setup_more(&plain, i) == 0);
    for (round = 0; round < 1000; round++) { s = any(), setup_turn(&s, rand() % SETS, rand() % 2 ? 1 : -1), CHECK(fits(&s)); for (i = 0; i < SET_TYRES; i++) CHECK(setup_times(&s, i) > 0); }
    /* each kind is the best one on its own ground, and the one the road asks for */
    for (i = 0; i < 2; i++) { const int road = TYRES_ROAD, rain = TYRES_RAIN, snow = TYRES_SNOW; CHECK(tyres_hold(road, i, 0, 0) == 1 && tyres_hold(rain, i, 1, 0) > tyres_hold(road, i, 1, 0) && tyres_hold(rain, i, 1, 0) > tyres_hold(snow, i, 1, 0) && tyres_hold(snow, i, 1, 1) > tyres_hold(rain, i, 1, 1) && tyres_hold(rain, i, 1, 1) > tyres_hold(road, i, 1, 1) && tyres_hold(snow, i, 1, 1) < tyres_hold(rain, i, 1, 0)); }
    CHECK(tyres_for(0, 0) == TYRES_ROAD && tyres_for(0, 1) == TYRES_ROAD && tyres_for(1, 0) == TYRES_RAIN && tyres_for(1, 1) == TYRES_SNOW && tyres_hold(TYRES_ROAD, 1, 0, 1) == 1);
    CHECK(fabsf(tyres_hold(TYRES_ROAD, 1, .5f, 0) - tyres_hold(TYRES_RAIN, 1, .5f, 0)) < .001f);
    for (round = 0; round < 300; round++) {
        for (a.n = 0, i = rand() % 330; i > 0; i--) { char name[32]; snprintf(name, sizeof name, "%sCar %d x", i & 1 ? "@" : "", i), s = any(), setup_keep(&a, name, &s); q = setup_of(&a, name), CHECK(a.n == SETUP_CARS || !memcmp(&q, &s, sizeof s)); }
        CHECK((n = setup_write(&a, t, sizeof t)) > 0), setup_read(&b, t), CHECK(a.n == b.n && setup_write(&b, u, sizeof u) == n && !strcmp(t, u));
        if (a.n) k = a.n, setup_keep(&a, a.car[rand() % a.n].car, &plain), CHECK(a.n == k - 1);
        for (i = 0; i < 40; i++) t[rand() % n] = (char)(rand() % 256);
        for (setup_read(&b, t), i = 0; i < b.n; i++) CHECK(fits(&b.car[i].s) && b.car[i].car[0]);
        CHECK(!setup_write(&a, t, 10));
    }
    printf("%d failed\n", g_bad);
    return g_bad != 0;
}
