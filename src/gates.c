/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see gates.h */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gates.h"

/* "104.18 16", then a line for each gate: the track's node, the time there, the time to the next; behind // is a remark */
static int times(const char *game, const char *scenery, int number, const char *kind, int *node, float *gives, float *gold)
{
    char path[600]; int size, n = 0; char *t, *l; float whole, at;
    *gold = 0, snprintf(path, sizeof path, "%s/RaceDat/%s_%02d.%s", game, scenery, number, kind);
    if (!(t = (char *)wr2_load_file(path, &size))) return 0;
    if (sscanf(t, "%f", &whole) == 1 && whole > 0 && whole < 3600) *gold = whole;
    for (l = strchr(t, '\n'); l && n < GATES; l = strchr(l + 1, '\n')) if (sscanf(l + 1, "%d %f %f", &node[n], &at, &gives[n]) == 3) { if (!(gives[n] >= 0 && gives[n] < 3600)) gives[n] = 0; n++; }
    free(t);
    return n;
}
static int fits(const race_gate *g)
{
    int k; float l = 0;
    for (k = 0; k < 3; k++) { if (!(fabsf(g->pos[k]) < 1e6f)) return 0; l += g->ahead[k] * g->ahead[k]; }
    return l > .9f && l < 1.1f;
}
int gates_way(const char *game, const char *scenery, int number, race_gate *g, float *gold)
{
    char path[600]; int size, n, i, k, node[GATES]; float gives[GATES]; uint8_t *b; const int m = times(game, scenery, number, "wpt", node, gives, gold);
    snprintf(path, sizeof path, "%s/Scenarios/%s/All/Tracks/%s_%02d.wtr", game, scenery, scenery, number);
    if (!(b = wr2_load_file(path, &size))) return 0;
    if (size < 16 || (memcpy(&n, b, 4), n < 2) || n > GATES || (size - 16) / 52 < n) { free(b); return 0; }
    for (i = 0; i < n; i++) {
        memcpy(g[i].pos, b + 16 + 52 * i + 4, 12), memcpy(g[i].m, b + 16 + 52 * i + 16, 36);
        for (k = 0; k < 3; k++) g[i].ahead[k] = g[i].m[3 * k + 2];
        g[i].reach = 70, g[i].wide = 1, g[i].gives = i < m ? gives[i] : 0;
        if (!fits(&g[i])) { free(b); return 0; }
    }
    for (i = 0; i < n; i++) {                            /* many look the wrong way in the file: each has to look to the next one, the last away from the one before, as the original turns them */
        const race_gate *from = &g[i + 1 < n ? i : i - 1], *to = from + 1; float d = 0;
        for (k = 0; k < 3; k++) d += (to->pos[k] - from->pos[k]) * g[i].ahead[k];
        if (d < 0) for (k = 0; k < 3; k++) g[i].ahead[k] = -g[i].ahead[k], g[i].m[3 * k] = -g[i].m[3 * k], g[i].m[3 * k + 2] = -g[i].m[3 * k + 2];
    }
    free(b);
    return n;
}
int gates_track(const char *game, const char *scenery, int number, const wr2_node *way, int n, race_gate *g, float *gold)
{
    int i, k, got = 0, node[GATES]; float gives[GATES]; const int m = times(game, scenery, number, "cpt", node, gives, gold);
    for (i = 0; i < m; i++) {
        const wr2_node *a; float half, middle; race_gate *q = &g[got];
        if (node[i] < 0 || node[i] >= n) continue;
        a = &way[node[i]], half = (a->right - a->left) / 20.f, middle = (a->right + a->left) / 20.f;
        for (k = 0; k < 3; k++) q->pos[k] = a->pos[k] + a->m[3 * k] * middle, q->ahead[k] = a->m[3 * k + 2];
        memcpy(q->m, a->m, 36), q->pos[1] += 15, q->reach = half + 10, q->wide = half / 50, q->gives = gives[i];
        if (fits(q) && half > 5) got++;
    }
    return got;
}
wr2_node *gates_line(const race_gate *g, int n, int *nodes)
{
    enum { EACH = 16 }; wr2_node *w = calloc((size_t)n * EACH, sizeof *w); int i, k, j;
    if (!w) return NULL;
    for (*nodes = n * EACH, i = 0; i < n; i++) for (j = 0; j < EACH; j++) {
        const race_gate *a = &g[i ? i - 1 : 0], *b = &g[i], *c = &g[i + 1 < n ? i + 1 : n - 1], *d = &g[i + 2 < n ? i + 2 : n - 1]; const float t = j / (float)EACH;
        for (k = 0; k < 3; k++) w[i * EACH + j].pos[k] = .5f * (2 * b->pos[k] + (c->pos[k] - a->pos[k]) * t + (2 * a->pos[k] - 5 * b->pos[k] + 4 * c->pos[k] - d->pos[k]) * t * t + (3 * b->pos[k] - a->pos[k] - 3 * c->pos[k] + d->pos[k]) * t * t * t);
        for (k = 0; k < 9; k += 4) w[i * EACH + j].m[k] = 1;
    }
    return w;
}
