/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - N.I.C.E. 1's tracks and cars as an option: made into files of N.I.C.E. 2 in memory while they are read (n1track.c and
 * n1car.c, from opennice) and put behind the readers of that game (n2track_read, nice2_read), so that everything else sees more tracks and
 * cars of N.I.C.E. 2: sceneries n2_N1Egypt1 .., cars N1Impala, N1Mustang, N1Hellcat. Nothing of them is kept. */
#ifndef NICE1_H
#define NICE1_H
void nice1_use(const char *nice1, const char *nice2);    /* the folders, UTF-8; nice1 "" = look for the game of GOG.com. Call again when one changes */
const char *nice1_folder(void);                          /* "" = none */
int  nice1_is_game(const char *folder);
int  nice1_cars(void);                                   /* 0 without N.I.C.E. 2, whose texts they are made after */
const char *nice1_car(int i);
#endif
