/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see setup.h */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <stdio.h>
#include <string.h>
#include "setup.h"

int setup_plain(const setup *s) { int i; for (i = 0; i < SETS; i++) if (s->at[i]) return 0; return 1; }
int setup_has(int what, int wr2) { return wr2 || (what != SET_ROLL && what != SET_LOCK && what != SET_BRAKES); }      /* N.I.C.E. 2's physics brakes the car as a whole and knows neither the others */
void setup_turn(setup *s, int what, int by)
{
    if (what == SET_TYRES) s->at[what] = (signed char)((s->at[what] + by + TYRES) % TYRES);
    else if (what >= 0 && what < SETS && s->at[what] + by >= -SET_MOST && s->at[what] + by <= SET_MOST) s->at[what] = (signed char)(s->at[what] + by);
}
float setup_times(const setup *s, int what)
{
    const float x = s->at[what] / (float)SET_MOST;       /* as far as N.I.C.E. 2's go, which knows five places of each */
    return what == SET_GEARS ? 1 / (1 + .25f * x) : what == SET_SPRINGS ? 1 + .5f * x : what == SET_DAMPERS ? 1 + .8f * x : what == SET_ROLL ? 1 + .9f * x : 1;
}
float setup_more(const setup *s, int what) { const float x = s->at[what] / (float)SET_MOST; return what == SET_LOCK ? .6f * x : what == SET_BRAKES ? .3f * x : 0; }

int setup_bits(const setup *s)
{
    int i, v = 0;
    for (i = 0; i < SET_TYRES; i++) v |= (s->at[i] & 15) << 4 * i;
    return v | (s->at[SET_TYRES] ? s->at[SET_TYRES] : 3) << 24;
}
int setup_from(setup *s, int bits)
{
    int i, ok = bits >= 0 && bits < 1 << 26 && (bits >> 24 || !bits);
    memset(s, 0, sizeof *s);
    for (i = 0; i < SET_TYRES; i++) { const int v = (bits >> 4 * i & 15) - (bits >> 4 * i & 8) * 2; ok &= v >= -SET_MOST && v <= SET_MOST, s->at[i] = (signed char)v; }
    s->at[SET_TYRES] = bits >> 24 == 0 ? TYRES_ROAD : bits >> 24 == 3 ? TYRES_WEATHER : (signed char)(bits >> 24 & 3);
    if (!ok) memset(s, 0, sizeof *s);
    return ok;
}
float tyres_hold(int rain, int hard, float wet) { return rain ? hard ? .92f - .09f * wet : 1 - .07f * wet : 1 - (hard ? .25f : .15f) * wet; }

static int low(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int same(const char *a, const char *b) { while (*a && low(*a) == low(*b)) a++, b++; return low(*a) == low(*b); }       /* the names of folders: large or small letters are the same */
static int find(const setup_book *b, const char *car) { int i; for (i = 0; i < b->n; i++) if (same(b->car[i].car, car)) return i; return -1; }
setup setup_of(const setup_book *b, const char *car) { static const setup plain; const int i = find(b, car); return i < 0 ? plain : b->car[i].s; }
void setup_keep(setup_book *b, const char *car, const setup *s)
{
    int i = find(b, car);
    if (setup_plain(s)) { if (i >= 0) b->car[i] = b->car[--b->n]; return; }
    if (i < 0) { if (b->n == SETUP_CARS || !car[0] || strlen(car) >= sizeof b->car[0].car || strpbrk(car, "\r\n\t")) return; i = b->n++, strcpy(b->car[i].car, car); }
    b->car[i].s = *s;
}
/* a line for each car: its numbers, then its name, which may have spaces */
int setup_write(const setup_book *b, char *to, int size)
{
    int i, k, n = snprintf(to, (size_t)size, "openwr2ce setups 1\n");
    for (i = 0; i < b->n && n < size; i++) {
        for (k = 0; k < SETS && n < size; k++) n += snprintf(to + n, (size_t)(size - n), "%d ", b->car[i].s.at[k]);
        if (n < size) n += snprintf(to + n, (size_t)(size - n), "%s\n", b->car[i].car);
    }
    return n < size ? n : 0;
}
void setup_read(setup_book *b, const char *t)
{
    b->n = 0;
    if (!t || strncmp(t, "openwr2ce setups 1", 18)) return;
    while ((t = strchr(t, '\n'))) {
        int v[SETS], at = 0, k, ok; char name[32] = ""; setup s;
        ok = sscanf(++t, "%4d %4d %4d %4d %4d %4d %4d %n", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &at) == SETS && at;
        for (k = 0; ok && k < SETS; k++) ok = k == SET_TYRES ? v[k] >= 0 && v[k] < TYRES : v[k] >= -SET_MOST && v[k] <= SET_MOST, s.at[k] = (signed char)v[k];
        if (!ok) continue;
        k = (int)strcspn(t + at, "\r\n");
        if (k > 0 && k < (int)sizeof name) memcpy(name, t + at, (size_t)k), name[k] = 0, setup_keep(b, name, &s);
    }
}
