/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the league career of N.I.C.E. 1: three leagues, a season of races for points and money, a shop, duels, a last chance to move up.
 * The rules are the original's, found out by reading its program; what is ours says so (local notes). Prices, prizes, lap times and the names of
 * the drivers are read from the installed game (n1book_read); without it own ones stand in. Car 0 is the player.
 * Knows no graphics, no menu, no driving, no files. */
#ifndef N1CAREER_H
#define N1CAREER_H
#include <stddef.h>
#include <stdint.h>
#define N1C_CARS 8
#define N1C_RACES 12
#define N1C_TRACKS 24                                    /* 12 of the game, then 12 of the TRACK PACK (German ALL IN ONE only) */
#define N1C_PEOPLE 40
#define N1C_PIECES 63                                    /* of a puzzle */
#define N1C_LEVELS 5
#define N1C_CLIPS 6
/* films wanted: 1 .. 55 the helicopter pilot's, these, and N1C_FILM_SHOP + good */
enum { N1C_FILM_IMPALA = 101, N1C_FILM_HELLCAT, N1C_FILM_END, N1C_FILM_DRUNKEN, N1C_FILM_REPAIR, N1C_FILM_SHOP = 200 };
enum { N1C_IMPALA, N1C_MUSTANG, N1C_HELLCAT, N1C_LEAGUES };
/* what the shop has: five parts in levels, the next level of all five at once, then what is fitted once and loaded */
enum { N1C_ENGINE, N1C_BRAKES, N1C_TYRES, N1C_BODY /* stronger, heavier */, N1C_SPRINGS, N1C_PARTS, N1C_SET = N1C_PARTS,
       N1C_NITRO, N1C_OIL, N1C_BALLS, N1C_NAILS, N1C_MINES, N1C_GUN, N1C_EMP, N1C_ROCKETS, N1C_BARRIER, N1C_SUCTION, N1C_SLASHER, N1C_REPAIR, N1C_GOODS };
#define N1C_FITTED (N1C_GOODS - N1C_NITRO)               /* 12; an index into load is good - N1C_NITRO */
enum { N1C_NO_ARM = -1 };                               /* n1career_arm: tuning parts and nitro are the car's own */
enum { N1C_PRICES = 1, N1C_PRIZES = 2, N1C_TIMES = 4, N1C_NAMES = 8, N1C_RECORDS = 16 };
/* lap records, one place each: per league and track one of the test drives and one of the league's races (0, 1 of the last index).
 * Duels and the qualification set none. ms 0 = none */
typedef struct { int ms; char name[64]; } n1record;
typedef struct { n1record r[N1C_LEAGUES][N1C_TRACKS][2]; } n1records;
typedef struct {
    int from;                                            /* N1C_PRICES ..: that much comes from the game */
    struct { int price[N1C_LEAGUES], clip /* rounds, 0 = always ready, five uses */, round /* price of one */; } good[N1C_GOODS];
    int prize[N1C_LEAGUES][3], limit[2][3][N1C_TRACKS] /* ms, the lap to move up from league 0, 1 by strength; 0 = unknown */;
    char name[N1C_PEOPLE][64];                           /* UTF-8, First "Nick" Last */
    n1records record;                                    /* those the game comes with, the 12 tracks of its own */
} n1book;

enum { N1C_PLAN, N1C_SEASON, N1C_OVER /* the season: n1career_offers, _choose */, N1C_QUALIFY /* that race is next */, N1C_DONE /* the career */ };
enum { N1C_FULL, N1C_FIRST, N1C_SECOND, N1C_PACK /* as FULL on the TRACK PACK */, N1C_OWN, N1C_PLANS };
enum { N1C_BY_LOT, N1C_DAY, N1C_NIGHT };
enum { N1C_STAY = 1, N1C_UP = 2, N1C_TRY /* the qualification */ = 4, N1C_END = 8 };
typedef struct { int who /* 0 .. 39, the player -1 */, paint, points, cash, part[N1C_PARTS], load[N1C_FITTED] /* -1 = not fitted */, hurt /* 1/100 % */, place /* in the last race, before the first: on the grid */, wins; } n1driver;
typedef struct { int track, light /* N1C_BY_LOT .. */, place /* the player's, 0 = not yet driven */, cash, points, fast; } n1event;
typedef struct {
    /* the player's wishes: league and plan before _begin, the others any time */
    int league, plan, strength /* 0 .. 2 */, laps /* 5 .. 20 */, arms /* 1 those that lie on the road, 2 those that shoot are allowed; 0 = neither, no tyre slashers either */, fierce /* weapons do 2.5 times the damage */, paint, pace /* %, ours: so much time to qualify; 100 = the original's */;
    int state, at /* races driven */, n, seed, season /* the how manieth */, ready /* the others have been shopping */, pieces, solved, score /* of the seasons before */, duels, titles;
    n1event race[N1C_RACES]; n1driver car[N1C_CARS];
    int nclip, clip[N1C_CLIPS];                          /* wanted on screen, oldest first: see n1career_clip_next */
} n1career;

enum { N1C_LEAGUE, N1C_DUEL, N1C_LIMIT /* the qualification */, N1C_TEST };
typedef struct {
    int car /* index into n1career.car */; const char *model /* folder below Autos */; int paint; char name[64]; int face /* 0 .. 19, P\FACE_%02d.TGA from 1 on; -1 = the player */;
    int strength /* %, how well the computer drives */, grid /* 1 = in front */, part[N1C_PARTS], load[N1C_FITTED] /* what it may use in this race */;
    float power, brakes, grip, stiff, body /* so many times as built; body divides all damage */, hurt /* % at the start */;
} n1start;
typedef struct { int kind, track; char scenery[32]; int way /* track of the scenery */, laps, night, fierce, cars, limit /* ms, 0 = none: who wins gets up */, bet, for_cash; n1start car[N1C_CARS] /* 0 = the player */; } n1race;
/* what came out, in the order of n1race.car */
typedef struct { struct { int place /* from 1 on */, out /* wrecked */; float lap /* s, its best; 0 = none */, hurt /* % at the end */; int load[N1C_FITTED] /* what is left */; } car[N1C_CARS]; int left /* given up, or thrown out after three false starts */; } n1drive;
typedef struct { int place, points, prize, fee, fast /* fastest lap: more money, a point, a piece */, pieces, puzzle /* $, it is complete */, lost /* 1 the equipment, 2 the parts lost a level as well */, won /* duel, qualification */, bet, over /* the season */, season_place, season_prize; } n1verdict;

void n1book_new(n1book *b);                              /* own prices and names */
/* the whole file niceaio.exe or nice1.exe (or its later parts), and nr2.txt beside niceaio.exe, else NULL. Gives b->from; what it does not find stays own */
int  n1book_read(n1book *b, const uint8_t *exe, size_t n, const uint8_t *text, size_t m);

void n1career_new(n1career *c);
int  n1career_add(n1career *c, int track, int light);    /* for the plan N1C_OWN, three races at least; 0 = no room */
int  n1career_begin(n1career *c, int seed);              /* the first season; 0 = the plan is no good */
int  n1career_next(n1career *c, const n1book *b, n1race *r);       /* the race of the league, or the qualification; 0 = none is next. As often as one likes */
void n1career_again(n1race *r);                          /* after a false start: the same once more, the player at the very back. The third one = n1drive.left */
int  n1career_dares(const n1career *c, int rival, int bet, int for_cash);         /* does car[rival] accept? */
int  n1career_duel(n1career *c, const n1book *b, int rival, int bet, int for_cash, int laps, n1race *r);   /* 0 = no: before the first race, or it does not accept */
int  n1career_test(n1career *c, const n1book *b, int track, int night, int all /* weapons and equipment to try */, n1race *r);      /* costs a little; alone */
void n1career_settle(n1career *c, const n1book *b, const n1race *r, const n1drive *d, n1verdict *v);
int  n1career_offers(const n1career *c);                 /* N1C_STAY .. as bits, only when N1C_OVER */
int  n1career_choose(n1career *c, const n1book *b, int what);      /* one of them */
void n1career_order(const n1career *c, int *who);        /* the standings, the first one first */
int  n1career_score(const n1career *c, const n1book *b); /* what the career would be worth now */

void n1career_scenery(int track, char *to, int size);    /* as in n1race.scenery */
int  n1career_paints(int league);

/* the shop, for the player. All give 0 if that cannot be */
const char *n1career_good(int good);                     /* own short English labels */
int  n1career_arm(int good);                             /* ARM_ of arms.h or N1C_NO_ARM */
int  n1career_sold(const n1career *c, int good);         /* is it offered in this league, with these rules? */
int  n1career_price(const n1career *c, const n1book *b, int good); /* the next level, or fitted and loaded; 0 = has it, or not sold */
int  n1career_buy(n1career *c, const n1book *b, int good);
int  n1career_worth(const n1career *c, const n1book *b, int good); /* what one gets for it */
int  n1career_sell(n1career *c, const n1book *b, int good);        /* a part goes back to as built */
int  n1career_room(const n1career *c, const n1book *b, int good);  /* rounds that still fit: a damaged car takes fewer */
int  n1career_load(n1career *c, const n1book *b, int good);        /* one round */
int  n1career_load_cost(const n1career *c, const n1book *b), n1career_load_all(n1career *c, const n1book *b);
int  n1career_mend_cost(const n1career *c, const n1book *b, int percent), n1career_mend(n1career *c, const n1book *b, int percent);
int  n1career_overhaul_cost(const n1career *c, const n1book *b), n1career_overhaul(n1career *c, const n1book *b);     /* mended and loaded, full */

/* the film wanted next, relative to the N.I.C.E. 1 folder (the names in any upper or lower case); 0 = none. Settling a race, a choice after
 * the season, buying and repairing add to them; they are in the save. After a call that returns 1: save */
int  n1career_clip_next(n1career *c, char *path, int size);

/* the records: own = what has been driven here (all 0 at first), kept beside the careers: a new career keeps them */
const n1record *n1record_of(const n1book *b, const n1records *own, int league, int track, int test);  /* the one that stands */
int  n1record_beat(const n1book *b, n1records *own, int league, int track, int test, float seconds, const char *name);      /* 1 = a new one */
int  n1records_save(const n1records *own, char *to, int size);    /* its length, 0 = no room */
int  n1records_load(n1records *own, const char *text);            /* 0 = that is no such file: nothing changed */

int  n1career_save(const n1career *c, char *to, int size);         /* its length, 0 = no room */
int  n1career_load_file(n1career *c, const char *text);  /* 0 = that is no such file: nothing changed */
#endif
