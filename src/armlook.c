/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the weapons as the older games have them, read from the installed game while the race is loaded: N.I.C.E. 2's Div/Objects, N.I.C.E. 1's OBJECTS (docs/formats.md,
 * "Weapons as the originals show them"). Made into meshes like a car's. Knows no graphics and no rules. */
#define _CRT_SECURE_NO_WARNINGS
#include "armlook.h"
#include "nice2.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif
#define TRIS 600
#define PARTS 12
#define N1 (1 / 12.f)                                    /* a unit of N.I.C.E. 1 in dm, as for its cars and tracks */
#define PATCH 16.f                                       /* half a patch of oil or nails: N.I.C.E. 2's, and how near a wheel sets one off (arms.c) */
enum { AS_IS, STAIN /* dark, the picture gives the outline */, SHAPE /* its own colours, the picture's alpha gives the outline */ };
typedef struct { float p[3], n[3], uv[2]; } corner;
typedef struct { corner c[3 * TRIS]; int of[TRIS], n, nparts; car_part part[PARTS]; car *to; } build;

static int part_of(build *b, int picture, int surface, int cut, const float *colour)
{
    car_part t = {0}; int k;
    t.picture = picture, t.surface = surface, t.cut = cut, memcpy(t.colour, colour, 12);
    for (k = 0; k < b->nparts; k++) if (b->part[k].picture == picture && b->part[k].surface == surface && b->part[k].cut == cut && !memcmp(b->part[k].colour, colour, 12)) return k;
    if (k < PARTS) b->part[b->nparts++] = t; else k = PARTS - 1;
    return k;
}
static void triangle(build *b, int part, const corner *c) { if (b->n < TRIS) memcpy(&b->c[3 * b->n], c, 3 * sizeof *c), b->of[b->n++] = part; }
static void facing(corner *c)                            /* its own normal for all three */
{
    float u[3], v[3], n[3], l; int i, k;
    for (k = 0; k < 3; k++) u[k] = c[1].p[k] - c[0].p[k], v[k] = c[2].p[k] - c[0].p[k];
    for (k = 0; k < 3; k++) n[k] = u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3];
    if ((l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2])) > 0) for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) c[i].n[k] = n[k] / l;
}
/* a picture of the game, its alpha made into what the part needs; -1 = not there */
static int picture_of(build *b, uint8_t *file, size_t n, int how)
{
    car *c = b->to; wr2_picture p; int i, k, varies = 0;
    if (!file) return -1;
    if (c->npictures == 32 || !nice2_tga(file, n, how != AS_IS, &p)) { free(file); return -1; }
    free(file);
    for (i = 1; i < p.levels; i++) free(p.data[i]), p.data[i] = NULL;
    p.levels = 1;
    for (i = 3; i < p.w * p.h * 4 && !varies; i += 4) varies = p.data[0][i] != p.data[0][3];
    for (i = 0; how != AS_IS && i < p.w * p.h; i++) {
        uint8_t *d = p.data[0] + 4 * (size_t)i; const int light = d[0] > d[1] ? d[0] > d[2] ? d[0] : d[2] : d[1] > d[2] ? d[1] : d[2];
        if (!varies || (how == STAIN && p.kind == 4 && light > 24 && d[3] == 255)) d[3] = light > 24 ? 255 : 0;
        if (how == STAIN) for (k = 0; k < 3; k++) d[k] = (uint8_t)(d[k] / 16);
    }
    wr2_smaller(&p);
    c->picture[c->npictures] = p;
    return c->npictures++;
}
/* grouped by part, into the one mesh of the car */
static int finish(build *b)
{
    car *c = b->to; car_mesh *m = &c->mesh[0]; int i, j, k;
    if (!b->n) return 0;
    m->vert = calloc((size_t)b->n * 3, sizeof *m->vert), m->part = calloc((size_t)b->nparts, sizeof *m->part);
    if (!m->vert || !m->part) { free(m->vert), free(m->part), m->vert = NULL, m->part = NULL; return 0; }
    for (k = 0; k < b->nparts; k++) {
        b->part[k].first = m->nverts;
        for (i = 0; i < b->n; i++) if (b->of[i] == k) for (j = 0; j < 3; j++) {
            const corner *s = &b->c[3 * i + j]; wr2_mesh_vertex *d = &m->vert[m->nverts++];
            memcpy(d->pos, s->p, 12), memcpy(d->normal, s->n, 12), memcpy(d->uv, s->uv, 8), d->colour[0] = d->colour[1] = d->colour[2] = d->colour[3] = 1;
        }
        b->part[k].count = m->nverts - b->part[k].first;
    }
    memcpy(m->part, b->part, (size_t)b->nparts * sizeof *m->part), m->nparts = b->nparts, c->nmeshes = 1;
    return 1;
}
/* what lies flat on the road: seen from above, a little over it, both ways round as the winding is not sure; width: half of its longer side, 0 = as it is */
static void lay(build *b, float width)
{
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}, s; int i, j; const int n = b->n;
    for (i = 0; i < 3 * n; i++) for (j = 0; j < 2; j++) lo[j] = fminf(lo[j], b->c[i].p[2 * j]), hi[j] = fmaxf(hi[j], b->c[i].p[2 * j]);
    s = width > 0 ? width / fmaxf(1, fmaxf(hi[0] - lo[0], hi[1] - lo[1]) / 2) : 1;
    for (i = 0; i < 3 * n; i++) { corner *c = &b->c[i]; for (j = 0; j < 2; j++) c->p[2 * j] = (c->p[2 * j] - (lo[j] + hi[j]) / 2) * s; c->p[1] = .2f, c->n[0] = c->n[2] = 0, c->n[1] = 1; }
    for (i = 0; i < n; i++) { corner c[3]; c[0] = b->c[3 * i], c[1] = b->c[3 * i + 2], c[2] = b->c[3 * i + 1], triangle(b, b->of[i], c); }
}
/* N.I.C.E. 2: Div/Objects/<name>.OIF, pictures Div/Textures */
static int of_nice2(build *b, const char *game, const char *name, int how)
{
    char file[48]; n2_mesh *m; int i, k, q, seen[8], ok; size_t n;
    if (!game[0]) return 0;
    snprintf(file, sizeof file, "%s.OIF", name);
    if (!(m = nice2_mesh(game, "Div/Objects", file))) return 0;
    for (i = 0; i < 8; i++) seen[i] = -2;
    for (i = 0; i < m->npolys; i++) {
        const n2_poly *p = &m->poly[i]; const int textured = (p->flags & 0x20) && p->tex >= 0 && p->tex < 8; float colour[3] = {1, 1, 1}; int pic = -1, part;
        if (p->n < 3) continue;
        if (textured) {
            if (seen[p->tex] == -2) { uint8_t *t; snprintf(file, sizeof file, "%.32s.TGA", m->tex[p->tex].name), t = nice2_file(game, "Div/Textures", file, &n), seen[p->tex] = picture_of(b, t, t ? n : 0, how); }
            if ((pic = seen[p->tex]) < 0) continue;
        } else colour[0] = (p->color >> 11) / 31.f, colour[1] = (p->color >> 5 & 63) / 63.f, colour[2] = (p->color & 31) / 31.f;
        part = part_of(b, pic, (p->flags & 0x800) ? SURFACE_LAMP : how == STAIN || (how == AS_IS && (p->flags & 0x100)) ? SURFACE_GLOSS : SURFACE_DULL, pic >= 0 && how != AS_IS, colour);
        for (q = 2; q < p->n; q++) {
            corner c[3];
            for (k = 0; k < 3; k++) { const n2_corner *s = &p->c[k ? q - 2 + k : 0]; memcpy(c[k].p, m->pos[s->vert], 12), c[k].uv[0] = s->u, c[k].uv[1] = s->v; }
            facing(c);
            if (p->flags & 0x100) for (k = 0; k < 3; k++) memcpy(c[k].n, m->normal[p->c[k ? q - 2 + k : 0].vert], 12);
            triangle(b, part, c);
        }
    }
    ok = b->n > 0;
    n2_mesh_free(m);
    return ok;
}
/* N.I.C.E. 1: OBJECTS\<name>.TBO, its picture TXPAGES\<page>.tga (u16 corners, faces, u32 0; corners f32 x y z; faces u16 corners, u16 colour, u32 flags, f32 normal,
 * then u16 vertex, u, v, 0 per corner, u and v in 1/16 pixel). The folders are written large in one edition, mixed in the other */
static uint8_t *read_n1(const char *game, const char *folder, const char *name, size_t *size)
{
    static const char *const way[2][2] = {{"OBJECTS", "Objects"}, {"TXPAGES", "TxPages"}}; char path[700]; uint8_t *b = NULL; int i, n = 0;
    for (i = 0; i < 2 && !b; i++) snprintf(path, sizeof path, "%s/%s/%s", game, way[!strcmp(folder, "TXPAGES")][i], name), b = wr2_load_file(path, &n);
    *size = b ? (size_t)n : 0;
    return b;
}
static unsigned le16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static float lef(const uint8_t *p) { float f; memcpy(&f, p, 4); return f > -1e6f && f < 1e6f ? f : 0; }
static int of_nice1(build *b, const char *game, const char *name, const char *page, int how)
{
    char file[48]; uint8_t *t, *pg; size_t n, np, o; unsigned nv, nf, f, k; int pic, w, h;
    if (!game[0]) return 0;
    snprintf(file, sizeof file, "%s.TBO", name);
    if (!(t = read_n1(game, "OBJECTS", file, &n))) return 0;
    snprintf(file, sizeof file, "%s.tga", page);
    pg = read_n1(game, "TXPAGES", file, &np);
    w = pg && np > 18 ? (int)le16(pg + 12) : 0, h = pg && np > 18 ? (int)le16(pg + 14) : 0;
    pic = picture_of(b, pg, np, how);
    nv = n >= 8 ? le16(t) : 0, nf = n >= 8 ? le16(t + 2) : 0, o = 8 + 12 * (size_t)nv;
    for (f = 0; pic >= 0 && w > 0 && h > 0 && f < nf && o + 20 <= n; f++) {
        const unsigned nc = le16(t + o), c565 = le16(t + o + 2), flags = le16(t + o + 4); const uint8_t *e = t + o + 20; float colour[3] = {1, 1, 1}, normal[3]; int part;
        o += 20 + 8 * (size_t)nc;
        if (o > n) break;
        if (!(flags & 0x20)) colour[0] = (c565 >> 11) / 31.f, colour[1] = (c565 >> 5 & 63) / 63.f, colour[2] = (c565 & 31) / 31.f;
        for (k = 0; k < 3; k++) normal[k] = lef(e - 12 + 4 * k);
        part = part_of(b, flags & 0x20 ? pic : -1, how == STAIN ? SURFACE_GLOSS : SURFACE_DULL, (flags & 0x20) && how != AS_IS, colour);
        for (k = 2; k < nc; k++) {
            corner c[3]; int j, ok = 1;
            for (j = 0; j < 3; j++) {
                const uint8_t *s = e + 8 * (size_t)(j ? k - 2 + (unsigned)j : 0); const unsigned v = le16(s); int a;
                if (v >= nv) { ok = 0; break; }
                for (a = 0; a < 3; a++) c[j].p[a] = lef(t + 8 + 12 * (size_t)v + 4 * a) * N1;
                c[j].uv[0] = le16(s + 2) / 16.f / w, c[j].uv[1] = le16(s + 4) / 16.f / h, memcpy(c[j].n, normal, 12);
            }
            if (ok) triangle(b, part, c);
        }
    }
    free(t);
    return b->n > 0;
}
static int one(build *b, const char *nice2, const char *nice1, int game /* 1, 2 */, int kind)
{
    const int flat = kind == ARM_OIL || kind == ARM_NAILS || kind == ARM_BALLS, how = kind == ARM_OIL ? STAIN : kind == ARM_NAILS || kind == ARM_BALLS ? SHAPE : AS_IS;
    int ok = 0;
    if (game == 2) {
        const char *name = kind == ARM_OIL ? "oelfleck" : kind == ARM_NAILS ? "nagfleck" : kind == ARM_GATLING || kind == ARM_NAILGUN ? "shot" : kind == ARM_MINE ? "mine1" : kind == ARM_MISSILE || kind == ARM_EMP ? "rakete1" : kind == ARM_GRENADE ? "granate1" : NULL;
        ok = name && of_nice2(b, nice2, name, how);
        if (ok && flat) lay(b, 0);
    } else {
        const char *name = kind == ARM_OIL ? "OEL_LACHE" : kind == ARM_NAILS ? "NAEGEL" : kind == ARM_BALLS ? "KUCHELN" : kind == ARM_MISSILE || kind == ARM_EMP ? "RAKETE" : kind == ARMLOOK_GUN ? "MGUN" : kind == ARMLOOK_RACK ? "MINES1" : kind == ARMLOOK_MINES ? "MINES2" : NULL;
        ok = name && of_nice1(b, nice1, name, flat ? "sprites" : "tunteile1", how);
        if (ok && flat) lay(b, kind == ARM_BALLS ? 0 : PATCH);        /* N.I.C.E. 1's oil and nails are three times as large as what is hit by these rules */
    }
    return ok;
}
int armlook_model(const char *nice2, const char *nice1, int old, int kind, car *c)
{
    build *b = malloc(sizeof *b); int i, ok = 0;
    memset(c, 0, sizeof *c);
    if (!b) return 0;
    for (i = 0; i < 2 && !ok; i++) {                     /* the race's own game first */
        b->n = b->nparts = 0, b->to = c;
        ok = one(b, nice2, nice1, (i == 0) == (old != 0) ? 1 : 2, kind) && finish(b);
        if (!ok) car_free(c), memset(c, 0, sizeof *c);
    }
    free(b);
    return ok;
}
/* N.I.C.E. 1's own places (0x40b55e .. 0x40b5b3 the gun, 0x40b3fc .. 0x40b436 the rear), in the units of its meshes, and the height of its cars' wheels in them */
void armlook_mount(const car *on, int kind, float at[3])
{
    static const struct { const char *code; float y, gun[3], rear[3]; } own[3] = {
        {"N1Impala", -48, {-47, 42, 179}, {0, -38, -338}}, {"N1Mustang", -44, {-47, 42, 136}, {0, 1, -303}}, {"N1Hellcat", -29, {-69, 24, 143}, {0, -18, -329}}};
    float lo[3] = {0}, hi[3] = {0}, top = -1e9f; const car_mesh *m = &on->mesh[0]; int i, k;
    for (i = 0; i < 3; i++) if (!_stricmp(on->code, own[i].code)) {
        const float *p = kind == ARMLOOK_GUN ? own[i].gun : own[i].rear;
        at[0] = p[0] * N1, at[1] = (p[1] - own[i].y) * N1 + on->radius, at[2] = p[2] * N1;
        return;
    }
    /* ours: any other car has the gun on its front, at the same side, and the rack behind its rear */
    for (i = 0; i < m->nverts; i++) for (k = 0; k < 3; k++) lo[k] = fminf(lo[k], m->vert[i].pos[k]), hi[k] = fmaxf(hi[k], m->vert[i].pos[k]);
    if (kind != ARMLOOK_GUN) { at[0] = 0, at[1] = on->radius + 1, at[2] = lo[2] + .5f; return; }
    at[0] = .4f * lo[0], at[2] = .5f * hi[2];
    for (i = 0; i + 2 < m->nverts; i += 3) {             /* how high the body is there */
        const float *a = m->vert[i].pos, *bb = m->vert[i + 1].pos, *cc = m->vert[i + 2].pos, d = (bb[0] - a[0]) * (cc[2] - a[2]) - (cc[0] - a[0]) * (bb[2] - a[2]); float u, v;
        if (fabsf(d) < 1e-6f) continue;
        u = ((at[0] - a[0]) * (cc[2] - a[2]) - (cc[0] - a[0]) * (at[2] - a[2])) / d, v = ((bb[0] - a[0]) * (at[2] - a[2]) - (at[0] - a[0]) * (bb[2] - a[2])) / d;
        if (u >= 0 && v >= 0 && u + v <= 1) top = fmaxf(top, a[1] + u * (bb[1] - a[1]) + v * (cc[1] - a[1]));
    }
    at[1] = (top > -1e8f ? top : hi[1] * .6f) + .45f;
}
