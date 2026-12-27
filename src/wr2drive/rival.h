/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the driver of a computer car of World Racing 2: finds its place on the track, looks ahead, steers, brakes. After the original's rules
 * and numbers; how it gets past others is our own (docs/formats.md, "Computer drivers"). Knows neither files nor graphics. */
#ifndef WR2_RIVAL_H
#define WR2_RIVAL_H
#include "physics.h"

typedef struct { int n; float length, length_ideal; wr2_node *node /* one more than n: the first again */; float *radius; } wr2_track;
int   wr2_track_make(wr2_track *t, const wr2_node *node, int n);         /* as from wr2_load_track; copies. 0 = not a track */
void  wr2_track_free(wr2_track *t);

typedef struct {
    int at; float part /* of the way to the next point */, along /* dm */, along_ideal, offset /* to the right of the middle, dm */, ideal, left, right, island, pos[3], m[3][3], line[3][3] /* right, up, forward: of the road, of the ideal line */;
    int laps;
} wr2_spot;
void  wr2_track_find(const wr2_track *t, const float pos[3], wr2_spot *s);                      /* s: the place before, or at < 0 */
void  wr2_track_put(const wr2_track *t, float along, float offset /* > 1e6 = ideal line */, float pos[3], float forward[3]);
/* how fast it is for what lies ahead, 1 = just as fast as each place can be passed if it brakes from now on (late: s from now on). vel: m/s; grip: 1 = 1 g; nodes: how far it looked */
float wr2_track_haste(const wr2_track *t, const wr2_spot *s, const float vel[3], float grip, float late, int *nodes);
float wr2_track_gap(const wr2_track *t, const wr2_spot *from, const wr2_spot *to);              /* dm ahead, < 0 = behind; the shorter way round */

typedef struct { const wr2_spot *spot; float speed /* along the track */, half[2] /* width, length, dm */; int ghost, stranger /* takes no part in the race */; } wr2_other;
typedef struct {
    float base, strength /* .4 .. 1 */, tyre /* 1 = the grip the original reckons with */; int favoured /* everything as in the original: more grip, rubber band */;
    float limit, demand, brake, gas, tired, slide, blend, target, turn, still, lost, mark; int marked, swerve, side, side_of; float boost, boost_least, boost_wait, boost_late /* s left */; int boosts /* so often since the last fill */; unsigned dice; int may_boost;
    float wait;                                          /* m/s it plans at most, 0 = as fast as it can: N.I.C.E. 2's opponents wait for a player far behind */
    float haste, late; int looked;                       /* see wr2_track_haste */
    int pit /* a stop in N.I.C.E. 1's pit lane, set by drive.c: 1 = no faster than pit_speed, 2 = and pit_at across */; float pit_speed /* m/s, 0 = stand */, pit_at /* dm right of the middle */;
    int turbine /* set by drive.c: here a Hellcat of N.I.C.E. 1 uses its turbine */;
    int reset;                                           /* it does not get on: put it back, then set this to 0 */
} wr2_rival;
void  wr2_rival_start(wr2_rival *r, float strength, int favoured);
/* sets what the driver of c wants; go 0 = waits for the start. other: all cars, me = its own number */
void  wr2_rival_think(wr2_rival *r, wr2_phys *c, const wr2_track *t, const wr2_other *other, int n, int me, int go, float dt);
void  wr2_rival_boost(wr2_rival *r, wr2_phys *c, int behind /* how many cars it has behind it */, float dt);      /* after thinking: nitro now? */
void wr2_rival_aid(wr2_rival *r, wr2_phys *c, const wr2_track *t, const wr2_spot *s, int full);          /* the original's brake assist: no more gas than the computer would give; full: brakes as it would */
void  wr2_rival_band(wr2_rival *r, float ahead_of_player /* m */, int between, int last /* the player has 500 m to go: nobody gets stronger than its own */, float dt);       /* the original's rubber band */
#endif
