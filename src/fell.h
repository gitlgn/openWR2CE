/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - things that stand fast in World Racing 2 (trees, palms, poles): they shake when a car hits them, and thin ones break at the foot and
 * fall. Our own, the original never moves them; for strong crashes only. Knows neither graphics nor any car physics. */
#ifndef FELL_H
#define FELL_H
#include "ground.h"
typedef struct fell fell;
typedef struct { int obj, what /* 0 shaken, 1 snaps, 2 strikes the ground */, tree; float at[3], hard /* m/s */, size /* dm, of crown or thing */; } fell_bang;

fell *fell_make(wr2_scenery *s);                         /* s must stay; NULL = no memory */
void  fell_free(fell *f);
float fell_needs(const fell *f, int obj, float mass /* kg of the car */);    /* m/s at which it breaks; <= 0 = never */
/* 1 = it breaks and falls the way the car went (from now on nothing meets it), 0 = it only shakes, if at all */
int   fell_hit(fell *f, ground *g, int obj, const float at[3] /* dm */, const float vel[3] /* m/s, the car's */, float mass, float slows[3] /* m/s to add to the car's speed */);
void  fell_step(fell *f, const ground *g, float dt);
void  fell_show(fell *f, float t);                       /* writes matrices into s->obj: 0 = before the last step .. 1 = after it */
int   fell_down(const fell *f, int obj);                 /* 1 = lies or falls */
int   fell_bangs(fell *f, fell_bang *o, int most);       /* since the last call */
int   fell_size(const fell *f, int obj, float *height, float *width);        /* dm, width of the solid part at bumper height; 0 = never moves */
int   fell_leaves(const fell *f, const float a[3], const float b[3]);      /* 1 = leaves hide b from a, or a is among them */
#endif
