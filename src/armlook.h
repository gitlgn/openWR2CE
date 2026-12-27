/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see armlook.c */
#ifndef ARMLOOK_H
#define ARMLOOK_H
#include "arms.h"
#include "car.h"
enum { ARMLOOK_GUN = ARMS_ALL, ARMLOOK_RACK, ARMLOOK_MINES, ARMLOOK_ALL };   /* what a car of N.I.C.E. 1 carries: its machine gun, the rack at its rear, the mines on it */
/* kind: ARM_ or ARMLOOK_; old: a race of N.I.C.E. 1. Folders "" = that game is not there. 0 = no original has one. To be freed with car_free */
int  armlook_model(const char *nice2, const char *nice1, int old, int kind, car *c);
void armlook_mount(const car *on, int kind /* ARMLOOK_ */, float at[3]);      /* where it sits on that car, in the car's axes */
#endif
