/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what blows do to the look of a car's body: dents and scratches, by the original's rules (docs/formats.md, "Damage").
 * Knows neither graphics nor driving. */
#ifndef DENTS_H
#define DENTS_H
#include "car.h"
#include "wr2drive/damage.h"
typedef struct { float at[3], half[3] /* dm, the car's axes */; int joint /* it sits on, -1 = the body */; } dents_glass;
typedef struct {
    int n, seen /* blows so far */; wr2_mesh_vertex *was, *now /* how scratched a corner is: 0 .. 1 in the red of its colour */; uint8_t *joint /* of each corner, + 1 */; int16_t *pane /* the window it belongs to, -1 = none */;
    dents_glass glass[64]; int nglass; uint64_t broken; float moved[CAR_JOINTS] /* dm: the most that new blows bent each joint, for flaps_hurt */; const car *of;
} dents;
void dents_split(car *c, float most);                    /* before all else: cuts long edges of the body's sheet, dm, so that there is something to bend. It keeps its shape */
int  dents_make(dents *d, const car *c);                 /* copies its body, c must stay; 0 = no memory */
void dents_free(dents *d);
int  dents_follow(dents *d, const wr2_damage *h, float front, float rear /* the axles, dm before the middle */, uint64_t gone /* joints that are no longer there */, int strong /* 0 = as the original; 1 = deeper, and windows break */);       /* 1 = now has changed: new blows, or the car is as new again */
float dents_deep(const wr2_blow *b, float high, const float at[3]);          /* how far a blow bends the sheet at a place, dm */
#endif
