/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the fourth track of Austria lies in the archive of N.I.C.E. 2, but in none of its lists, and is not finished. This finishes it
 * while it is read; nothing of it is stored. From opennice (game/alps4.c): change both. docs/formats.md, "Tracks of N.I.C.E. 2". */
#ifndef ALPS4_H
#define ALPS4_H
#include <stddef.h>
#include <stdint.h>
/* n2track_read_game with this track in it: Austria/Austria4.*, the other way round Austria/Rustria4.*, and its line in Strecken.txt.
 * All else, and everything where the archive does not hold the level, as it lies in the folder. For n2track_read (n2track.h) */
uint8_t *alps4_read(const char *game, const char *path, size_t *size);
void alps4_forget(void);                                 /* the level kept from the last time */
#endif
