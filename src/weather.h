/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - wind and rain: how strong they are, where puddles lie, the rings in them, and the drops on the glass before the eye.
 * All of this is our own (docs/formats.md, "Wind, water, rain"). Knows no graphics. */
#ifndef WEATHER_H
#define WEATHER_H
enum { WEATHER_DRY, WEATHER_LIGHT, WEATHER_HEAVY, WEATHER_RAINS };
#define WEATHER_RINGS 24
#define WEATHER_DROPS 900
typedef struct {
    float wind[2] /* x, z: where it blows to, length 1 */, force /* 0 calm .. 1 a storm */, blown /* dm the air has moved so far: gusts travel with it */;
    float rain /* 0 .. 1 */, wet /* 0 .. 1, the ground */;
    float ring[WEATHER_RINGS][4];                        /* x, z in the world, age in s, strength (0 = none) */
} weather;
typedef struct { float x, y /* 0 .. 1 from the bottom left, x in heights of the picture */, r /* of its half width */, dx, dy /* its way in the last second */; } weather_drop;

void weather_set(int rain, int at_once);                 /* WEATHER_...; at_once: the ground is already wet */
const weather *weather_now(void);
void weather_step(float dt);                             /* wind, wetness, rings */
float weather_puddle(float x, float z);                  /* 0 = none .. 1 = middle of one, on level hard ground when it is wet. The same as puddle() in modern.hlsl */
void weather_ring(float x, float z, float strength);
/* the glass: wide = width / height of the picture; speed ahead, m/s; ahead, side: how fast that changes and how it is pushed to the right, m/s^2; open: rain reaches it */
void weather_glass(float dt, float wide, float speed, float ahead, float side, int open);
void weather_splash(int drops);                          /* water flies against it */
void weather_wipe(void);
int weather_drops(const weather_drop **d);
#endif
