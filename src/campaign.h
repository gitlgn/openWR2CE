/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the careers of N.I.C.E. 2 and N.I.C.E. 1 and the arcade game of N.I.C.E. 2: their pages (pages.h), their files, and one race for all of
 * them, which main.c drives. The rules are in n2career.c, n1career.c and arcade.c. Knows no graphics and no driving. */
#ifndef CAMPAIGN_H
#define CAMPAIGN_H
#include "arms.h"
#include "drive.h"
enum { CAMPAIGN_NONE, CAMPAIGN_NICE2, CAMPAIGN_ARCADE, CAMPAIGN_NICE1, CAMPAIGNS };
typedef struct { char car[32] /* its folder in Autos */, name[24]; int32_t paint, grid /* 1 = in front */, strength /* % */, part[5] /* as drive_nice2_parts */, times[5] /* or, if not 0, as drive_nice2_times, thousandths */, load[ARMS_ALL] /* shots, -1 = not there, all -2 = as arms.c hands them out */, tank /* nitro, %, if the race has "once" */; } campaign_car;
typedef struct {                                         /* plain numbers and letters: goes into a replay as it is */
    int32_t of /* CAMPAIGN_... */; char scenery[32]; int32_t track, light /* 1 .. 4 */, rain /* WEATHER_ */, laps, kind /* RACE_ */, cars, nitro /* % */, breaks, arms, fierce /* weapons do 2.5 times the damage */, endless /* a test drive: no race, just drive */, once /* each car starts with its own nitro and no lap fills it up */;
    int32_t worn[6];                                     /* %, the player's car: engine, tyres, brakes, springs, body, gearbox */
    campaign_car car[DRIVE_CARS];                        /* 0 = the player */
} campaign_race;
typedef struct { int place[DRIVE_CARS] /* from 1 on */, lap_points /* at the end of each lap of the player's: cars + 1 - their place */, laps, out /* 1 a wreck, 2 given up */, won /* fox hunt: the player's side */, worn[6], shots[ARMS_ALL]; float km, time, best /* s, 0 = none */, time_of[DRIVE_CARS]; struct { int out; float best, hurt /* % */, tank /* 0 .. 1 */; int shots[ARMS_ALL]; } of[DRIVE_CARS] /* the same of every car */; } campaign_drive;
void campaign_open(const char *nice2, const char *(*beside)(const char *name), int keep);       /* before the menu; keep: its files may be written */
const campaign_race *campaign_now(void);                 /* the race the menu wants (menu_choice.camp) */
void campaign_done(const campaign_race *r, const campaign_drive *d);            /* once it is over: into the career, and written */
int  campaign_show(const char *name);                     /* for --menu: one of these pages with those it hangs on below it; 0 = none of them */
float campaign_record(void);                             /* s, the lap record of the race taken last (N.I.C.E. 1); 0 = it sets none */
void campaign_lap(float seconds);                        /* the player has got under it: into the records, at once */
float campaign_limit(void);                              /* s, the lap to beat in the race taken last (qualification of N.I.C.E. 1); 0 = none */
const char *campaign_page(int of);                       /* the page to come back to, for --menu; it shows what came of the race */
int  campaign_fits(const campaign_race *r);              /* 0 = one out of a file that cannot be */
#endif
