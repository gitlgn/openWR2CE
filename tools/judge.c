/* SPDX-License-Identifier: GPL-3.0-or-later
 * Checks src/judge.c: gcc -Isrc tools/judge.c src/judge.c -lm && ./a.out */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "judge.h"
static int bad;
#define IS(what, x) ((x) ? (void)0 : (void)(bad++, printf("WRONG: %s\n", what)))
static float due(float a, float b, float most) { float d = b - a; if (d < 0) d += 1000; return d / (most < 20 ? most : 20); }
static float wide(char c) { (void)c; return 7; }
static judge_car car(float x, float z, float ax, float az, float speed) { judge_car c = {{x, 0, z}, {ax, 0, az}, {ax * speed, 0, az * speed}, speed, x, az >= 0 ? 1.f : -1.f}; return c; }
int main(void)
{
    const float dt = 1 / 60.f; judge j; judge_in q = {1, 0, 20, 20, -1, 0, 1000, due}; int p[JUDGE_KINDS], i, sum;
    judge_clear(&j), judge_wall(&j, 19, 20); for (sum = i = 0; i < 300; i++) judge_step(&j, &q, dt, p), sum += p[JUDGE_ERROR];
    IS("a light blow costs nothing", sum == 0);
    judge_wall(&j, 15, 20), judge_wall(&j, 15, 20); for (sum = i = 0; i < 300; i++) judge_step(&j, &q, dt, p), sum += p[JUDGE_ERROR];
    IS("30 m/s together: 2 points", sum == 2);
    judge_wall(&j, 300, 20); for (sum = i = 0; i < 300; i++) judge_step(&j, &q, dt, p), sum += p[JUDGE_ERROR];
    IS("4 at most", sum == 4);
    judge_wall(&j, 300, 5); IS("slow is no error", judge_step(&j, &q, 3, p) == 0);
    /* a cut: 200 m of the lap in 4 s over 80 m of grass */
    q.beyond = 5; for (i = 0; i < 240; i++) judge_step(&j, &q, dt, p);
    q.beyond = 0, q.along = 200, judge_step(&j, &q, dt, p); IS("6 s saved: 8 points", p[JUDGE_CUT] == 8);
    q.along = 950, q.beyond = 5; for (i = 0; i < 240; i++) judge_step(&j, &q, dt, p);
    q.beyond = 0, q.along = 150, judge_step(&j, &q, dt, p); IS("across the line as well", p[JUDGE_CUT] == 8);
    q.beyond = 5; for (i = 0; i < 240; i++) judge_step(&j, &q, dt, p);
    q.beyond = 0, q.along = 160, judge_step(&j, &q, dt, p); IS("just beside the road is no cut", p[JUDGE_CUT] == 0);
    q.beyond = 5; for (i = 0; i < 240; i++) judge_step(&j, &q, dt, p);
    q.beyond = 0, q.along = 400, q.resets = 1, judge_step(&j, &q, dt, p); IS("put back is no cut", p[JUDGE_CUT] == 0);
    {
        judge_car a = car(0, 0, 0, 1, 30), b = car(0, 40, 0, 1, 20), c = car(0, 40, 0, -1, 20), d = car(18, 2, 0, 1, 30), e = car(30, 0, 1, 0, 20);
        IS("the one behind", judge_blame(&a, &b) == 1 && judge_blame(&b, &a) == 2);
        IS("head on: the one against the track", judge_blame(&a, &c) == 2 && judge_blame(&c, &a) == 1);
        d.vel[0] = -5; IS("side by side: who comes over from the right", judge_blame(&a, &d) == 2 && judge_blame(&d, &a) == 1);
        d.vel[0] = 0, a.vel[0] = 5; IS("side by side: who comes over from the left", judge_blame(&a, &d) == 1 && judge_blame(&d, &a) == 2);
        IS("a tail into a flank: nobody", judge_blame(&a, &e) == 0);
        judge_clear(&j), judge_met(&j, 3, 20, &a, &b); for (sum = i = 0; i < 300; i++) judge_step(&j, &q, dt, p), sum += p[JUDGE_UNFAIR];
        IS("a hard push from behind: 2 points", sum == 2);
        judge_met(&j, 3, 20, &b, &a), judge_met(&j, 3, 20, &a, &b); for (sum = i = 0; i < 300; i++) judge_step(&j, &q, dt, p), sum += p[JUDGE_UNFAIR];
        IS("hit back at once is forgiven", sum == 0);
        judge_met(&j, 99, 20, &a, &b), judge_met(&j, -1, 20, &a, &b);
    }
    IS("grades", judge_grade(9) == 0 && judge_grade(10) == 1 && judge_grade(24) == 3 && judge_grade(55) == 10 && judge_grade(500) == 10);
    {
        judge_line l = {{0}}; int most = 0;
        for (i = 0; i < 100; i++) judge_say(&l, "a message"); IS("a full line stays whole", strlen(l.text) < JUDGE_LINE);
        for (i = 0; i < 100000 && (l.text[0] || l.solid > 0); i++) judge_moves(&l, dt, wide, 300), most = i; IS("it runs through and goes", !l.text[0] && l.solid <= 0 && most > 60);
    }
    printf(bad ? "%d wrong\n" : "all fine\n", bad);
    return bad;
}
