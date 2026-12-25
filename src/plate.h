/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the number plate with the player's own text, composed from the game's plate and font pictures as the
 * original does it. Reads files and knows no graphics. */
#ifndef PLATE_H
#define PLATE_H
#include "wr2.h"

#define PLATES 12               /* ids 1 .. 12 = stdstuff/Plate01.tga .. Plate12.tga */
#define PLATE_CHARS 11          /* as many as the menu of the original lets one type */

/* 256x64 BGRA with all smaller sizes; text as typed (it goes through plate_clean). 1 = ok, to be freed with
 * wr2_free_picture; 0 = no such plate, or a file is missing or damaged (p is then empty). */
int  plate_make(const char *game, int id, const char *text, wr2_picture *p);
/* 1 = the car shows its parts nplate_us_* and hides nplate_eu_*, 0 = the other way round (also for unknown ids) */
int  plate_american(int id);
/* in place: what the font can show, at most PLATE_CHARS characters and size - 1. UTF-8 or Latin-1 in. */
void plate_clean(char *text, int size);
#endif
