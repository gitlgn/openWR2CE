/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drawing interface. draw_d3d11.c is the only file that knows the graphics API. */
#ifndef DRAW_H
#define DRAW_H
#include "wr2.h"
typedef struct { float eye[3], right[3], up[3], fwd[3], tan_y, reach /* dm of clear sight */, time; } draw_view;
typedef struct { int triangles, objects, calls; double ms; } draw_count;

int  draw_init(void *hwnd, int w, int h, char *why, int nwhy);          /* hwnd NULL = picture only */
void draw_resize(int w, int h);
int  draw_scenery(const char *game, const wr2_scenery *s, int *missing);  /* takes over all it needs; 0 = failed */
void draw_frame(const draw_view *v, int sky, draw_count *n);
int  draw_picture(const char *path);                                      /* the last frame as .bmp */
void draw_show(int vsync);
#endif
