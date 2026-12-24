/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the music: the pieces of World Racing 2, of N.I.C.E. 2 and N.I.C.E. 1 (the games' folders or Steam's soundtracks) and the player's own (MyMusic). Read where they lie, never copied. */
#ifndef MUSIC_H
#define MUSIC_H
enum { MUSIC_WR2 = 1, MUSIC_NICE2 = 2, MUSIC_NICE1 = 4, MUSIC_OWN = 8, MUSIC_ALL = 15 };
int  music_find(const char *game, const char *nice2);    /* looks for the pieces; which of the four there are */
int  music_found(void);
void music_choose(int which);                            /* MUSIC_...; one that is not there = that of World Racing 2 */
void music_volume(int percent);                          /* 0 = nothing is read either */
void music_mix(float *stereo, int frames, int wait);     /* adds to it, SOUND_RATE; wait: for tests that are faster than the clock */
void music_close(void);
#endif
