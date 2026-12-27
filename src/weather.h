/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - wind and rain: how strong they are, where puddles lie, the rings in them, and the drops on the glass before the eye.
 * All of this is our own (docs/formats.md, "Wind, water, rain"). Knows no graphics. */
#ifndef WEATHER_H
#define WEATHER_H
enum { WEATHER_DRY, WEATHER_LIGHT, WEATHER_HEAVY, WEATHER_TURNS /* it changes, by lot */, WEATHER_COMES /* dry, then rain */, WEATHER_CLEARS /* rain, then dry */, WEATHER_SNOW /* it falls all the time and lies */, WEATHER_FOG /* dry, but one sees no further than 100 m */, WEATHER_RAINS };
#define WEATHER_RINGS 24
#define WEATHER_DROPS 900
typedef struct {
    float wind[2] /* x, z: where it blows to, length 1 */, force /* 0 calm .. 1 a storm */, blown /* dm the air has moved so far: gusts travel with it */;
    float rain /* 0 .. 1 */, wet /* 0 .. 1, the ground */, cover /* 0 .. 1, cloud: it comes before the rain */, snow /* 0 .. 1, falling; rain is less then */, white /* 0 .. 1, how much of it lies; wet is less then */, fog /* 0 .. 1 */, sand /* 0 .. 1, how much blows over the ground */;
    float ring[WEATHER_RINGS][4];                        /* x, z in the world, age in s, strength (0 = none) */
} weather;
typedef struct { float x, y /* 0 .. 1 from the bottom left, x in heights of the picture */, r /* of its half width */, dx, dy /* its way in the last second */, white /* 1 a flake .. 0 a drop */; } weather_drop;

/* how the weather goes during a drive: known beforehand for each second, from a number alone, so that a replay has the same. After an hour it runs backwards */
#define WEATHER_COURSE 3600
#define WEATHER_PARTS 5
typedef struct { int kind /* WEATHER_... */, seed; float whole /* s the drive will take about */, at[WEATHER_COURSE + 1][WEATHER_PARTS] /* what falls, how much lies on the ground, cover, share of the first two that is snow, fog */; } weather_course;
void weather_plan(weather_course *c, int kind, int seed, float whole);
void weather_turn(weather_course *c, int kind, int seed, float now);     /* from now on another one: it comes within seconds, the ground follows */
void weather_at(const weather_course *c, float t, float o[WEATHER_PARTS]);
void weather_set(const float at[WEATHER_PARTS]);                     /* that is how it is just now */
const weather *weather_now(void);
void weather_sand(float much);                           /* how much this place has, when dry */
void weather_step(float dt);                             /* wind, rings */
float weather_puddle_in(float x, float z, float wet);     /* the same for a ground so wet */
float weather_ice(float x, float z);                    /* the same places under snow: ice, 0 .. 1; ice() in modern.hlsl */
float weather_puddle(float x, float z);                  /* 0 = none .. 1 = middle of one, on level hard ground when it is wet. The same as puddle() in modern.hlsl */
void weather_ring(float x, float z, float strength);
/* the glass: wide = width / height of the picture; speed ahead, m/s; ahead, side: how fast that changes and how it is pushed to the right, m/s^2; open: rain reaches it */
void weather_glass(float dt, float wide, float speed, float ahead, float side, int open);
void weather_splash(int drops);                          /* water flies against it */
void weather_wipe(void);
int weather_drops(const weather_drop **d);
#endif
