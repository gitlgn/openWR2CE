/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what else World Racing 2 has around its races, as pages (pages.h): the ranking, the demo race, the language and how the menu looks;
 * and the race to watch while nobody does anything. */
#ifndef MORE_H
#define MORE_H
void more_open(const char *game);                        /* before the menu */
int  more_language(void);                                /* the menu speaks what is set. 0 = there is no such language */
int  more_tip(void);                                     /* the text number of the next tip, 0 = none; counts on */
int  more_film(int which, char *path, int size);         /* REST_FILM_... of wr2rest.h; 0 = not there */
int  more_champion(void);                                /* every mission of the career has a medal and its film was not shown yet; asked once */
int  more_attract(void);                                 /* puts a race to watch into the menu's choice; 0 = none */
#endif
