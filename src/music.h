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

/* ---- the player: the pieces by index, sorted by source, then title; an index that is not there = "", 0, nothing */
int         music_count(void);
const char *music_title(int i);                          /* from the file name, without its ending and leading number */
int         music_from(int i);                           /* MUSIC_... */
void        music_allow(int i, int on);                  /* the choice by lot takes allowed ones of the chosen source; all off = as if all were on */
int         music_allowed(int i);
int         music_write(char *to, int size);             /* a line for each piece that is off ("wr2 name.wma"); its length, 0 = no room or none off */
void        music_read(const char *text);                /* replaces what is off; pieces that are not there now are kept */
int         music_now(void);                             /* what is heard, -1 = nothing */
void        music_play(int i);                           /* now, even if its source is not chosen; ends a pause */
void        music_skip(int by);                          /* > 0: the next by lot, < 0: that many back in a short history; ends a pause */
void        music_pause(int on);
void        music_time(float *at, float *length);        /* seconds; length 0 = not known */
void        music_duck(float to);                        /* the volume goes softly to this share (0 .. 1), back at 1 */
#endif
