/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the traffic of World Racing 2: the net of streets of a scenery (Traffic/Streets/) and what its cars are like
 * (Traffic/<name>/). Formats: docs/formats.md. Knows neither graphics nor driving. Lengths in dm. */
#ifndef WR2STREETS_H
#define WR2STREETS_H
#include "wr2car.h"

typedef struct { float side[2] /* of each lane, to the right of the line */; int marked /* the second lane is that of the others */, lanes; } wr2_lanes;
typedef struct { float pos[3], ahead[3]; } wr2_street_node;
typedef struct { int lanes; float speed /* m/s */, from /* 0 .. 1 of the street */; } wr2_street_part;
typedef struct { int street; unsigned tracks /* a bit for each track of the scenery on which it counts */; } wr2_yield;
enum { STREET_JUNCTION = 1 /* a way across one */, STREET_CLOSED = 2, STREET_RIGHT = 16 /* cars show that they turn */, STREET_LEFT = 32 };
typedef struct {                                         /* one direction from node to node */
    int from, to, part, nparts; float out, in /* how long the tangents are */, length;
    int weight, flags, other /* the opposite direction, -1 = none */, before /* the street that leads here, -1 = none */, next, nnext /* where it goes on: numbers of streets in a row */, yield, nyields /* whom to let pass */;
} wr2_street;
typedef struct { char name[32], horn[32], siren[32]; float pace /* times the speed of the street */, siren_for /* s */; } wr2_street_car;
typedef struct {
    wr2_lanes *lane; wr2_street_node *node; wr2_street *street; wr2_street_part *part; wr2_yield *yield; int nlanes, nnodes, nstreets, nparts, nyields;
    int cars; float seen, beam, solid /* how far around the players */; int city /* both lanes are equally fast */; wr2_street_car model[24]; int nmodels;
} wr2_streets;

void wr2_streets_rings(int on);                          /* ours: Hockenheim and the test centre have a net, but no list of cars; on = they get Italy's */
int  wr2_load_streets(const char *game, const char *scenery, wr2_streets *s, char *why, int nwhy);      /* 0 = no traffic there, or damaged */
void wr2_free_streets(wr2_streets *s);
void wr2_street_at(const wr2_streets *s, int street, float t, float pos[3], float along[3] /* by t */, float bend[3] /* by t twice; may be NULL */);
const wr2_street_part *wr2_street_part_at(const wr2_streets *s, int street, float t);

typedef struct {
    wr2_car_data body;                                   /* its simple body, mass and inertia, wheels, gears; the rest is 0 */
    float low, high /* travel of the springs */, spring, damper, front /* share of the weight */, torque[17] /* Nm at 0, 1000 .. */, drag_of_revs, flywheel, clutch_most, ratio[9] /* reverse, 0, 1st .. */, lamp[2][3] /* rear, front */;
    char wheel[32], sound[32]; float sound_revs;
} wr2_traffic_data;
int wr2_traffic_facts(const char *game, const char *name, wr2_traffic_data *d, char *why, int nwhy);
#endif
