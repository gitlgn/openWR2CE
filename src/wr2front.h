/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what the menu of World Racing 2 knows: its texts in the player's language, the tracks, the cars (FrontEnd/WR2.ds, runtime.fxp). */
#ifndef WR2FRONT_H
#define WR2FRONT_H
#define FRONT_TEXTS 1300
typedef struct { int scenery /* 1 .. 6, front_scenery */, number, metres, direction /* 1 clockwise, 2 against it */; char map[40] /* its picture, below FrontEnd/Daten */; } front_track;
typedef struct { char code[32], maker[32], title[64]; int kw, hp, power_at, ccm, torque, torque_at, top, kg; float to_100; } front_car;
typedef struct { char *text[FRONT_TEXTS]; int ntracks, ncars; front_track track[256]; front_car car[160]; } wr2_front;
extern const char *const front_scenery[7];               /* the folder in Scenarios; [0] = none */
int wr2_load_front(const char *game, wr2_front *f);      /* 0 = failed. Texts in UTF-8, never NULL; cars by maker and name */
#endif
