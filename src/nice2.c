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
static uint8_t *read_file(const char *game, const char *dir, const char *name, size_t *size)
{
    char path[600]; const char *leaf = strrchr(dir, '/'); uint8_t *b, *o = NULL; int n; uint32_t i, count;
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
static int tga(const uint8_t *b, size_t n, int keyed, wr2_picture *p)
{
    int w, h, bpp, x, y, k, pal, palbytes, c; size_t off, need;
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
    for (k = 1; k < 14 && (w > 1 || h > 1); k++) {
        int w2 = w > 1 ? w / 2 : 1, h2 = h > 1 ? h / 2 : 1; const uint8_t *s = p->data[k - 1]; uint8_t *d = malloc((size_t)w2 * h2 * 4);
        if (!d) break;
        for (y = 0; y < h2; y++) for (x = 0; x < w2; x++) {
            int x0 = x * w / w2, y0 = y * h / h2, x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
            for (c = 0; c < 4; c++) d[(y * w2 + x) * 4 + c] = (uint8_t)((s[(y0 * w + x0) * 4 + c] + s[(y0 * w + x1) * 4 + c] + s[(y1 * w + x0) * 4 + c] + s[(y1 * w + x1) * 4 + c] + 2) / 4);
        }
        p->data[k] = d, p->size[k] = w2 * h2 * 4, p->levels = k + 1, w = w2, h = h2;
    }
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
typedef struct { char mesh[33]; float half[2], z[2], radius, y, lamp[3] /* the headlights, on both sides */; n2_name paint[32]; } facts;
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
            else if (key == 3) { if (i >= 3 && i < 6) f->lamp[i - 3] = (float)atof(a); }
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
            if (i) snprintf(dir, sizeof dir, "Div/Textures"); else snprintf(dir, sizeof dir, "Autos/%s/Textures", code);
            snprintf(file, sizeof file, "%s.TGA", s);
            if (!(b = read_file(game, dir, file, &n))) continue;
            ok = tga(b, n, keyed, &c->picture[c->npictures]), free(b);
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
int nice2_load_car(const char *game, const char *code, int paint, car *c, char *why, int nwhy)
{
    static const char *const level[] = {"hidt", "norm"}; facts f; int i, k, pic, ok = 1;
    memset(c, 0, sizeof *c);
    if (strlen(code) >= sizeof c->code || strpbrk(code, "/\\:.") || !describe(game, code, &f, c)) { snprintf(why, nwhy, "no car %s", code); return 0; }
    snprintf(c->code, sizeof c->code, "%s", code), c->radius = f.radius;
    pic = c->npaints ? picture(game, code, f.paint[(paint % c->npaints + c->npaints) % c->npaints].name, 0, c) : -1;
    for (k = 0; k < 2 && ok; k++) {
        n2_mesh *m = NULL, *fine; char dir[100], name[48]; int v;
        snprintf(name, sizeof name, "%s.OIF", k ? f.mesh : code);
        for (i = 0; i < 2 && !m; i++) snprintf(dir, sizeof dir, "Autos/%s/Objects/%s", code, level[i]), m = mesh(game, dir, name);
        if (!m) { snprintf(why, nwhy, "no mesh %s of car %s", name, code), ok = 0; break; }
        fine = k ? finer_wheel(m, FINE) : finer_body(m, FINE);
        ok = build(game, code, fine ? fine : m, !k, k ? NULL : f.lamp, pic >= 0 ? f.paint[(paint % c->npaints + c->npaints) % c->npaints].name : NULL, pic, c, &c->mesh[k]), c->nmeshes = k + 1;
        for (v = 0; !k && v < c->mesh[0].nverts; v++) c->mesh[0].vert[v].pos[1] += f.radius;       /* the body's origin lies one radius above the ground */
        n2_mesh_free(fine), n2_mesh_free(m);
    }
    for (i = 0; i < 4; i++) c->wheel[i].mesh = 1, c->wheel[i].radius = f.radius, c->wheel[i].mirrored = !(i & 1), c->wheel[i].at[0] = (i & 1 ? 1 : -1) * f.half[i / 2], c->wheel[i].at[1] = f.y + f.radius, c->wheel[i].at[2] = f.z[i / 2];
    if (!ok) car_free(c);
    return ok;
}
/* what the driving physics wants to know: the text file as it is, and the box around the body (y from the body's own origin) */
char *nice2_drive_text(const char *game, const char *code, float lo[3], float hi[3])
{
    static const char *const level[] = {"norm", "hidt"}; char dir[100], name[48], *t; size_t n; n2_mesh *m = NULL; int i, k;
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
    for (i = 0; i < c->nmeshes; i++) free(c->mesh[i].vert), free(c->mesh[i].part);
    c->npictures = c->nmeshes = 0;
}
