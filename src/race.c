/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see race.h. The countdown is the original's: 3, 2, 1 when so many seconds are left, then go; whoever has a head start leaves earlier. */
#include <math.h>
#include <string.h>
#include "race.h"
#define QUIET 1                                          /* s before the three; our own */

void race_start(race *r, int cars, int laps, const float *late)
{
    int i;
    memset(r, 0, sizeof *r), r->cars = r->still = cars, r->fell = -1, r->laps = laps, r->fox = -1, r->wait = 3 + QUIET + (late ? late[0] : 0), r->on = 1, r->count = 99;
    for (i = 0; i < cars; i++) r->car[i].place = i + 1, r->late[i] = late ? late[i] : 0;
}
void race_bar(race *r, float bar) { r->bar = bar, r->beat = 0; }
void race_kind(race *r, int kind)
{
    if (r->cars < 2 && kind != RACE_RUSH) kind = RACE_LAPS;
    r->kind = kind, r->knock = kind == RACE_KNOCK, r->fox = kind == RACE_FLEE ? 0 : kind == RACE_CHASE ? 1 : -1;
    if (kind >= RACE_DEATH) r->laps = 1 << 20;           /* they do not count */
}
void race_told(race *r, int i, int laps, int there, int out, float time, float last, float best) { race_car *c = &r->car[i]; r->told |= 1 << i, c->laps = laps, c->there = there && !out, c->time = time, c->last = last, c->best = best, c->wreck = out; }
float race_late(int kind, int place) { return (kind == RACE_FLEE || kind == RACE_CHASE) && place > 1 ? RACE_HEAD : 0; }
void race_wreck(race *r, int i)
{
    race_car *c = &r->car[i];
    if (!r->on || c->wreck || c->there) return;
    c->wreck = 1;
    if (r->kind == RACE_DEATH) c->dropped = r->cars - r->still-- + 1, r->news = i + 1;
    if (!i) race_lost(r);
}
/* fox hunt, by N.I.C.E. 2's rule: the fox is caught once it has not been the first for half a minute, or drives no more; it wins if it is the first over the line for the last time */
static int judge(race *r, float dt)
{
    race_car *me = &r->car[0]; int i, over = 0;
    if (r->wait > 0 || r->won) return RACE_NOTHING;
    if (r->fox >= 0) {
        const race_car *f = &r->car[r->fox]; int caught = f->wreck;
        for (i = 0; i < r->cars; i++) caught |= i != r->fox && r->car[i].there && !(i == 0 && r->out) && !f->there;
        r->fled = f->place > 1 && !f->there ? r->fled + dt : 0, caught |= r->fled >= RACE_CAUGHT;
        if (caught || f->there) over = (r->fox == 0) == !caught ? 1 : -1;
    } else if (r->kind == RACE_DEATH) over = r->still <= 1 && !me->dropped;
    else if (r->kind == RACE_RUSH && r->time >= RACE_LIMIT) over = me->place == 1 && me->score ? 1 : -1;
    if (!over || (me->there && r->out)) return RACE_NOTHING;
    r->won = over, r->out = over < 0, me->there = 1, me->time = r->time;
    return over > 0 ? RACE_FINISH : RACE_OUT;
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
void race_lost(race *r) { race_car *c = &r->car[0]; if (r->on && !c->there && r->kind == RACE_DEATH && !c->dropped) c->dropped = r->cars - r->still-- + 1; if (r->on && !c->there) r->out = c->there = 1, c->time = r->time, r->won = r->fox >= 0 || r->kind >= RACE_DEATH ? -1 : 0; }
static int home(const race *r, int a) { return r->car[a].there && (a || !r->out); }
static int before(const race *r, int a, int b)           /* whoever is there first, then whoever has come further */
{
    const race_car *x = &r->car[a], *y = &r->car[b];
    if (r->kind == RACE_RUSH) return x->score != y->score ? x->score > y->score : a < b;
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
    r->fell = r->news - 1, r->news = 0;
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
        if (r->told >> i & 1 || c->there || c->dropped || spot[i].laps <= c->laps) continue;
        {   /* the moment it crossed the line, not the end of the step */
            const float over = speed[i] > 1 ? spot[i].along / speed[i] : 0, at = r->time - (over < 0 ? 0 : over > dt ? dt : over), lap = at - c->since;
            c->laps++, c->last = lap, c->since = at; if (!c->best || lap < c->best) c->best = lap;
            if (lap < r->bar) { r->bar = lap; if (!i) r->beat = lap; }                               /* N.I.C.E. 1: a lap of anybody raises the bar, only the player's is written */
            if (c->laps >= r->laps) c->there = 1, c->time = at;
            if (!i) what = c->there ? RACE_FINISH : RACE_LAP;
            if (r->knock && c->place == r->still && r->still > 1 && r->cars - c->laps < c->place) {      /* the original's rule: the last one as it crosses the line itself, the first time after one lap */
                c->dropped = r->cars - r->still-- + 1, c->there = 0, r->fell = i;
                if (!i) r->out = c->there = 1, c->time = r->time, what = RACE_OUT;
            }
        }
    }
    for (race_order(r, order), i = 0; i < r->cars; i++) r->car[order[i]].place = i + 1;
    if (r->kind >= RACE_FLEE && (i = judge(r, dt))) what = i;
    if (r->car[0].there) r->after += dt;
    return what;
}
