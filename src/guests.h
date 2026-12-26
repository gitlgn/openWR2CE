/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - cars nobody could drive: the street vehicles of World Racing 2 (Traffic/), four of which are cars that N.I.C.E. 2 knows by name
 * but does not have, and two models out of the scenery of N.I.C.E. 2, a camper and a station wagon. They are put behind the readers of nice2.h
 * and drive as cars of N.I.C.E. 2, whose files theirs are made like. Their codes begin with ~. Sources: docs/formats.md, "Guests". Knows no graphics. */
#ifndef GUESTS_H
#define GUESTS_H
void guests_use(const char *wr2);                        /* the folder, UTF-8. Call again when it changes */
int  guests(const char *nice2);                          /* how many there are; those of the scenery only with N.I.C.E. 2 */
const char *guest(int i);
int  guest_lost(const char *code);                       /* one of the lost ones, not just of the street */
const char *guest_sound(const char *code, char engine[80], char horn[80]);       /* the folder they are in, NULL = no guest */
#endif
