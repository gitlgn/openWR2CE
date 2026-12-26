/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - do ground_near and ground_ray_near find the same as ground_ray?   neartest <World Racing 2> <scenery> */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/ground.h"
static float r(float a) { return a * (2 * (float)rand() / (float)RAND_MAX - 1); }
int main(int argc, char **argv)
{
    static wr2_scenery s; static ground_piece q[20000]; char why[300]; ground *g; int i, k, j, n, full = 0, hits = 0, bad = 0, most = 0;
    if (argc < 3 || !wr2_load_scenery(argv[1], argv[2], 1, &s, why, sizeof why) || !(g = ground_make(&s))) return 1;
    for (i = 0; i < 20000; i++) {
        float mid[3], lo[3], hi[3]; const float *at = i & 1 ? s.obj[rand() % s.nobjs].pos : s.vert[s.index[((unsigned)rand() * 32768u + (unsigned)rand()) % (3 * (unsigned)s.npolys)]].pos;
        for (k = 0; k < 3; k++) mid[k] = at[k] + r(15), lo[k] = mid[k] - 26, hi[k] = mid[k] + 26;
        if ((n = ground_near(g, lo, hi, q, 20000)) < 0) { full++; continue; }
        if (n > most) most = n;
        for (j = 0; j < 20; j++) {
            float a[3], b[3]; ground_hit x, y; int e, f;
            for (k = 0; k < 3; k++) a[k] = mid[k] + r(25), b[k] = mid[k] + r(25);
            e = ground_ray(g, a, b, &x), f = ground_ray_near(g, q, n, a, b, &y), hits += e;
            if (e != f || (e && fabsf(x.t - y.t) > 2e-3f)) bad++;
        }
    }
    printf("%s: %d lines, %d hits, %d differ, %d boxes too full, at most %d pieces\n", argv[2], 20 * i, hits, bad, full, most);
    return bad > hits / 1000;
}
