/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the set-up of a car, for each car its own. World Racing 2 has none; the idea, gears, springs with dampers and tyres and how far they go
 * are N.I.C.E. 2's (its window at F12), the rest is ours. Knows no driving, no graphics. docs/formats.md, "Set-up". */
#ifndef SETUP_H
#define SETUP_H
enum { SET_GEARS /* short .. long */, SET_SPRINGS /* soft .. hard */, SET_DAMPERS, SET_ROLL /* the bars against leaning */, SET_LOCK /* of the driven axles: open .. locked */, SET_BRAKES /* more at the rear .. at the front */, SET_TYRES /* TYRES_ */, SETS };
enum { TYRES_WEATHER /* what the road asks for at the start and in the pits */, TYRES_ROAD, TYRES_RAIN, TYRES_SNOW, TYRES };
#define SET_MOST 5                       /* each but the tyres: -5 .. 5, 0 = as built */
typedef struct { signed char at[SETS]; } setup;
int   setup_plain(const setup *s);                       /* as built, tyres by the weather */
int   setup_has(int what, int wr2);                      /* does a car of World Racing 2 (or else of N.I.C.E.) know that? */
void  setup_turn(setup *s, int what, int by);            /* in the menu */
float setup_times(const setup *s, int what);             /* SET_GEARS (the ratios), _SPRINGS, _DAMPERS, _ROLL: so many times as much; 1 = as built */
float setup_more(const setup *s, int what);              /* SET_LOCK, _BRAKES: so much more, 0 = as built */
/* for a replay: never 0, which is what a replay from before there were set-ups says: all cars on road tyres */
int   setup_bits(const setup *s);                        /* 27 bits */
int   setup_from(setup *s, int bits);                    /* 0 = these are none */
float tyres_hold(int tyres /* TYRES_, not _WEATHER */, int hard /* ground */, float wet /* 0 .. 1 */, float snow /* 0 .. 1: share of it that is snow */);       /* so many times the grip of road tyres on a dry one */
int   tyres_for(float wet, float snow);                   /* what the road asks for: TYRES_ */

/* all cars that are not as built */
#define SETUP_CARS 300
typedef struct { int n; struct { char car[32]; setup s; } car[SETUP_CARS]; } setup_book;
setup setup_of(const setup_book *b, const char *car);    /* as built if it is not there */
void  setup_keep(setup_book *b, const char *car, const setup *s);
int   setup_write(const setup_book *b, char *to, int size);        /* its length, 0 = no room */
void  setup_read(setup_book *b, const char *text);       /* lines that make no sense are left out; NULL = nothing */
#endif
