/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - ways of gates: read from the files of the game (docs/formats.md, "Gates"). */
#ifndef GATES_H
#define GATES_H
#include "wr2.h"
#include "race.h"
#define GATES 128
/* gold = the time the makers needed, s, 0 = not known. Both: how many, 0 = not there */
int gates_way(const char *game, const char *scenery, int number, race_gate *g, float *gold);                              /* across country, .wtr and .wpt */
int gates_track(const char *game, const char *scenery, int number, const wr2_node *way, int n, race_gate *g, float *gold); /* on a track, .cpt */
wr2_node *gates_line(const race_gate *g, int n, int *nodes);              /* a line through all of them, for the pilot of the tests */
#endif
