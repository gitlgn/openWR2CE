/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - where a scenery has water, and how a car floats and sinks in it, by the original's rule. Places in dm, y up, speeds in m/s. Knows
 * neither graphics nor any car physics. */
#ifndef WATER_H
#define WATER_H
#include "loose.h"

typedef struct water water;
water *water_make(const wr2_scenery *s);          /* NULL = none there or no memory; s must stay */
void   water_free(water *w);
int    water_painted(const water *w);              /* 1 = that of N.I.C.E. 2, whose cars drive on the bottom: they float only by our own rules */
/* for the camera and such, not for cars: */
int    water_over(const water *w, const ground *g, const float p[3], float *level);   /* 1 = p is under water: *level = y of the surface. w NULL = 0 */
int    water_top(const water *w, float x, float z, float near_y, float *level);        /* surface nearest to near_y at x, z, no ground asked; for the camera and splashes */
/* all zero to start with, and again whenever the car is put somewhere else */
typedef struct { float used /* s of its 30 s of reserve gone */, under /* share of the body's height below the level */, deep /* dm the lowest of its six sides' middles is below the level: washes off the dirt */, level /* of the water it is in */, time /* s, for the swell */; int in /* the level is known */; } water_swim;
typedef struct { float at[3] /* on the surface */, hard /* 1/8 of the speed along + twice that up or down, m/s: the harder, the more drops */, size /* dm */; int n; float line[16][2] /* x, z on the level, evenly round the hull where the surface cuts it */; } water_splash;
/* one step of a car in or near water, after the caller has moved it. A surface that touches its box tells it the level; the level is kept until the
 * whole box is above it, so roads below it in tunnels stay dry. Changes c->vel and c->spin only. gravity: m/s2 the caller has pulled it down with in
 * this step, taken back while it swims. faster: 0 = as in the original, else the reserve goes (1 + faster) times as fast (ours: for a wreck).
 * 0 = no surface cuts the body, 1 = one does, 2 = and it has just struck the water; o (may be NULL) is filled for 1 and 2 */
int    water_float(const water *w, water_swim *s, loose_car *c, float gravity, float faster, float dt, water_splash *o);
#endif
