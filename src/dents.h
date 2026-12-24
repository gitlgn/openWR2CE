/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what blows do to the look of a car's body: dents and scratches, by the original's rules (docs/formats.md, "Damage").
 * Knows neither graphics nor driving. */
#ifndef DENTS_H
#define DENTS_H
#include "car.h"
#include "wr2drive/damage.h"
typedef struct { int n, seen /* blows so far */; wr2_mesh_vertex *was, *now; } dents;    /* how scratched a corner is: 0 .. 1 in the red of its colour */
int  dents_make(dents *d, const car_mesh *body);         /* copies it; 0 = no memory */
void dents_free(dents *d);
int  dents_follow(dents *d, const wr2_damage *h, float front, float rear /* the axles, dm before the middle */);       /* 1 = now has changed: new blows, or the car is as new again */
#endif
