/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of src/tricks.c: gcc -Isrc tools/tricks.c src/tricks.c -lm */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "drift.h"
#include "tricks.h"
#define DT .05f
static tricks t; static tricks_in in; static int failed, got[5], losses, closed, praised; static float val[5];

static void begin(int gentle)
{
    tricks_clear(&t), t.gentle = gentle, memset(&in, 0, sizeof in), memset(got, 0, sizeof got), memset(val, 0, sizeof val), losses = closed = praised = 0;
    in.up[1] = 1, in.speed = 30, in.touching = 15, in.race = 1, in.place = 5;
}
/* so many seconds at this speed along z */
static void go(float s)
{
    int i, k, n = (int)lroundf(s / DT);
    for (i = 0; i < n; i++) {
        in.pos[2] += in.speed * 10 * DT;
        tricks_step(&t, &in, DT);
        for (k = 0; k < t.ev.nbanked; k++) got[t.ev.banked[k].kind]++, val[t.ev.banked[k].kind] = t.ev.banked[k].value;
        losses += t.ev.lost, closed += t.ev.closed, praised = t.ev.praise ? t.ev.praise : praised;
        if (t.ev.drop_drift) in.drift_state = DRIFT_NOT, in.drift_points = 0;
    }
}
static int abs_ok(void)
{
    int i, ok = t.combo >= -5 && t.combo <= 5 && t.combo_total >= 0;
    for (i = 0; i < t.n; i++) ok &= t.e[i].kind >= 1 && t.e[i].kind <= 4 && t.e[i].state >= 2 && t.e[i].state <= 5 && t.e[i].value == t.e[i].value && t.e[i].left <= 5;
    return ok;
}
static void check(const char *what, int ok) { printf("%-44s %s\n", what, ok ? "ok" : "FAILED"); failed += !ok; }
static void two(float s) { in.touching = 5, go(s), in.touching = 15; }
static void air(float s) { in.touching = 0, go(s), in.touching = 15; }

int main(void)
{
    int i, g, ok;
    begin(1), go(1), two(3), go(2);
    check("two wheels 3 s", got[TRICK_TWO] == 1 && fabsf(val[TRICK_TWO] - 3) < .06f && t.two_sum == 30 && praised == TRICK_PRAISE_TWO && !losses);
    begin(1), go(1), air(1), go(2);                      /* 20 steps at 15 dm: 19 counted from take-off */
    check("jump 30 m", got[TRICK_JUMP] == 1 && val[TRICK_JUMP] > 27 && val[TRICK_JUMP] < 31 && praised == TRICK_PRAISE_JUMP && t.jumps == 1);
    begin(1), go(1), air(.15f), go(2);
    check("jump too short", !got[TRICK_JUMP] && !t.n && !losses);
    begin(1), in.route = 1, in.off = 300, go(1), air(1), go(2);
    check("jump off the route", !got[TRICK_JUMP] && !t.jumps);
    begin(1), in.route = 1, in.off = 100, in.angle = 3.14159f, go(1), air(1), go(2);
    check("jump on the route, wrong way round", got[TRICK_JUMP] == 1);
    begin(1), go(1), in.place = 4, go(1), in.place = 2, go(4);
    check("overtaking 3 places", got[TRICK_OVERTAKE] == 1 && val[TRICK_OVERTAKE] == 3);
    for (g = 0; g < 2; g++) {                            /* a car touches while a jump waits */
        begin(g), go(1), air(1), go(.3f), in.place = 4, go(.3f), in.car = 1, go(DT), in.car = 0, go(6);
        check(g ? "overtaking, counter-contact (gentle)" : "overtaking, counter-contact (original)", !got[TRICK_OVERTAKE] && losses && got[TRICK_JUMP] == g);
    }
    for (g = 0; g < 2; g++) {                            /* overtake, drift and two wheels end in the same step */
        begin(g), go(1), in.drift_state = DRIFT_ON, in.drift_points = 50, in.touching = 5, go(2), in.place = 4, go(DT);
        in.touching = 15, in.drift_state = DRIFT_PAUSE, go(1), in.drift_state = DRIFT_NOT, in.drift_count = 1, in.drift_last = 50, go(8);
        check(g ? "combination of 3 (gentle)" : "combination of 3 (original)", closed == 3 && t.combo_total == 3 && t.combos == 1 && !t.n);
    }
    for (g = 0; g < 2; g++) {                            /* a waiting jump, then a two-wheel voided by a wall */
        begin(g), go(1), air(1), go(.2f), in.touching = 5, go(.3f), in.wall = 1, go(DT), in.wall = 0, in.touching = 15, go(6);
        check(g ? "void trick spares the waiting (gentle)" : "void trick takes the waiting (original)", got[TRICK_JUMP] == g);
    }
    begin(1), go(1), air(1), go(.2f), air(.5f), go(2);
    check("bounce within .5 s", got[TRICK_JUMP] == 1 && val[TRICK_JUMP] < 31);
    begin(1), go(1), two(2), go(.1f), two(.3f), go(3);
    check("two wheels again within .2 s is swallowed", got[TRICK_TWO] == 1);
    begin(1), go(1), in.touching = 0, go(1), in.resets = 1, in.safe = 4, go(DT), in.touching = 15, go(2);
    check("reset voids the jump", !got[TRICK_JUMP] && losses);
    begin(1), go(1), in.speed = 2, two(3), go(2);
    check("too slow", !got[TRICK_TWO] && !t.n);
    begin(1), in.race = 0, go(1), in.place = 1, two(3), air(1), go(3);
    check("no race: no events", !got[TRICK_TWO] && !got[TRICK_JUMP] && !got[TRICK_OVERTAKE] && !t.jumps);
    for (g = 0, ok = 1; g < 2; g++) {
        unsigned r = 1;
        begin(g);
        for (i = 0; i < 10000; i++) {
#define ROLL(n) ((int)((r = r * 1103515245u + 12345u) >> 16) % (n))
            if (!ROLL(15)) in.touching = ROLL(3) ? 15 : ROLL(16);
            if (!ROLL(40)) in.place = 1 + ROLL(8);
            if (!ROLL(30)) in.drift_state = ROLL(3);
            if (!ROLL(90)) in.drift_count++, in.drift_last = 10 + ROLL(500);
            if (!ROLL(500)) in.resets++;
            in.drift_points = (float)ROLL(300), in.wall = !ROLL(200), in.car = !ROLL(200), in.body = !ROLL(300), in.speed = ROLL(50) ? 30.f : 1.f;
            go(DT);
            ok &= t.n >= 0 && t.n <= TRICKS_MAX && abs_ok();
        }
    }
    check("10000 random steps, both ways", ok);
    return failed != 0;
}
