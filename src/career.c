/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see career.h */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "career.h"

static const front_mission *mission_of(const wr2_front *f, int m) { return m > 0 && m < f->nmissions ? &f->mission[m] : NULL; }
#define MOST 10000000        /* a mission's prize or bonuses: all of them together still fit, and the file takes nothing above */
static int most(int v, int top) { return v > top ? top : v; }
int career_points(const career *c) { int i, n = 0; for (i = 1; i < FRONT_MISSIONS; i++) n += c->mission[i].cash + c->mission[i].bonus; return n; }
/* open for so many points, unless another mission has to be done for it first */
static int release(career *c, const wr2_front *f)
{
    const int points = career_points(c); int i, n = 0;
    for (i = 1; i < f->nmissions; i++) if (f->mission[i].races && !c->mission[i].open && !f->mission[i].after && f->mission[i].points <= points) c->mission[i].open = 1, n++;
    return n;
}
void career_new(career *c, const wr2_front *f) { memset(c, 0, sizeof *c), release(c, f); }
/* a mission's races by their order; those with the same one as the table has them */
static int nth_race(const wr2_front *f, int m, int n)
{
    int i, k, before;
    for (i = 1; i < f->nraces; i++) if (f->race[i].mission == m) {
        for (before = 0, k = 1; k < f->nraces; k++) before += f->race[k].mission == m && (f->race[k].order < f->race[i].order || (f->race[k].order == f->race[i].order && k < i));
        if (before == n) return i;
    }
    return 0;
}
void career_begin(career *c, const wr2_front *f, int m)
{
    c->now = c->race = c->order = c->won = c->spare = c->place = c->left = c->ahead = c->spared = 0, memset(c->series, 0, sizeof c->series);
    if (mission_of(f, m) && c->mission[m].open && (c->race = nth_race(f, m, 0))) c->now = m;
}
int career_next(const career *c, const wr2_front *f, career_task *t)
{
    const front_mission *m = mission_of(f, c->now); front_race *r = &t->r;
    memset(t, 0, sizeof *t);
    if (!m || c->race < 1 || c->race >= f->nraces) return 0;
    *r = f->race[c->race], t->index = c->race, t->gold = f->gold[c->race], t->order = c->order, t->of = r->event > 20 ? 0 : m->races;
    if (!r->cars) r->cars = m->series ? m->series : 1;
    switch (r->init) {
    case 16: r->damage = c->spared; /* fall through */       /* what the race before left of it; nothing left = no limit, as there */
    case 1: t->soft = 1; break;
    case 3: case 7: r->lead = c->left; break;
    case 4: r->lead = c->ahead; break;
    case 5: r->total = c->left > 0 ? c->left : 1; break;
    case 10: r->carry = c->left; break;
    }
    if ((r->init == 2 || !r->start) && c->place) r->start = c->place;
    r->cars = r->cars < 1 ? 1 : r->cars > CAREER_CARS ? CAREER_CARS : r->cars, r->start = r->start < 1 || r->start > r->cars ? r->cars : r->start;
    return 1;
}
static int tenths(float s) { return (int)ceilf(s * 10 - .001f); }
void career_limits(const career_task *t, float gold, int want[GOALS])
{
    const front_race *r = &t->r; int i, best = (t->gold ? t->gold : tenths(gold)) + (r->init == 10 ? r->carry : 0);
    for (i = 0; i < GOALS; i++) want[i] = -1;
    if (r->place) want[GOAL_PLACE] = r->place;
    if (r->ahead) want[GOAL_AHEAD] = r->ahead;
    if (r->damage) want[GOAL_DAMAGE] = r->damage;
    if (r->total) want[GOAL_TIME] = r->total;
    if (r->lap) want[GOAL_LAP] = r->lap;
    if (r->fast_times) want[GOAL_FAST] = r->fast_times;
    if (r->average) want[GOAL_AVERAGE] = r->average;
    if (r->drifts) want[GOAL_DRIFTS] = r->drifts;
    if (r->mode >= 3 && r->mode <= 5 && (t->gold || gold > 0)) { if (r->total) want[GOAL_GOLD] = best, want[GOAL_SILVER] = best + (r->total - best) / 2; else want[GOAL_TIME] = best; }      /* one limit, or three medals */
}
/* the mission is through: what is it worth? The numbers are its event codes */
static void finish(career *c, const wr2_front *f, const front_mission *m, const career_verdict *race, int must, int place, int cars, career_verdict *v)
{
    static const int same[] = {0, 1064, 1066, 1065}; career_mission *q = &c->mission[c->now]; int medal = 0, times = -1, sum = c->won, i, final = 1; const int was = q->medal, now = c->now;
    v->over = 1;
    switch (m->event) {
    case 1: case 2: medal = 1; break;
    case 4: sum--; /* fall through */
    case 3: medal = sum >= 3 ? 1 : sum == 2 ? 2 : sum == 1 ? 3 : 0; break;
    case 5: for (i = 1; i < cars; i++) final += c->series[i] > c->series[0]; medal = (race->passed || !must) && final <= 3 ? final : 0; break;       /* the table alone, unless a race had to be passed */
    case 6: medal = race->passed; break;
    case 7: medal = race->passed ? race->medal > 0 ? 4 - race->medal : 3 : 0; break;
    case 8: times = c->spare > 0 ? c->spare : 0; medal = times > 0; break;
    case 9: medal = race->passed && place <= 3 ? place : 0; break;
    case 10: medal = race->passed, times = medal ? c->spare : 0; break;
    case 11: times = sum - 2 > 0 ? sum - 2 : 0, medal = times > 0; break;
    case 12: medal = race->passed, times = medal && place < 4 ? 4 - place : 0; break;
    default: medal = race->passed;
    }
    if (!medal) v->text = was ? 122 : m->failed;
    else {
        const int worth = times >= 0 ? most(times, MOST / (m->cash > 0 ? m->cash : 1)) * m->cash : medal == 1 ? m->cash : m->cash / (medal == 2 ? 2 : 4);
        if (was && (times >= 0 ? worth <= q->cash : medal > was)) v->text = 122;
        else if (was && times < 0 && medal == was) v->text = same[medal];
        else v->text = was && times >= 0 ? 1083 : m->event == 1 ? 1027 : m->event == 2 ? 1036 : medal == 1 ? m->gold : medal == 2 ? m->silver : m->bronze, q->cash = worth, q->medal = medal;
        if (medal == 1) for (i = 1; i < f->nmissions; i++) if (f->mission[i].after == now && !c->mission[i].open) c->mission[i].open = 1, v->opened++;
    }
    v->medal = medal, v->cash = q->cash, career_begin(c, f, 0);
}
void career_settle(career *c, const wr2_front *f, const career_task *t, float gold, const career_drive *d, career_verdict *v)
{
    static const int prize[CAREER_CARS] = {30, 24, 18, 12, 6, 3, 0, 0};
    const front_mission *m = mission_of(f, c->now); const front_race *r = &t->r; const int place = d->place[0]; int want[GOALS], i, over;
    memset(v, 0, sizeof *v);
    if (!m || t->index != c->race) return;
    career_limits(t, gold, want);
    for (v->passed = !d->out, i = 0; i < GOALS; i++) if ((v->goal[i].set = want[i] >= 0)) {
        int got = 0, met = 0, bonus = 0;
        switch (i) {
        case GOAL_PLACE: got = place, met = got <= want[i], bonus = (want[i] - got) * 10; break;
        case GOAL_AHEAD: {                               /* of the first one who must not be before the player */
            const int next = r->place && place <= r->place ? r->place + 1 : place + 1; const float then = next <= d->cars ? d->time_at[next] : 0;
            got = next > d->cars ? 0 : tenths(then > 0 ? then - d->time : d->after), met = got >= want[i] && !(r->place && place > r->place), bonus = got - want[i]; break;
        }
        case GOAL_TIME: got = tenths(d->time), met = got <= want[i], bonus = (want[i] - got) / 10; break;
        case GOAL_LAP: got = tenths(d->best), met = got > 0 && got <= want[i], bonus = (want[i] - got) / 10; break;
        case GOAL_FAST: got = d->fast, met = got >= want[i], bonus = (got - want[i]) * 10; break;
        case GOAL_AVERAGE: got = (int)lroundf(d->average), met = got >= want[i], bonus = got - want[i]; break;
        case GOAL_DAMAGE: got = (int)d->damage, met = got <= want[i], bonus = want[i] - got; break;
        case GOAL_SILVER: case GOAL_GOLD: got = tenths(d->time), met = got <= want[i], bonus = (want[i] - got) / 10; break;
        default: got = d->drifts, met = got >= want[i], bonus = got - want[i];
        }
        if (d->out) met = 0;
        if (!met) bonus = 0;
        v->goal[i].want = want[i], v->goal[i].got = got, v->goal[i].met = met, v->goal[i].bonus = bonus, v->bonus += bonus;
        if (i != GOAL_SILVER && i != GOAL_GOLD) v->passed &= met;
    }
    v->medal = v->passed ? 1 + (v->goal[GOAL_SILVER].set && v->goal[GOAL_SILVER].met) + (v->goal[GOAL_GOLD].set && v->goal[GOAL_GOLD].met) : 0;       /* 3 gold, as the original counts them */
    c->mission[c->now].bonus = most(c->mission[c->now].bonus + v->bonus, MOST), c->won += v->medal, c->place = place;
    c->left = want[GOAL_TIME] >= 0 ? want[GOAL_TIME] - tenths(d->time) : 0, c->left = c->left < 0 ? 0 : c->left;
    c->spared = v->goal[GOAL_DAMAGE].bonus;
    c->ahead = place < d->cars ? tenths(d->time_at[place + 1] > 0 ? d->time_at[place + 1] - d->time : d->after) : 0, c->ahead = c->ahead < 0 ? 0 : c->ahead;
    for (i = 0; i < d->cars && i < CAREER_CARS; i++) if (d->place[i] >= 1 && d->place[i] <= CAREER_CARS) c->series[i] += prize[d->place[i] - 1];
    {   static const int row[12] = {-1, -1, GOAL_PLACE, GOAL_AHEAD, GOAL_DAMAGE, GOAL_TIME, GOAL_LAP, GOAL_FAST, GOAL_AVERAGE, GOAL_SILVER, GOAL_GOLD, GOAL_DRIFTS};
        int k = r->bonus_row >= 2 && r->bonus_row < 12 ? row[r->bonus_row] : -1;
        if (k == GOAL_GOLD && !v->goal[k].set) k = GOAL_TIME;      /* one limit only: that is the makers' time */
        if (k >= 0) c->spare = most(c->spare + v->goal[k].bonus, 1000000); }
    if (r->event > 20) {                                 /* the same race again and again, for as long as it is passed */
        over = !v->passed || r->event >= f->nraces || !f->race[r->event].laps;
        if (v->passed) c->spare = ++c->order, c->race = r->event;
    } else {
        over = c->order + 1 >= m->races || (r->event >= 6 && r->event <= 8 && !v->passed) || !(i = nth_race(f, c->now, c->order + 1));
        if (!over) c->race = i, c->order++;
    }
    v->text = v->passed ? r->success : r->failed;
    if (over) { career_verdict race = *v; finish(c, f, m, &race, r->event >= 6 && r->event <= 8, place, d->cars, v); }
    v->opened += release(c, f);
}

/* ---- the file beside the program: words and numbers */
int career_save(const career *c, char *to, int size)
{
    int i, n = snprintf(to, size, "openwr2ce career 1\n");
    for (i = 1; i < FRONT_MISSIONS && n < size; i++) if (c->mission[i].open) n += snprintf(to + n, size - n, "mission %d %d %d %d\n", i, c->mission[i].medal, c->mission[i].cash, c->mission[i].bonus);
    if (c->now && n < size) n += snprintf(to + n, size - n, "now %d %d %d %d %d %d %d %d\nseries %d %d %d %d %d %d %d %d\n", c->now, c->race, c->order, c->won, c->spare, c->place, c->left, c->ahead, c->series[0], c->series[1], c->series[2], c->series[3], c->series[4], c->series[5], c->series[6], c->series[7]);
    if (c->now && c->spared && n < size) n += snprintf(to + n, size - n, "spared %d\n", c->spared);
    return n < size ? n : 0;
}
int career_load(career *c, const wr2_front *f, const char *t)
{
    career n; int v[8], i, k;
    if (!t || strncmp(t, "openwr2ce career 1", 18)) return 0;
    memset(&n, 0, sizeof n);
    while ((t = strchr(t, '\n'))) {
        t++;
        if (sscanf(t, "mission %d %d %d %d", v, v + 1, v + 2, v + 3) == 4) {
            if (!mission_of(f, v[0]) || v[1] < 0 || v[1] > 3 || v[2] < 0 || v[2] > MOST || v[3] < 0 || v[3] > MOST) continue;
            n.mission[v[0]].open = 1, n.mission[v[0]].medal = v[1], n.mission[v[0]].cash = v[2], n.mission[v[0]].bonus = v[3];
        } else if (sscanf(t, "now %d %d %d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) == 8) {
            for (k = 1, i = 0; i < 8; i++) k &= v[i] >= 0 && v[i] <= 1000000;
            if (k && mission_of(f, v[0]) && n.mission[v[0]].open && v[1] > 0 && v[1] < f->nraces && v[5] <= CAREER_CARS) n.now = v[0], n.race = v[1], n.order = v[2], n.won = v[3], n.spare = v[4], n.place = v[5], n.left = v[6], n.ahead = v[7];
        } else if (sscanf(t, "spared %d", v) == 1) n.spared = v[0] > 0 && v[0] <= 100 ? v[0] : 0;
        else if (sscanf(t, "series %d %d %d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) == 8) for (i = 0; i < 8; i++) n.series[i] = v[i] < 0 || v[i] > 10000 ? 0 : v[i];
    }
    release(&n, f), *c = n;
    return 1;
}
