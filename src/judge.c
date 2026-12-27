/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see judge.h */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "judge.h"

void judge_clear(judge *j) { int i; for (memset(j, 0, sizeof *j), j->error_since = 1e3f, i = 0; i < JUDGE_CARS; i++) j->of[i].hit = 1e3f; }
void judge_wall(judge *j, float hard, float speed) { if (fabsf(speed) > 7) j->error += hard, j->error_since = 0; }
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
int judge_blame(const judge_car *a, const judge_car *b)
{
    float d[3], l; int k, na, nb;
    for (k = 0; k < 3; k++) d[k] = b->pos[k] - a->pos[k];
    if ((l = sqrtf(dot(d, d))) < 1e-3f) return 0;
    na = dot(a->ahead, d) > .7f * l ? 1 : dot(a->ahead, d) < -.7f * l ? -1 : 0, nb = -dot(b->ahead, d) > .7f * l ? 1 : -dot(b->ahead, d) < -.7f * l ? -1 : 0;        /* its nose, its tail or its flank is towards the other */
    if (na * nb < 0) return na > 0 ? 1 : 2;              /* the one behind */
    if (na > 0 && nb > 0) {                              /* head on: the one that drives against the track */
        if (a->with * b->with >= 0) return 0;
        return a->with < 0 ? a->speed > 8.3f ? 1 : 0 : b->speed > 8.3f ? 2 : 0;
    }
    if (na || nb) return 0;
    {                                                    /* side by side: the one that leans over */
        float r[3] = {a->ahead[2] * a->with, 0, -a->ahead[0] * a->with}, push = dot(a->vel, r) + dot(b->vel, r);
        return push * (a->side - b->side) > 0 ? b->speed > 8.3f ? 2 : 0 : a->speed > 8.3f ? 1 : 0;
    }
}
void judge_met(judge *j, int other, float hard, const judge_car *me, const judge_car *it)
{
    int who;
    if (other < 0 || other >= JUDGE_CARS || !(hard > .6f)) return;
    who = judge_blame(me, it);
    if (who == 1) j->of[other].sum += hard, j->of[other].since = 0; else if (who == 2) j->of[other].hit = 0;
}
int judge_step(judge *j, const judge_in *q, float dt, int points[JUDGE_KINDS])
{
    int i, any = 0;
    for (i = 0; i < JUDGE_KINDS; i++) points[i] = 0;
    if ((j->error_since += dt) >= 2 && j->error > 0) {
        if (j->error > 20) points[JUDGE_ERROR] = (int)fminf(4, 1 + floorf((j->error - 20) / 8));
        j->error = 0;
    }
    for (i = 0; i < JUDGE_CARS; i++) {
        j->of[i].hit += dt, j->of[i].since += dt;
        if (j->of[i].sum <= 0) continue;
        if (j->of[i].since > 2) { if (j->of[i].hit > 4 && j->of[i].sum >= 8) points[JUDGE_UNFAIR] += (int)fminf(4, floorf(log2f(j->of[i].sum) - 2)); j->of[i].sum = 0; }
        else j->of[i].sum = fmaxf(0, j->of[i].sum - dt);
    }
    if (points[JUDGE_UNFAIR] > 4) points[JUDGE_UNFAIR] = 4;
    if (j->off.on && q->resets != j->off.resets) j->off.on = 0;                  /* put back: nothing gained */
    if (!q->track) j->off.on = 0;
    else if (q->beyond > 2.5f) {
        if (!j->off.on) j->off.on = 1, j->off.resets = q->resets, j->off.at = q->along, j->off.way = j->off.time = 0;
        j->off.time += dt, j->off.way += q->pace * dt;
    } else if (j->off.on) {
        float got = q->along - j->off.at, saved;
        if (got < -q->lap / 2) got += q->lap;            /* over the line */
        if (j->off.on = 0, j->off.time > .2f && j->off.way > 4 && got > 1 && got < q->lap / 2) {
            saved = q->due(j->off.at, q->along, j->off.way / j->off.time) - j->off.time;
            points[JUDGE_CUT] = (int)fmaxf(0, fminf(10, floorf(1.33f * saved + .25f)));
        }
    }
    for (i = 1; i < JUDGE_KINDS; i++) j->points[i] += points[i], any |= points[i] > 0;
    return any;
}
int judge_grade(int drift) { const int g = drift / 5 - 1; return g < 0 ? 0 : g > 10 ? 10 : g; }

void judge_say(judge_line *l, const char *text)
{
    size_t n = strlen(l->text); char add[JUDGE_LINE];
    if (n + strlen(text) + 5 > sizeof l->text) return;   /* full: this one is lost, as there */
    if (!n) l->x = 1e6f;                                 /* the first comes in at the right */
    snprintf(add, sizeof add, "+ %s  ", text), memcpy(l->text + n, add, strlen(add) + 1);
}
void judge_moves(judge_line *l, float dt, float (*wide)(char c), float room)
{
    float w;
    if (!l->text[0]) { l->solid = fmaxf(0, l->solid - dt); return; }             /* a second to go, half a one to come */
    l->solid = fminf(1, l->solid + 2 * dt);
    if (l->x > room) l->x = room;
    l->x -= (l->x > 0 ? 100 : 50) * dt;                  /* twice as fast until it has come in */
    while (l->text[0] && l->x + (w = wide(l->text[0])) < 0) memmove(l->text, l->text + 1, strlen(l->text)), l->x += w;
}
