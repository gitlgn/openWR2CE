/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drawing interface. draw_vulkan.c is the only file that knows the graphics API. */
#ifndef DRAW_H
#define DRAW_H
#include "wr2.h"
typedef struct { float eye[3], right[3], up[3], fwd[3], tan_y, reach /* dm of clear sight */, time; } draw_view;
typedef struct { int triangles, objects, calls; double gpu_ms /* of an earlier frame; 0 = not known yet */; } draw_count;

int  draw_init(void *window, int w, int h, char *why, int nwhy);         /* an SDL_Window, or NULL = pictures only */
const char *draw_card(void);
void draw_resize(int w, int h);
int  draw_scenery(const char *game, const wr2_scenery *s, int *missing);  /* takes over all it needs; 0 = failed */
void draw_frame(const draw_view *v, int sky, draw_count *n);              /* must be followed by one of the next two */
int  draw_show(void);                                                     /* into the window; 0 = the card is lost */
int  draw_picture(const char *path);                                      /* as .bmp; NULL = only wait until it is drawn */
#endif
