/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the road points of a level of N.I.C.E. 2 as that game has them, out of the .LVL: for what its other files say by road point or by distance
 * (src/n2pits.c, src/n2ambient.c). Mirrored as src/n2track.c does it. Formats: opennice, docs/formats.md. */
#ifndef N2ROAD_H
#define N2ROAD_H
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "n2track.h"
typedef struct { float pos[3] /* dm */, right[3], up[3], dist /* dm along the lap, by the file */; } n2road_point;
typedef struct { int n, mirrored; n2road_point *p; float lap; char folder[24], name[32] /* of the files: the level, "R..." the other way round */; } n2road;

static inline float n2road_num(const uint8_t *b) { float v; memcpy(&v, b, 4); return isfinite(v) && fabsf(v) < 1e7f ? v : 0; }
static inline int n2road_plain(const char *s) { return *s && !strpbrk(s, "/\\:") && !strstr(s, ".."); }
static inline int n2road_same(const char *a, const char *b) { for (; *a && *b; a++, b++) if ((*a | 32) != (*b | 32)) return 0; return !*a && !*b; }
/* level: as in Strecken.txt ("Austria1"); track 1, 2 the other way round, 3 and 4 the same as in a mirror. 0 = not there; p is to be freed */
static inline int n2road_load(const char *game, const char *level, int track, n2road *r)
{
    n2track_entry list[64]; char path[200]; uint8_t *b; size_t size = 0, at; int i, k, count, nr;
    memset(r, 0, sizeof *r);
    if (!game || !level || track < 1 || track > 4 || !*game) return 0;
    for (count = n2track_list(game, list, 64), i = 0; i < count; i++) if (n2road_same(list[i].level, level)) snprintf(r->folder, sizeof r->folder, "%s", list[i].folder), snprintf(r->name, sizeof r->name, "%s", list[i].level);
    if (!n2road_plain(r->folder) || !n2road_plain(r->name)) return 0;
    if ((track - 1) & 1) r->name[0] = 'R';
    r->mirrored = track > 2;
    snprintf(path, sizeof path, "%s/%s.LVL", r->folder, r->name);
    if (!(b = n2track_read(game, path, &size))) return 0;
    if (size < 12) { free(b); return 0; }
    nr = b[4] | b[5] << 8, at = 12 + 16u * (size_t)(b[0] | b[1] << 8) + 48u * (size_t)(b[2] | b[3] << 8);
    if (nr < 8 || at > size || 76u * (size_t)nr > size - at || !(r->p = calloc((size_t)nr, sizeof *r->p))) { free(b); return 0; }
    for (i = 0; i < nr; i++) {
        const uint8_t *s = b + at + 76u * (size_t)i; n2road_point *p = &r->p[i]; const float file = n2road_num(s + 16); float d = 0;
        for (k = 0; k < 3; k++) p->pos[k] = n2road_num(s + 4 * k), p->right[k] = n2road_num(s + 20 + 12 * k), p->up[k] = n2road_num(s + 24 + 12 * k);
        if (r->mirrored) p->pos[0] = -p->pos[0], p->right[1] = -p->right[1], p->right[2] = -p->right[2], p->up[0] = -p->up[0];
        if (i) { for (k = 0; k < 3; k++) d += (p->pos[k] - p[-1].pos[k]) * (p->pos[k] - p[-1].pos[k]); d = sqrtf(d); }
        p->dist = !i ? file : file > p[-1].dist ? file : p[-1].dist + d;        /* some files have zeros here and there */
    }
    {   float d = 0; for (k = 0; k < 3; k++) d += (r->p[0].pos[k] - r->p[nr - 1].pos[k]) * (r->p[0].pos[k] - r->p[nr - 1].pos[k]); r->lap = r->p[nr - 1].dist + sqrtf(d); }
    r->n = nr, free(b);
    return r->lap > 100 ? 1 : (free(r->p), r->p = NULL, r->n = 0);
}
/* lines end with CR or LF, quotes do not count, ';' begins a comment line */
static inline char *n2road_line(char **t)
{
    char *s = *t, *e, *o, *c;
    while (s && *s) {
        e = s + strcspn(s, "\r\n"), *t = *e ? e + 1 : e, *e = 0;
        for (o = c = s; *c; c++) if (*c != '"') *o++ = *c;
        *o = 0;
        if (*s && *s != ';') return s;
        s = *t;
    }
    return NULL;
}
#endif
