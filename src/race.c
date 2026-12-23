/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see race.h. The countdown is the original's: 3, 2, 1 when so many seconds are left, then go; whoever has a head start leaves earlier. */
#include <math.h>
#include <string.h>
#include "race.h"
#define QUIET 1                                          /* s before the three; our own */

void race_start(race *r, int cars, int laps, float lead)
{
    int i;
    memset(r, 0, sizeof *r), r->cars = cars, r->laps = laps, r->lead = lead, r->wait = 3 + QUIET + lead, r->on = 1, r->count = 99;
    for (i = 0; i < cars; i++) r->car[i].place = i + 1;
}
int race_others_go(const race *r) { return r->wait <= r->lead; }
static int before(const race *r, int a, int b)           /* whoever is there first, then whoever has come further */
{
    const race_car *x = &r->car[a], *y = &r->car[b];
    if (x->there && y->there) return x->time < y->time || (x->time == y->time && a < b);
    return x->there != y->there ? x->there : x->way > y->way || (x->way == y->way && a < b);
}
void race_order(const race *r, int *car)
{
    int i, k, n;
    for (n = 0; n < r->cars; n++) { for (i = n; i > 0 && before(r, n, car[i - 1]); i--) ; for (k = n; k > i; k--) car[k] = car[k - 1]; car[i] = n; }
}
int race_step(race *r, const drive_spot *spot, const float *speed, float dt)
{
    int i, what = RACE_NOTHING, order[DRIVE_CARS];
    if (!r->on) return what;
    if (r->wait > 0) {
        const int was = r->count; int now;
        r->wait -= dt; if (r->wait < dt * .5f) r->wait = 0;
        now = (int)ceilf(r->wait);
        if (now < was && (now <= 3 || (r->lead > 0 && now < 9))) r->count = now, what = RACE_COUNT;
    } else r->time += dt;
    for (i = 0; i < r->cars; i++) {
        race_car *c = &r->car[i];
        c->way = (double)spot[i].laps * spot[i].lap + spot[i].along;
        if (c->there || spot[i].laps <= c->laps) continue;
        {   /* the moment it crossed the line, not the end of the step */
            const float over = speed[i] > 1 ? spot[i].along / speed[i] : 0, at = r->time - (over < 0 ? 0 : over > dt ? dt : over), lap = at - c->since;
            c->laps++, c->last = lap, c->since = at; if (!c->best || lap < c->best) c->best = lap;
            if (c->laps >= r->laps) c->there = 1, c->time = at;
            if (!i) what = c->there ? RACE_FINISH : RACE_LAP;
        }
    }
    for (race_order(r, order), i = 0; i < r->cars; i++) r->car[order[i]].place = i + 1;
    if (r->car[0].there) r->after += dt;
    return what;
}
