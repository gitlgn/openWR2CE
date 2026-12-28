/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the career of World Racing 2: which missions are open, what a race asks for and what it earns. The rules are the original's
 * (docs/formats.md, "The career"), its tables are read by wr2front.c. Knows no graphics, no cars, no driving. */
#ifndef CAREER_H
#define CAREER_H
#include "wr2front.h"
#define CAREER_CARS 8
enum { GOAL_PLACE, GOAL_AHEAD, GOAL_DAMAGE, GOAL_TIME, GOAL_LAP, GOAL_FAST, GOAL_AVERAGE, GOAL_SILVER, GOAL_GOLD, GOAL_DRIFTS, GOALS };
typedef struct { int open, medal /* 1 gold, 2 silver, 3 bronze */, cash, bonus /* of all its races, ever */; } career_mission;
typedef struct {
    career_mission mission[FRONT_MISSIONS];
    int now /* the mission under way, 0 = none */, race /* its next one, in front.race */, order /* the how manieth, from 0 */;
    int won /* its races passed so far, or their medals */, spare /* what "so many times the prize" counts */, place /* in the race before */, left, ahead /* 1/10 s, likewise */, spared /* % of damage, likewise */, series[CAREER_CARS] /* points of a championship */;
} career;
/* the next race as it is to be driven: what depends on the race before is filled in */
typedef struct { front_race r; int index, order, of /* so many, 0 = without end */, soft /* opponents weaker than the setting */, gold /* 1/10 s, the makers' time, 0 = only the track's file knows it */; } career_task;
/* what came out of it; times s, 0 = not there */
typedef struct { int drifts, cars, out /* its time ran out */, place[CAREER_CARS] /* of each car, 0 = the player */, fast /* times it held the top speed */; float time, best, time_at[CAREER_CARS + 1] /* of who came 1st, 2nd ... */, damage /* % */, after /* s since the finish: so far ahead of all who are not there */, average /* km/h */; } career_drive;
typedef struct {
    struct { int set, met, want, got, bonus; } goal[GOALS];
    int passed, medal, bonus, over /* the mission too */, text /* what the game says to that */, cash, opened /* missions newly open */;
} career_verdict;

void career_new(career *c, const wr2_front *f);
int  career_load(career *c, const wr2_front *f, const char *text);       /* 0 = that is no such file: nothing changed */
int  career_save(const career *c, char *to, int size);                   /* its length */
int  career_points(const career *c);
void career_begin(career *c, const wr2_front *f, int mission);           /* from its first race */
int  career_next(const career *c, const wr2_front *f, career_task *t);   /* 0 = no mission under way */
void career_limits(const career_task *t, float gold /* s, from the track's file; 0 = none */, int want[GOALS] /* -1 = not asked */);
void career_settle(career *c, const wr2_front *f, const career_task *t, float gold, const career_drive *d, career_verdict *v);
#endif
