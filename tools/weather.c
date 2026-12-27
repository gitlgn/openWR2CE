/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - looks at the weather of many drives: does it change in time, never by a jump, cloud first, then rain, the road dry last?
 *   weather          build: gcc -Isrc tools/weather.c src/weather.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/weather.h"
static int g_bad;
#define CHECK(c) ((void)((c) || (g_bad++, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c))))
static weather_course a, b;
static void smooth_(const weather_course *c)
{
    int i, k; float o[WEATHER_PARTS], was[WEATHER_PARTS] = {0};
    for (i = 0; i < 4 * WEATHER_COURSE; i++) {
        weather_at(c, i * .5f, o);
        for (k = 0; k < WEATHER_PARTS; k++) CHECK(o[k] >= 0 && o[k] <= 1), CHECK(!i || fabsf(o[k] - was[k]) < .15f), was[k] = o[k];
        CHECK(o[2] >= fminf(1, o[0] * 1.6f) - .1f);
    }
}
int main(void)
{
    static const char *const name[] = {"dry", "light", "heavy", "changing", "coming", "clearing", "snow", "fog"}; int kind, seed, i, k;
    for (kind = 0; kind < WEATHER_RAINS; kind++) {
        float rains = 0, first = 0, lead = 0, dries = 0; int changes = 0, none = 0, drives = 0;
        for (seed = 0; seed < 400; seed++) {
            const float whole = 90.f + seed % 40 * 45; float o[WEATHER_PARTS], was = -1; int n = 0, cloud = -1, change = -1, stop = -1;
            weather_plan(&a, kind, seed * 163 & 0xffff, whole), weather_plan(&b, kind, seed * 163 & 0xffff, whole), CHECK(!memcmp(&a, &b, sizeof a));
            if (seed % 8 == 0) smooth_(&a);
            for (i = 0; i <= (int)a.whole; i++) {
                weather_at(&a, (float)i, o), rains += o[0] > 0;
                if (was >= 0 && (o[0] > 0) != (was > 0)) { n++; if (o[0] > 0 && cloud >= 0) lead += i - cloud; if (change < 0) change = i; if (o[0] <= 0) stop = i; }
                if (o[2] > .2f && cloud < 0 && o[0] <= 0) cloud = i;
                if (stop >= 0 && o[1] <= 0) dries += i - stop, stop = -1;
                was = o[0];
            }
            drives += (int)a.whole, changes += n, none += !n, first += change > 0 ? change / a.whole : 0;
            if (kind <= WEATHER_HEAVY || kind == WEATHER_SNOW || kind == WEATHER_FOG) CHECK(!n); else if (kind != WEATHER_TURNS) CHECK(n == 1 && change < .75f * a.whole);
            weather_at(&a, 0, o), CHECK(o[4] == (kind == WEATHER_FOG));
            if (kind == WEATHER_COMES || kind == WEATHER_DRY || kind == WEATHER_FOG) CHECK(o[0] == 0 && o[1] == 0); else if (kind != WEATHER_TURNS) CHECK(o[0] > 0 && o[1] >= .6f);
            for (k = 0; k < 3; k++) { const float now = (float)(rand() % 3400); float p[WEATHER_PARTS], q[WEATHER_PARTS]; int m; weather_at(&a, now, p), weather_turn(&a, rand() % WEATHER_RAINS, rand(), now), weather_at(&a, now + 1, q); for (m = 0; m < WEATHER_PARTS; m++) CHECK(fabsf(p[m] - q[m]) < .5f); }
            if (seed % 8 == 0) smooth_(&a);
        }
        printf("%-9s rains %2.0f %% of the time, %.1f changes a drive, %d of 400 without, the first after %2.0f %% of it\n", name[kind], 100 * rains / drives, changes / 400.f, none, 100 * first / 400);
    }
    weather_plan(&a, WEATHER_COMES, 5, 300), printf("coming, 300 s:");
    for (i = 0; i <= 300; i += 20) { float o[WEATHER_PARTS]; weather_at(&a, (float)i, o), printf(" %d: %.2f/%.2f/%.2f", i, o[0], o[1], o[2]); }
    printf("\n%d failed\n", g_bad);
    return g_bad != 0;
}
