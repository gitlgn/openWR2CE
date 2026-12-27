/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of the rules of N.I.C.E. 1's races (src/n1race.h): cc -Isrc -o n1race tools/n1race.c -lm */
#include <stdio.h>
#include "n1race.h"
static int g_faults;
static void is(const char *what, float got, float want, float near) { const int ok = fabsf(got - want) <= near; printf("%-52s %8.2f  (%g)%s\n", what, got, want, ok ? "" : "   WRONG"), g_faults += !ok; }
int main(void)
{
    {   float p[9] = {54, 0, 0, 30, 0, 100, 20, 0, 0}; int burst = 1, k; float t = 0;
        n1_pit_mend(p, &burst, 1 / 60.f);
        is("pits: a flat tyre at once", p[5], 0, 0), is("pits: burst gone", (float)burst, 0, 0);
        for (k = 0; k < 59; k++) n1_pit_mend(p, &burst, 1 / 60.f);
        is("pits: motor after a second", p[0], 44, .1f), is("pits: body after a second", p[3], 20, .1f);
        for (t = 1; n1_pit_mend(p, &burst, 1 / 60.f) && t < 100; t += 1 / 60.f) ;
        is("pits: all whole after (s)", t, 5.4f, .1f);
        is("pits: in at 3 points, 1800 units", (float)n1_pit_in(3, 1800 / 12.f), 1, 0), is("pits: not at 1600 units", (float)n1_pit_in(3, 1600 / 12.f), 0, 0), is("pits: not 6 points before", (float)n1_pit_in(6, 200), 0, 0);
    }
    {   n1_turbo t = {0, 1, 0, 0}; int k, first = -1; float v = 0; const float dt = 1 / 60.f;
        for (k = 0; k < 240; k++) { if (n1_turbo_step(&t, 1, 1, dt)) { v += n1_turbo_push(v) * dt; if (first < 0) first = k; } }
        is("turbine: takes hold after the driver's key (s)", first * dt, N1_TURBO_WAIT, .03f);
        is("turbine: 3.7 s of it, from a stand (km/h)", v * 3.6f, 27.34f * (4 - .3f) * 3.6f, 5);
        is("turbine: push below 111 m/s", n1_turbo_push(100), 27.34f, .01f), is("turbine: push at 130 m/s", n1_turbo_push(130), 2.825f, .05f);
        for (k = 0; k < 90; k++) n1_turbo_step(&t, 0, 1, dt);
        is("turbine: 1.5 s let go, spooled down", t.spool, 0, 0), is("turbine: off", (float)t.on, 0, 0);
        for (first = -1, k = 0; k < 90; k++) if (n1_turbo_step(&t, 1, 0, dt) && first < 0) first = k;
        is("turbine: a computer driver waits (s)", first * dt, 1, .03f);
    }
    if (g_faults) printf("%d faults\n", g_faults); else puts("all fine");
    return g_faults != 0;
}
