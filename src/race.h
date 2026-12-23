/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a race: countdown, laps, times, places, finish. Knows nothing of cars, files or graphics. Car 0 is the player. */
#ifndef RACE_H
#define RACE_H
#include "drive.h"
enum { RACE_NOTHING, RACE_COUNT /* another second of the countdown: see count */, RACE_LAP /* the player has another lap */, RACE_FINISH /* ... the last one */ };
typedef struct { int laps /* complete */, place, there /* over the line for the last time */; float time /* s; then the whole */, since /* the lap began */, last, best /* 0 = none */; double way; } race_car;
typedef struct {
    int cars, laps, on, count /* 3, 2, 1, 0 = go; more = not yet shown */; float lead /* s the others start earlier */, wait /* s until the player starts */, time /* s since then */, after /* s since the player's finish */; race_car car[DRIVE_CARS];
} race;
void race_start(race *r, int cars, int laps, float lead);
/* one step later: where each car is and how fast, m/s. One of the above */
int  race_step(race *r, const drive_spot *spot, const float *speed, float dt);
int  race_others_go(const race *r);
void race_order(const race *r, int *car);                /* the cars from the first place to the last */
#endif
