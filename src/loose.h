/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - things that a car can knock over or push away: cones, beacons, signs, crates, parked cars. They move as in World Racing 2, by its
 * rules and numbers (docs/formats.md, "Things that give way"). Knows neither graphics nor any car physics. */
#ifndef LOOSE_H
#define LOOSE_H
#include "ground.h"
typedef struct {
    float pos[3] /* centre of mass, dm */, axis[3][3] /* right, up, forward */, lo[3], hi[3] /* its box, from pos along the axes */, vel[3] /* m/s */, spin[3] /* rad/s, in the world: a point r from pos moves with spin x r */, mass, inertia[3] /* about the axes, kg m2 */;
    int nhull, nfaces; const float (*hull)[3]; const uint16_t (*face)[3]; const float (*side)[3]; float struck[3], by[3] /* m/s: the hardest change of its speed by a thing in this step, and where */, from[3];     /* its body, if it has one: corners from there along the axes, triangles, outwards; nfaces 0 = the box */
} loose_car;
typedef struct loose loose;

int    loose_kind(const wr2_scenery *s, int kind);       /* does this kind of object give way? ground.c leaves these out */
loose *loose_make(wr2_scenery *s);                       /* s must stay; NULL = no memory */
void   loose_free(loose *l);
/* c: the car, already moved; only its speeds change if it hits something. NULL = none. How many things it touches. dt 0 = one more car in the same step, no time passes for the things */
int    loose_step(loose *l, const ground *g, loose_car *c, float dt);
extern int (*loose_level)(const ground *g, const float at[3], float *level);       /* is there water over a place, and its surface; NULL = never. Ours: they float */
extern int loose_strong;                                 /* 1 = they knock over each other: our own */
void   loose_show(loose *l, float t);                    /* writes their places into the scenery's objects: 0 = before the last step .. 1 = after it */
int    loose_heavy(const loose *l, int *from, float least /* kg */, float (*corner)[3], int most);        /* the next thing from number *from on (0 = the first) that weighs so much, where the game put it: its corners; how many, 0 = no more */
typedef struct { int kind /* of object */, bounced /* 0 = a car kicked it, 1 = it fell onto something */; float at[3], hard /* m/s */; } loose_bang;
int    loose_bangs(loose *l, loose_bang *o, int most);    /* what there was to hear since the last call */
typedef struct { int n, moved, awake; float fastest /* m/s */, lowest /* dm over the ground its middle is, of the moved ones */; } loose_count;
void   loose_look(const loose *l, const ground *g, loose_count *c);          /* for tests */
#endif
