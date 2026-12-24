/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/guide.c on every track of a game folder: drives round it at a steady speed and says what was shown.
 * cc -Isrc -o guide tools/guide.c src/guide.c src/wr2.c src/wr2streets.c src/wr2car.c src/nice2.c src/finer.c src/wr2drive/rival.c -lm; guide <game folder> [km/h] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "guide.h"

int main(int argc, char **argv)
{
    static const char *const name[] = {"Egypten", "Hawaii", "HHeimRing", "Italien", "Miami", "Testcenter"};
    const float speed = argc > 2 ? (float)atof(argv[2]) / 3.6f : 30; int i, t, k, all = 0;
    if (argc < 2) return fprintf(stderr, "guide <game folder> [km/h]\n"), 1;
    for (i = 0; i < (int)(sizeof name / sizeof *name); i++) for (t = 1; t <= 32; t++) {
        static wr2_scenery s; static guide_map m; static guide_light l[400]; static wr2_streets net; wr2_node *way; wr2_bend *bend; wr2_board *board; char why[300]; int n, nbends, nboards, kinds[6] = {0}, red = 0, lit = 0, most = 0, strokes = 0, line = 0, streets; float eye[3], at[GUIDE_LINE][3][4]; guide_arrow a;
        snprintf(s.folder, sizeof s.folder, "%s/Scenarios/%s", argv[1], name[i]), snprintf(s.name, sizeof s.name, "%s", name[i]);
        if (!(way = wr2_load_track(&s, 1, t, &n))) continue;
        nboards = wr2_load_boards(&s, 1, t, n, &bend, &nbends, &board), streets = wr2_load_streets(argv[1], name[i], &net, why, sizeof why);
        guide_streets(streets ? &net : NULL);
        if (!guide_track(way, n, bend, nbends, board, nboards)) { printf("%s %d: no track\n", name[i], t); goto next; }
        for (k = 0; k < n; k++) {
            const wr2_node *p = &way[k], *q = &way[(k + 1) % n]; float f[3] = {p->m[2], p->m[5], p->m[8]}, v[3], len = 0; int j, steps;
            for (j = 0; j < 3; j++) v[j] = f[j] * speed, eye[j] = p->pos[j] - f[j] * 60, len += (q->pos[j] - p->pos[j]) * (q->pos[j] - p->pos[j]);
            for (steps = (int)fminf(200, sqrtf(len) / (speed * 10) * 60) + 1; steps > 0; steps--) guide_step(p->pos, f, v, 1, GUIDE_ARCADE, 1.f / 60);
            j = guide_lights(eye, l, 400), most = j > most ? j : most, lit += j > 0;
            guide_map_begin(&m, p->pos, f), guide_map_spot(&m, way[0].pos, GUIDE_CROSS, 9, (const uint8_t[4]){255, 255, 255, 255}), strokes = m.nstrokes > strokes ? m.nstrokes : strokes, line += guide_line(at) == GUIDE_LINE;
        }
        for (k = 0; k < n; k++) {
            float f[3] = {way[k].m[2], way[k].m[5], way[k].m[8]}, v[3] = {f[0] * speed, f[1] * speed, f[2] * speed}; int j;
            for (j = 0; j < 8; j++) guide_step(way[k].pos, f, v, 1, GUIDE_CLASSIC, 1.f / 60);
            guide_turn(&a), j = abs(a.kind); if (j > 5) { printf("bad kind %d\n", a.kind); return 1; }
            kinds[j]++, red += a.kind && a.colour[1] < .5f;
        }
        printf("%-10s %2d: %5d points, %3d bends with %4d boards; shown: none %d, 1: %d, 2: %d, 3: %d, back %d, double %d; too fast %d; lights at %d points, at most %d; map at most %d lines%s\n", name[i], t, n, nbends, nboards, kinds[0], kinds[1], kinds[2], kinds[3], kinds[4], kinds[5], red, lit, most, strokes, line == n ? "" : " IDEAL LINE MISSING"), all++;
next:   guide_clear(), free(way); if (nboards) free(bend), free(board); if (streets) wr2_free_streets(&net);
    }
    return printf("%d tracks\n", all), !all;
}
