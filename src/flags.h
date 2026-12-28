/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - flags for the lands of the older games' tracks, drawn here in the shape of World Racing 2's own five. Knows no graphics. */
#ifndef FLAGS_H
#define FLAGS_H
#include <stdint.h>
enum { FLAG_SIZE = 280 };
/* land: the tracks' folder ("Austria", "N1Greece"); out: FLAG_SIZE x FLAG_SIZE x 4, BGRA, top down; 0 = no such flag. out NULL = only asks */
int flag_draw(const char *land, uint8_t *out);
#endif
