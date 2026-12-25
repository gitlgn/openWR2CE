/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a championship of one's own: which races, who has how many points, who starts where (docs/formats.md, "A championship of one's own").
 * Knows no graphics, no menu, no driving. */
#ifndef SERIES_H
#define SERIES_H
#define SERIES_RACES 12
#define SERIES_CARS 8
enum { SERIES_PLAN, SERIES_RUNS, SERIES_OVER };
enum { GRID_RESULT /* the last result, as in the original's career */, GRID_TURNED /* who leads starts last */, GRID_LOT, GRIDS };
#define SERIES_TABLES 2                                  /* points of World Racing 2, of N.I.C.E. 2 */
typedef struct { char scenery[32]; int track, laps; } series_race;
typedef struct {
    int n; series_race race[SERIES_RACES]; char car[32]; int paint, rivals, others /* as in menu_choice */, alike, light /* 1 .. 4, 0 = by turns */, rain /* 0 .. 2, 3 = by lot, 4 .. 6 = it changes during the race: WEATHER_... + 1 */, table, grid;       /* the plan */
    int state, at /* races driven */, seed; struct { int points, wins, place /* in the last race, 0 = none yet */, got /* there */; char name[24]; } car_[SERIES_CARS]; int cars;       /* how it stands; 0 = the player */
} series;
void series_new(series *s);
int  series_add(series *s, const char *scenery, int track, int laps);    /* 0 = full */
int  series_begin(series *s, int seed);                                  /* races without laps are left out; 0 = none is left */
int  series_light(const series *s, int race), series_rain(const series *s, int race);
void series_grid(const series *s, int cars, int *place);                 /* of the next race: where each car starts, from 1 on */
int  series_settle(series *s, const int *place, int cars);               /* 1 = that was the last race */
void series_order(const series *s, int *who);                            /* the first one first; equal points: the player, then who has won more */
int  series_save(const series *s, char *to, int size);                   /* its length */
int  series_load(series *s, const char *text);                           /* 0 = that is no such file: nothing changed */
#endif
