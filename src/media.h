/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - films and music in the menu: the pages (pages.h), and playing one film with its sound. */
#ifndef MEDIA_H
#define MEDIA_H
void media_open(const char *game, const char *nice2, const char *nice1);         /* before the menu: which films there are is only looked up on its page */
int  media_play(const char *path, void (*after)(void));  /* a page with nothing but this film; after: once it is closed. 0 = not playable */
void media_keep(void (*keep)(void));                       /* called when a piece of music is taken out of the choice or put back */
#endif
