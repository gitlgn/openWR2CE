/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - pictures of N.I.C.E. 2 and N.I.C.E. 1 on the pages of their careers (pages.h: sheet_pic), read from the installed games when
 * a page wants them, put together and made as small as they are shown. Knows no graphics and no menu. */
#ifndef ART_H
#define ART_H
#include "pages.h"

void art_folders(const char *nice2, const char *nice1);      /* the games' folders, "" or NULL = not there; the strings must stay */
int  art_there(int game, const char *file);                  /* is this picture in that game? Remembered */
/* BGRA, top down, straight alpha, to be freed; no larger than w_max x h_max, its own shape kept. NULL = a file is missing or damaged */
unsigned char *art_picture(const sheet_pic *p, int w_max, int h_max, int *w, int *h);
#endif
