/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - how the cars of World Racing 2 drive: own code, compared with the original piece by piece.
 * Knows neither files nor the scenery; it asks for the ground under a wheel. Lengths in dm, speeds in m/s, forces in N, angles in rad.
 * Wheels: 0 front left, 1 front right, 2 rear left, 3 rear right. */
#ifndef WR2_PHYSICS_H
#define WR2_PHYSICS_H
#include "../wr2car.h"
#include "damage.h"

typedef struct { float point[3], normal[3], grip /* 1 = asphalt */, roll /* what the ground holds back */; int marks /* tyres can get hot on it */; } wr2_touch;
typedef struct wr2_phys wr2_phys;
typedef int (*wr2_ask)(void *who, int wheel, const float from[3], const float to[3], wr2_touch *t);     /* 0 = nothing there */
typedef void (*wr2_body)(void *who, wr2_phys *c, float dt);                                             /* after the car has moved: does its body hit something? */

struct wr2_phys {
    /* the car */
    float mass, inertia[3] /* about right, up, forward */, centre[3], mount[2][3] /* half track, height, z; front, rear */, radius[2];
    float spring, damper, low, high /* travel, low < 0 */, stabilizer, front /* share of the weight */;
    float grip, grip_rear, slip[2], slip_less[2], back_force, drag;
    int drive /* 0 rear, 1 front, 2 all */, gears; float lock, ratio[9] /* reverse, 0, 1st .. */;
    float brakes_front /* ours: so much more of the braking there, less behind; 0 = as in the original */;
    float torque[22], torque_step, top_revs, clutch_most, flywheel, engine_brake;
    /* what the driver wants */
    float want_steer /* rad, to the right */, gas, brake, handbrake; int by_itself /* changes gears */, self_reverse /* the brake becomes reverse */, traction /* control */, plus /* the original's Arcade Plus: all wheels driven from the second gear on */, all /* they were in the last step */;
    /* how it is */
    float pos[3], m[3][3] /* columns right, up, forward */, vel[3], spin[3] /* about right, up and, the other way round, forward */;
    float old_pos[3], old_m[3][3];
    float travel[4], mean_travel[4], load[4], load_now[4], wheel[4] /* rad/s */, turn[4], last[4][3] /* where they touched */, normal[4][3];
    float ahead[4] /* speed over the ground in the wheel's direction */, wheel_vel[4][3];
    float steer, lock_to[2] /* left, right */, revs, mean_revs, clutch, shift_wait, shift_cut, power;
    float falls /* times the gravity */; int doubled /* in the air it falls twice as fast */, banked /* made for steep bends: higher, on harder springs */;       /* zones of the scenery change them */
    int gear /* -1 .. */, touching /* a bit for each wheel */, slips[4] /* 1 spins, 2 locked */, reversing; float air[3] /* how the air around it moves, m/s: behind others */, tow /* how much of that goes its way */;
    float nitro /* left, 1 = 13 s of it */; int boost /* it burns now; the driver's, taken back when there is none left */;
    wr2_damage hurt;
    int nscrapes; struct { float at[3], hard[3], normal[3], along[3]; } scrape[4];      /* where the body met something hard in this step, world: how much that changed its speed, m/s as the damage counts it, and how it slides along there */
    int held;                        /* traction control takes gas away just now */
};

void  wr2_phys_setup(wr2_phys *c, const wr2_car_data *d, float ease /* 0 .. 1, the game's slider between simulation and arcade */);
void  wr2_phys_ease(wr2_phys *c, const wr2_car_data *d, float ease);                           /* another place of the slider while it drives */
void  wr2_phys_stand(wr2_phys *c, const float pos[3], const float right[3], const float up[3], const float forward[3]);
void  wr2_phys_driver(wr2_phys *c, float steer, float gas, float brake, int handbrake);        /* -1 .. 1, 0 .. 1 */
int   wr2_phys_shift(wr2_phys *c, int by);                                                     /* gears by hand: 1 up, -1 down. 0 = there is none */
void  wr2_phys_wake(wr2_phys *c, const wr2_phys *lead, float share);                            /* before a step, after air = 0: what another car drags along; for each of them */
void  wr2_phys_step(wr2_phys *c, float dt, wr2_ask ask, wr2_body body, void *who);
void  wr2_phys_wear(wr2_phys *c, float dt);                                                    /* after each step: what wears down, heats up and breaks. Nothing while hurt.on is 0 */
/* pieces of it, for the body and for comparing */
void  wr2_phys_move(wr2_phys *c, float dt);                                                    /* from the old place to the new one */
void  wr2_phys_push(wr2_phys *c, int n, const float (*at)[3], const float (*force)[3], float dt);       /* at: in the world, from pos */
float wr2_phys_bounce(wr2_phys *c, const float at[3], const float normal[3]);                  /* off something solid; how hard, m/s */
typedef struct { float at[3] /* from pos */, normal[3] /* length 1 */, out[3] /* the way out of it */; int first /* the first triangle that is inside */; } wr2_dent;
int   wr2_phys_inside(const wr2_phys *c, const wr2_car_data *d, const float (*tri)[3][3], int n, wr2_dent *o);          /* what of these triangles is inside the car's simple body: how many of them, 0 = none */
float wr2_phys_collide(wr2_phys *c, const wr2_car_data *d, const float (*tri)[3][3], int n, float dt, int *which /* triangle, may be NULL */);      /* the car has moved: meets, bounces, moves on. How hard, m/s; < 0 = touched nothing */
int   wr2_phys_overlap(const wr2_phys *a, const wr2_car_data *da, const wr2_phys *b, const wr2_car_data *db, float at[3]);      /* do two cars touch, and where (world) */
float wr2_phys_crash(wr2_phys *a, const wr2_car_data *da, wr2_phys *b, const wr2_car_data *db);     /* a has moved: is put beside b, then they push each other. How fast they met, m/s; < 0 = did not touch */
float wr2_phys_torque(const wr2_phys *c, float revs, float gas);
int   wr2_phys_up(const wr2_phys *c);                    /* the next gear would pull harder than this one: the light on the rev counter */
#endif
