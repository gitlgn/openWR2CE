/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - where one looks from while driving (docs/formats.md, "Views"). Knows no graphics. */
#ifndef CAMERA_H
#define CAMERA_H
#include "car.h"
#include "drive.h"
enum { VIEW_FAR, VIEW_NEAR, VIEW_INSIDE, VIEW_BONNET, VIEW_BUMPER, VIEW_COUNT };
typedef struct { float eye[3], right[3], up[3], fwd[3], tan_y; } camera_look;
void camera_car(const car *c);                           /* measures it: where the driver's head is, the windscreen, the bumper */
int  camera_can(int view);                               /* does this car have it? */
/* dt < 0 = at once, after a jump. turned: how far one looks aside and down, rad. step < 0 = a fixed distance */
void camera_follow(const drive_pose *p, float dt, int view, int behind /* look back */, const float turned[2], const ground *g, const water *w, camera_look *o);
/* beside the track: from there onto the car, as television does */
void camera_watch(const float eye[3], const float at[3], float dt, camera_look *o);
/* chooses such places itself, always one that sees the car. dt as above */
extern int (*camera_leaves)(const float a[3], const float b[3]);            /* do leaves hide b from a? the ground does not know. NULL = never */
void camera_tv(const drive_pose *p, const float vel[3], float dt, const ground *g, const water *w, camera_look *o);
void camera_round(const drive_pose *p, float dt, const ground *g, camera_look *o);          /* goes round the car */
extern int camera_ours;                                  /* 0 = the original's places, lens and rope; 1 = calmer, further away with a narrower lens */
void camera_axes(float yaw, float pitch, camera_look *o);
#endif
