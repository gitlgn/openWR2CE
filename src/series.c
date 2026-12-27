/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a championship of one's own, see series.h. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "series.h"

static const int g_prize[SERIES_TABLES][SERIES_CARS] = {{30, 24, 18, 12, 6, 3}, {10, 6, 4, 3, 2, 1}};
/* the same number for the same season, race and thing each time: the program starts anew between two races */
static unsigned lot(const series *s, int race, int what) { unsigned h = (unsigned)s->seed * 2654435761u + (unsigned)race * 40503u + (unsigned)what * 9973u; h ^= h >> 15, h *= 0x85ebca6bu, h ^= h >> 13, h *= 0xc2b2ae35u; return h ^ h >> 16; }

void series_new(series *s) { memset(s, 0, sizeof *s), s->rivals = 7, s->light = 2, s->alike = 1; }
int series_add(series *s, const char *scenery, int track, int laps)
{
    series_race *r = &s->race[s->n];
    if (s->n >= SERIES_RACES) return 0;
    snprintf(r->scenery, sizeof r->scenery, "%.31s", scenery), r->track = track, r->laps = laps, s->n++;
    return 1;
}
int series_begin(series *s, int seed)
{
    int i, n = 0;
    for (i = 0; i < s->n; i++) if (s->race[i].laps > 0) s->race[n++] = s->race[i];
    s->n = n, s->at = 0, s->seed = seed & 0xffffff, s->cars = 0, memset(s->car_, 0, sizeof s->car_), s->state = n && s->car[0] && s->rivals > 0 ? SERIES_RUNS : SERIES_PLAN;
    return s->state == SERIES_RUNS;
}
int series_light(const series *s, int race) { return s->light ? s->light : 1 + (int)((lot(s, 0, 1) + (unsigned)race) % 4); }
int series_rain(const series *s, int race) { static const int often[5] = {0, 1, 0, 2, 3}; return s->rain < 3 ? s->rain : s->rain > 3 ? s->rain - 1 : often[lot(s, race, 2) % 5]; }

static int ahead(const series *s, int a, int b)          /* in the standings */
{
    if (s->car_[a].points != s->car_[b].points) return s->car_[a].points > s->car_[b].points;
    if (!a || !b) return !a;
    return s->car_[a].wins != s->car_[b].wins ? s->car_[a].wins > s->car_[b].wins : a < b;
}
void series_order(const series *s, int *who)
{
    int i, k, n;
    for (i = 0; i < s->cars; i++) { for (n = k = 0; k < s->cars; k++) n += k != i && ahead(s, k, i); who[n] = i; }
}
void series_grid(const series *s, int cars, int *place)
{
    int i, k;
    for (i = 0; i < cars; i++) {                         /* one behind each that comes before it: no place twice, whatever the file says */
        for (place[i] = 1, k = 0; k < cars; k++) if (k != i) {
            int before;
            if (s->grid == GRID_LOT) { const unsigned a = lot(s, s->at, 10 + k), b = lot(s, s->at, 10 + i); before = a != b ? a < b : k < i; }
            else if (!s->at) before = !i ? 1 : k && k < i;         /* the first race: as a single one, the player at the end */
            else if (s->grid == GRID_TURNED) before = ahead(s, i, k);
            else { const int a = s->car_[k].place ? s->car_[k].place : 99, b = s->car_[i].place ? s->car_[i].place : 99; before = a != b ? a < b : k < i; }
            place[i] += before;
        }
    }
}
int series_settle(series *s, const int *place, int cars)
{
    int i;
    if (s->state != SERIES_RUNS) return 0;
    if (cars > SERIES_CARS) cars = SERIES_CARS;
    if (cars > s->cars) s->cars = cars;
    for (i = 0; i < s->cars; i++) s->car_[i].place = i < cars && place[i] >= 1 && place[i] <= SERIES_CARS ? place[i] : 0, s->car_[i].got = s->car_[i].place ? g_prize[s->table][s->car_[i].place - 1] : 0, s->car_[i].points += s->car_[i].got, s->car_[i].wins += s->car_[i].place == 1;
    if (++s->at < s->n) return 0;
    s->state = SERIES_OVER;
    return 1;
}

int series_save(const series *s, char *to, int size)
{
    int i, n = snprintf(to, size, "openwr2ce series 1\nplan %d %d %d %d %d %d %d %d %s\n", s->paint, s->rivals, s->others, s->alike, s->light, s->rain, s->table, s->grid, s->car[0] ? s->car : "-");
    for (i = 0; i < s->n && n < size; i++) n += snprintf(to + n, size - n, "race %d %d %s\n", s->race[i].track, s->race[i].laps, s->race[i].scenery);
    if (n < size) n += snprintf(to + n, size - n, "state %d %d %d\n", s->state, s->at, s->seed);
    for (i = 0; i < s->cars && n < size; i++) n += snprintf(to + n, size - n, "car %d %d %d %d %s\n", s->car_[i].points, s->car_[i].wins, s->car_[i].place, s->car_[i].got, s->car_[i].name);
    return n < size ? n : 0;
}
static int in(int v, int a, int b) { return v >= a && v <= b; }
static int plain(const char *t) { return t[0] && !strpbrk(t, "/\\:."); }       /* it becomes part of a path */
int series_load(series *s, const char *t)
{
    series q; char line[160], word[32]; int first = 1, a, b, c, d, planned = 0;
    if (!t) return 0;
    for (series_new(&q); *t;) {
        const int n = (int)strcspn(t, "\r\n"), k = n < (int)sizeof line - 1 ? n : (int)sizeof line - 1; int v[8], at = 0;
        memcpy(line, t, k), line[k] = 0, t += n, t += strspn(t, "\r\n");
        if (first) { if (strcmp(line, "openwr2ce series 1")) return 0; first = 0; continue; }
        if (sscanf(line, "plan %d %d %d %d %d %d %d %d %31s", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, word) == 9) {
            if (!in(v[0], 0, 99) || !in(v[1], 1, SERIES_CARS - 1) || !in(v[2], 0, 2) || !in(v[3], 0, 1) || !in(v[4], 0, 4) || !in(v[5], 0, 8) || !in(v[6], 0, SERIES_TABLES - 1) || !in(v[7], 0, GRIDS - 1) || !plain(word)) return 0;
            q.paint = v[0], q.rivals = v[1], q.others = v[2], q.alike = v[3], q.light = v[4], q.rain = v[5], q.table = v[6], q.grid = v[7], planned = 1, strcpy(q.car, strcmp(word, "-") ? word : "");
        } else if (sscanf(line, "race %d %d %31s", &a, &b, word) == 3) { if (!in(a, 1, 32) || !in(b, 0, 99) || !plain(word) || !series_add(&q, word, a, b)) return 0; }
        else if (sscanf(line, "state %d %d %d", &a, &b, &c) == 3) q.state = a, q.at = b, q.seed = c;
        else if (sscanf(line, "car %d %d %d %d %n", &a, &b, &c, &d, &at) == 4 && at) {
            if (q.cars >= SERIES_CARS || !in(a, 0, 10000) || !in(b, 0, SERIES_RACES) || !in(c, 0, SERIES_CARS) || !in(d, 0, 100)) return 0;
            q.car_[q.cars].points = a, q.car_[q.cars].wins = b, q.car_[q.cars].place = c, q.car_[q.cars].got = d, snprintf(q.car_[q.cars++].name, sizeof q.car_[0].name, "%.23s", line + at);
        }
    }
    if (!planned || !in(q.state, 0, 2) || !in(q.at, 0, q.n) || (q.state == SERIES_RUNS && (q.at >= q.n || !q.car[0])) || (q.state == SERIES_OVER && !q.cars)) return 0;
    *s = q;
    return 1;
}
