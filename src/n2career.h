/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the career of N.I.C.E. 2: three championships (Premium, Classic, Bonsai) with a league each, money, cars, tuning, repairs, weapons,
 * a sponsor, special races, race series and twelve keys. The rules are the original's as opennice read them (opennice, docs/career.md), taken over
 * from its game/career.c and career.h, with what main.c and menu.c there did around them. All prices, prizes and clips come from the player's
 * nice_2.dat (tables.h). Knows no graphics, no menu, no driving; touches no file but through tables.h.
 *
 * Use: tables_load(folder), n2career_world(installed tracks and cars), then n2career_new or n2career_load into a struct of one's own.
 * A race: n2career_task_make (changes nothing: the same arguments give the same task, also after the program has started anew), drive it,
 * fill an n2career_result, n2career_done. Then show news[] and ask n2career_clip_next for clips. After every call that returns 1: save.
 *
 * Numbers of the original that run through everything:
 * - cars by class (table AutoDB): 1 Premium, 2 Classic, 3 Bonsai are bought, 9 (weapon cars) only hired; 4 F1, 6 trucks, 7 monster trucks,
 *   8 karts are only lent in special races. Index of a championship: 0 Premium, 1 Classic, 2 Bonsai; [3] of use[] is the weapon car.
 * - parts 0 .. 4: engine (torque), tyres (grip), brakes (brake grip), suspension (slides less), body (hit damage / (1 + 0.2 x level)), level 0 .. 5.
 * - damages 0 .. 11, percent (the race's car +0x514 + 4k): 0 engine, 1 tyres, 2 brakes, 3 suspension, 4 body, 7 springs (suspension),
 *   8 gearbox; 5, 6, 9 .. 11 are read by no rule here. A wr2_damage fills them: motor 0, worst tyre 1, brakes 2, springs 3 and 7, body 4, gearbox 8.
 * - weapons and accessories 0 .. 21 (the engine's numbers, the same as ARM_ in arms.h): store item[] = shots + 1, 0 = not bought.
 * - weather 0 day, 1 night, 2 rain, 3 snow, 4 fog, 5 evening, 6 morning, 7 rainy night.
 * - track 1 as it lies, 2 reversed, 3 mirrored, 4 both (world.h); scenery "n2_<level>". */
#ifndef N2CAREER_H
#define N2CAREER_H
#include <stddef.h>

#define N2C_DRIVERS 8                    /* of a championship, 0 = the player */
#define N2C_CARS 16                      /* owned or hired */
#define N2C_USED 80                      /* used cars at the dealer's */
#define N2C_RACES 16                     /* of a season */
#define N2C_PARTS 5
#define N2C_WEAR 12
#define N2C_ITEMS 22
#define N2C_BOOK_LINES 64
#define N2C_NEWS 8
#define N2C_CLIPS 12
#define N2C_WORLD 64                     /* tracks and cars n2career_world takes */
#define N2C_SAVE 32768                   /* room that a save text always fits in */
#define N2C_SEASON_RACES 8               /* what the menu starts with; 4 .. 16 */

enum { N2C_ENGINE, N2C_TYRES, N2C_BRAKES, N2C_SUSPENSION, N2C_BODY };
enum { N2C_CHAMPIONSHIP, N2C_SERIES, N2C_SPECIAL, N2C_TEST, N2C_EVENTS };
enum { N2C_NORMAL, N2C_KNOCKOUT, N2C_FOX, N2C_DEATH };     /* kind of race */
/* ko of a season */
#define N2C_KO 1                         /* the last of every race is out; 7 races */
#define N2C_ARMED 2                      /* with weapons */

typedef struct { char car[32]; int paint, part[N2C_PARTS], nitro, km, wear[N2C_WEAR], hired; } n2career_car;
typedef struct { char level[24]; int weather; } n2career_plan;
typedef struct { char level[24]; int place /* < 0: retired */, points /* so far */, standing, prize; } n2career_run;    /* a race of a season */
enum { N2C_BOOK_BUY, N2C_BOOK_SELL, N2C_BOOK_TEST, N2C_BOOK_TRAVEL, N2C_BOOK_REPAIR, N2C_BOOK_TUNE, N2C_BOOK_NITRO, N2C_BOOK_ARMS, N2C_BOOK_CHEAT,
       N2C_BOOK_PRIZE, N2C_BOOK_SPONSOR, N2C_BOOK_BONUS, N2C_BOOK_SERIES, N2C_BOOK_SPECIAL, N2C_BOOK_HUNT, N2C_BOOK_KINDS };
typedef struct { int kind, cls, amount; char what[32] /* car folder, level, item number, sponsor number or "" */; } n2career_booking;
enum { N2C_TALLY_RACES, N2C_TALLY_WINS, N2C_TALLY_PODIUM, N2C_TALLY_PRIZE, N2C_TALLY_SEASONS, N2C_TALLY_TITLES, N2C_TALLY_OUT, N2C_TALLIES };
/* what happened; n2career_news_text says it in English */
enum { N2C_NEWS_TRANSPORT /* a $ */, N2C_NEWS_REPAIRED /* a $, 0 = free */, N2C_NEWS_SPONSOR /* a $, b sponsor */, N2C_NEWS_BONUS /* a $, b sponsor */,
       N2C_NEWS_PRIZE /* a $, b points */, N2C_NEWS_SERIES /* a $, b place */, N2C_NEWS_SPECIAL /* a $, b place */,
       N2C_NEWS_HUNT /* a $, b: 1 the player was the fox, 2 their side won */, N2C_NEWS_OUT /* a: driver 0 .. 7, b: FahrerDB row */,
       N2C_NEWS_SEASON /* a place */, N2C_NEWS_UP /* a new league */, N2C_NEWS_MASTER, N2C_NEWS_STAY, N2C_NEWS_DOWN /* a new league */, N2C_NEWS_NO_UP,
       N2C_NEWS_ALL_KEYS, N2C_NEWS_KINDS };
typedef struct { int what, a, b; } n2career_news;

typedef struct {
    int league /* 0 Rookie .. 3 Master */, next /* races driven */, season, placed /* races that count for the sponsor */, paid /* contract bonus, this season */,
        basic /* sponsor's basic amount, this season */, series /* the race series before the next race is driven */, ko, best /* best final place, 0 = none */, best_league;
    int points[N2C_DRIVERS], grid[N2C_DRIVERS] /* place in the last race = next grid */, out[N2C_DRIVERS] /* knock-out: the place, 0 = still in */;
    int who[N2C_DRIVERS];                                /* rows of FahrerDB; [0] is not used: that is n2career.driver */
    char rival[N2C_DRIVERS][32];                         /* their car folders */
    n2career_plan plan[N2C_RACES];
    n2career_run now[N2C_RACES], before[N2C_RACES];      /* this season and the one before */
    int nnow, nbefore;
} n2career_class;

typedef struct {
    int on /* a career is running */, races /* of a season */, money, str[4] /* opponents' strength %: classes 0 .. 2, other cars */, sponsor /* row of Sponsoren, -1 */,
        keys /* bit class * 4 + league */, use[4] /* index into car[], -1 */, at /* row of StreckenDB of the last race */;
    n2career_class c[3];
    int ncar; n2career_car car[N2C_CARS];
    int special /* on offer: row of SpecialTrophys + 1; rows + 1 fox hunt, + 2 with weapons, + 3 death match; 0 = none */; n2career_plan where;
    int item[N2C_ITEMS], set[3][8] /* item + 1, 0 = empty */, active /* the set for the races */;
    int driver /* the player's figure: row of FahrerDB */, cls /* the championship looked at; the shop, the series and the fox hunt go by it */;
    n2career_booking book[N2C_BOOK_LINES]; int nbook /* newest last */, booked /* all there ever were */;
    int tally[N2C_TALLIES];
    n2career_car used[N2C_USED]; int used_age[N2C_USED], nused, market /* filled once */;
    unsigned seed;
    int ended /* the last race was the last of a season */;
    int nnews; n2career_news news[N2C_NEWS];            /* of the last race or season end */
    int nclip; char clip[N2C_CLIPS][64];                /* wanted on screen, oldest first: see n2career_clip_next */
    int adapt /* switch, ours: opponents get stronger or weaker by the player's places */, paid_repair /* switch, ours: repairs after a race are paid honestly */;
    /* the two switches are the caller's: not saved, kept by n2career_load and n2career_new */
} n2career;

typedef struct {                         /* what the player chose */
    int event /* N2C_CHAMPIONSHIP .. N2C_TEST */, laps;
    char level[24]; int track, weather, weapons;         /* race series only */
    int hunter;                                          /* fox hunt: 0 the player is the fox, 1 a hunter */
    char car[32];                                        /* test drive: the dealer's car */
} n2career_choice;
typedef struct {
    char car[32]; int driver /* row of FahrerDB, -1 */, paint /* rivals: by lot, take it modulo the car's paints */, grid /* 1 = front */;
    char name[24] /* "" = the player */; int strength /* %, 0 = the player */, part[N2C_PARTS] /* rivals have none in this career */;
    int of /* which driver of the championship: 0 .. 7 */;
} n2career_entry;
typedef struct {                         /* what a race needs */
    int event, kind /* N2C_NORMAL .. */, cls, stamp /* for n2career_done */, next;
    char scenery[32]; int track, laps, weather;
    int ncars; n2career_entry car[N2C_DRIVERS];          /* car[0] = the player */
    int damage /* 0 = none */, nitro /* the race has it, for all cars, as the original */, endless /* test drive */;
    int wear[N2C_WEAR];                                  /* of the player's car at the start */
    int weapons /* 1 = the race has them */, load[N2C_DRIVERS][N2C_ITEMS] /* shots, -1 = not there */;
} n2career_task;
typedef struct {                         /* and what came of it */
    int place[N2C_DRIVERS];              /* of task.car[i], from 1; knock-out and death match: by the order they were out */
    int lap_points;                      /* of the player: at the end of every lap the cars in the race + 1 - their place */
    int laps;                            /* driven by the winner or as planned; 0 = task.laps */
    int out;                             /* 1 wrecked, 2 given up */
    int km;                              /* driven */
    int wear[N2C_WEAR];                  /* of the player's car at the end, percent; used where the car was their own */
    int ammo[N2C_ITEMS];                 /* the player's shots left; -1 = as before */
    int won;                             /* fox hunt: the player's side won */
} n2career_result;
typedef struct { char name[40]; int price, ammo /* of one shot */, full /* how many fit in */, rivals /* they use it, too */; } n2career_item;
typedef struct { char name[24], slogan[80]; int basic, win, second, fourth, bonus, place, share, standing; } n2career_sponsor;

/* what is installed: levels as n2track_list gives them ("Austria1"), cars as their folders in Autos. Copied. Needs tables_load.
 * 0 = no career possible (tables missing, no tracks, no cars of the classes 1 .. 3) */
int  n2career_world(const char *const *level, int nlevels, const char *const *car, int ncars);

int  n2career_new(n2career *c, int races /* 4 .. 16 */, int driver, int ko, int league, unsigned seed);      /* 0 = no career possible: c unchanged */
int  n2career_save(const n2career *c, char *to, int size);             /* its length, 0 = no room */
int  n2career_load(n2career *c, const char *text);                     /* 0 = that is no such file: nothing changed */

/* the season */
int  n2career_races(const n2career *c, int cls);                      /* of its season */
int  n2career_left(const n2career *c, int cls);                       /* drivers still in */
int  n2career_standing(const n2career *c, int cls, int driver);        /* from 1 */
int  n2career_keys(const n2career *c);                                 /* 0 .. 12; 12 = the game is won */
int  n2career_mode(n2career *c, int ko);                               /* before the first race of c->cls' season; 0 = too late or the same */
int  n2career_choose_driver(n2career *c, int row);                     /* another figure; a rival who had it takes the old one */
int  n2career_drivers(void);                                           /* rows of FahrerDB (name, age, nation, picture: table_text) */
int  n2career_look(n2career *c, int cls);                              /* c->cls */
int  n2career_use(n2career *c, int car);                               /* that owned car drives its class from now on */
int  n2career_season_end(n2career *c);                                 /* gives up the rest of c->cls' season; 0 = none driven yet */

/* races */
int  n2career_special(const n2career *c, char *name, int size, int *klass, int *fox /* 1 hunt, 2 with weapons */, int *death);    /* prize money of the race on offer, 0 = none */
int  n2career_task_make(const n2career *c, const n2career_choice *choice, n2career_task *t);     /* 0 = not possible (no car, not on offer ...) */
int  n2career_done(n2career *c, const n2career_task *t, const n2career_result *r);              /* 0 = that task is stale: nothing changed */
int  n2career_pot(const n2career *c, const char *level, int track, int laps, int series);        /* prize pot of a race of c->cls */
int  n2career_share(int pot, int points, int laps, int cars, int klass);                         /* a driver's part of it */

/* money */
int  n2career_fact(const char *car, const char *column);              /* of AutoDB: Preis, Klassenzugehoerigkeit, Leistung, TopSpeed, AutoGewicht, AnzahlGaenge */
int  n2career_price(const char *car);                                  /* 0 = not for sale */
int  n2career_class_of(const char *car);                               /* 0 .. 2 championship, 3 weapon car, -1 never owned */
int  n2career_worth(const n2career_car *car);                          /* what selling it brings */
int  n2career_used_price(const n2career_car *car);
int  n2career_repair_cost(const n2career_car *car);
int  n2career_part_cost(const n2career_car *car, int part);            /* the next level; 0 = there is none */
int  n2career_set_cost(const n2career_car *car);                       /* all parts one level up */
int  n2career_nitro_cost(const n2career_car *car);                     /* 0 = it has it */
int  n2career_fee(const char *car);                                    /* a test drive */
n2career_car *n2career_mine(n2career *c);                              /* the car for c->cls, NULL = none */
n2career_car *n2career_weapon_car(n2career *c);                        /* NULL = none */
/* each returns 1 when done, else nothing changed (too little money: a clip says so) */
int  n2career_buy(n2career *c, const char *car, int paint);
int  n2career_hire(n2career *c, const char *car, int paint);           /* weapon cars only, costs nothing, one at a time */
int  n2career_used_count(n2career *c, const char *car);                /* the first look sets the used market up */
const n2career_car *n2career_used(n2career *c, const char *car, int n);
int  n2career_buy_used(n2career *c, const char *car, int n);
int  n2career_test_drive(n2career *c, const char *car);                /* pays it; then task_make with N2C_TEST */
int  n2career_sell(n2career *c, int car);                              /* a hired one goes back */
int  n2career_repair(n2career *c, int car);
int  n2career_tune(n2career *c, int car, int part);
int  n2career_tune_set(n2career *c, int car);
int  n2career_nitro(n2career *c, int car);

/* weapons and accessories: the driver's, not a car's */
int  n2career_goods(int item, n2career_item *goods);                   /* 0 = is not sold */
int  n2career_armed(const n2career *c);                                /* how many are owned */
int  n2career_load_cost(const n2career *c, int item);                  /* to fill it up */
int  n2career_arm(n2career *c, int item);                              /* buys it loaded, or fills it up as far as the money goes */
int  n2career_set_next(n2career *c, int set, int place);               /* the next of the store not yet in the set, then empty; returns item + 1 or 0 */
int  n2career_set_active(n2career *c, int set);

/* sponsors */
int  n2career_sponsors(void);
void n2career_offer(int sponsor, int cls, n2career_sponsor *s);
int  n2career_may_sign(const n2career *c);                             /* without one, or before the first races of the seasons */
int  n2career_sign(n2career *c, int sponsor);

/* news and clips */
void n2career_news_text(const n2career *c, const n2career_news *n, char *out, int size);
int  n2career_clip_next(n2career *c, char *path, int size);            /* the next one to show, relative to the N.I.C.E. 2 folder ("EddiAVIs/go_1.avi"); 0 = none */
void n2career_clip(n2career *c, const char *group_or_file);            /* wants one more: a group of EddiDB, or a file */
void n2career_ask(n2career *c, const char *requester);                 /* Eddi's clip of one of the original's questions (table Requester) */
void n2career_driver_clip(n2career *c, int driver);                    /* the one of a driver (row of FahrerDB) */
void n2career_greet(n2career *c, unsigned which);                      /* one of the clips of the game's start; draws no lot of the career's */

/* the original's cheat words */
enum { N2C_HILDEGARD /* + 250 000 */, N2C_LISELOTTE /* the car fully tuned */, N2C_ARMANDA /* every class a league up */, N2C_LIKEPAMELA /* as LISELOTTE */,
       N2C_LISELOTTE_ARMS /* every weapon 99 shots */ };
int  n2career_cheat(n2career *c, int word);

#endif
