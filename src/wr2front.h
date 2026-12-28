/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what the menu of World Racing 2 knows: its texts in the player's language, the tracks, the cars (FrontEnd/WR2.ds, runtime.fxp). */
#ifndef WR2FRONT_H
#define WR2FRONT_H
#define FRONT_TEXTS 1300
#define FRONT_MISSIONS 80
#define FRONT_RACES 160
#define FRONT_TRACKS 512
typedef struct { int scenery /* 1 .. 6, front_scenery */, number, metres, direction /* 1 clockwise, 2 against it */, kind /* 1 road, 3 partly unpaved, 4 off the road; 2 = of four tracks, meaning unknown */; char map[40] /* its picture, below FrontEnd/Daten */; int way /* it is a way of gates: that of this race in race[] */; const char *place /* the scenery's name for loading; the menu fills it */; } front_track;
typedef struct { char code[32], maker[32], title[64]; int kw, hp, power_at, ccm, torque, torque_at, top, kg, score /* the shop's price is made of it */; float to_100; } front_car;
typedef struct { char name[24], plate_text[16]; int colour, plate /* 1 .. 12 */; } front_driver;
/* the career, both from 1 on; texts by their number, times in 1/10 s, 0 = not asked. What the numbers do: career.c */
typedef struct { int name, points /* needed */, races, after /* the mission that opens it, 0 = the points */, event, cash, series /* cars in its championship */, failed, gold, silver, bronze, result /* what it pays: 1 medals, 2 a special test, 3 money */; } front_mission;
typedef struct {
    int headline, text, success, failed, mission, order /* from 1 */, scenery, number, open /* a way of gates, no closed track */, metres, laps, cars, start, lead, lead_metres, lead_from, mode /* 3 gates against the clock, 4 their seconds are given bit by bit, 5 likewise on a track */;
    int nitro /* % */, traffic /* % */, place, average, drifts, ahead, damage, total, lap, fast, fast_times, strength /* %, -1 = the player's setting */, event, init, bonus_row, same /* cars of the others: 1 as the player's, 2 like it, 0 = other */, carry; char car[32], other[5][32];
} front_race;
typedef struct { char *text[FRONT_TEXTS]; int ntracks, ncars, nmissions, nraces; front_track track[FRONT_TRACKS]; front_car car[160]; front_mission mission[FRONT_MISSIONS]; front_race race[FRONT_RACES]; int gold[FRONT_RACES] /* 1/10 s, the makers' time on a race's way of gates; not in front_race, which replays hold as it is */; } wr2_front;
extern const char *const front_scenery[7];               /* the folder in Scenarios; [0] = none */
int wr2_load_front(const char *game, wr2_front *f);      /* 0 = failed. Texts in UTF-8, never NULL; cars by maker and name */
int wr2_load_drivers(const char *game, front_driver *d, int room);       /* the opponents by name; how many */
#endif
