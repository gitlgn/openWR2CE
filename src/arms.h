/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the weapons of N.I.C.E. 2 by that game's rules (docs/formats.md, "Weapons"): what flies and lies about, whom it hits, what it does, and how
 * computer drivers use it. Knows no graphics, no physics and no files: it is told where all cars are and says what happens to them.
 * Lengths in dm, speeds in m/s. Nothing here depends on time or an earlier drive: replays reckon it again.
 * Two weapons of N.I.C.E. 1 that N.I.C.E. 2 lacks come on top (arms_n1), after opennice (game/n1arms.c): ball bearings and the crash barrier deflector. */
#ifndef ARMS_H
#define ARMS_H
#include "drive.h"
#include "ground.h"
enum { ARM_GATLING, ARM_OIL, ARM_NAILS, ARM_NAILGUN, ARM_SLICER, ARM_MINE, ARM_MISSILE, ARM_EMP, ARM_GRENADE, ARM_REPAIR, ARM_CARRERA, ARM_GROUND, ARM_ACDC, ARM_SHRINK, ARM_REMOTE, ARM_BUNGEE, ARM_STEERING, ARM_MOTOR, ARM_BRAKES, ARM_TURBO, ARM_COUNTER, ARM_NIGHT, ARMS };        /* that game's numbers; ACDC, REMOTE and NIGHT never worked there */
enum { ARM_BALLS = ARMS, ARM_DEFLECTOR, ARMS_ALL };    /* N.I.C.E. 1's. The deflector is never chosen or fired: it works by itself */
#define ARMS_BODIES (DRIVE_CARS + 16)                    /* the racers, then the traffic */
#define ARMS_SHOTS 96
typedef struct { int there, out /* drives no more */, flat /* 1 left, 2 right side */, finished; float pos[3] /* on the ground */, axis[3][3], vel[3], lo[3], hi[3] /* in its axes */, mass, hurt /* % */, tank, along /* m of the race */, road[3] /* the way of the road there, for the deflector; all 0 = not known */; int old /* N.I.C.E. 1's rules: its repair set (n1race.h) */; } arms_body;
typedef struct { int body, by, what /* ARM_ */, flat /* as above */, mends /* its tyres */; float at[3], dv[3] /* change of speed, where it was struck */, keeps /* so much of its speed */, spin /* rad/s about up */, hurt /* %, the body */; float heal /* % off every part of the damage (N.I.C.E. 1's repair set) */; } arms_hit;
typedef struct { int kind /* ARM_ of who fired it */; float pos[3], axis[3][3], age, left; } arms_shot;
enum { ARMS_FIRE, ARMS_BOOM, ARMS_SPARK, ARMS_BOUNCE, ARMS_ZAP, ARMS_TICK /* ammunition is out or no target */, ARMS_CUT, ARMS_WARN };
typedef struct { int what, kind, body /* who, -1 = nobody */; float at[3]; } arms_news;
void arms_start(const ground *g, int racers, float from /* s until they work */, int streets /* computer drivers go for the traffic, too */, int hunt /* death match */);
void arms_stop(void);
void arms_n1(int on, unsigned seed);                     /* right after arms_start: every racer has five loads of ball bearings and a deflector for five to ten hits (the seed decides; a replay needs the same) */
/* after arms_start (and arms_n1): what a car has, instead of the full load. shots[ARMS_ALL]: -1 = it has not got this one, else so many rounds (never anything
 * for ACDC, REMOTE and NIGHT). 0 .. ARMS-1 are N.I.C.E. 2's 22 weapons in the order of ARM_GATLING .. ARM_NIGHT; ARM_BALLS and ARM_DEFLECTOR are N.I.C.E. 1's,
 * of the deflector the number is the hits it can still turn aside. A car with shots in one of the two has it as with arms_n1, with or without that call */
void arms_load(int car, const int *shots);
void arms_left(int car, int *shots);                     /* shots[ARMS_ALL]: the same numbers as they are now */
int  arms_on(void);
void arms_fire(int car, int held, int turn /* 1 the next weapon, -1 the one before */);        /* before each step, for who is no computer driver */
void arms_self(int car, int on);                         /* the computer uses them */
void arms_step(const arms_body *b, int n, float time /* of the race, s */, float lap /* m, 0 = none */, float dt);
int  arms_hits(const arms_hit **h);                      /* of this step */
int  arms_told(const arms_news **q);                     /* likewise, for eye and ear */
int arms_working(int car, int arm);                       /* ARM_SLICER, ARM_GROUND, ARM_REPAIR: it is at work */
int arms_mending(int car);                               /* N.I.C.E. 1's repair set is at work on it */
const drive_hex *arms_spell(int body);                   /* what weapons do to its driving just now; NULL = nothing */
float arms_size(int body);                               /* 1 = as large as it is */
int  arms_shots(arms_shot *o, int most);
/* for the display */
typedef struct { int arm, count, full, busy /* it is at work */, wait /* s until the weapons work */, target /* body, -1 = none */, aims /* it needs one */, chased /* a missile follows */; float at[3]; int deflector /* hits it can still turn aside */; } arms_view;
void arms_look(int car, arms_view *v);
const char *arms_name(int arm);
void arms_give(int car, int arm);                        /* for tests: this one in its hands */
int  arms_struck(int body);                              /* who hit it within the last ten seconds, -1 = nobody */
#endif
