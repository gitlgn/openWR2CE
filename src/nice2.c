/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the cars of N.I.C.E. 2: containers, packed files, pictures, meshes, car data (opennice, docs/formats.md).
 * Every size and index out of a file is checked. */
#define _CRT_SECURE_NO_WARNINGS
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
#define FINE 4                                           /* every edge of a body is cut into so many */

static unsigned le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned be16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static float bef(const uint8_t *p) { uint32_t u = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; float f; memcpy(&f, &u, 4); return f; }

/* ---- files: <folder>/<its last name>.SYN first, then the loose file, like the game */
static uint8_t *unpack(const uint8_t *b, size_t n, size_t *size)
{
    size_t want, at = 0, s = 8, len, dist; uint8_t *o; unsigned flags = 0, mask = 0;
    if (n < 8 || memcmp(b, "!SSM", 4)) { if ((o = malloc(n + 1))) memcpy(o, b, n), o[n] = 0, *size = n; return o; }
    want = le32(b + 4);
    if (want > 64u << 20 || !(o = malloc(want + 1))) return NULL;
    for (; at < want; mask >>= 1) {
        if (!mask) { if (s >= n) break; flags = b[s++], mask = 0x80; }
        if (flags & mask) { if (s >= n) break; o[at++] = b[s++]; continue; }
        if (s + 2 > n) break;
        len = (b[s] & 15u) + 3, dist = (b[s] & 0xF0u) << 4 | b[s + 1], s += 2;
        if (!dist || dist > at) break;
        for (; len && at < want; len--, at++) o[at] = o[at - dist];
    }
    if (at < want) { free(o); return NULL; }             /* damaged */
    o[want] = 0, *size = want;
    return o;
}
uint8_t *(*nice2_read)(const char *dir, const char *name, size_t *size);
const nice2_more *nice2_guests;
static uint8_t *read_file(const char *game, const char *dir, const char *name, size_t *size)
{
    char path[600]; const char *leaf = strrchr(dir, '/'); uint8_t *b, *o = NULL; int n; uint32_t i, count;
    if (nice2_read && (o = nice2_read(dir, name, size))) return o;
    snprintf(path, sizeof path, "%s/%s/%s.SYN", game, dir, leaf ? leaf + 1 : dir);
    if ((b = wr2_load_file(path, &n))) {
        int found = 0;
        if (n >= 16 && !memcmp(b, "FNYS", 4)) for (i = 0, count = le32(b + 4); i < count && 16 + 32 * ((size_t)i + 1) <= (size_t)n && !found; i++) {
            const uint8_t *e = b + 16 + 32 * (size_t)i; char en[25];
            memcpy(en, e, 24), en[24] = 0;
            if (!_stricmp(en, name)) { size_t off = le32(e + 24), len = le32(e + 28); found = 1; if (off <= (size_t)n && len <= n - off) o = unpack(b + off, len, size); }
        }
        free(b);
        if (found) return o;
    }
    snprintf(path, sizeof path, "%s/%s/%s", game, dir, name);
    if ((b = wr2_load_file(path, &n))) o = unpack(b, n, size), free(b);
    return o;
}

/* ---- pictures: .TGA with 8, 16, 24 or 32 bits; made into BGRA with all smaller sizes */
int nice2_tga(const uint8_t *b, size_t n, int keyed, wr2_picture *p)
{
    int w, h, bpp, x, y, k, pal, palbytes; size_t off, need;
    memset(p, 0, sizeof *p);
    if (n < 18) return 0;
    w = le16(b + 12), h = le16(b + 14), bpp = b[16], pal = b[1] == 1 && b[2] == 1 && bpp == 8 && b[7] == 24, palbytes = pal ? le16(b + 5) * 3 : 0;
    if (!pal && !(b[2] == 2 && (bpp == 16 || bpp == 24 || bpp == 32))) return 0;
    off = 18u + b[0] + (size_t)palbytes, need = (size_t)w * h * (bpp / 8);
    if (!w || !h || w > 4096 || h > 4096 || off > n || need > n - off || !(p->data[0] = malloc((size_t)w * h * 4))) return 0;
    p->w = w, p->h = h, p->kind = 4, p->levels = 1, p->size[0] = w * h * 4;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        const uint8_t *s = b + off + ((size_t)(b[17] & 0x20 ? y : h - 1 - y) * w + x) * (bpp / 8); uint8_t *d = p->data[0] + ((size_t)y * w + x) * 4;
        if (bpp == 16) { unsigned v = le16(s); for (k = 0; k < 3; k++, v >>= 5) d[k] = (uint8_t)((v & 31) << 3 | (v & 31) >> 2); }
        else if (pal && (s[0] + 1) * 3 > palbytes) memset(d, 0, 4);
        else { if (pal) s = b + 18 + b[0] + s[0] * 3; memcpy(d, s, 3); }
        d[3] = !keyed ? 255 : bpp == 32 ? s[3] : d[0] | d[1] | d[2] ? 255 : 0;
    }
    wr2_smaller(p);
    return 1;
}

/* ---- meshes: .OIF */
void n2_mesh_free(n2_mesh *m) { if (m) free(m->pos), free(m->normal), free(m->poly), free(m->tex), free(m); }
static void cross3(const float *a, const float *b, const float *c, float *n)       /* (b - a) x (c - a) */
{
    float u[3], v[3]; int i;
    for (i = 0; i < 3; i++) u[i] = b[i] - a[i], v[i] = c[i] - a[i];
    n[0] = u[1] * v[2] - u[2] * v[1], n[1] = u[2] * v[0] - u[0] * v[2], n[2] = u[0] * v[1] - u[1] * v[0];
}
static void unit(float *n) { float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l > 0) n[0] /= l, n[1] /= l, n[2] /= l; }
static n2_mesh *mesh(const char *game, const char *dir, const char *name)
{
    size_t n, v0 = 36, p0, t0; uint8_t *b = read_file(game, dir, name, &n); n2_mesh *m = NULL; int i, k;
    if (!b) return NULL;
    if (n < 36 || memcmp(b, "FORM", 4) || memcmp(b + 8, "3DOBHEAD", 8) || memcmp(b + 28, "VRTX", 4) || !(m = calloc(1, sizeof *m))) { free(b); return NULL; }
    m->nverts = be16(b + 22), m->npolys = be16(b + 24), m->ntex = be16(b + 26), p0 = v0 + 16u * m->nverts + 8, t0 = p0 + 88u * m->npolys + 8;
    m->pos = calloc((size_t)m->nverts + 1, sizeof *m->pos), m->normal = calloc((size_t)m->nverts + 1, sizeof *m->normal), m->poly = calloc((size_t)m->npolys + 1, sizeof *m->poly), m->tex = calloc((size_t)m->ntex + 1, sizeof *m->tex);
    if (t0 - 8 > n || (m->ntex && t0 + 32u * m->ntex > n) || !m->pos || !m->normal || !m->poly || !m->tex) { n2_mesh_free(m), free(b); return NULL; }
    for (i = 0; i < m->nverts; i++) for (k = 0; k < 3; k++) { float f = bef(b + v0 + 16 * i + 4 + 4 * k); m->pos[i][k] = f > -1e5f && f < 1e5f ? f : 0; }
    for (i = 0; i < m->ntex; i++) memcpy(m->tex[i].name, b + t0 + 32 * i, 32);
    for (i = 0; i < m->npolys; i++) {
        const uint8_t *s = b + p0 + 88 * (size_t)i; n2_poly *p = &m->poly[i]; float nn[3];
        p->flags = (uint16_t)be16(s), p->n = be16(s + 2), p->color = (uint16_t)be16(s + 4), p->tex = (int)be16(s + 6) < m->ntex ? (int)be16(s + 6) : -1;
        if (p->n > 12) p->n = 12;
        for (k = 0; k < p->n; k++) p->c[k].vert = be16(s + 16 + 6 * k), p->c[k].u = ((int16_t)be16(s + 18 + 6 * k) + 8) / 4096.f, p->c[k].v = ((int16_t)be16(s + 20 + 6 * k) + 8) / 4096.f;
        for (k = 0; k < p->n; k++) if (p->c[k].vert >= m->nverts) p->n = 0;
        if (p->n < 3) continue;
        cross3(m->pos[p->c[0].vert], m->pos[p->c[1].vert], m->pos[p->c[2].vert], nn);
        for (k = 0; k < p->n; k++) { float *d = m->normal[p->c[k].vert]; d[0] += nn[0], d[1] += nn[1], d[2] += nn[2]; }
    }
    for (i = 0; i < m->nverts; i++) unit(m->normal[i]);
    free(b);
    return m;
}

/* ---- the car */
typedef struct { char mesh[33]; float half[2], z[2], radius, y, lamp[2][3] /* tail and head lights, on both sides; x 0 = none */; n2_name paint[32]; } facts;
static int describe(const char *game, const char *code, facts *f, car *c)
{
    char dir[80], name[48], *t, *line, *next, *a, *e; size_t n; int key = 0, i;
    memset(f, 0, sizeof *f), snprintf(dir, sizeof dir, "Autos/%s", code), snprintf(name, sizeof name, "%s.txt", code);
    if (!(t = (char *)read_file(game, dir, name, &n))) return 0;
    for (line = t; line && *line; line = next) {
        if ((next = strpbrk(line, "\r\n"))) *next++ = 0;
        line += *line == '"';                            /* some files quote everything */
        if (*line == '#') { key = !_strnicmp(line, "#REIF", 5) ? 1 : !_strnicmp(line, "#TEXT", 5) ? 2 : !_strnicmp(line, "#LITS", 5) ? 3 : 0; continue; }
        if (*line == '!' && (a = strchr(line, ','))) a += 1 + strspn(a + 1, " \""), snprintf(c->title, sizeof c->title, "%.*s", (int)strcspn(a, "\",\t"), a);
        if (!key || !*line || *line == '!') continue;
        for (i = 0, a = line; a; a = e, i++) {
            if ((e = strchr(a, ','))) *e++ = 0;
            a += strspn(a, " \"\t"), a[strcspn(a, " \"\t")] = 0;
            if (key == 2) { if (c->npaints < 32 && *a) snprintf(f->paint[c->npaints++].name, 33, "%s", a); }
            else if (key == 3) { if (i < 6) f->lamp[i / 3][i % 3] = (float)atof(a); }
            else if (i == 5) snprintf(f->mesh, sizeof f->mesh, "%s", a);
            else if (i < 7) { float *d[7] = {&f->half[0], &f->half[1], &f->z[0], &f->z[1], &f->radius, NULL, &f->y}; *d[i] = (float)atof(a); }
        }
        key = 0;
    }
    free(t);
    { char old[48]; int o = 0; memcpy(old, c->title, sizeof old); for (i = 0; old[i] && o < (int)sizeof c->title - 3; i++) { unsigned char ch = (unsigned char)old[i]; if (ch < 128) c->title[o++] = ch; else c->title[o++] = (char)(0xc0 | ch >> 6), c->title[o++] = (char)(0x80 | (ch & 63)); } c->title[o] = 0; }      /* Latin-1 in the file */
    return f->mesh[0] && f->radius > 0 && f->radius < 100;
}
/* the original only knows the last 8 letters of a name */
static int picture(const char *game, const char *code, const char *name, int keyed, car *c)
{
    char dir[80], file[48]; int i; const char *s = name;
    if (c->npictures == 32) return -1;
    for (;;) {
        for (i = 0; i < 2; i++) {
            size_t n; uint8_t *b; int ok;
            if (i) snprintf(dir, sizeof dir, "Div/Textures"); else snprintf(dir, sizeof dir, strchr(code, '/') ? "%s" : "Autos/%s/Textures", code);
            snprintf(file, sizeof file, "%s.TGA", s);
            if (!(b = read_file(game, dir, file, &n))) continue;
            ok = nice2_tga(b, n, keyed, &c->picture[c->npictures]), free(b);
            if (ok) return c->npictures++;
            wr2_free_picture(&c->picture[c->npictures]);
        }
        if (s != name || strlen(name) <= 8) break;
        s = name + strlen(name) - 8;
    }
    fprintf(stderr, "missing %s of %s\n", name, code);
    return -1;
}
static float brightness(int v, int most) { return (float)v / most; }
/* faces of the same kind together, each with its own corners */
/* glass close to a headlight is its cover, not a window */
static int on_lamp(const n2_mesh *m, const n2_poly *p, const float *lamp)
{
    float c[3] = {0}, d = 0; int i, k;
    if (!lamp || lamp[0] == 0) return 0;
    for (i = 0; i < p->n; i++) for (k = 0; k < 3; k++) c[k] += m->pos[p->c[i].vert][k] / p->n;
    for (c[0] = fabsf(c[0]), k = 0; k < 3; k++) { float x = c[k] - (k ? lamp[k] : fabsf(lamp[0])); d += x * x; }
    return d < 4.5f * 4.5f;
}
static int build(const char *game, const char *code, const n2_mesh *m, int body, const float *lamp, const char *coat /* name of the paint, NULL = none */, int paint, car *c, car_mesh *o)
{
    int i, k, q, j, n = 0, *part = malloc((size_t)m->npolys * sizeof *part + 1), *made = malloc((size_t)m->ntex * 2 * sizeof *made + 1);
    for (i = 0; i < m->npolys; i++) n += m->poly[i].n > 2 ? 3 * (m->poly[i].n - 2) : 0;
    o->vert = calloc((size_t)n + 1, sizeof *o->vert), o->part = calloc(256, sizeof *o->part);
    if (!part || !made || !o->vert || !o->part) { free(part), free(made); return 0; }
    for (i = 0; i < 2 * m->ntex; i++) made[i] = -2;
    for (i = 0; i < m->npolys; i++) {
        const n2_poly *p = &m->poly[i]; car_part t = {0}; const char *name = p->tex < 0 ? "" : m->tex[p->tex].name; int cut = (p->flags & 0x2000) != 0;
        part[i] = -1;
        if (p->n < 3) continue;
        t.picture = -1, t.surface = body && p->flags & 0x100 ? SURFACE_GLOSS : SURFACE_DULL, t.colour[0] = t.colour[1] = t.colour[2] = 1;
        if (!_stricmp(name, "chrome") && on_lamp(m, p, lamp)) t.surface = SURFACE_LAMP, t.colour[0] = t.colour[1] = .8f, t.colour[2] = .84f;
        else if (!_stricmp(name, "chrome")) t.surface = SURFACE_GLASS, t.colour[0] = .03f, t.colour[1] = .19f, t.colour[2] = .22f;        /* no picture but the mark of the windows */
        else if (p->tex < 0) t.colour[0] = brightness(p->color >> 11, 31), t.colour[1] = brightness(p->color >> 5 & 63, 63), t.colour[2] = brightness(p->color & 31, 31);
        else {
            int *s = &made[2 * p->tex + cut], own = !_stricmp(name, code);
            if (*s == -2) *s = own && paint >= 0 && !cut ? paint : picture(game, code, own && coat ? coat : name, cut, c);
            t.picture = *s, t.cut = cut;                 /* also in the paint: a wheel arch may be a plate with a hole */
            if (own && t.surface == SURFACE_GLOSS) t.surface = SURFACE_PAINT;
            if (!body && !own) t.surface = SURFACE_TYRE;
        }
        if (p->flags & 0x800) t.surface = SURFACE_LAMP;
        for (k = 0; k < o->nparts && (o->part[k].picture != t.picture || o->part[k].surface != t.surface || o->part[k].cut != t.cut || memcmp(o->part[k].colour, t.colour, 12)); k++) ;
        if (k == o->nparts) { if (k == 256) k = 255; else o->part[o->nparts++] = t; }
        part[i] = k;
    }
    for (k = 0; k < o->nparts; k++) {
        o->part[k].first = o->nverts;
        for (i = 0; i < m->npolys; i++) if (part[i] == k) for (q = 2; q < m->poly[i].n; q++) {
            const n2_poly *p = &m->poly[i]; int c3[3] = {0, 0, 0}; float flat[3];
            c3[1] = q - 1, c3[2] = q, cross3(m->pos[p->c[0].vert], m->pos[p->c[q - 1].vert], m->pos[p->c[q].vert], flat), unit(flat);
            for (j = 0; j < 3; j++) {
                const n2_corner *s = &p->c[c3[j]]; wr2_mesh_vertex *d = &o->vert[o->nverts++]; const float *nn = p->flags & 0x100 || !_stricmp(p->tex < 0 ? "" : m->tex[p->tex].name, "chrome") ? m->normal[s->vert] : flat;
                memcpy(d->pos, m->pos[s->vert], 12), memcpy(d->normal, nn, 12), d->uv[0] = s->u, d->uv[1] = s->v, d->colour[0] = d->colour[1] = d->colour[2] = d->colour[3] = 1;
            }
        }
        o->part[k].count = o->nverts - o->part[k].first;
    }
    free(part), free(made);
    return 1;
}
int nice2_is_game(const char *folder)
{
    char p[600]; int n; uint8_t *b;
    snprintf(p, sizeof p, "%s/Autos/Autos.SYN", folder);
    if (!(b = wr2_load_file(p, &n))) snprintf(p, sizeof p, "%s/Autos/panth/panth.SYN", folder), b = wr2_load_file(p, &n);
    free(b);
    return b != NULL;
}
int nice2_name(const char *game, const char *code, char *title, int size) { static car c; const int g = nice2_guests ? nice2_guests->name(code, title, size) : -1; if (g >= 0) return g; { facts f; memset(&c, 0, sizeof c); if (!describe(game, code, &f, &c)) return 0; snprintf(title, size, "%s", c.title); return 1; } }
/* ours: where the exhausts are, the files do not say it. Most cars with pipes have them as loose pieces of 7 faces with the picture of the tyres: narrow, long, low, at the rear.
 * Some only have them painted (or at the side): those by hand. The others have none to be seen: then two under the rear edge. Karts: none */
static int in_face(const n2_mesh *m, const n2_poly *p, float x, float y, float *z)
{
    int q; for (q = 2; q < p->n; q++) {
        const float *a = m->pos[p->c[0].vert], *b = m->pos[p->c[q - 1].vert], *c = m->pos[p->c[q].vert], d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]); float u, v;
        if (fabsf(d) < 1e-6f) continue;
        u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / d, v = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / d;
        if (u >= 0 && v >= 0 && u + v <= 1) { *z = a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2]); return 1; }
    }
    return 0;
}
static void pipe_at(car *c, float x, float y, float z, float aside)
{
    wr2_point *o = &c->spot[c->nspots]; const float n = 1 / sqrtf(1 + aside * aside); int i;
    for (i = 0; i < c->nspots; i++) if (fabsf(c->spot[i].at[0] - x) < .5f && fabsf(c->spot[i].at[1] - y) < .6f) { if (z < c->spot[i].at[2]) c->spot[i].at[2] = z; return; }       /* one pipe out of two pieces */
    if (c->nspots >= 8) return;
    memset(o, 0, sizeof *o), o->kind = 1, o->size[0] = 1.5f, o->size[1] = 2, o->part = -1, o->at[0] = x, o->at[1] = y, o->at[2] = z;
    o->m[2][0] = aside * n, o->m[2][2] = -n, o->m[1][1] = 1, o->m[0][0] = -n, o->m[0][2] = -aside * n, c->nspots++;
}
static void exhausts(const n2_mesh *m, float radius, car *c)
{
    static const struct { const char *code; float x[2], y, z /* 0 = where the body ends there */, aside; } known[] = {
        {"mistxt", {3.9f, 4.7f}, 3, 0, 0}, {"f1", {3.35f}, 2.7f, 0, 0}, {"sgtt", {.45f}, 2.8f, 0, 0}, {"leman", {.6f}, 3, 0, 0}, {"cat", {5.2f}, 1.67f, -3.8f, .6f}, {"bave3", {3.45f, 4.2f}, 3.08f, 0, 0}, {"kart"}, {"lahm"}};
    int *u = malloc((size_t)m->nverts * sizeof *u + 1), i, j, k, q; float back = 1e9f, wide = 0;
    if (!u) return;
    for (i = 0; i < m->nverts; i++) u[i] = i, back = fminf(back, m->pos[i][2]), wide = fmaxf(wide, fabsf(m->pos[i][0]));
    for (i = 0; i < (int)(sizeof known / sizeof *known); i++) if (!_stricmp(known[i].code, c->code)) {
        for (k = 0; k < 2; k++) for (j = -1; j < 2 && known[i].x[k] > 0; j += 2) {
            const float x = j * known[i].x[k]; float z = known[i].z, h;
            if (j < 0 && !_stricmp(c->code, "bave3")) continue;      /* on the right alone */
            if (z == 0) for (z = 1e9f, q = 0; q < m->npolys; q++) if (m->poly[q].n > 2 && in_face(m, &m->poly[q], x, known[i].y - radius, &h)) z = fminf(z, h);
            if (z < 0) pipe_at(c, x, known[i].y, z, j * known[i].aside);
        }
        free(u); return;
    }
    if (!_stricmp(c->code, "truck")) {                 /* the bent ends of the two stacks beside its cab, blowing back and a little up */
        for (j = -1; j < 2; j += 2) {
            wr2_point *o = &c->spot[c->nspots]; const int had = c->nspots;
            pipe_at(c, j * 8.76f, 28.9f, 3.2f, 0);
            if (c->nspots > had) o->m[2][1] = .45f, o->m[2][2] = -.893f, o->m[1][1] = .893f, o->m[1][2] = .45f;
        }
        free(u); return;
    }
    if (!_stricmp(c->code, "N1Hellcat")) {             /* ours: the mouth of its turbine's nozzle, measured on the model; the wing reaches further back */
        pipe_at(c, 0, 7.27f, -29.7f, 0);
        if (c->nspots) c->spot[c->nspots - 1].size[0] = 2.6f, c->spot[c->nspots - 1].size[1] = 26;
        free(u); return;
    }
    for (i = 0; i < m->nverts; i++) for (j = 0; j < i; j++) if (fabsf(m->pos[i][0] - m->pos[j][0]) + fabsf(m->pos[i][1] - m->pos[j][1]) + fabsf(m->pos[i][2] - m->pos[j][2]) < .002f) { u[i] = u[j]; break; }
    for (k = 1; k; ) for (k = 0, i = 0; i < m->npolys; i++) {                 /* the smallest number of a piece goes round */
        const n2_poly *p = &m->poly[i]; int low = 1 << 30;
        for (q = 0; q < p->n; q++) { const int a = u[u[p->c[q].vert]]; if (a < low) low = a; }
        for (q = 0; q < p->n; q++) { int *a = &u[p->c[q].vert]; if (u[*a] > low) u[*a] = low, k = 1; if (*a > low) *a = low, k = 1; }
    }
    for (j = 0; j < m->nverts; j++) if (u[j] == j) {
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; int faces = 0, tyre = 0;
        for (i = 0; i < m->npolys; i++) if (m->poly[i].n > 2 && u[m->poly[i].c[0].vert] == j) {
            const n2_poly *p = &m->poly[i]; faces++, tyre += p->tex >= 0 && !_stricmp(m->tex[p->tex].name, "reifen");
            for (q = 0; q < p->n; q++) for (k = 0; k < 3; k++) lo[k] = fminf(lo[k], m->pos[p->c[q].vert][k]), hi[k] = fmaxf(hi[k], m->pos[p->c[q].vert][k]);
        }
        if (faces == 7 && tyre == 7 && hi[0] - lo[0] > .4f && hi[0] - lo[0] < 1.2f && hi[1] - lo[1] < 1.6f && hi[2] - lo[2] > 1 && lo[2] < back + 3 && hi[1] + radius < 6) pipe_at(c, (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2 + radius, lo[2], 0);
    }
    if (!c->nspots) for (j = -1; j < 2; j += 2) {
        const float x = j * .4f * wide; float y = 1e9f, z = back + 1;
        for (i = 0; i < m->npolys; i++) for (q = 0; q < m->poly[i].n; q++) { const float *p = m->pos[m->poly[i].c[q].vert]; if (p[2] < back + 3 && p[1] < y) y = p[1]; }
        pipe_at(c, x, y + radius - .1f, z, 0);
    }
    free(u);
}
/* the lamps of a car that has them as numbers alone. The original lets them shine by themselves, that they light up something at night and the indicators are ours */
void nice2_lamps(car *c, const float lamp[2][3], float radius)
{
    static const float size[3][2] = {{3, 5}, {5, 8}, {2.4f, 3}}; static const uint8_t colour[3][4] = {{255, 64, 64, 255}, {255, 255, 255, 255}, {255, 150, 40, 255}}; int j, k, had = 0;
    for (j = 0; j < c->nspots; j++) had |= c->spot[j].kind == 2 || c->spot[j].kind == 3 ? 1 : c->spot[j].kind == 5 || c->spot[j].kind == 6 ? 2 : 0;
    for (k = 0; k < 8; k++) {
        const int front = k >> 1 & 1, blinks = k >> 2, what = blinks ? 2 : front; const float *at = lamp[front], side = k & 1 ? 1.f : -1.f; wr2_point *s = &c->spot[c->nspots];
        if (c->nspots >= CAR_SPOTS || had & 1 << blinks || at[0] == 0) continue;
        memset(s, 0, sizeof *s), s->kind = blinks ? k & 1 ? 6 : 5 : front ? 2 : 3, s->size[0] = size[what][0], s->size[1] = size[what][1], memcpy(s->colour, colour[what], 4), s->part = -1;
        s->at[0] = side * (fabsf(at[0]) + blinks), s->at[1] = at[1] + radius, s->at[2] = at[2], s->m[0][0] = front ? 1.f : -1.f, s->m[1][1] = 1, s->m[2][2] = front ? 1.f : -1.f, c->nspots++;
    }
}
uint8_t *nice2_file(const char *game, const char *dir, const char *name, size_t *size) { return read_file(game, dir, name, size); }
n2_mesh *nice2_mesh(const char *game, const char *dir, const char *name) { return mesh(game, dir, name); }
int nice2_make_car(const char *game, const char *pictures, const n2_mesh *body, const char *wheel_pictures, const n2_mesh *wheel, float radius, const float half[2], const float z[2], car *c)
{
    int i, k, ok = 1;
    memset(c, 0, sizeof *c), c->radius = radius, c->npaints = 1;
    for (k = 0; k < 2 && ok; k++) {
        const n2_mesh *m = k ? wheel : body; n2_mesh *fine = k ? finer_wheel(m, FINE) : finer_body(m, FINE);
        ok = build(game, k ? wheel_pictures : pictures, fine ? fine : m, !k, NULL, NULL, -1, c, &c->mesh[k]), c->nmeshes = k + 1;
        for (i = 0; !k && i < c->mesh[0].nverts; i++) c->mesh[0].vert[i].pos[1] += radius;
        if (ok && !k) exhausts(m, radius, c);
        n2_mesh_free(fine);
    }
    for (i = 0; i < 4; i++) c->wheel[i].mesh = 1, c->wheel[i].radius = radius, c->wheel[i].mirrored = !(i & 1), c->wheel[i].at[0] = (i & 1 ? 1 : -1) * half[i / 2], c->wheel[i].at[1] = radius, c->wheel[i].at[2] = z[i / 2];
    if (!ok) car_free(c);
    return ok;
}
/* ---- ours: the cars of N.I.C.E. 1 have their windows and lamps painted on. Where: measured on their paints (all of a car are laid out alike) and on the
 * body seen straight from the front and from behind; pixels of the paint, dm from the car's middle and from the ground */
typedef struct { int n; float at[7][2]; } pane;
typedef struct { const char *code; int high; pane pane[10]; struct { int kind; float x, y, size[2]; } lamp[7]; } n1_look;
static const n1_look g_n1look[3] = {
    {"N1Impala", 482, {{4, {{206, 18}, {220.5f, 18}, {220.5f, 42.3f}, {213, 42.3f}}}, {4, {{224.3f, 14.7f}, {315, 15.5f}, {294.6f, 42.3f}, {224.3f, 42.3f}}}, {4, {{155, 42}, {188.5f, 9}, {195, 13}, {202.6f, 42.8f}}}, {3, {{337, 19}, {362, 41}, {319, 42.3f}}}, {3, {{150, 170.5f}, {176.7f, 146.5f}, {191, 170.5f}}}, {4, {{202, 143.9f}, {288, 143}, {288, 171.3f}, {218.8f, 171.3f}}}, {4, {{291, 146.5f}, {307, 146.5f}, {299, 171.3f}, {291, 171.3f}}}, {4, {{318, 139.9f}, {324.7f, 137}, {357.5f, 170.5f}, {310, 171.3f}}}, {6, {{138.6f, 260}, {176, 260}, {178, 318.6f}, {182.5f, 327}, {168.6f, 332}, {150.5f, 324}}}, {6, {{326, 260}, {357.5f, 260}, {356, 307.5f}, {347.8f, 329}, {322.8f, 322.8f}, {326, 296}}}},
        {{2, 8.3f, 7.8f, {3.6f, 6}}, {2, 6.7f, 7.8f, {3.6f, 6}}, {3, 6.1f, 5.95f, {2.4f, 4}}, {4, 7.75f, 5.95f, {2.6f, 0}}, {5, 9.35f, 5.95f, {2.4f, 3}}, {5, 9.2f, 6.8f, {2.2f, 3}}}},
    {"N1Mustang", 529, {{5, {{250.5f, 10.5f}, {318, 10.5f}, {327.5f, 35}, {320, 36.8f}, {223, 35.5f}}}, {4, {{322, 11.7f}, {346, 11.7f}, {359.7f, 24.5f}, {329.3f, 33.8f}}}, {4, {{186, 142}, {250, 142}, {282, 167.7f}, {178, 167.7f}}}, {4, {{156, 144}, {182.5f, 143.2f}, {175.5f, 165.4f}, {146.3f, 158}}}, {4, {{55.5f, 306.5f}, {127, 306}, {127, 370}, {55.5f, 370}}}, {7, {{267, 304.4f}, {297.8f, 293.8f}, {305, 301.8f}, {310.7f, 334}, {312.6f, 370}, {276.5f, 370}, {275, 334}}}},
        {{2, 7, 6.05f, {4.6f, 7.5f}}, {3, 4.35f, 8.35f, {2.8f, 4.6f}}, {3, 6.6f, 8.35f, {2.4f, 4}}, {4, 5.7f, 8.35f, {2.6f, 0}}, {5, 7.05f, 8.35f, {2.4f, 3}}, {5, 6.9f, 2.5f, {2.2f, 3}}}},
    {"N1Hellcat", 425, {{4, {{264.5f, 206}, {312.5f, 206}, {312.5f, 227}, {264.5f, 225.5f}}}, {4, {{315.5f, 206}, {355.5f, 206}, {355.5f, 229}, {315.5f, 228}}}, {5, {{265, 228.5f}, {291.5f, 229}, {291.5f, 261}, {271, 258}, {265, 252}}}, {4, {{294.5f, 229}, {333.5f, 230}, {333.5f, 266.5f}, {294.5f, 261.5f}}}, {5, {{336.5f, 230.5f}, {355.5f, 231}, {355.5f, 267}, {351, 269}, {336.5f, 267}}}},
        {{2, 7.65f, 2.8f, {3.6f, 6}}, {2, 6.3f, 2.8f, {3.6f, 6}}, {3, 6.55f, 6.6f, {2.8f, 4.6f}}, {5, 7.95f, 6.6f, {2.4f, 3}}, {5, 8.6f, 2.8f, {2.2f, 3}}}}};
static const n1_look *n1_looks(const char *code) { int i; for (i = 0; i < 3; i++) if (!_stricmp(code, g_n1look[i].code)) return &g_n1look[i]; return NULL; }
static int in_pane(const pane *p, float x, float y)
{
    int i, j, in = 0;
    for (i = 0, j = p->n - 1; i < p->n; j = i++) if ((p->at[i][1] > y) != (p->at[j][1] > y) && x < p->at[i][0] + (p->at[j][0] - p->at[i][0]) * (y - p->at[i][1]) / (p->at[j][1] - p->at[i][1])) in ^= 1;
    return in;
}
/* the glass goes into the picture's alpha: 0 = a window */
static int n1_glaze(const n1_look *l, wr2_picture *t)
{
    int i, k, x, y, any = 0;
    if (t->kind != 4 || t->w != 512 || t->h != l->high || t->size[0] < t->w * t->h * 4) return 0;
    for (y = 0; y < t->h; y++) for (x = 0; x < t->w; x++) {
        int n = 0;
        for (k = 0; k < 16; k++) for (i = 0; i < 10; i++) if (l->pane[i].n && in_pane(&l->pane[i], (float)x + (k & 3) * .25f + .125f, (float)y + (k >> 2) * .25f + .125f)) { n++; break; }
        if (n) t->data[0][4 * ((size_t)y * t->w + x) + 3] = (uint8_t)(255 - n * 255 / 16), any = 1;
    }
    return any;
}
static float n1_end(const car_mesh *m, float x, float y, float way)      /* how far the body reaches there, forwards or back */
{
    float far_ = 0; int i;
    for (i = 0; i + 2 < m->nverts; i += 3) {
        const float *a = m->vert[i].pos, *b = m->vert[i + 1].pos, *c = m->vert[i + 2].pos, d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]); float u, v;
        if (fabsf(d) < 1e-6f) continue;
        u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / d, v = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / d;
        if (u >= 0 && v >= 0 && u + v <= 1) far_ = fmaxf(far_, way * (a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2])));
    }
    return far_ * way;
}
static void n1_lamps(const n1_look *l, car *c)
{
    static const uint8_t colour[4][4] = {{255, 255, 255, 255}, {255, 64, 64, 255}, {255, 255, 255, 255}, {255, 150, 40, 255}}; int i, k, blinks = 0;
    for (i = 0; i < 7 && l->lamp[i].kind; i++) {
        const int kind = l->lamp[i].kind, front = kind == 2 || (kind == 5 && blinks++);
        for (k = -1; k < 2 && c->nspots < CAR_SPOTS; k += 2) {
            wr2_point *s = &c->spot[c->nspots++]; const float z = n1_end(&c->mesh[0], k * l->lamp[i].x, l->lamp[i].y, front ? 1.f : -1.f);
            memset(s, 0, sizeof *s), s->kind = kind == 5 && k > 0 ? 6 : kind, memcpy(s->size, l->lamp[i].size, 8), memcpy(s->colour, colour[kind - 2], 4), s->part = -1;
            s->at[0] = k * l->lamp[i].x, s->at[1] = l->lamp[i].y, s->at[2] = z + (front ? .1f : -.1f), s->m[0][0] = s->m[2][2] = front ? 1.f : -1.f, s->m[1][1] = 1;
        }
    }
}
int nice2_load_car(const char *game, const char *code, int paint, car *c, char *why, int nwhy)
{
    static const char *const level[] = {"hidt", "norm"}; facts f; int i, k, pic, ok = nice2_guests ? nice2_guests->load(game, code, c, why, nwhy) : -1;
    if (ok >= 0) return ok;
    memset(c, 0, sizeof *c), ok = 1;
    if (strlen(code) >= sizeof c->code || strpbrk(code, "/\\:.") || !describe(game, code, &f, c)) { snprintf(why, nwhy, "no car %s", code); return 0; }
    snprintf(c->code, sizeof c->code, "%s", code), c->radius = f.radius;
    pic = c->npaints ? picture(game, code, f.paint[(paint % c->npaints + c->npaints) % c->npaints].name, 0, c) : -1;
    for (k = 0; k < 2 && ok; k++) {
        n2_mesh *m = NULL, *fine; char dir[100], name[48]; int v;
        snprintf(name, sizeof name, "%s.OIF", k ? f.mesh : code);
        for (i = 0; i < 2 && !m; i++) snprintf(dir, sizeof dir, "Autos/%s/Objects/%s", code, level[i]), m = mesh(game, dir, name);
        if (!m) { snprintf(why, nwhy, "no mesh %s of car %s", name, code), ok = 0; break; }
        fine = k ? finer_wheel(m, FINE) : finer_body(m, FINE);
        ok = build(game, code, fine ? fine : m, !k, k ? NULL : f.lamp[1], pic >= 0 ? f.paint[(paint % c->npaints + c->npaints) % c->npaints].name : NULL, pic, c, &c->mesh[k]), c->nmeshes = k + 1;
        for (v = 0; !k && v < c->mesh[0].nverts; v++) c->mesh[0].vert[v].pos[1] += f.radius;       /* the body's origin lies one radius above the ground */
        if (ok && !k) exhausts(m, f.radius, c);
        n2_mesh_free(fine), n2_mesh_free(m);
    }
    for (i = 0; i < 4; i++) c->wheel[i].mesh = 1, c->wheel[i].radius = f.radius, c->wheel[i].mirrored = !(i & 1), c->wheel[i].at[0] = (i & 1 ? 1 : -1) * f.half[i / 2], c->wheel[i].at[1] = f.y + f.radius, c->wheel[i].at[2] = f.z[i / 2];
    if (ok && n1_looks(code)) {
        const n1_look *l = n1_looks(code);
        if (pic >= 0 && n1_glaze(l, &c->picture[pic])) for (i = 0; i < c->mesh[0].nparts; i++) if (c->mesh[0].part[i].picture == pic && c->mesh[0].part[i].surface == SURFACE_PAINT) c->mesh[0].part[i].glazed = 1;
        n1_lamps(l, c);
    }
    if (!ok) car_free(c); else nice2_lamps(c, f.lamp, f.radius);
    return ok;
}
/* what the driving physics wants to know: the text file as it is, and the box around the body (y from the body's own origin) */
char *nice2_drive_text(const char *game, const char *code, float lo[3], float hi[3])
{
    static const char *const level[] = {"norm", "hidt"}; char dir[100], name[48], *t; size_t n; n2_mesh *m = NULL; int i, k;
    if (nice2_guests && code[0] == '~') return nice2_guests->text(game, code, lo, hi);
    if (strlen(code) >= 32 || strpbrk(code, "/\\:.")) return NULL;
    snprintf(name, sizeof name, "%s.OIF", code);
    for (i = 0; i < 2 && !m; i++) snprintf(dir, sizeof dir, "Autos/%s/Objects/%s", code, level[i]), m = mesh(game, dir, name);
    if (!m || !m->nverts) { n2_mesh_free(m); return NULL; }
    for (i = 0; i < m->nverts; i++) for (k = 0; k < 3; k++) { if (!i || m->pos[i][k] < lo[k]) lo[k] = m->pos[i][k]; if (!i || m->pos[i][k] > hi[k]) hi[k] = m->pos[i][k]; }
    n2_mesh_free(m), snprintf(dir, sizeof dir, "Autos/%s", code), snprintf(name, sizeof name, "%s.txt", code);
    t = (char *)read_file(game, dir, name, &n);
    return t;
}
void car_free(car *c)
{
    int i;
    for (i = 0; i < c->npictures; i++) wr2_free_picture(&c->picture[i]);
    for (i = 0; i < CAR_MESHES; i++) free(c->mesh[i].vert), free(c->mesh[i].part), c->mesh[i].vert = NULL, c->mesh[i].part = NULL;
    for (i = 0; i < 2; i++) free(c->hold[i]), c->hold[i] = NULL;
    c->npictures = c->nmeshes = 0;
}
