/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - check of the opponents' strength from race to race (src/adapt.h): cc -Isrc -o adapt tools/adapt.c -lm */
#include <stdio.h>
#include "adapt.h"
static int g_faults;
static void is(const char *what, int got, int want) { printf("%-44s %4d  (%d)%s\n", what, got, want, got == want ? "" : "   WRONG"), g_faults += got != want; }
int main(void)
{
    int a[5] = {0}, b[5] = {0}, c[5] = {50, 90, 60, 70, 80}, d[5] = {0}, i, k, s;
    is("first race, driven as set", adapt_next(a, 70, 70), 70), is("the list then: 1", a[0], 54), is("2", a[1], 86), is("3", a[2], 62), is("4", a[3], 78), is("5", a[4], 70);
    is("first race, 10 stronger", adapt_next(b, 80, 70), 77);
    is("the oldest goes, best and worst do not count", adapt_next(c, 100, 70), 77), is("the oldest now", c[0], 90), is("the newest", c[4], 100);
    is("never above 100", adapt_next(d, 140, 100), 100), is("no room above: all the same", d[0], 100);
    for (s = 40, i = 0; i < 30; i++) s = adapt_next(d, 100, s);
    is("always the strongest: ends at", s, 100);
    for (i = 0; i < 30; i++) s = adapt_next(d, 40, s);
    is("always the weakest: ends at", s, 40);
    for (k = -50; k < 200; k++) for (i = -50; i < 200; i++) { int e[5] = {i, k, 0, 300, -9}; s = adapt_next(e, k, adapt_within(i)); if (s < 40 || s > 100) g_faults++; }
    puts(g_faults ? "FAULTS" : "all fine");
    return g_faults != 0;
}
