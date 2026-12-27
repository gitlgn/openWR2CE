/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - plays sounds read from the installed game: mixes them, near and far, left and right. What is to be heard when: menu.c, race.c by numbers,
 * noise.c for driving. Without a sound card nothing is heard, but all of this may still be called. */
#ifndef SOUND_H
#define SOUND_H
enum { SOUND_CLICK, SOUND_SELECT, SOUND_START, SOUND_GO /* and one, two, three behind it */, SOUND_ONE, SOUND_TWO, SOUND_THREE, SOUND_GATE, SOUNDS };
#define SOUND_RATE 48000
#define SOUND_KEPT 640                                   /* sounds that go on: numbers from 0 */
void sound_open(const char *game, int card);             /* card 0 = play nothing, only sound_mix */
void sound_volume(int percent);
void sound_play(int which);
void sound_instead(int which, const float *data, int n, int rate);     /* one channel, for this one of the menu; NULL = its own again */

/* driving. Places in m, axes as in car.h. at NULL = in the ears; near: up to about there it is loud */
int  sound_load(const char *file);                       /* "Sounds/..", without .wav; the same file only once. -1 = not there */
int  sound_load_from(const char *folder, const char *file);           /* likewise, out of another game's folder */
int  sound_rate(int sample);                              /* Hz, as recorded */
int  sound_make(const char *name, const float *data, int n);         /* one of our own, one channel at SOUND_RATE, copied; its number as from sound_load */
void sound_ear(const float at[3], const float right[3], const float vel[3]);
void sound_keep(int n, int sample, float loud, float pitch, const float *at, const float *vel, float near);        /* it goes on like this from now on; loud 0 = no more */
float sound_seconds(int sample);                          /* how long it is */
void sound_once(int sample, float loud, float pitch, const float *at, float near);
void sound_hold(int on);                                 /* driving is silent as long as this lasts */
void sound_beside(void (*mix)(float *stereo, int frames));       /* adds something of its own to every bit (a film); by the thread of the sound */
void sound_mix(float *stereo, int frames);               /* the next bit of all of it; the sound card asks for this by itself */
#endif
