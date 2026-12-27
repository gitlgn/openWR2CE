/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what driving leaves in the air and on the ground: smoke, dust, stones, sparks, flying bits, the marks of the tyres, flames from the exhaust.
 * The original's rules (docs/formats.md "Smoke, dust, sparks"). Knows no graphics: it only says which triangles there are. */
#ifndef EFFECTS_H
#define EFFECTS_H
#include "drive.h"
typedef struct { float pos[3], uv[2]; uint8_t colour[4] /* r g b, how much it covers */; } effect_corner;
enum { EFFECT_MARK, EFFECT_BIT /* no picture */, EFFECT_STONE, EFFECT_SMOKE, EFFECT_SPARK /* adds light */, EFFECT_FLAME /* adds light */, EFFECT_GLOW /* a lamp, adds light */, EFFECT_BOARD /* a light arrow, no picture, adds light */, EFFECT_WATER /* no picture, only in the modern look: mist, or with the second uv below 0 a drop */, EFFECT_BILLOW /* the same: dense smoke, dust, steam, fire. uv: + 2 for each step of its shape and of its heat, 31 = white hot */, EFFECT_SHOT /* a gun's shot as the original has it, adds light, in both looks */, EFFECT_KINDS };        /* in the order to draw them */
#define EFFECT_CORNERS 98000
void effects_clear(void);
void effects_wheels(int car, const drive_wheel w[4], float dt);          /* after each step: what its tyres do */
void effects_scrape(int car, const drive_scrape *s, const float paint[3], float dt);          /* it drags along something hard */
void effects_engine(int car, const float at[3], const wr2_damage *h, float dt);               /* at: where the smoke of a bad engine comes out, world */
void effects_burst(const float at[3], const float side[3], const float ahead[3], float speed);         /* a tyre bursts */
void effects_exhaust(int car, int nitro, float revs /* 1 = the most it has */, int shift /* the gear changes in this moment */, float dt);          /* how large its flames are */
void effects_jet(int style);                             /* the flames from the next frame on: 0 = the original's model, 1 = a jet as in N.I.C.E. 1's film, 2 = like a real car's, 3 = nitro as in arcade racers */
int effects_spray(const float at[3]);                                    /* how much of the water in the air is just there */
void effects_shards(const float at[3], const float axis[3][3], const float half[3], const float vel[3], const float colour[3], int n);     /* a window or a lamp breaks: at world, half along the axes, dm; vel m/s */
/* our own, for the modern look; without effects_rich(1) nothing of it happens */
void effects_rich(int on);
void effects_crash(int car, const float at[3], const float vel[3], float hard /* change of speed, m/s */, const float dust[3] /* colour of the ground */);      /* a blow: sparks, steam, a cloud of dust */
#define EFFECT_BURNERS (DRIVE_CARS + 16)                 /* more numbers than cars: for the traffic */
void effects_burn(int car, const float at[3], const float vel[3], const wr2_damage *h, int wet /* no flame lives there */, float dt);          /* after each step: a bad engine smokes, a dead one burns; at: the engine, world, vel m/s */
void effects_blast(const float at[3], const float vel[3] /* m/s */);        /* something blows up */
void effects_zap(const float at[3], float wide, int n);  /* blue sparks */
void effects_trail(const float at[3], const float back[3] /* m/s */, int smokes);        /* once a step behind a missile */
void effects_splash(const float at[3], const float vel[3] /* m/s */, float hard, float size);        /* something falls into water: at its surface */
void effects_hull(const float (*line)[2], int n, float level, const float middle[3], const float vel[3], float hard, float dt);      /* drops along the line where the surface cuts a body: the original's rule */
void effects_bubbles(const float at[3] /* on the surface */, float much, float dt);
void effects_leaves(const float at[3], float size, int n, int bare /* chips of wood */);
typedef struct { float at[3], colour[3], reach /* dm */; } effect_light;
int  effects_lights(effect_light *o, int most);                          /* fires and sparks throw light, too */
void  effects_soil(int car, float much);                 /* for pictures: so dirty it is */
float effects_dirt(int car);
void effects_soil(int car, float much);                  /* so dirty it is now, 0 .. 1 */                                             /* 0 .. 1, by the original's rule: grows with what the wheels tear out of soft ground */
void effects_wash(int car, float much);                  /* dirt and snow */
float effects_snowed(int car);                           /* ours: snow that its wheels have thrown onto it, 0 .. 1 */
void effects_step(float dt);                                             /* once after all cars */
/* the triangles as they are now, three corners each; first[kind] .. first[kind + 1] belong to a kind. rest: how long after the last step, s, up to a step before it */
const effect_corner *effects_show(const float eye[3], const float right[3], const float up[3], float rest, int first[EFFECT_KINDS + 1]);
void effects_flame(int car, const wr2_mesh *m, const float size[2] /* the most wide, long */, const float at[3][4], const float eye[3]);           /* only for the next effects_show; place -> world */
void effects_board(const wr2_mesh *m, const float at[3][4], const uint8_t colour[4]);          /* likewise */
void effects_strip(const float p[4][3] /* near left, near right, far left, far right */, const float along[2] /* m */, const uint8_t colour[2][4] /* near, far */);          /* likewise: a piece of the line on the road */
void effects_shot(const wr2_mesh_vertex *v, int n, const float at[3][4], float level /* 0 .. 1 */);          /* likewise: n corners, three a triangle, their picture that of EFFECT_SHOT */
void effects_lamp(const float at[3], const float ahead[3] /* where it shines */, float size, const uint8_t colour[4], float level /* 0 .. 1 */, const float eye[3], const float right[3], const float up[3], float tan_y);          /* likewise */
#endif
