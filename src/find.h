/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - where the games are installed: looks through what Steam and GOG.com have put on this computer. Knows no game: is() says what is one. Ours. */
#ifndef FIND_H
#define FIND_H
int find_game(int (*is)(const char *folder), char *out, int size);      /* 1 = found; UTF-8 */
int find_steam(char *out, int size);                     /* the folder with Steam's games, where a question for one had best begin; 0 = no Steam */
#endif
