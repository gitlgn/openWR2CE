/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the sounds of the surroundings of a track of N.I.C.E. 2: <folder>/Sounds.txt, <level>.SND and <folder>/Sounds/. When what is heard, and
 * how loud, after opennice (engine/sound_load.c, engine/sound.c n2_ambient_frame). Read out of the installed game; knows no graphics, no driving and no mixer.
 * N.I.C.E. 1's tracks have no such files: there is nothing for them. */
#ifndef N2AMBIENT_H
#define N2AMBIENT_H
#include "n2road.h"
#define N2AMBIENT_RATE 48000                             /* of the waves, as sound_make (sound.h) wants them */
#define N2AMBIENT_MOST 64                                /* sounds in the list, places, stretches */
#define N2AMBIENT_CHANNELS (3 * N2AMBIENT_MOST)          /* channel numbers in n2ambient_heard: 0 .. this - 1 */
enum { N2A_PLACE /* at a spot, goes on */, N2A_BED /* along a stretch of the road, goes on */, N2A_NOW_AND_THEN /* on a stretch, once and again */, N2A_ECHO /* a tunnel: no sound of its own */ };
typedef struct { char file[64] /* "Austria/Sounds/Bach", in the game folder, without .wav */; float *data; int n, rate /* Hz of the file */; } n2ambient_wave;   /* data: one channel, -1 .. 1 */
typedef struct {
    int kind, wave /* -1 = none */, from, to /* road points from which it is heard */;
    float pos[3] /* dm, of N2A_PLACE */, loud /* 0 .. 1 */, reach /* m: full up to here, then 1 / distance */, first[2], again[2] /* s from .. to, of N2A_NOW_AND_THEN */;
} n2ambient_sound;
typedef struct { n2road road; n2ambient_wave wave[N2AMBIENT_MOST]; int nwaves; n2ambient_sound sound[2 * N2AMBIENT_MOST]; int nsounds; float fade[2 * N2AMBIENT_MOST], wait[2 * N2AMBIENT_MOST]; int armed[2 * N2AMBIENT_MOST]; unsigned dice; } n2ambient;
typedef struct {
    int channel /* always the same for the same sound */, sound, wave, once /* 1 = start it now, once; else it goes on, loud 0 = silent */, placed /* 0 = in the ears */;
    float loud /* 0 .. 1, distance included */, pitch /* 1 = as recorded */, pan /* -1 left .. 1 right */, at[3] /* dm, where it is if placed */;
} n2ambient_heard;
n2ambient *n2ambient_load(const char *game, const char *level, int track);      /* level "Austria1", track 1 .. 4 as in world.h; NULL = nothing to hear */
void n2ambient_free(n2ambient *a);
/* one step for the ear at this place (dm), right: to its right, unit. o: every sound that goes on (silent ones too) and those that start now;
 * returns how many, at most `most` (N2AMBIENT_CHANNELS always suffices). echo may be NULL: 1 = in a tunnel */
int  n2ambient_step(n2ambient *a, const float ear[3], const float right[3], float dt, n2ambient_heard *o, int most, int *echo);
#endif
