/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - photo mode: the world stands still, the camera is free (docs/formats.md, "Photo mode"). Knows SDL's keys, no graphics. */
#ifndef PHOTO_H
#define PHOTO_H
#include <SDL3/SDL.h>
#include "camera.h"
#include "ground.h"
typedef struct { int on, bare /* no text */; float eye[3], yaw, pitch, tilt /* rad */, tan_y, focus /* dm, 0 = on the car */, wide /* dm */, gain; } photo;
extern photo g_photo;
void photo_begin(const float eye[3], float yaw, float pitch, float tan_y);
enum { PHOTO_NOT, PHOTO_USED, PHOTO_TAKE, PHOTO_END };
int  photo_event(const SDL_Event *e);
void photo_turn(float aside, float down);                /* rad */
/* go: ahead, aside, up, -1 .. 1; not through the ground or a wall. NULL = there is no ground */
void photo_move(const float go[3], int fast, float dt, const ground *g);
/* car: where it is. The distance the lens is set to, dm */
float photo_see(const float car[3], camera_look *o);
const char *photo_line(float focus);                     /* what is set, and which of it the arrows change */
const char *photo_help(void);
#endif
