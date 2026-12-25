/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a car of another physics as a box, so that wr2_phys_crash can reckon with it, and what has become of it. */
#ifndef WR2_BOX_H
#define WR2_BOX_H
#include "physics.h"
#include "../loose.h"
#include <string.h>
static void wr2_box_from(wr2_phys *c, wr2_car_data *d, const loose_car *b)
{
    int i, k;
    memset(c, 0, sizeof *c), d->nhull = 8, d->nfaces = 12, c->mass = b->mass, memcpy(c->inertia, b->inertia, 12), memcpy(c->pos, b->pos, 12), memcpy(c->old_pos, b->pos, 12), memcpy(c->vel, b->vel, 12), c->centre[1] = (b->lo[1] + b->hi[1]) * .5f;
    for (i = 0; i < 8; i++) for (k = 0; k < 3; k++) d->hull[i][k] = i >> k & 1 ? b->hi[k] : b->lo[k];
    for (i = 0; i < 12; i++) {                           /* two for each side of the box */
        const int x = i / 4, y = (x + 1) % 3, z = (x + 2) % 3, up = i >> 1 & 1, one = up << x;
        d->face[i][0] = (uint16_t)one, d->face[i][1] = (uint16_t)(one | (i & 1 ? 1 << z | 1 << y : 1 << y)), d->face[i][2] = (uint16_t)(one | (i & 1 ? 1 << z : 1 << y | 1 << z));
        for (k = 0; k < 3; k++) d->side[i][k] = k == x ? up ? 1.f : -1.f : 0;
    }
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) c->m[k][i] = c->old_m[k][i] = b->axis[i][k];
    for (i = 0; i < 3; i++) c->spin[i] = (b->axis[i][0] * b->spin[0] + b->axis[i][1] * b->spin[1] + b->axis[i][2] * b->spin[2]) * (i == 2 ? -1 : 1);
}
static void wr2_box_to(loose_car *b, const wr2_phys *c)
{
    int k;
    for (memcpy(b->pos, c->pos, 12), memcpy(b->vel, c->vel, 12), k = 0; k < 3; k++) b->spin[k] = c->m[k][0] * c->spin[0] + c->m[k][1] * c->spin[1] - c->m[k][2] * c->spin[2];
}
#endif
