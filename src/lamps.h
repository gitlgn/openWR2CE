/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what the lamps of the cars light up. The game's models say where lamps are, where they look and in which colour (wr2_point); it draws
 * only a glow there. The light they throw is our own, for the modern look (docs/formats.md, "Lamps"). Knows neither graphics nor driving. */
#ifndef LAMPS_H
#define LAMPS_H
#include "wr2.h"
#define LAMPS 128                                        /* alight at once, the nearest */
#define LAMP_VIEWS 6                                     /* cars whose headlights throw shadows */
typedef struct { float at[3], dir[3], right[3], colour[3], reach /* dm */, glass /* its lens, dm */; int beam /* a headlight, else soft to all sides before it */; float apart /* a beam comes from two lamps, so far to the left and right of at, dm */; float cone /* cosine of half its opening - 1.001, 0 = soft */; int view /* number of its shadow map, -1 = none */; } lamp;
typedef struct { float at[3], right[3], up[3], fwd[3]; } lamp_view;          /* between the two headlights of a car */
typedef struct { int kind /* as in wr2_point */, main /* the one of its kind and side that lights up something; the others only shine themselves */, broken, stop /* only shines when braking */, joint /* of the car it sits on, -1 = none */; float at[3], ahead[3], colour[3], size, phase, lit; } car_lamp;
typedef struct { int n; car_lamp l[40]; } car_lamps;     /* points that lie together are one lamp */
typedef struct { float stop /* 0 .. 1 */; int reverse, left, right /* indicators, just now */, flash /* headlights up */; float siren /* s it still goes, 0 = off */; } lamp_state;

float lamps_flash(int kind, float phase, float lit, float siren, float *turn /* rad, where a lamp that turns looks now */);      /* 0 or 1: kinds 8 and 9 */
void lamps_make(car_lamps *c, const wr2_point *p, int n);
int  lamps_hit(car_lamps *c, const float at[3], float reach);                /* those nearer than that (in the car's axes) break: how many. NULL = all are whole again */
int  lamps_torn(car_lamps *c, uint64_t joints);         /* what has come loose goes dark */
int  lamps_dead(const car_lamps *c, const wr2_point *p);                     /* is this point's lamp broken? */
void lamps_begin(const float eye[3], const float fwd[3], float bright /* 1 = a dry day: what lamps throw far is lost in the sun and not reckoned; 0 = night */);
void lamps_car(const car_lamps *c, const float pos[3], const float axis[3][3], const lamp_state *s);
int  lamps_end(const lamp **l, const lamp_view **v, int *nviews);            /* stay until the next lamps_begin */
#endif
