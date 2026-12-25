/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see armshape.c */
#ifndef ARMSHAPE_H
#define ARMSHAPE_H
#include "arms.h"
int arms_shape(int kind /* ARM_ */, car *c);             /* 0 = that one is not to be seen. forward = z, up = y; to be freed with car_free */
#endif
