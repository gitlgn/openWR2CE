/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what driving sounds like: engines, tyres, wind, gears, blows, and what is to be heard in the scenery. The rules and numbers are the original's
 * (docs/formats.md, "Sound"). Asks drive.h how the cars are and tells sound.h what to play. */
#ifndef NOISE_H
#define NOISE_H
#include "wr2.h"
void noise_ready(const char *game, const wr2_scenery *s);       /* s must stay */
void noise_track(const char *nice2, const char *level, int track);       /* a track of N.I.C.E. 2 has the sounds of its surroundings from that game; level as in n2ambient.h, NULL = no more */
void noise_follow(float dt, int cars, const float eye[3] /* dm */, const float right[3]);        /* after the steps of this picture; cars 0 = nobody drives */
void noise_arms(const char *nice2);                       /* the weapons' sounds: N.I.C.E. 2's own if that game is there, else ours */
void noise_arm(int what /* ARMS_ */, int kind /* ARM_ */, const float at[3] /* dm */, int mine);
/* N.I.C.E. 1's cars have its sounds (with noise_engines on): what only its races know */
typedef struct { int arm /* chosen, -1 = it has none */, gun /* its machine gun fires */, knife, sucker /* the ground effect is on */, mending, waiting /* for the start */, place /* 1.., once it is over the line for the last time; else 0 */; } noise_race;
void noise_n1(const noise_race *r, float dt);               /* each picture, the player's car */
void noise_hit(int what /* ARM_ */, int by_me, int at_me);  /* a weapon's hit */
void noise_chased(int on, float dt);                      /* a missile follows the player */
void noise_engines(int own);                              /* cars of N.I.C.E. 2 and 1: 1 = their own engines and horns, 0 = those of World Racing 2 */
void noise_around(int percent);                           /* how loud the surroundings are: birds, water, a town */
void noise_radio(int place, int cars /* still in the race */, float hurt /* 0 .. 1, the worst part */, int wreck, float dt);     /* the player races in a car of N.I.C.E. 2: what the pits tell them; dt < 0 = a new race */
void noise_horn(int on);                                         /* that of the player's car */
void noise_sheltered(int on);                                    /* rain does not reach the eye */
#endif
