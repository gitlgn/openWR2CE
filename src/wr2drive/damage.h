/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what breaks on a car of World Racing 2 and what that does to it: the original's rules (docs/formats.md, "Damage").
 * Every part has 0 .. 100 %; it is felt from 50 % on. Knows neither files nor graphics. */
#ifndef WR2_DAMAGE_H
#define WR2_DAMAGE_H
#include <stdint.h>
#define WR2_BLOWS 4

/* the numbers of the game's damageSim.txt, in its order; what is not here is not used by the original either */
typedef struct {
    float cool, heat, over_revs, nitro, water_low, water_high, hot_motor;
    float drift, two_wheels, wear /* % a metre */, hot_tyre, tyre_grip, burst_slip;
    float brake_heat, brake_cool, hot_brake;
    float bottom, offroad;
    float hull, brake, springs, motor, gearbox, flaps, shifting;
} wr2_damage_rules;
extern wr2_damage_rules wr2_rules;
int wr2_damage_read(const char *text);                                   /* the whole file; NULL = the numbers the game comes with. How many it found */

/* a blow the body has had, for its looks. All in the car's axes */
typedef struct { float at[3] /* dm, from pos */, dir[3] /* length 1 */, hard /* change of speed there, dm/s */, along[3] /* how it slides along what it hits, m/s */; } wr2_blow;
typedef struct {
    int on /* 0 = nothing breaks */, offroad;
    float motor, gearbox, springs, body, brakes, tyre[4], worst_tyre;    /* % */
    float bad_motor, bad_gearbox, bad_springs, bad_body, bad_brakes;     /* 0 .. 1, how much it is felt */
    float total;                                                         /* %, what the career asks for */
    float heat /* of the engine */, brake_heat /* 0 .. 100 */, fade /* of the brakes */, slide[4] /* 0 .. 1, each tyre */, skid[4];
    float stutter, runs /* s the engine has little power, s until then */, pull /* a bent axle steers there: -1, 1 */;
    float time /* s of the race */;
    int burst, lost /* a bit for each wheel, gear */, nlost, dead;
    uint32_t chance;
    float high;                                          /* dm: pos is so far above the road; for the looks */
    int blows; wr2_blow blow[WR2_BLOWS] /* the last ones: number n in n % WR2_BLOWS */;
} wr2_damage;

void  wr2_damage_new(wr2_damage *h, int on, int offroad, uint32_t chance);
float wr2_damage_chance(wr2_damage *h);                                  /* 0 .. 1, the same on every computer */
void  wr2_damage_hit(wr2_damage *h, const float at[3], const float dv[3] /* dm/s */, const float along[3] /* m/s */);        /* in the car's axes */
float wr2_damage_felt(float part);
void  wr2_damage_mend(wr2_damage *h, float much /* % */);                 /* in the pits: the two worst parts by so much; once all are whole it is as new */
void  wr2_damage_sum(wr2_damage *h);                                     /* from the parts: how much each is felt, and the whole */
#endif
