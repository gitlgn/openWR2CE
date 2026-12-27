/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what shows the way: arrows before the bends, light arrows beside them, the ideal line, the map. World Racing 2's rules
 * (docs/formats.md, "Showing the way"). Knows no graphics: it says where something is and what it looks like. Lengths in dm, speeds in m/s. */
#ifndef GUIDE_H
#define GUIDE_H
#include "wr2.h"
#include "wr2streets.h"

enum { GUIDE_OFF, GUIDE_ARCADE /* light arrows in the scenery */, GUIDE_CLASSIC /* a picture of the bend */ };
enum { GUIDE_BACK = 4 /* the wrong way */, GUIDE_DOUBLE = 5 /* a bend right after to the other side */, GUIDE_JUMP = 7 };
#define GUIDE_LINE 48                                    /* so many points of the ideal line are shown */
typedef struct { int kind /* 0 = none, 1 .. 3 = the tighter the more, or one of the above; < 0 = to the left */; float shown /* 0 .. 1 */, colour[3]; } guide_arrow;
typedef struct { float at[3][4] /* place -> world */; uint8_t colour[4]; } guide_light;
/* the map: pixels of the original from its middle, where the car is, which looks up; x to the right, y down */
#define GUIDE_MAP 64                                     /* so far to each side */
enum { GUIDE_DOT, GUIDE_CROSS /* the gate to come */, GUIDE_POINTER /* it lies farther there */, GUIDE_START };
typedef struct { float a[2], b[2], wide; uint8_t colour[4]; } guide_stroke;
typedef struct { int what; float at[2], size, turn /* rad, clockwise */; uint8_t colour[4]; } guide_mark;
typedef struct { int nstrokes, nmarks; guide_stroke stroke[3000]; guide_mark mark[48]; } guide_map;

void guide_clear(void);
void guide_streets(const wr2_streets *s);                 /* for the map; stays the caller's; NULL = none */
int  guide_track(const wr2_node *node, int n, const wr2_bend *bend, int nbends, const wr2_board *board, int nboards);        /* copied; a closed track. 0 = failed */
/* after each step: where the car is, which way it looks and moves, how much grip it has (1 = 1 g); arrows: GUIDE_ */
void guide_step(const float pos[3], const float ahead[3], const float vel[3], float grip, int arrows, float dt);
void guide_turn(guide_arrow *a);                         /* what to show at the top of the picture */
int  guide_lights(const float eye[3], guide_light *o, int most);
/* ours: the ideal line as a strip on the road, piece by piece; colour: green = go on, yellow = just right, red = brake; the last one of each: how much of it is seen */
#define GUIDE_STRIP 160
typedef struct { float at[4][3] /* near left, near right, far left, far right */, along[2] /* m, runs on evenly */; uint8_t colour[2][4] /* near, far */; } guide_piece;
int  guide_strip(guide_piece *o, int most, int all /* 0 = only where to brake */);
/* ours: away from the road */
typedef struct { float beyond /* m from its border; < 0 = on the road */, to[3] /* where to come back */; int other /* on another part of the track than the one that counts */; } guide_astray;
int  guide_off(const float pos[3], guide_astray *o);     /* after guide_step; 0 = no track */
int  guide_line(float at[GUIDE_LINE][3][4]);             /* the ideal line ahead, place -> world; how many */
void guide_map_begin(guide_map *m, const float pos[3], const float ahead[3]);            /* streets, track, start */
void guide_map_spot(guide_map *m, const float pos[3], int what, float size, const uint8_t colour[4]);      /* a gate becomes a pointer at the edge */
#endif
