/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see race.h. The countdown is the original's: 3, 2, 1 when so many seconds are left, then go; whoever has a head start leaves earlier. */
#include <math.h>
#include <string.h>
#include "race.h"
#define QUIET 1                                          /* s before the three; our own */

void race_start(race *r, int cars, int laps, const float *late)
{
    int i;
    memset(r, 0, sizeof *r), r->cars = r->still = cars, r->fell = -1, r->laps = laps, r->wait = 3 + QUIET + (late ? late[0] : 0), r->on = 1, r->count = 99;
    for (i = 0; i < cars; i++) r->car[i].place = i + 1, r->late[i] = late ? late[i] : 0;
}
int race_goes(const race *r, int car) { return r->time - r->wait + r->late[0] >= r->late[car]; }
void race_gates(race *r, const race_gate *g, int n, int last, float left) { r->gate = g, r->ngates = n, r->last = last, r->timed = left >= 0, r->left = left; }
/* the original's rule: from one side of the gate to the other, whichever way, no further from its middle than it reaches. Who starts on the first one has it at once */
int race_through(race *r, const float pos[3], float dt)
{
    const race_gate *g = &r->gate[r->at]; race_car *c = &r->car[0]; float d[3], s = 0, far = 0, was = r->side; int k;
    if (!r->on || r->wait > 0 || c->there || r->at >= r->ngates) return RACE_NOTHING;
    if (r->timed && r->left > 0 && (r->left -= dt) < 0) { r->left = 0, r->out = c->there = 1, c->time = r->time; return RACE_OUT; }      /* 0 = it does not run yet */
    for (k = 0; k < 3; k++) d[k] = pos[k] - g->pos[k], s += d[k] * g->ahead[k], far += d[k] * d[k];
    r->side = s;
    if (!r->last && !was) return RACE_NOTHING;           /* on a track the first gate is the line ahead: it must be crossed, however wide the road is */
    if (was * s > 0 || far > g->reach * g->reach) return RACE_NOTHING;
    r->at++, r->left += g->gives;
    if (r->at < r->ngates || !r->last) return RACE_GATE;
    c->there = 1, c->laps = r->laps, c->last = c->best = c->time = r->time;
    return RACE_FINISH;
}
void race_lost(race *r) { race_car *c = &r->car[0]; if (r->on && !c->there) r->out = c->there = 1, c->time = r->time; }
static int home(const race *r, int a) { return r->car[a].there && (a || !r->out); }
static int before(const race *r, int a, int b)           /* whoever is there first, then whoever has come further */
{
    const race_car *x = &r->car[a], *y = &r->car[b];
    if (x->dropped || y->dropped) return x->dropped && y->dropped ? x->dropped > y->dropped : !x->dropped;
    if (home(r, a) && home(r, b)) return x->time < y->time || (x->time == y->time && a < b);
    return home(r, a) != home(r, b) ? home(r, a) : x->way > y->way || (x->way == y->way && a < b);
}
void race_order(const race *r, int *car)
{
    int i, k, n;
    for (n = 0; n < r->cars; n++) { for (i = n; i > 0 && before(r, n, car[i - 1]); i--) ; for (k = n; k > i; k--) car[k] = car[k - 1]; car[i] = n; }
}
int race_step(race *r, const drive_spot *spot, const float *speed, float dt)
{
    int i, what = RACE_NOTHING, order[DRIVE_CARS];
    r->fell = -1;
    if (!r->on) return what;
    if (r->wait > 0) {
        const int was = r->count; int now;
        r->wait -= dt; if (r->wait < dt * .5f) r->wait = 0;
        now = (int)ceilf(r->wait);
        if (now < was && (now <= 3 || (r->late[0] > 0 && now < 9))) r->count = now, what = RACE_COUNT;
    } else r->time += dt;
    for (i = 0; i < r->cars; i++) {
        race_car *c = &r->car[i];
        c->way = (double)spot[i].laps * spot[i].lap + spot[i].along;
        if (c->there || c->dropped || spot[i].laps <= c->laps) continue;
        {   /* the moment it crossed the line, not the end of the step */
            const float over = speed[i] > 1 ? spot[i].along / speed[i] : 0, at = r->time - (over < 0 ? 0 : over > dt ? dt : over), lap = at - c->since;
            c->laps++, c->last = lap, c->since = at; if (!c->best || lap < c->best) c->best = lap;
            if (c->laps >= r->laps) c->there = 1, c->time = at;
            if (!i) what = c->there ? RACE_FINISH : RACE_LAP;
            if (r->knock && c->place == r->still && r->still > 1 && r->cars - c->laps < c->place) {      /* the original's rule: the last one as it crosses the line itself, the first time after one lap */
                c->dropped = r->cars - r->still-- + 1, c->there = 0, r->fell = i;
                if (!i) r->out = c->there = 1, c->time = r->time, what = RACE_OUT;
            }
        }
    }
    for (race_order(r, order), i = 0; i < r->cars; i++) r->car[order[i]].place = i + 1;
    if (r->car[0].there) r->after += dt;
    return what;
}
