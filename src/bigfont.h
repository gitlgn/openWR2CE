/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - World Racing 2's letters made of triangles (stdstuff/BigFont.vef), those of the countdown, as one large picture: sharp at any size. Knows no graphics. */
#ifndef BIGFONT_H
#define BIGFONT_H
#include "wr2.h"
#define BIGFONT_SIGNS 13                                 /* the figures and GO! */
typedef struct { float left[BIGFONT_SIGNS], step[BIGFONT_SIGNS]; } bigfont;
typedef struct { float x, y, w, h /* where its cut lies, from the pen on the line, y down; 1 = the size of the letters */, step /* to the next pen */, u0, v0, u1, v1; } bigfont_cut;
int bigfont_load(const char *path, bigfont *f, wr2_picture *p);    /* white with alpha; 0 = missing or damaged. Then wr2_free_picture */
int bigfont_sign(const bigfont *f, int c, bigfont_cut *q);         /* 0 = not among them */
#endif
