/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a race: countdown, laps, times, places, finish. Knows nothing of cars, files or graphics. Car 0 is the player. */
#ifndef RACE_H
#define RACE_H
#include "drive.h"
enum { RACE_NOTHING, RACE_COUNT /* another second of the countdown: see count */, RACE_LAP /* the player has another lap */, RACE_FINISH /* ... the last one */, RACE_GATE, RACE_OUT /* its time has run out */ };
enum { RACE_LAPS, RACE_KNOCK /* at the end of each lap the last one drops out */, RACE_FLEE /* fox hunt: the player is the fox */, RACE_CHASE /* ... or one of the hunters */, RACE_DEATH /* the last one who still drives */, RACE_RUSH /* who stops the most of the traffic within RACE_LIMIT */, RACE_KINDS };
#define RACE_HEAD 15.f                                   /* s the fox starts before the hunters */
#define RACE_CAUGHT 30.f                                 /* s it may be behind one of them */
#define RACE_LIMIT 180.f
typedef struct { int laps /* complete */, place, there /* over the line for the last time */; float time /* s; then the whole */, since /* the lap began */, last, best /* 0 = none */; double way; int dropped /* knocked out: the how manieth, 0 = still in it */, score /* cars of the traffic */, wreck; } race_car;
typedef struct { float pos[3], ahead[3] /* length 1 */, reach /* dm */, gives /* s */, m[9] /* for the eye: columns right, up, forward */, half /* dm, on a track: from pos to the borders of the road, where its two posts stand; 0 = one post in the middle */; } race_gate;
typedef struct {
    int told /* a bit for each car that another computer counts for */; int kind, fox /* which car, -1 = none */, won /* 1 the player's side, -1 the other; 0 = nobody yet, or a race where places count */; int news /* 1 + who was wrecked since the last step */; float fled /* s the fox is not the first */;
    int knock /* set by race_kind */, still /* so many are in it */, fell /* the car that dropped out in this step, -1 = none */; int cars, laps, on, out /* the time ran out, or the car is a wreck */, count /* 3, 2, 1, 0 = go; more = not yet shown */; float late[DRIVE_CARS] /* s each starts after the first ones */, wait /* s until the player starts */, time /* s since then */, after /* s since the player's finish */; race_car car[DRIVE_CARS];
    const race_gate *gate; int ngates, at /* the next one */, last /* it is the finish */, timed /* the clock must not run out */; float left /* s */, side;
    float bar /* a lap record to beat, s, 0 = none is watched */, beat /* the player's lap that has beaten it, 0 = none; for the caller to take and set to 0 */;
} race;
void race_bar(race *r, float bar);                       /* after race_start: watch for a lap record, s (.bar, .beat) */
void race_start(race *r, int cars, int laps, const float *late /* NULL = all together */);
void race_kind(race *r, int kind);                       /* after race_start, whose head start has to fit: race_late */
float race_late(int kind, int place);                    /* s the car on that place of the grid, 1 = in front, starts after the first */
void race_told(race *r, int car, int laps, int there, int out, float time, float last, float best);       /* in the LAN: its own computer counts for it. Before race_step */
void race_wreck(race *r, int car);                       /* it drives no more; as often as one likes */
void race_gates(race *r, const race_gate *g, int n, int last, float left /* s; < 0 = as long as it takes */);        /* after race_start; g stays the caller's */
int  race_through(race *r, const float pos[3], float dt);/* after race_step: where the player's car is */
/* one step later: where each car is and how fast, m/s. One of the above */
int  race_step(race *r, const drive_spot *spot, const float *speed, float dt);
void race_lost(race *r);                                 /* the player's car drives no more: out, but the others race on */
int  race_goes(const race *r, int car);                  /* may this one? */
void race_order(const race *r, int *car);                /* the cars from the first place to the last */
#endif
