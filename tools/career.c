/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - plays the career without driving: can every mission be opened, does its file come back as it was, does it stand nonsense?
 *   career <game folder>          build: gcc -Isrc tools/career.c src/career.c src/wr2front.c src/wr2.c -lm */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/career.h"
static wr2_front f;
/* what the menu's script pays, on a mission made up for it */
static int paid(int event, int drifts, int row, int got, int place, int race_event, int want)
{
    static wr2_front g; static career c; career_task t; career_drive d; career_verdict v;
    memset(&g, 0, sizeof g), g.nmissions = g.nraces = 2, g.mission[1].races = 1, g.mission[1].event = event, g.mission[1].cash = 100, g.mission[1].series = 3;
    g.race[1].mission = g.race[1].order = g.race[1].laps = 1, g.race[1].cars = 3, g.race[1].drifts = drifts, g.race[1].bonus_row = row, g.race[1].place = want, g.race[1].event = race_event;
    career_new(&c, &g), career_begin(&c, &g, 1);
    if (!career_next(&c, &g, &t)) return -1;
    memset(&d, 0, sizeof d), d.cars = 3, d.drifts = got, d.place[0] = place, d.place[1] = place == 1 ? 2 : 1, d.place[2] = place == 3 ? 2 : 3, d.time = 60;
    career_settle(&c, &g, &t, 0, &d, &v);
    return c.mission[1].cash + c.mission[1].bonus;
}
static void drive(const career_task *t, int well, career_drive *d)           /* well: all that is asked, by a little; else anything */
{
    int want[GOALS], i; const int n = t->r.cars;
    memset(d, 0, sizeof *d), career_limits(t, t->r.open ? 100 : 0, want), d->cars = n;
    d->place[0] = well ? 1 : 1 + rand() % n;
    for (i = 1; i < n; i++) d->place[i] = i == d->place[0] - 1 ? n : i < d->place[0] ? i : i + 1;
    for (i = 1; i < n; i++) if (!well) d->place[i] = 1 + rand() % n;
    d->time = well ? .5f * (want[GOAL_GOLD] > 0 ? want[GOAL_GOLD] : want[GOAL_TIME] > 0 ? want[GOAL_TIME] : 1000) / 10 : rand() % 3000 / 10.f, d->best = well ? .9f * (want[GOAL_LAP] > 0 ? want[GOAL_LAP] : 600) / 10 : rand() % 1000 / 10.f;
    for (i = 1; i <= n; i++) d->time_at[i] = i < d->place[0] ? d->time * .9f : i == d->place[0] ? d->time : well ? d->time + 30 * i : rand() % 2 ? d->time + rand() % 60 : 0;
    d->after = 5, d->fast = well ? 20 : rand() % 6, d->drifts = well ? 99999 : rand() % 900, d->average = well ? 500.f : (float)(rand() % 300);
}
int main(int argc, char **argv)
{
    static career c, back; static char text[20000], cut[20000]; career_task t; career_drive d; career_verdict v; int round, i, k, races = 0, open, gold, bad = 0, n, fresh = 1, again = 0;
    if (argc < 2 || !wr2_load_front(argv[1], &f)) return printf("no tables\n"), 1;
    if (paid(10, 300, 11, 450, 1, 0, 0) != 15150 || paid(10, 300, 11, 299, 1, 0, 0) || paid(5, 0, 0, 0, 3, 0, 2) != 25 || paid(5, 0, 0, 0, 3, 8, 2)) return printf("the prizes are wrong: %d %d %d %d\n", paid(10, 300, 11, 450, 1, 0, 0), paid(10, 300, 11, 299, 1, 0, 0), paid(5, 0, 0, 0, 3, 0, 2), paid(5, 0, 0, 0, 3, 8, 2)), 1;
    printf("%d missions, %d races\n", f.nmissions - 1, f.nraces - 1), career_new(&c, &f);
    for (round = 0; round < 400; round++) {
      for (gold = 0, i = 1; i < f.nmissions; i++) gold += c.mission[i].medal == 1;
      if (gold == f.nmissions - 1) break;
      for (again += !fresh, n = fresh, fresh = 0, i = 1; i < f.nmissions; i++) if (c.mission[i].open && (c.mission[i].medal != 1 || !n)) {      /* nothing new left: all once more, for their points */
        fresh |= c.mission[i].medal != 1;
        for (career_begin(&c, &f, i), k = 0; k < 30 && career_next(&c, &f, &t); k++) {
            drive(&t, !(t.of == 0 && t.order > 4), &d), career_settle(&c, &f, &t, t.r.open ? 100 : 0, &d, &v), races++;
            if (!v.over && v.passed != 1) printf("mission %d race %d: not passed\n", i, t.index);
            if (career_save(&c, text, sizeof text) < 20 || !career_load(&back, &f, text) || memcmp(&c, &back, sizeof c)) bad++;
        }
    }
    }
    for (open = gold = 0, i = 1; i < f.nmissions; i++) { open += c.mission[i].open, gold += c.mission[i].medal == 1; if (c.mission[i].medal != 1) printf("mission %d: open %d medal %d, needs %d, after %d\n", i, c.mission[i].open, c.mission[i].medal, f.mission[i].points, f.mission[i].after); }
    printf("driven well: %d open, %d gold, %d points in %d races, all repeated %d times; files that did not come back: %d\n", open, gold, career_points(&c), races, again, bad);
    for (srand(5), n = 0, round = 0; round < 300; round++) for (career_new(&c, &f), k = 0; k < 60; k++) {
        do i = 1 + rand() % (f.nmissions - 1); while (!c.mission[i].open);
        for (career_begin(&c, &f, i), i = 0; i < 40 && career_next(&c, &f, &t); i++) drive(&t, rand() % 3 == 0, &d), career_settle(&c, &f, &t, t.r.open ? 80 : 0, &d, &v), n++;
    }
    printf("anyhow: %d races, at the end %d points\n", n, career_points(&c));
    for (career_begin(&c, &f, 1), n = career_save(&c, text, sizeof text), round = 0; round < 20000; round++) {
        memcpy(cut, text, n + 1); for (k = rand() % 8; k >= 0; k--) cut[20 + rand() % (n - 20)] = (char)(rand() % 3 ? '0' + rand() % 12 : rand());
        cut[rand() % 4 ? n : rand() % n] = 0;
        if (career_load(&back, &f, cut) && career_next(&back, &f, &t)) drive(&t, 1, &d), career_settle(&back, &f, &t, 0, &d, &v);
    }
    return printf("20000 damaged files read\n"), bad != 0;
}
