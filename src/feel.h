/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what the hands feel of the driving: tyres, ground, blows. Ours: a gamepad shakes, a steering wheel pulls (docs/formats.md, "Controls"). */
#ifndef FEEL_H
#define FEEL_H
#include "drive.h"
void feel_step(const drive_pose *p);                     /* after each step of the driving, car 0 */
void feel_hands(float dt);                               /* once a frame: to the devices */
void feel_nothing(void);
#endif
