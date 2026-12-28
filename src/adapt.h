/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - how strong the opponents are in the next race, by the last five: World Racing 2's rule (docs/formats.md, "The career"). Knows nothing else. */
#ifndef ADAPT_H
#define ADAPT_H
#include <math.h>
#define ADAPT_LAST 5
static inline int adapt_within(int v) { return v < 40 ? 40 : v > 100 ? 100 : v; }
/* last: the oldest first, 0 = not driven yet; drove: % at which the opponents went in the race just over, old: what it was set to. Gives the new strength */
static inline int adapt_next(int last[ADAPT_LAST], int drove, int old)
{
    int i, low = 0, high = 0, n = 0, sum = 0;
    drove = adapt_within(drove);
    for (i = 0; i + 1 < ADAPT_LAST; i++) last[i] = last[i + 1];
    last[ADAPT_LAST - 1] = drove;
    if (last[0] < 40) {                                  /* not five yet: made up round this one */
        int d = 16;
        if (drove + d > 100) d = 100 - drove;
        if (drove - d < 40) d = drove - 40;
        last[0] = drove - d, last[1] = drove + d, last[2] = drove - d / 2, last[3] = drove + d / 2;
    }
    for (i = 1; i < ADAPT_LAST; i++) { if (last[i] < last[low]) low = i; if (last[i] > last[high]) high = i; }
    for (i = 0; i < ADAPT_LAST; i++) if (i != low && i != high) sum += last[i] - old, n++;
    return adapt_within(old + (int)floorf((float)sum / (1.414f * (float)n) + .5f));
}
#endif
