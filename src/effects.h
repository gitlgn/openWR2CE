/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what driving leaves in the air and on the ground: smoke, dust, stones, sparks, flying bits, the marks of the tyres, flames from the exhaust.
 * The original's rules (docs/formats.md "Smoke, dust, sparks"). Knows no graphics: it only says which triangles there are. */
#ifndef EFFECTS_H
#define EFFECTS_H
#include "drive.h"
typedef struct { float pos[3], uv[2]; uint8_t colour[4] /* r g b, how much it covers */; } effect_corner;
enum { EFFECT_MARK, EFFECT_BIT /* no picture */, EFFECT_STONE, EFFECT_SMOKE, EFFECT_SPARK /* adds light */, EFFECT_FLAME /* adds light */, EFFECT_GLOW /* a lamp, adds light */, EFFECT_BOARD /* a light arrow, no picture, adds light */, EFFECT_WATER /* no picture, only in the modern look: mist, or with the second uv below 0 a drop */, EFFECT_KINDS };        /* in the order to draw them */
#define EFFECT_CORNERS 90000
void effects_clear(void);
void effects_wheels(int car, const drive_wheel w[4], float dt);          /* after each step: what its tyres do */
void effects_scrape(int car, const drive_scrape *s, const float paint[3], float dt);          /* it drags along something hard */
void effects_engine(int car, const float at[3], const wr2_damage *h, float dt);               /* at: where the smoke of a bad engine comes out, world */
void effects_burst(const float at[3], const float side[3], const float ahead[3], float speed);         /* a tyre bursts */
void effects_exhaust(int car, int nitro, float revs /* 1 = the most it has */, int shift /* the gear changes in this moment */, float dt);          /* how large its flames are */
int effects_spray(const float at[3]);                                    /* how much of the water in the air is just there */
void effects_shards(const float at[3], const float axis[3][3], const float half[3], const float vel[3], const float colour[3], int n);     /* a window or a lamp breaks: at world, half along the axes, dm; vel m/s */
void effects_step(float dt);                                             /* once after all cars */
/* the triangles as they are now, three corners each; first[kind] .. first[kind + 1] belong to a kind. rest: how long after the last step, s, up to a step before it */
const effect_corner *effects_show(const float eye[3], const float right[3], const float up[3], float rest, int first[EFFECT_KINDS + 1]);
void effects_flame(int car, const wr2_mesh *m, const float size[2] /* the most wide, long */, const float at[3][4], const float eye[3]);           /* only for the next effects_show; place -> world */
void effects_board(const wr2_mesh *m, const float at[3][4], const uint8_t colour[4]);          /* likewise */
void effects_lamp(const float at[3], const float ahead[3] /* where it shines */, float size, const uint8_t colour[4], float level /* 0 .. 1 */, const float eye[3], const float right[3], const float up[3], float tan_y);          /* likewise */
#endif
