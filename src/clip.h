/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - cutting flat shapes at the faces of a body: the way World Racing 2 finds out where things touch. q needs room for 25 corners. */
#ifndef CLIP_H
#define CLIP_H
#include <string.h>
/* what of a flat shape lies behind a face; the order of the sums matters: a corner exactly on the face is dropped */
static int cut(const float (*p)[3], int n, const float *h, const float *s, float (*q)[3])
{
    float was[3], now[3], a, b, t; int j, k, m = 0;
    for (k = 0; k < 3; k++) was[k] = p[n - 1][k] - h[k];
    for (a = (was[0] * s[0] + was[1] * s[1] + was[2] * s[2]), j = 0; j < n && m < 24; j++, memcpy(was, now, 12), a = b) {
        for (k = 0; k < 3; k++) now[k] = p[j][k] - h[k];
        b = now[0] * s[0] + now[1] * s[1] + now[2] * s[2];
        if (a < 0) { for (k = 0; k < 3; k++) q[m][k] = was[k] + h[k]; m++; }
        if (!(a * b < 0) || m >= 24) continue;
        if (a >= 0) for (t = a / (a - b), k = 0; k < 3; k++) q[m][k] = (now[k] - was[k]) * t + was[k] + h[k];
        else for (t = b / (b - a), k = 0; k < 3; k++) q[m][k] = now[k] + (was[k] - now[k]) * t + h[k];
        m++;
    }
    return m;
}
#endif
