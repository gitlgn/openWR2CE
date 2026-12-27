/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - great moments: when a drift, a ride on two wheels, a jump or a crash is worth being shown again at once, after the original's rules
 * (docs/formats.md, "Great moments"), and where all cars were in the last seconds. Knows no graphics; the drive itself is not touched. */
#ifndef MOMENT_H
#define MOMENT_H
#include "drive.h"
#define MOMENT_CARS (DRIVE_CARS + 16 /* of the traffic */)
#define MOMENT_KEPT 5                                    /* s */
#define MOMENT_REST 30                                   /* s from one to the next */
enum { MOMENT_NONE, MOMENT_DRIFT, MOMENT_TWO, MOMENT_JUMP, MOMENT_CRASH };
typedef struct { int great /* MOMENT_: a trick that was better than usual was counted in this step */; float much /* its points, seconds or metres */; int touching /* a bit for each wheel */; float hit /* dm/s, the hardest blow in this step */, spin /* rad/s, about any axis */; } moment_in;
typedef struct { int kind; float wait /* s until it is shown */, last /* s since the last one */, crash /* s since its first blow, < 0 = none */, air, blows, turned, best[MOMENT_CRASH + 1] /* of this drive so far */; } moment;
void moment_clear(moment *m);                            /* a new drive */
int  moment_step(moment *m, const moment_in *q, float dt);     /* MOMENT_: show the last MOMENT_KEPT seconds now */
int  moment_drift(int points, int all, int count);       /* is this one worth it? all, count: with this one */
/* one step of all cars; a pose with resets 0 = there is none */
void moment_keep(const drive_pose *const *car, int n);
int  moment_kept(void);                                  /* steps */
const drive_pose *moment_pose(int step /* 0 = the oldest */, int car);
#endif
