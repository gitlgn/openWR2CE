/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see tricks.h */
#include <math.h>
#include <string.h>
#include "drift.h"
#include "tricks.h"

void tricks_clear(tricks *t) { memset(t, 0, sizeof *t); t->gentle = 1, t->since_wall = t->since_car = 1000; }

static void drop(tricks *t, int i) { memmove(t->e + i, t->e + i + 1, (size_t)(--t->n - i) * sizeof *t->e); }
static int is_open(const trick *e) { return e->state == TRICK_RUNNING || e->state == TRICK_PENDING; }
/* the newest of a kind that is in a state of the mask, -1 = none */
static int find(const tricks *t, int kind, int mask) { int i = t->n; while (--i >= 0) if (t->e[i].kind == kind && (mask >> t->e[i].state & 1)) break; return i; }
#define OPEN (1 << TRICK_RUNNING | 1 << TRICK_PENDING)
static trick *add(tricks *t, int kind)
{
    trick *e;
    if (t->n == TRICKS_MAX) drop(t, 0);                  /* the oldest is written over */
    e = &t->e[t->n++], memset(e, 0, sizeof *e), e->kind = kind, e->state = TRICK_RUNNING, e->left = -1, e->second = (int)t->time;
    return e;
}

/* 1 = it shows red now, 0 = too small, it is gone */
static int strike(tricks *t, int i)
{
    static const float least[5] = {0, 1, 10, 10, 5}; trick *e = &t->e[i];
    if (fabsf(e->value) < least[e->kind]) { drop(t, i); return 0; }
    if (e->state != TRICK_PENDING || e->left > 0) e->left = 5;
    e->value = -e->value, e->state = TRICK_LOST, e->combo = 0;
    return 1;
}
static int counted(const tricks *t)
{
    int i, k = 0;
    for (i = 0; i < t->n; i++) k += t->e[i].combo && (t->e[i].state == TRICK_BANKED || (t->e[i].state == TRICK_PENDING && t->e[i].left > 0));
    return k > 5 ? 5 : k;
}
static void close_combo(tricks *t, int k) { t->combo_total += k, t->combos++, t->ev.closed = k, t->combo = k, t->combo_done = 1, t->combo_time = 3, t->high = 0; }

/* trick i is void (the original's 0x509040) */
static void spoil(tricks *t, int i, int race)
{
    int k;
    if (!t->gentle) {
        for (i = t->n - 1; i >= 0; i--) if (is_open(&t->e[i])) t->ev.lost |= strike(t, i);
        t->ev.drop_drift = 1;
        return;
    }
    t->ev.lost |= strike(t, i);
    if (!race) return;
    if ((k = counted(t)) > 1) close_combo(t, k);
    for (k = 0; k < t->n; k++) t->e[k].combo = 0;
    t->high = 0, t->clock = 0;
}

static void bank(tricks *t, trick *e, int race)
{
    e->state = TRICK_BANKED;
    if (!race || t->ev.nbanked >= TRICKS_MAX) return;
    t->ev.banked[t->ev.nbanked].kind = e->kind, t->ev.banked[t->ev.nbanked].points = e->points, t->ev.banked[t->ev.nbanked++].value = e->value;
}

static void overtake(tricks *t, const tricks_in *in, float dt)
{
    const int gained = in->place > 0 && t->place > 0 ? t->place - in->place : 0; int i = find(t, TRICK_OVERTAKE, OPEN); trick *e;
    if (i < 0) {
        if (gained > 0 && t->since_car > 1) e = add(t, TRICK_OVERTAKE), e->value = (float)gained, e->window = 3;
        return;
    }
    e = &t->e[i];
    if (e->state == TRICK_RUNNING) e->state = TRICK_PENDING, e->left = 5;
    if (gained < 0 || (gained > 0 && t->since_car <= 1)) { t->ev.lost |= strike(t, i); return; }        /* this one only */
    if (gained > 0) { e->value += (float)gained, e->window = 3, e->left = 5; return; }
    if (t->since_car <= 1) { spoil(t, i, 1); return; }
    if ((e->window -= dt) > 0) return;
    if (t->since_car <= 4) { spoil(t, i, 1); return; }
    e->points = 10 * (int)e->value, e->combo = 1, bank(t, e, 1);
}

static void drifting(tricks *t, const tricks_in *in)
{
    int i = find(t, TRICK_DRIFT, OPEN); trick *e;
    if (in->drift_count != t->drifts) {                  /* drift.c has counted one */
        e = i < 0 ? add(t, TRICK_DRIFT) : &t->e[i], i = -1;
        e->value = (float)(e->points = in->drift_last), e->combo |= e->value > 10;
        if (e->left <= 0) e->left = 5;
        bank(t, e, 1), t->ev.praise = TRICK_PRAISE_DRIFT;
    }
    if (in->drift_state == DRIFT_NOT) {                  /* gone without counting; under ten it was none */
        if (i < 0) return;
        if (t->e[i].value >= 10) spoil(t, i, 1); else drop(t, i);
        return;
    }
    e = i < 0 ? add(t, TRICK_DRIFT) : &t->e[i];
    e->value = in->drift_points, e->points = (int)e->value;
    if (e->value > 10) e->combo = 1;
    if (in->drift_state == DRIFT_ON) e->state = TRICK_RUNNING, e->left = -1;
    else if (e->state == TRICK_RUNNING) e->state = TRICK_PENDING, e->left = 5;
}

static int two_bad(const tricks *t, const tricks_in *in, const trick *e, int slow, int safe)
{
    return slow || safe || in->body || e->value + 1 > t->since_wall || e->value + 1 > t->since_car;
}
static void two_wheels(tricks *t, const tricks_in *in, int sides, int slow, int safe, float dt)
{
    int i = find(t, TRICK_TWO, 1 << TRICK_RUNNING); trick *e;
    if (sides == 1 && i < 0) {
        const int was = find(t, TRICK_TWO, 1 << TRICK_PENDING);
        if (was < 0 || t->e[was].left <= 4.8f) add(t, TRICK_TWO), i = t->n - 1;     /* else it is swallowed */
    }
    if (i >= 0) {
        e = &t->e[i];
        if (sides == 1) e->value += dt, e->points = (int)lroundf(e->value * 10);
        if (slow || (e->age > 0 && two_bad(t, in, e, slow, safe))) { spoil(t, i, 1); return; }          /* no test as it starts */
        if (sides != 1) { if (e->points >= 10) e->state = TRICK_PENDING, e->left = 5, e->combo = 1; else drop(t, i); }
    }
    if (sides == 1) return;
    for (i = 0; i < t->n; i++) {
        e = &t->e[i];
        if (e->kind != TRICK_TWO || e->state != TRICK_PENDING) continue;
        if (e->left >= 4) { if (two_bad(t, in, e, slow, safe)) { spoil(t, i, 1); return; } continue; }
        t->twos++, t->two_sum += e->points, bank(t, e, 1);
        if (e->value > 2 && e->value >= .9f * (float)t->two_sum / (10.f * (float)t->twos)) t->ev.praise = TRICK_PRAISE_TWO;
        if (e->value >= 2) t->ev.sound_two = 1;
    }
}

static void jump(tricks *t, const tricks_in *in, int sides, int slow, int safe)
{
    const int bad = slow || safe || (in->route && !(in->off <= 250 && fabsf(cosf(in->angle)) >= .5f)) || (in->body && sides == 2);
    int i = find(t, TRICK_JUMP, 1 << TRICK_RUNNING), k; trick *e;
    if (sides == 2 && i < 0) {
        const int was = find(t, TRICK_JUMP, 1 << TRICK_PENDING);
        if (was < 0 || t->e[was].left <= 4.5f) e = add(t, TRICK_JUMP), memcpy(e->from, in->pos, sizeof e->from), i = t->n - 1;  /* else a bounce */
    }
    if (i >= 0) {
        float d[3], up = 0;
        e = &t->e[i];
        if (sides == 2) {
            for (k = 0; k < 3; k++) d[k] = in->pos[k] - e->from[k], up += d[k] * in->up[k];
            for (k = 0; k < 3; k++) d[k] -= up * in->up[k];
            e->value = .1f * sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), e->points = (int)e->value;
        }
        if (slow || (e->age > 0 && (bad || (int)t->time - e->second > 5))) { spoil(t, i, in->race); return; }
        if (sides != 2) { if (e->value >= 5) e->state = TRICK_PENDING, e->left = 5, e->combo = 1; else drop(t, i); }
    }
    if (sides == 2) return;
    for (i = 0; i < t->n; i++) {
        e = &t->e[i];
        if (e->kind != TRICK_JUMP || e->state != TRICK_PENDING) continue;
        if (e->left > 4) { if (bad || (int)t->time - e->second > 5) { spoil(t, i, in->race); return; } continue; }
        bank(t, e, in->race);
        if (!in->race) continue;
        t->jumps++, t->jump_sum += e->points;
        if (e->value > 25 && e->value >= .9f * (float)t->jump_sum / (float)t->jumps) t->ev.praise = TRICK_PRAISE_JUMP;
    }
}

/* the original's 0x508cd0, in its order */
static void combos(tricks *t, int race, float dt)
{
    int i, k = counted(t), running = 0, lost = 0, sum = 0;
    for (i = 0; i < t->n; i++) running |= t->e[i].state == TRICK_RUNNING;
    t->clock = (running ? 0 : t->clock) + dt;
    if (t->combo_time > 0) t->combo_time -= dt;
    for (i = 0; i < t->n; i++) {
        trick *e = &t->e[i];
        e->age += dt;
        if (e->state == TRICK_RUNNING) continue;
        e->left -= dt;
        if (e->left <= 0 && e->state != TRICK_PENDING) drop(t, i--);
        else lost |= e->state == TRICK_LOST;
    }
    if (!race) return;
    if (lost && !t->gentle) { k = -k, t->combo_total = 0; if (t->combo > 0) t->combo = -t->combo, t->high = -t->high; }
    if (k > 1 && k > t->high) t->combo = t->high = k, t->combo_done = 0, t->combo_time = 3;
    if (!k && !lost) t->high = 0;
    if (t->clock > 5 && k > 1) {
        for (i = 0; i < t->n; i++) sum += t->e[i].points * (i + 1);
        if (sum > 0) close_combo(t, k), t->n = 0;
    }
}

void tricks_step(tricks *t, const tricks_in *in, float dt)
{
    const int slow = fabsf(in->speed) <= 2.5f, reset = t->started && in->resets != t->resets, safe = reset || in->safe > 0;
    const int sides = slow ? 0 : !(in->touching & 5) + !(in->touching & 10);
    memset(&t->ev, 0, sizeof t->ev);
    if (!t->started || reset) t->place = in->place;      /* being put back gains nothing */
    if (!t->started) t->drifts = in->drift_count, t->started = 1;
    t->time += dt;
    t->since_wall = in->wall ? 0 : fminf(1000, t->since_wall + dt), t->since_car = in->car ? 0 : fminf(1000, t->since_car + dt);
    if (in->race) {
        overtake(t, in, dt);
        if (!t->ev.drop_drift) drifting(t, in);
        two_wheels(t, in, sides, slow, safe, dt);
    }
    jump(t, in, sides, slow, safe);
    combos(t, in->race, dt);
    t->place = in->place, t->resets = in->resets, t->drifts = in->drift_count;
}
