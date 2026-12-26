/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the pages for races in the LAN (lan.h): the games there are, and the lobby. They are lists (pages.h) and send the player to World Racing 2's own pages
 * for the track, the car and the race. Knows no graphics and no driving. */
#ifndef LOBBY_H
#define LOBBY_H
void lobby_pages(void);                                  /* once, before the first menu_open */
int  lobby_again(const char *way /* lan_way_back */);    /* the program was started anew after a race: back into the lobby. 0 = it cannot be */
void lobby_step(void);                                   /* for each picture of the menu */
int  lobby_test(int players);                            /* without anybody at the keys: ready at once, the host starts when so many are there. 1 = it starts */
int  lobby_starts(void);                                 /* the host has given the start: load */
#endif
