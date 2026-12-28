/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the player: who they are, what they own, what they have driven, what they can pay. Prices and money as the original reckons
 * them (local notes on the menu script); everything unlocked is a switch of ours. Cars, rims, vinyls and tracks are known by their names,
 * never by an index that could shift. Knows no graphics, no SDL, no driving. */
#ifndef PROFILE_H
#define PROFILE_H
#define PROFILE_NAME 48                  /* bytes of a car's, track's, rim's or vinyl's name, the end included */
#define PROFILE_CARS 256
#define PROFILE_TRACKS 256
#define PROFILE_PARTS 2048
#define PROFILE_UNKNOWN 4096
#define PROFILE_TEXT (1 << 19)           /* a file is never longer */
enum { PROFILE_CAR, PROFILE_TRACK, PROFILE_RIM, PROFILE_VINYL, PROFILE_RENT };
enum { PROFILE_OK, PROFILE_NO_MONEY, PROFILE_OWNED, PROFILE_BAD };
/* the rows of the score, numbered as the original does. 1 and 2 (the missions) are kept by career.c, 4 (experience) is reckoned anew each time */
enum { SCORE_RANKING = 3, SCORE_EXPERIENCE = 4, SCORE_LEAD, SCORE_BEST_LAP, SCORE_DRIFT, SCORE_OVERTAKING, SCORE_TWO_WHEELS, SCORE_JUMPS, SCORE_COMBOS,
       SCORE_MISFORTUNE, SCORE_FAIRNESS, SCORE_CHEATING, SCORE_LAPS, SCORE_GATES, SCORE_GATES_MORE, SCORE_ROWS };
/* where money went or came from, besides the score */
enum { CASH_CHEATS = 2, CASH_TRACKS, CASH_CARS, CASH_VINYLS, CASH_RIMS, CASH_SPLIT, CASH_RENT, CASH_ROWS };
enum { STAT_RACES, STAT_FINISHED, STAT_WINS, STAT_SECOND, STAT_THIRD, STAT_KM, STAT_SECONDS, STAT_DRIFTS, STAT_DRIFT_POINTS, STAT_OVERTAKING, STAT_TWO_COUNT, STAT_TWO_SECONDS,
       STAT_JUMP_COUNT, STAT_JUMP_METRES, STAT_COMBO_COUNT, STAT_COMBO_SUM, STAT_DAMAGE /* sum of % */, STAT_TOP_SPEED /* the most, km/h */, STATS };
typedef struct { char name[PROFILE_NAME]; int owned, drives; double km; char rim[PROFILE_NAME], vinyl[PROFILE_NAME] /* "" = as delivered */; } profile_car;
typedef struct { char name[PROFILE_NAME]; int owned, drives; double seconds; } profile_track;
typedef struct { int kind /* PROFILE_RIM or PROFILE_VINYL */; char car[PROFILE_NAME], name[PROFILE_NAME]; } profile_part;
typedef struct {
    char name[24], plate_text[12];
    int plate /* 1 .. 12 */, colour /* 0 .. 18 */, body /* driver figure, 0 .. 11 */, unlocked;
    int score[SCORE_ROWS], cash[CASH_ROWS]; double stat[STATS];
    int ncars, ntracks, nparts, nunknown; profile_car car[PROFILE_CARS]; profile_track track[PROFILE_TRACKS]; profile_part part[PROFILE_PARTS];
    char unknown[PROFILE_UNKNOWN];       /* lines of a file that mean nothing to us: written back as they are */
} profile;                               /* some 300 KB: not for the stack */

/* a race that was driven to its results (one given up counts for nothing, as in the original) */
typedef struct {
    const char *car, *track;             /* NULL or "" = leave out */
    int career /* a mission or championship, else a single race */, drift_goal /* the mission asks for drift points: they are not paid for */;
    int finished, place;                 /* 1 = won */
    int alone;                           /* nobody else drove: the place pays nothing */
    float seconds, km, damage /* % */, top_speed /* km/h */;
    int lead /* 0 .. 100 */, best_lap /* 0, 2 .. 12 */;
    int drifts, drift_points, overtaking /* points, 10 a place */;
    int two_count, two_tenths /* the sum of the tricks' points = tenths of a second */, jump_count, combo_count, combo_sum; float jump_metres /* their sum */;
    int misfortune, fairness, cheating;  /* taken off */
    int extra[3];                        /* single race only: rows SCORE_LAPS, SCORE_GATES, SCORE_GATES_MORE */
} profile_race;

void profile_new(profile *p);
void profile_set_name(profile *p, const char *name, const char *plate_text);       /* NULL = keep */
/* what the race brings into each row (all SCORE_ROWS set); gives their sum */
int  profile_score(const profile_race *r, int row[SCORE_ROWS]);
void profile_drove(profile *p, const profile_race *r);                             /* once, when the results are there */
/* experience: cars and tracks driven, missions driven, whole km. It is score but not money */
int  profile_experience(const profile *p, int missions);
int  profile_total_score(const profile *p, int career_points, int missions);
int  profile_money(const profile *p, int career_points);                           /* career_points = career_points() of career.h */
/* value: a car's Score (CarsDB), a track's metres; rims and vinyls have one price. -1 = not for sale */
int  profile_price(int kind, int value);
int  profile_owns(const profile *p, int kind, const char *name, const char *part); /* name = car or track folder; part = rim or vinyl, else NULL */
int  profile_may(const profile *p, int kind, const char *name, const char *part);  /* owned, or everything unlocked, or as delivered */
int  profile_buy(profile *p, int kind, const char *name, const char *part, int value, int career_points);  /* PROFILE_OK ... ; PROFILE_RENT: one drive, nothing kept */
int  profile_choose(profile *p, int kind, const char *car, const char *part);      /* PROFILE_RIM or PROFILE_VINYL, "" = as delivered; 0 = not allowed */
const profile_car *profile_car_of(const profile *p, const char *name);             /* NULL = never touched */
const profile_track *profile_track_of(const profile *p, const char *name);

int  profile_write(const profile *p, char *to, int size);                          /* its length, 0 = no room */
int  profile_read(profile *p, const char *text, int length);                       /* 0 = that is no such file: p untouched */
int  profile_save(const profile *p, const char *path);                             /* path in UTF-8; 0 = failed, the old file stays */
/* 1 = read; 0 = no file; -1 = there is one that we cannot read: do not save over it. In both of these p is a new profile */
int  profile_load(profile *p, const char *path);
#endif
