/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - points for drifts: the original's rules (docs/formats.md, "Drift points"). Knows no car, no track, no graphics. */
#ifndef DRIFT_H
#define DRIFT_H
typedef struct { float vel[3] /* m/s */, right[3], up[3], forward[3], sideways /* what pushes it to its right, m/s^2 */, grip /* of car and ground together, 1 = 1 g */, track[3] /* which way the track goes */, off /* its middle, m */, calm /* s since it last hit something */; } drift_look;
typedef struct { int state /* DRIFT_ */, back /* it looks the wrong way */, last /* points of the last one */, count; float points, time, pause; int total; } drift;
enum { DRIFT_NOT, DRIFT_ON, DRIFT_PAUSE /* it may still go on */ };
/* one step later. 1 = one is over and counts: last */
int drift_step(drift *d, const drift_look *q, float dt);
#endif
