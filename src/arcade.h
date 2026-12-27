/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the arcade game of N.I.C.E. 2: four levels of races, points, the grid from the race before, new cars for places one to three,
 * weapons for class 9, a Hall of Fame of ten. Taken over from opennice (game/arcade.c; the rules: its docs/menus.md section 2).
 * The caller owns all of it in one struct; lots are drawn from a number in it. Knows no graphics, no menu, no driving. */
#ifndef ARCADE_H
#define ARCADE_H
#include "n2track.h"
#define ARCADE_DRIVERS 8                                 /* 0 = the player */
#define ARCADE_CARS 64
#define ARCADE_RACES 96                                  /* 4 levels of at most 24 */
#define ARCADE_TRACKS 64
#define ARCADE_FAME 10
#define ARCADE_TEXT 16384                                /* a saved game is never longer */
/* its two films, below the game's folder; no table names the second: ours */
#define ARCADE_FILM_START "DivAVIs/intarcad.avi"
#define ARCADE_FILM_OVER "DivAVIs/gameover.avi"
enum { ARCADE_UP = 1 /* next level */, ARCADE_OVER = 2, ARCADE_WON = 4 };
/* the race conditions of the original, in its numbering */
enum { ARCADE_DAY, ARCADE_NIGHT, ARCADE_RAIN, ARCADE_SNOW, ARCADE_FOG, ARCADE_EVENING, ARCADE_MORNING, ARCADE_SKIES };

typedef struct { char code[32] /* the folder in Autos */, title[48] /* UTF-8 */; int klass /* 9 = with weapons */, paints, power /* orders the winning */; } arcade_model;
typedef struct { int points /* of this level */, standing /* 1 .. 8 */, grid /* 1 .. 8: the place in the race before */; char name[24]; } arcade_driver;
typedef struct { char folder[24], level[24]; int conditions /* ARCADE_DAY ... */, done; } arcade_race;
typedef struct { char code[32]; int klass, need /* races among the first three */, open; } arcade_car;
typedef struct { char name[24]; int score; } arcade_score;
typedef struct {
    int on /* a game runs */, per /* races in a level, 3 .. 24 */, kind /* opponents: 0 all the player's car, 1 cars of the player's class */, laps /* 3 .. 24 */, strength /* 20 .. 100 %, as wished */;
    int next /* races driven */, level /* 0 .. 3 */, tops /* races among the first three */, score, nplan, ncars;
    unsigned lot;
    char name[24];
    arcade_driver driver[ARCADE_DRIVERS], after[ARCADE_DRIVERS] /* as the last race left the table, before a new level starts at zero */;
    arcade_race plan[ARCADE_RACES];
    arcade_car car[ARCADE_CARS];                         /* in the order in which they are won */
    arcade_score fame[ARCADE_FAME];                      /* outlives the games */
} arcade;

/* the next race, ready to start */
typedef struct {
    int race /* number in the plan: give it back with the result */, level;
    char scenery[32] /* "n2_Austria1" */; int track /* 1 .. 4: as it lies, the other way round, mirrored, both */, laps;
    int conditions /* ARCADE_DAY ... */, light /* 1 morning, 2 day, 3 evening, 4 night */, rain /* WEATHER_DRY, _LIGHT or _HEAVY */;
    struct { char car[32], name[24]; int paint, grid; } driver[ARCADE_DRIVERS];          /* 0 = the player */
    int strength, weapons;
} arcade_start;
typedef struct { int race, place[ARCADE_DRIVERS] /* by driver, from 1 */, given_up /* the player: counted as last */; } arcade_result;
typedef struct { int what /* ARCADE_UP, _OVER, _WON */, place, points /* got */, nfresh, fresh[ARCADE_CARS] /* numbers in car[] */; } arcade_news;

/* the cars of an installed N.I.C.E. 2 with what the game needs of them, by title; how many. The car "cheat" is left out */
int  arcade_read_cars(const char *game, arcade_model *m, int most);
void arcade_init(arcade *a);
/* a new game; per, kind, laps, strength of a are used, the Hall of Fame stays. others: the seven opponents' names, NULL or "" = ours.
 * tracks: of n2track_list. A problem or NULL */
const char *arcade_new(arcade *a, const char *player, const char *const *others, const n2track_entry *tracks, int ntracks, const arcade_model *m, int nm, unsigned seed);
int  arcade_open(const arcade *a, int race[3]);          /* the races that may be chosen: how many */
int  arcade_ways(const arcade *a, int way[4]);           /* the values of "track" the level allows: how many */
int  arcade_won(const arcade *a, const arcade_model *m, int nm, int *model /* ARCADE_CARS */);        /* the player's choice: by class, the weakest first */
/* pick: 0 .. 2 of arcade_open; model: of arcade_won; way: of arcade_ways. Changes nothing: the same question, the same answer. 0 = that may not be */
int  arcade_next(const arcade *a, const arcade_model *m, int nm, int pick, int model, int paint, int way, arcade_start *o);
int  arcade_done(arcade *a, const arcade_result *r, arcade_news *news);      /* 0 = no such race or places, nothing changed */
int  arcade_lost(const arcade *a);                      /* the game that ran is over and not won */
int  arcade_save(const arcade *a, char *to, int size);   /* its length, 0 = too small */
int  arcade_load(arcade *a, const char *text);           /* 0 = that is no such file: nothing changed. A damaged game is dropped, the rest kept */
#endif
