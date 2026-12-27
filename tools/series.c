/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drives championships by lot: does the file come back as it was, does every car have a place of its own on the grid, do damaged files do no harm?
 *   series          build: gcc -Isrc tools/series.c src/series.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/series.h"
static int g_bad;
#define CHECK(c) ((void)((c) || (g_bad++, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c))))
static int whole(const int *p, int n) { int i, seen = 0; for (i = 0; i < n; i++) if (p[i] < 1 || p[i] > n || seen >> p[i] & 1) return 0; else seen |= 1 << p[i]; return 1; }
int main(void)
{
    static const int prize[2][8] = {{30, 24, 18, 12, 6, 3}, {10, 6, 4, 3, 2, 1}}; int round, i, k, first[8] = {0}; char a[4000], b[4000];
    for (round = 0; round < 3000; round++) {
        series s, t; int place[8], last[8] = {0}, sum[8] = {0}, who[8], cars, out = 0;
        series_new(&s), s.rivals = 1 + rand() % 7, s.grid = rand() % GRIDS, s.table = rand() % 2, s.light = rand() % 5, s.rain = rand() % 9, cars = s.rivals + 1, strcpy(s.car, "@zonda");
        for (k = 1 + rand() % SERIES_RACES, i = 0; i < k; i++) { const int laps = rand() % 4; CHECK(series_add(&s, "Italien", 1 + rand() % 32, laps)), out += !laps; }
        if (k == SERIES_RACES) CHECK(!series_add(&s, "Italien", 1, 1));
        CHECK(series_begin(&s, rand()) == (k > out)), CHECK(s.n == k - out);
        while (s.state == SERIES_RUNS) {
            const int at = s.at; int over;
            CHECK(series_save(&s, a, sizeof a) > 0), memset(&t, 77, sizeof t), CHECK(series_load(&t, a)), CHECK(series_save(&t, b, sizeof b) > 0 && !strcmp(a, b));
            CHECK(series_light(&t, at) == series_light(&s, at) && series_light(&s, at) >= 1 && series_light(&s, at) <= 4 && series_rain(&s, at) >= 0 && series_rain(&s, at) <= 7);
            series_grid(&t, cars, place), CHECK(whole(place, cars));
            if (s.grid == GRID_LOT) first[place[0] - 1] += cars == 8; else if (!at) CHECK(place[0] == cars); else if (s.grid == GRID_RESULT) CHECK(!memcmp(place, last, cars * sizeof *place));
            if (at && s.grid == GRID_TURNED) { series_order(&s, who); for (i = 0; i < cars; i++) CHECK(place[who[i]] == cars - i); }
            for (i = 0; i < cars; i++) last[i] = i + 1;
            for (i = cars - 1; i > 0; i--) { const int j = rand() % (i + 1), v = last[i]; last[i] = last[j], last[j] = v; }
            over = series_settle(&s, last, cars), CHECK(over == (at + 1 == s.n));
            for (i = 0; i < cars; i++) sum[i] += prize[s.table][last[i] - 1], CHECK(s.car_[i].points == sum[i]), snprintf(s.car_[i].name, sizeof s.car_[i].name, "Driver no. %d", i);
            for (series_order(&s, who), i = 1; i < cars; i++) CHECK(sum[who[i - 1]] >= sum[who[i]] && (sum[who[i - 1]] > sum[who[i]] || who[i]));
        }
        for (i = 0; i < 20; i++) {                       /* damaged files */
            const int n = series_save(&s, a, sizeof a); int m;
            for (m = 0; m < 3; m++) a[rand() % n] = (char)(1 + rand() % 255);
            if (rand() % 3 == 0) a[rand() % n] = 0;
            if (series_load(&t, a)) { CHECK(t.at <= t.n && t.cars <= 8 && t.rivals >= 1 && t.rivals <= 7), series_grid(&t, t.rivals + 1, place), CHECK(whole(place, t.rivals + 1)); if (t.state == SERIES_RUNS) series_settle(&t, place, t.rivals + 1); }
        }
    }
    printf("start places by lot:"); for (i = 0; i < 8; i++) printf(" %d", first[i]);
    printf("\n%d failed\n", g_bad);
    return g_bad != 0;
}
