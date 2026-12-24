/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - parts of a car that come loose, swing and fall off, by the original's rules (docs/formats.md, "Loose parts"), and what lies about afterwards.
 * Knows neither graphics nor driving. */
#ifndef CRASH_H
#define CRASH_H
#include "car.h"
#include "ground.h"
#define CRASH_BITS 96                                    /* parts lying about at once; the oldest goes for a new one */
typedef struct { int state /* 0 shut, 1 swings, -1 gone */; float hurt, turn[3], spin[3] /* about its own axes, rad, rad/s */; float was[3] /* m/s, its hinge */; } flap;
typedef struct { flap f[CAR_JOINTS]; int fresh; float pos[3], axis[3][3], turns[3]; uint64_t open /* a bit for each that swings */, gone; } flaps;
typedef struct { int owner /* whose part it is */, joint, still; float pos[3] /* its middle, dm */, turn[3][3] /* columns: the car's axes when it was built */, vel[3] /* m/s */, spin[3], half[3], middle[3] /* in the car */, mass, rest, age; } crash_bit;
typedef struct { float at[3], hard /* m/s */, size /* dm */; } crash_bang;
typedef struct { float pos[3], axis[3][3], vel[3], lo[3], hi[3]; } crash_car;

extern int crash_strong;                                 /* 0 = as the original, 1 = more of everything: our own */
void flaps_clear(flaps *f);                              /* all shut */
void flaps_hurt(flaps *f, const car *c, const float *moved /* dm, how far this blow bent each joint's sheet; cleared */, float factor);
/* one step. pos, axis of the car as in drive.h; body: %, its damage. What falls off now goes among the bits */
void flaps_step(flaps *f, const car *c, int owner, const float pos[3], const float axis[3][3], int jumped /* it was put elsewhere */, float body, float dt);
void flaps_place(const flaps *f, const car *c, int joint, float m[3][4]);              /* car -> car, one row each for x, y, z */
void bits_clear(int owner /* -1 = all */);
void bits_step(const ground *g, const crash_car *car, int ncars, float dt);
int  bits_show(int i, float back /* s ago */, float at[3][4], int *owner, int *joint);                         /* 0 = there is none; i < CRASH_BITS */
int  bits_bangs(crash_bang *b, int most);                /* since the last call */
#endif
