/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the sounds of the menu, read from the installed game. Without a sound card all of this does nothing. */
#ifndef SOUND_H
#define SOUND_H
enum { SOUND_CLICK, SOUND_SELECT, SOUND_START, SOUNDS };
void sound_open(const char *game);
void sound_volume(int percent);
void sound_play(int which);
#endif
