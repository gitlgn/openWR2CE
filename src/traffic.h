/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the traffic of World Racing 2: a few cars that drive on the net of streets around the players, by the original's rules
 * (docs/formats.md, "Traffic"). Knows no graphics. Lengths in dm, speeds in m/s. */
#ifndef TRAFFIC_H
#define TRAFFIC_H
#include "drive.h"
#include "ground.h"
#include "wr2streets.h"
#include "wr2drive/physics.h"
#define TRAFFIC_MOST 16

typedef struct { float pos[3], ahead[3], vel[3], front, rear /* how far it reaches from pos */; } traffic_racer;
typedef struct { int there, brakes, signs /* indicators that are lit just now: 1 left, 2 right */, model /* number in the list of the scenery */; float horn /* 1 = it sounds now */, siren /* s left; police, ambulances, tow trucks after somebody has run into them */, revs, gas, vel[3]; drive_pose pose; } traffic_view;

/* reads what it needs for a scenery and chooses the cars; percent of the original's number. How many cars; 0 = none, why says if something is missing */
int  traffic_open(const char *game, const char *scenery, int percent, char *why, int nwhy);
void traffic_close(void);
int  traffic_cars(void);
const wr2_traffic_data *traffic_facts(int car, const wr2_street_car **model);
void traffic_start(const ground *g, int track, const traffic_racer *r, int n);       /* puts them on the streets; g must stay */
void traffic_step(const traffic_racer *r, int n);       /* 1 / DRIVE_RATE s, after the players' cars */
void traffic_wet(float wet, float snow /* share of it; then they have snow tyres */);                             /* ours: how wet the road is, 0 .. 1: they brake earlier and hold less, on road tyres. < 0 = makes no difference, as in the original */
extern const drive_strangers traffic_strangers;          /* for drive_with: the players' cars and they push each other, opponents drive around them */
void traffic_breaks(int on);                             /* ours: they get dents, and one that has had too much stays where it is. From the next time a car is put on the street */
const wr2_damage *traffic_damage(int car);
void traffic_struck(int car, const float at[3], const float dv[3] /* m/s */, float keeps /* of its speed */, float hurt /* % */, int stops /* it drives no more */);       /* by a weapon */
int  traffic_stopped(int car);                           /* somebody has seen to it that it drives no more */
void traffic_look(int car, traffic_view *v);
typedef struct { int there, solid, asleep, waits, street, lane, resets; float far /* from the nearest player */, speed, allowed, aside /* from the line it wants to drive on */, up; } traffic_state;
void traffic_check(int car, traffic_state *s);           /* for tests */
#endif
