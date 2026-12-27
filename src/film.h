/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - replays: what the driver did in each step, from which the whole drive is reckoned again (docs/formats.md, "Replays").
 * Knows no driving, no graphics. The original wrote down where everything was, ten times a second. */
#ifndef FILM_H
#define FILM_H
#include <stdint.h>
#include "campaign.h"
#include "drive.h"
#include "wr2front.h"
#define FILM_MOST (30 * 60 * DRIVE_RATE)                 /* steps: half an hour, as in the original */
typedef struct {                                         /* what a drive starts from */
    char scenery[32], car[32]; int32_t paint, track, weather /* 1 .. 4; bits 4 - 6 the rain + 1, 0 = nobody said; bit 7: the wet road holds less; from bit 8 on 16 of the lot by which it changes */, laps, rivals, nitro, traffic, there /* bit 0: at the place below, else on the track; above it setup_bits() of the car, 0 = from before there were set-ups */; float at[3], ahead[3];
    int32_t ease, strength, damage;                      /* at the start; a step may change them */
    int32_t knock /* RACE_...: which kind of race */, things /* bit 0: those of the track stand there; above it where the opponents come from: 0 World Racing 2, 1 N.I.C.E. 2, 2 both; bit 3: N.I.C.E. 2's break; bit 4: weapons; bit 5: opponents of the same class; from bit 6 on 3 bits for each car: its start place - 1, all 0 = as usual */, on /* 1 = the race below, one of the career; 2 = its opponents a tenth weaker; 3 = the race film_race gives */; front_race race;
} film_start;
typedef struct { int16_t steer, pedal; uint8_t flags, ease, strength, check /* of where all cars were after it */, aids, arms /* 1 fire, 2 the next one, 4 the one before; what steers x 8 (two bits), gas with the brake in sevenths x 32 */; } film_step;      /* ease and strength: 7 bits, above them those of the damage */
void film_begin(const film_start *s);                    /* what there was is gone */
void film_race_is(const campaign_race *r);               /* after film_begin, with on = 3 */
const campaign_race *film_race(void);
void film_round(drive_input *in);                        /* what is driven has to be exactly what is written */
void film_add(const drive_input *in, int ease, int strength, int damage, uint8_t check);
void film_stop(void);                                    /* something that no step can say has changed: nothing more is added */
int  film_length(void);                                  /* steps */
int  film_old(void);                                     /* a file from before N.I.C.E. 1's pit lane and turbine */
int  film_loose(void);                                   /* ... or from before the cars were kept in their places until the start */
int  film_rolls(void);                                   /* a file of version 3: before the start no handbrake held the cars */
int  film_whole(void);                                   /* it goes until now, not stopped and not full */
const film_start *film_from(void);
int  film_get(int step, drive_input *in, int *ease, int *strength, int *damage, uint8_t *check);        /* 0 = it ends there */
int  film_save(const char *path);
int  film_load(const char *path, char *why, int nwhy);
uint8_t film_check(uint8_t so_far, const drive_pose *p);

/* the ghost: how the best lap went, twenty times a second */
void ghost_open(const char *path);                       /* that of this track and car; it need not be there yet */
float ghost_time(const char *path);                       /* the lap in that file, s; 0 = none */
void ghost_lap(void);                                    /* a new lap begins */
void ghost_add(const drive_pose *p, float time /* since then, s */);
int  ghost_done(float time);                             /* the lap is over; 1 = it is the new best one, and is written */
float ghost_best(void);                                  /* s, 0 = there is none */
int  ghost_at(float time, drive_pose *p);                /* 0 = there is none, or it is there already */
int  ghost_gap(const float pos[3], float time, float *behind /* s, < 0 = ahead of it */);      /* 0 = not near its way */
#endif
