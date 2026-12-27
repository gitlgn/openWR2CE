/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2track.h. Read after opennice (game/data.c, engine/world.c), same licence. Every count and offset out of a file is checked.
 *
 * Faces become triangles with their own corners, gathered by material. Light is the original's (docs/renderer.md there), worked out once:
 * a track face has shade 255 (no sun of ours) and half its light as baked light, which the ground shader doubles.
 * Materials: 32 = one picture by u, v; 208 = with holes. A flat colour is a 1x1 picture named "#rrrr" (RGB565).
 * The widths of the road are not in the files; they are measured here over the faces alone, so that the nodes are whole after loading and
 * ground.c (which wants the objects too, through hooks of a later step) is not needed. Where a road splits (two tunnels of Hawaii1 and 2)
 * the road points run through the wall between the halves, in the original's files too: there the borders span both and `island` says how
 * wide the middle is. No floor is made up: the original has none there either (its ray to the ground only knows faces). */
#define _CRT_SECURE_NO_WARNINGS
#include "n2track.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

#define MAXTEX 1024
static const float SUN[3] = {-0.59761f, 0.71714f, -0.35857f};  /* towards it, by day; x the other way round on a mirrored track (0x40eede) */
#define SUN_STRENGTH 1.25f                                /* k (0x4990d0) */
#define SKY_LIGHT .15f                                    /* c (0x485728) */

static unsigned le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned be16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static float bits(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static float lef(const uint8_t *p) { return bits(le32(p)); }
static float bef(const uint8_t *p) { return bits((uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]); }
static int sound_number(float f) { return f > -1e6f && f < 1e6f; }       /* not NaN either */
static float finite0(float f) { return sound_number(f) ? f : 0; }

static void cross(const float *u, const float *v, float *n) { n[0] = u[1] * v[2] - u[2] * v[1], n[1] = u[2] * v[0] - u[0] * v[2], n[2] = u[0] * v[1] - u[1] * v[0]; }
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void sub(const float *a, const float *b, float *o) { o[0] = a[0] - b[0], o[1] = a[1] - b[1], o[2] = a[2] - b[2]; }
static void unit(float *n) { float l = sqrtf(dot(n, n)); if (l > 1e-20f && l < 1e18f) n[0] /= l, n[1] /= l, n[2] /= l; else n[0] = n[2] = 0, n[1] = 1; }
static void face_normal(const float *a, const float *b, const float *c, float *n) { float u[3], v[3]; sub(b, a, u), sub(c, a, v), cross(u, v, n); }
static uint8_t byte_of(float v) { return (uint8_t)(v <= 0 ? 0 : v >= 1 ? 255 : v * 255 + .5f); }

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

/* a track takes hundreds of files out of the same few containers */
typedef struct { char path[600]; uint8_t *b; int n; unsigned used; } container;
static container g_syn[4]; static unsigned g_clock;
void n2track_forget(void) { int i; for (i = 0; i < 4; i++) free(g_syn[i].b); memset(g_syn, 0, sizeof g_syn); }
static const container *syn_open(const char *path)
{
    int i, old = 0;
    for (i = 0; i < 4; i++) { if (!strcmp(g_syn[i].path, path)) { g_syn[i].used = ++g_clock; return &g_syn[i]; } if (g_syn[i].used < g_syn[old].used) old = i; }
    free(g_syn[old].b);
    snprintf(g_syn[old].path, sizeof g_syn[old].path, "%s", path), g_syn[old].used = ++g_clock, g_syn[old].n = 0;
    g_syn[old].b = wr2_load_file(path, &g_syn[old].n);
    return &g_syn[old];
}
uint8_t *n2track_read_game(const char *game, const char *path, size_t *size)
{
    char full[600], dir[200]; const char *name = strrchr(path, '/'), *leaf; uint8_t *b, *o = NULL; int n; uint32_t i, count;
    if (name && (size_t)(name - path) < sizeof dir) {
        const container *c;
        snprintf(dir, sizeof dir, "%.*s", (int)(name - path), path), name++, leaf = strrchr(dir, '/'), leaf = leaf ? leaf + 1 : dir;
        snprintf(full, sizeof full, "%s/%s/%s.SYN", game, dir, leaf), c = syn_open(full);
        if (c->b && c->n >= 16 && !memcmp(c->b, "FNYS", 4)) for (i = 0, count = le32(c->b + 4); i < count && 16 + 32 * ((size_t)i + 1) <= (size_t)c->n; i++) {
            const uint8_t *e = c->b + 16 + 32 * (size_t)i; char en[25];
            memcpy(en, e, 24), en[24] = 0;
            if (!_stricmp(en, name)) { size_t off = le32(e + 24), len = le32(e + 28); return off <= (size_t)c->n && len <= c->n - off ? unpack(c->b + off, len, size) : NULL; }
        }
    }
    snprintf(full, sizeof full, "%s/%s", game, path);
    if ((b = wr2_load_file(full, &n))) o = unpack(b, n, size), free(b);
    return o;
}
uint8_t *(*n2track_read)(const char *game, const char *path, size_t *size) = n2track_read_game;
int (*n2track_zones)(const char *folder, const char *level, int n, signed char *zone, int *land);
int (*n2track_turbo)(const char *, const char *, int, unsigned char *);
int (*n2track_way)(const char *, const char *, float (**)[3]);

/* a name out of a file that becomes part of a path */
static int plain(const char *s) { return *s && !strpbrk(s, "/\\:") && !strstr(s, ".."); }
static uint8_t *read_in(const char *game, size_t *size, const char *folder, const char *sub_, const char *name, const char *ending)
{
    char path[200];
    if (!plain(name)) return NULL;
    snprintf(path, sizeof path, "%s/%s%s%s", folder, sub_, name, ending);
    return n2track_read(game, path, size);
}

/* ---- texts: lines end with CR or LF, quotes do not count */
static char *next_line(char **t)
{
    char *s = *t, *e, *o, *c;
    while (s && *s) {
        e = s + strcspn(s, "\r\n"), *t = *e ? e + 1 : e;
        *e = 0;
        for (o = c = s; *c; c++) if (*c != '"') *o++ = *c;
        *o = 0;
        if (*s && *s != ';') return s;
        s = *t;
    }
    return NULL;
}
static char *field(char **l)                             /* up to the next comma; NULL at the end */
{
    char *s = *l, *c;
    if (!s) return NULL;
    if ((c = strchr(s, ','))) *c = 0, *l = c + 1; else *l = NULL;
    s += strspn(s, " \t");
    for (c = s + strlen(s); c > s && (c[-1] == ' ' || c[-1] == '\t'); ) *--c = 0;
    return s;
}

int n2track_list(const char *game, n2track_entry *e, int most)
{
    size_t n; char *b = (char *)n2track_read(game, "Strecken.txt", &n), *t = b, *l, *a, folder[24] = ""; int got = 0;
    if (!b) return 0;
    while (got < most && (l = next_line(&t))) {
        const unsigned char *c; int o = 0;
        if (*l == '#') { snprintf(folder, sizeof folder, "%.23s", l + 1), folder[strcspn(folder, " \t,")] = 0; continue; }
        a = field(&l);
        if (!a || !l || !plain(a) || strlen(a) >= sizeof e->level || !plain(folder)) continue;
        memset(&e[got], 0, sizeof *e), strcpy(e[got].level, a), strcpy(e[got].folder, folder);
        for (c = (const unsigned char *)l; *c && o < (int)sizeof e->title - 3; c++)     /* Latin-1 in the file */
            if (*c < 128) e[got].title[o++] = (char)*c; else e[got].title[o++] = (char)(0xc0 | *c >> 6), e[got].title[o++] = (char)(0x80 | (*c & 63));
        got++;
    }
    free(b);
    return got;
}

/* ---- meshes: .OIF */
typedef struct { int vert; float u, v; } corner;
typedef struct { int flags, color, tex, n; float scale; /* of the light, 0..1 */ corner c[12]; } poly;
typedef struct { int nverts, npolys, ntex; float (*pos)[3]; poly *poly; char (*tex)[33]; } oif;
static void oif_free(oif *m) { free(m->pos), free(m->poly), free(m->tex), memset(m, 0, sizeof *m); }
static int oif_load(const char *game, const char *folder, const char *name, oif *m)
{
    size_t n, p0, t0; uint8_t *b = read_in(game, &n, folder, "Objects/", name, ".OIF"); int i, k;
    memset(m, 0, sizeof *m);
    if (!b) return 0;
    if (n < 36 || memcmp(b, "FORM", 4) || memcmp(b + 8, "3DOBHEAD", 8) || memcmp(b + 28, "VRTX", 4)) goto bad;
    m->nverts = be16(b + 22), m->npolys = be16(b + 24), m->ntex = be16(b + 26), p0 = 36 + 16u * m->nverts + 8, t0 = p0 + 88u * (size_t)m->npolys + 8;
    if (t0 - 8 > n || (m->ntex && t0 + 32u * m->ntex > n)) goto bad;
    m->pos = calloc((size_t)m->nverts + 1, sizeof *m->pos), m->poly = calloc((size_t)m->npolys + 1, sizeof *m->poly), m->tex = calloc((size_t)m->ntex + 1, sizeof *m->tex);
    if (!m->pos || !m->poly || !m->tex) goto bad;
    for (i = 0; i < m->nverts; i++) for (k = 0; k < 3; k++) m->pos[i][k] = finite0(bef(b + 36 + 16 * (size_t)i + 4 + 4 * k));
    for (i = 0; i < m->ntex; i++) memcpy(m->tex[i], b + t0 + 32 * (size_t)i, 32);
    for (i = 0; i < m->npolys; i++) {
        const uint8_t *s = b + p0 + 88 * (size_t)i; poly *p = &m->poly[i];
        p->flags = be16(s), p->n = be16(s + 2), p->color = be16(s + 4), p->tex = (int)be16(s + 6) < m->ntex ? (int)be16(s + 6) : -1;
        {   const int off = (int16_t)be16(s + 8), sc = (int16_t)be16(s + 10); p->scale = !off && sc > 0 && sc < 255 ? sc / 255.f : 1; }
        if (p->n > 12) p->n = 12;
        for (k = 0; k < p->n; k++) p->c[k].vert = be16(s + 16 + 6 * k), p->c[k].u = ((int16_t)be16(s + 18 + 6 * k) + 8) / 4096.f, p->c[k].v = ((int16_t)be16(s + 20 + 6 * k) + 8) / 4096.f;
        for (k = 0; k < p->n; k++) if (p->c[k].vert >= m->nverts) p->n = 0;
        if (p->n < 3) p->n = 0;
    }
    free(b);
    return 1;
bad:
    oif_free(m), free(b);
    return 0;
}

/* ---- pictures: .TGA with 8, 16, 24 or 32 bits; BGRA with all smaller sizes. keyed: black is a hole */
static int tga(const uint8_t *b, size_t n, int keyed, wr2_picture *p)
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
/* <folder>/Textures, then Div/Textures; the original only knows the last 8 letters of a name */
#define BAY "CAUSTIC~"                                   /* before a picture's name: the water in it, see bay */
static int picture(const char *game, const char *folder, const char *name, int keyed, wr2_picture *p)
{
    const char *s = !strncmp(name, BAY, sizeof BAY - 1) ? name + sizeof BAY - 1 : name; int i;
    memset(p, 0, sizeof *p);
    for (;;) {
        for (i = 0; i < 2; i++) {
            size_t n; uint8_t *b = read_in(game, &n, i ? "Div" : folder, "Textures/", s, ".TGA"); int ok;
            if (!b) continue;
            ok = tga(b, n, keyed, p), free(b);
            if (ok) return 1;
            wr2_free_picture(p);
        }
        if (s != name || strlen(name) <= 8) return 0;
        s = name + strlen(name) - 8;
    }
}
static int flat_picture(unsigned c, wr2_picture *p)
{
    uint8_t *d;
    memset(p, 0, sizeof *p);
    if (!(d = malloc(4))) return 0;
    d[0] = (uint8_t)((c & 31) * 255 / 31), d[1] = (uint8_t)((c >> 5 & 63) * 255 / 63), d[2] = (uint8_t)((c >> 11 & 31) * 255 / 31), d[3] = 255;
    p->w = p->h = 1, p->kind = 4, p->levels = 1, p->data[0] = d, p->size[0] = 4;
    return 1;
}
static const char *game_of(const wr2_scenery *s, char *game, size_t n, const char **folder)
{
    const char *cut = strrchr(s->folder, '/');
    snprintf(game, n, "%.*s", cut ? (int)(cut - s->folder) : 0, s->folder), *folder = cut ? cut + 1 : s->folder;
    return game;
}
static int keyed_texture(const wr2_scenery *s, int tex) { int i; for (i = 0; i < s->nmats; i++) if (s->mat[i].tex[0] == tex) return (s->mat[i].mode & 0xf0) == 208; return 0; }
int n2track_picture(const wr2_scenery *s, int tex, wr2_picture *p)
{
    char game[300]; const char *folder; unsigned c;
    memset(p, 0, sizeof *p);
    if (tex < 0 || tex >= s->ntex) return 0;
    if (s->tex[tex][0] == '#') return sscanf(s->tex[tex] + 1, "%x", &c) == 1 && flat_picture(c, p);
    game_of(s, game, sizeof game, &folder);
    return picture(game, folder, s->tex[tex], keyed_texture(s, tex), p);
}
int n2track_object_picture(const wr2_scenery *s, const char *tex, int cut, wr2_picture *p)
{
    char game[300]; const char *folder;
    game_of(s, game, sizeof game, &folder);
    return picture(game, folder, tex, cut, p);
}

/* prop[0] = 3: a plant ("&"), turned to the eye; prop[57] = 1: its mesh the other way round (mirrored or reversed, not both) */
int n2track_object(const wr2_scenery *s, int kind, wr2_mesh *m)
{
    char game[300]; const char *folder, *name; oif o; int i, k, q, j, flip, n = 0, nparts = 0, *part = NULL, key[256]; float (*normal)[3] = NULL;
    memset(m, 0, sizeof *m);
    if (kind < 0 || kind >= s->nkinds) return 0;
    game_of(s, game, sizeof game, &folder), name = s->kind[kind], flip = s->prop[kind][57] != 0;
    if (!oif_load(game, folder, name + (*name == '&'), &o)) return 0;
    for (i = 0; i < o.npolys; i++) n += o.poly[i].n ? 3 * (o.poly[i].n - 2) : 0;
    if (flip) for (i = 0; i < o.nverts; i++) o.pos[i][0] = -o.pos[i][0];
    part = malloc(((size_t)o.npolys + 1) * sizeof *part), normal = calloc((size_t)o.nverts + 1, sizeof *normal);
    m->vert = calloc((size_t)n + 1, sizeof *m->vert), m->index = calloc((size_t)n + 1, 4), m->part = calloc(256, sizeof *m->part);
    if (!part || !normal || !m->vert || !m->index || !m->part) { wr2_free_mesh(m), oif_free(&o), free(part), free(normal); return 0; }
    for (i = 0; i < o.npolys; i++) {
        poly *p = &o.poly[i]; float f[3]; wr2_mesh_part t; int chrome, id, cut = (p->flags & 0x2000) != 0;
        part[i] = -1;
        if (!p->n) continue;
        if (flip) for (k = 0; k < p->n / 2; k++) { corner c = p->c[k]; p->c[k] = p->c[p->n - 1 - k], p->c[p->n - 1 - k] = c; }
        face_normal(o.pos[p->c[0].vert], o.pos[p->c[1].vert], o.pos[p->c[2].vert], f);
        for (k = 0; k < p->n; k++) for (j = 0; j < 3; j++) normal[p->c[k].vert][j] += f[j];
        chrome = p->tex >= 0 && !_stricmp(o.tex[p->tex], "chrome");
        memset(&t, 0, sizeof t), t.lod = -1, t.diffuse[0] = t.diffuse[1] = t.diffuse[2] = .5f;
        if (p->tex < 0 || chrome) {                      /* flat: the shader doubles diffuse */
            const unsigned c = chrome ? 0x0987 : (unsigned)p->color;
            t.diffuse[0] = (c >> 11 & 31) / 62.f, t.diffuse[1] = (c >> 5 & 63) / 126.f, t.diffuse[2] = (c & 31) / 62.f, id = 0x20000 | (int)c;
        } else snprintf(t.tex, sizeof t.tex, "%s", o.tex[p->tex]), t.cut = cut, id = p->tex * 2 + cut;
        for (j = 0; j < 3; j++) t.diffuse[j] *= p->scale;
        id |= (int)(p->scale * 255) << 20;
        for (k = 0; k < nparts && key[k] != id; k++) ;
        if (k == nparts) { if (k == 256) k = 255; else t.mat = k, key[k] = id, m->part[nparts++] = t; }
        part[i] = k;
    }
    for (i = 0; i < o.nverts; i++) unit(normal[i]);
    for (k = 0; k < nparts; k++) {
        m->part[k].first = m->nindex;
        for (i = 0; i < o.npolys; i++) if (part[i] == k) for (q = 2; q < o.poly[i].n; q++) {
            const poly *p = &o.poly[i]; const int c3[3] = {0, q - 1, q}; float f[3];
            face_normal(o.pos[p->c[0].vert], o.pos[p->c[q - 1].vert], o.pos[p->c[q].vert], f), unit(f);
            for (j = 0; j < 3; j++) {
                const corner *c = &p->c[c3[j]]; wr2_mesh_vertex *v = &m->vert[m->nverts];
                memcpy(v->pos, o.pos[c->vert], 12), memcpy(v->normal, p->flags & 0x100 ? normal[c->vert] : f, 12);
                /* a plant is lit (shadow x k + c) x 0.71 wherever it faces (0x41b485): a normal up gives the sun's 0.72 and does not turn with it */
                if (*name == '&') v->normal[0] = v->normal[2] = 0, v->normal[1] = 1;
                v->uv[0] = c->u, v->uv[1] = c->v, v->colour[0] = v->colour[1] = v->colour[2] = v->colour[3] = 1;
                m->index[m->nindex++] = (uint32_t)m->nverts++;
            }
        }
        m->part[k].count = m->nindex - m->part[k].first;
    }
    m->nparts = nparts;
    oif_free(&o), free(part), free(normal);
    return 1;
}

/* The original's rule (0x431f50): only plants that reach further than 50 dm are solid, and then a body of its own is there in their place,
 * Div/Objects/bcoll.OIF, made for one that reaches 320 dm */
int n2track_trunk(const wr2_scenery *s, int kind, float (*corner)[3], int most, float *radius)
{
    char game[300]; const char *folder, *name; oif m; int i, k, q, n = 0; float far_ = 0;
    if (kind < 0 || kind >= s->nkinds || *(name = s->kind[kind]) != '&') return 0;
    game_of(s, game, sizeof game, &folder);
    if (!oif_load(game, folder, name + 1, &m)) return 0;
    for (i = 0; i < m.nverts; i++) far_ = fmaxf(far_, sqrtf(dot(m.pos[i], m.pos[i])));
    oif_free(&m), *radius = far_;
    if (!(far_ > 0) || !oif_load(game, "Div", "bcoll", &m)) return 0;
    for (i = 0; i < m.npolys; i++) for (q = 2; q < m.poly[i].n && n + 3 <= most; q++) {
        const int c[3] = {m.poly[i].c[0].vert, m.poly[i].c[q - 1].vert, m.poly[i].c[q].vert}; int j;
        for (j = 0; j < 3; j++, n++) for (k = 0; k < 3; k++) corner[n][k] = m.pos[c[j]][k] * far_ / 320;
    }
    oif_free(&m);
    return n;
}

/* ---- the ground, for measuring the road: triangles in squares of 6.4 m */
#define CELL 64.f
typedef struct { const wr2_scenery *s; int w, h, *first, *list; float x0, z0; } grid;
static int cell(float v, float from, int n) { float c = floorf((v - from) / CELL); return !(c > 0) ? 0 : c >= n ? n - 1 : (int)c; }
static void grid_free(grid *g) { free(g->first), free(g->list); }
static int grid_make(grid *g, const wr2_scenery *s)
{
    float lo[2] = {0, 0}, hi[2] = {0, 0}; int i, k, c, x, z, pass, total = 0;
    memset(g, 0, sizeof *g), g->s = s;
    for (i = 0; i < s->nverts; i++) for (k = 0; k < 2; k++) { float v = s->vert[i].pos[2 * k]; if (!i || v < lo[k]) lo[k] = v; if (!i || v > hi[k]) hi[k] = v; }
    g->x0 = lo[0], g->z0 = lo[1];
    if (!((hi[0] - lo[0]) / CELL < 2048 && (hi[1] - lo[1]) / CELL < 2048)) return 0;
    g->w = (int)((hi[0] - lo[0]) / CELL) + 1, g->h = (int)((hi[1] - lo[1]) / CELL) + 1;
    if (!(g->first = calloc((size_t)g->w * g->h + 1, sizeof *g->first))) return 0;
    for (pass = 0; pass < 2; pass++) {                   /* count, then fill from the back */
        for (i = 0; i < s->npolys; i++) {
            int x0 = 1 << 30, x1 = -1, z0 = 1 << 30, z1 = -1;
            for (c = 0; c < 3; c++) {
                const float *v = s->vert[s->index[3 * i + c]].pos; x = cell(v[0], g->x0, g->w), z = cell(v[2], g->z0, g->h);
                x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, z0 = z < z0 ? z : z0, z1 = z > z1 ? z : z1;
            }
            if ((int64_t)(x1 - x0 + 1) * (z1 - z0 + 1) > 4096) continue;       /* no face of a real track is that large */
            for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
                if (pass) g->list[--g->first[z * g->w + x]] = i; else if (total < 1 << 24) g->first[z * g->w + x]++, total++; else return 0;
            }
        }
        if (!pass) {
            for (i = 0; i < g->w * g->h; i++) g->first[i + 1] += g->first[i];
            if (!(g->list = malloc((size_t)total * sizeof *g->list + 1))) return 0;
        }
    }
    return 1;
}
static int of_tri(const wr2_scenery *s, int tri);
/* is (x, z) over triangle number tri, and how high is it there */
static int over(const wr2_scenery *s, int tri, float x, float z, float *h)
{
    const uint32_t *t = s->index + 3 * (size_t)tri; const float *a = s->vert[t[0]].pos, *b = s->vert[t[1]].pos, *d = s->vert[t[2]].pos;
    const float ux = b[0] - a[0], uz = b[2] - a[2], vx = d[0] - a[0], vz = d[2] - a[2], det = ux * vz - uz * vx; float u, v;
    if (fabsf(det) < 1e-3f) return 0;
    u = ((x - a[0]) * vz - (z - a[2]) * vx) / det, v = (ux * (z - a[2]) - uz * (x - a[0])) / det;
    if (u < -.002f || v < -.002f || u + v > 1.004f) return 0;
    *h = a[1] + u * (b[1] - a[1]) + v * (d[1] - a[1]);
    return 1;
}
/* the highest face under (x, z) between lo and hi whose picture is wanted (NULL = any); -1 = none. Walls and ceilings do not count.
 * Faces lie on one another (and in another order on a reversed track): what one asks for must not depend on which comes first */
static int under(const grid *g, float x, float z, float lo, float hi, const uint8_t *wanted, float *y)
{
    const int c = cell(z, g->z0, g->h) * g->w + cell(x, g->x0, g->w); int i, best = -1; float h;
    for (i = g->first[c]; i < g->first[c + 1]; i++)
        if (over(g->s, g->list[i], x, z, &h) && h >= lo && h <= hi && (best < 0 || h > *y) && (!wanted || wanted[of_tri(g->s, g->list[i])])) best = g->list[i], *y = h;
    return best;
}
/* does anything stand between two points close together? */
static int blocked(const grid *g, const float *a, const float *b)
{
    const wr2_scenery *s = g->s; int x, z, i, k; float d[3];
    sub(b, a, d);
    for (z = cell(fminf(a[2], b[2]), g->z0, g->h); z <= cell(fmaxf(a[2], b[2]), g->z0, g->h); z++)
        for (x = cell(fminf(a[0], b[0]), g->x0, g->w); x <= cell(fmaxf(a[0], b[0]), g->x0, g->w); x++)
            for (i = g->first[z * g->w + x]; i < g->first[z * g->w + x + 1]; i++) {
                const uint32_t *t = s->index + 3 * (size_t)g->list[i]; const float *p = s->vert[t[0]].pos; float e[3], f[3], n[3], w[3], c[3], det, at, u, v;
                sub(s->vert[t[1]].pos, p, e), sub(s->vert[t[2]].pos, p, f), sub(a, p, w), cross(e, f, n), det = -dot(d, n);
                if (fabsf(det) < 1e-9f) continue;
                at = dot(w, n) / det;
                if (!(at >= 0 && at <= 1)) continue;
                for (k = 0; k < 3; k++) c[k] = w[(k + 1) % 3] * d[(k + 2) % 3] - w[(k + 2) % 3] * d[(k + 1) % 3];
                u = dot(f, c) / det, v = -dot(e, c) / det;
                if (u >= 0 && v >= 0 && u + v <= 1) return 1;
            }
    return 0;
}

static int of_tri(const wr2_scenery *s, int tri)         /* its picture; parts lie one after the other */
{
    int i = 0;
    while (i < s->nparts - 1 && tri >= s->part[i].poly + s->part[i].npoly) i++;
    return s->mat[s->part[i].mat].tex[0];
}
#define STEP 2.5f
#define WIDEST 400.f                                     /* dm to each side */
#define GAP 100.f                                        /* at most so far from the middle of a split road to its halves */
/* from `from` dm beside the node (to the right) on towards sign while the ground goes on: how far it gets */
static float widen(const grid *g, const float *p, const float *r, float from, float sign, float h, const uint8_t *here)
{
    float a[3] = {p[0] + from * r[0], h + 5, p[2] + from * r[2]}, b[3], y, w;
    for (w = from + sign * STEP; w * sign <= WIDEST; w += sign * STEP) {
        b[0] = p[0] + w * r[0], b[2] = p[2] + w * r[2];
        if (under(g, b[0], b[2], h - 6, h + 6, here, &y) < 0) break;
        b[1] = y + 5;
        if (blocked(g, a, b)) break;
        memcpy(a, b, 12), h = y;
    }
    return w - sign * STEP;
}
/* left and right: from the middle sideways while the ground goes on, its picture is one that the road has and nothing stands there */
static void widths(const wr2_scenery *s, wr2_node *node, int n, int *no_ground)
{
    grid g; int i, k, side, *count = calloc((size_t)s->ntex + 1, sizeof *count), *seen = calloc((size_t)s->ntex + 1, sizeof *seen); float (*d)[2] = calloc((size_t)n + 1, sizeof *d), (*inner)[2] = calloc((size_t)n + 1, sizeof *inner), y;
    uint8_t *mid = calloc((size_t)n + 1, 1), *road = calloc((size_t)s->ntex + 1, 1), *here = malloc((size_t)s->ntex + 1);
    *no_ground = 0;
    if (!count || !seen || !d || !inner || !mid || !road || !here || !grid_make(&g, s)) { for (i = 0; i < n; i++) node[i].left = -600, node[i].right = 600; goto out; }
    for (i = 0; i < n; i++) {                            /* the pictures of the road: those under the middle at one node in 50 */
        const float *p = node[i].pos; const int c = cell(p[2], g.z0, g.h) * g.w + cell(p[0], g.x0, g.w); float top = 0;
        if (under(&g, p[0], p[2], p[1] - 30, p[1] + 10, NULL, &top) < 0) { ++*no_ground; continue; }
        mid[i] = 1;
        for (k = g.first[c]; k < g.first[c + 1]; k++) if (over(s, g.list[k], p[0], p[2], &y) && y <= top && y >= top - .1f && seen[of_tri(s, g.list[k])] != i + 1) seen[of_tri(s, g.list[k])] = i + 1, count[of_tri(s, g.list[k])]++;
    }
    for (i = 0; i < s->ntex; i++) road[i] = count[i] && count[i] * 50 >= n;
    for (i = 0; i < n; i++) {
        const float *p = node[i].pos; float r[3] = {node[i].m[0], 0, node[i].m[6]}, top = p[1], ideal = node[i].ideal; const float l = sqrtf(r[0] * r[0] + r[2] * r[2]);
        d[i][0] = d[i][1] = 60;
        if (!(l > .1f)) continue;
        r[0] /= l, r[2] /= l, memcpy(here, road, (size_t)s->ntex);
        if (mid[i]) {                                    /* what lies under this node belongs to the road here (the line of the start) */
            const int c = cell(p[2], g.z0, g.h) * g.w + cell(p[0], g.x0, g.w);
            under(&g, p[0], p[2], p[1] - 30, p[1] + 10, NULL, &top);
            for (k = g.first[c]; k < g.first[c + 1]; k++) if (over(s, g.list[k], p[0], p[2], &y) && y <= top && y >= top - .1f) here[of_tri(s, g.list[k])] = 1;
            for (side = 0; side < 2; side++) d[i][side] = fabsf(widen(&g, p, r, 0, side ? 1.f : -1.f, top, here));
        } else for (side = 0; side < 2; side++) {        /* nothing under the middle: does a road go on beside it? */
            const float sign = side ? 1.f : -1.f; float w, h = 0;
            for (w = STEP; w <= GAP && under(&g, p[0] + sign * w * r[0], p[2] + sign * w * r[2], p[1] - 10, p[1] + 10, road, &h) < 0; w += STEP) ;
            if (w <= GAP) d[i][side] = fabsf(widen(&g, p, r, sign * w, sign, h, here)), inner[i][side] = w;
        }
        side = ideal > 0;
        if (mid[i] && fabsf(ideal) > d[i][side] + 10 && under(&g, p[0] + ideal * r[0], p[2] + ideal * r[2], p[1] - 15, p[1] + 15, NULL, &y) >= 0) {
            /* the racing line cannot be reached from the middle: a barrier or a strip between two roadways (Germany). Measured from the line */
            const float sign = side ? 1.f : -1.f; const int c = cell(p[2] + ideal * r[2], g.z0, g.h) * g.w + cell(p[0] + ideal * r[0], g.x0, g.w); float h = y, back;
            for (k = g.first[c]; k < g.first[c + 1]; k++) if (over(s, g.list[k], p[0] + ideal * r[0], p[2] + ideal * r[2], &y) && y <= h && y >= h - .1f) here[of_tri(s, g.list[k])] = 1;
            d[i][side] = fabsf(widen(&g, p, r, ideal, sign, h, here));
            back = widen(&g, p, r, ideal, -sign, h, here) * sign;
            if (back > 0) inner[i][side] = back;
        }
    }
    for (i = 0; i < n; i++) for (side = 0; side < 2; side++) {    /* the middle one of five, at least 2 m, and the racing line inside */
        float v[5], t; int a, b;
        for (k = 0; k < 5; k++) v[k] = d[(i + k - 2 + n) % n][side];
        for (a = 1; a < 5; a++) for (b = a; b && v[b] < v[b - 1]; b--) t = v[b], v[b] = v[b - 1], v[b - 1] = t;
        t = fmaxf(v[2], 20), t = fmaxf(t, (side ? node[i].ideal : -node[i].ideal) + 10), t = fminf(t, 3000);
        if (side) node[i].right = (int16_t)(t * 10); else node[i].left = (int16_t)(-t * 10);
    }
    for (i = 0; i < n; i++) {
        if (mid[i]) node[i].island = (int16_t)(fminf(fmaxf(inner[i][0], inner[i][1]), 1000) * 10);
        else if (inner[i][0] > 0 && inner[i][1] > 0) node[i].island = (int16_t)(fminf(inner[i][0], inner[i][1]) * 10), --*no_ground;
    }
    grid_free(&g);
out:
    free(count), free(seen), free(d), free(inner), free(mid), free(road), free(here);
}

/* ---- the level */
typedef struct { float grip, roll, bump; float fast /* dust only above this speed */; char name[32]; } ground_line;
/* TXExtra.txt: name, dust from speed, dust, dust more with speed, bumps, grip, drag */
static int surfaces(const char *game, const char *folder, ground_line *g, int most)
{
    size_t n; char *b = (char *)read_in(game, &n, folder, "", "TXExtra", ".txt"), *t = b, *l, *a; int got = 0, k;
    while (b && got < most && (l = next_line(&t))) {
        float v[6] = {0, 6, 2.2f, 0, 1, 0};
        if (!(a = field(&l)) || !*a) continue;
        snprintf(g[got].name, sizeof g->name, "%.31s", a);
        for (k = 0; k < 6 && (a = field(&l)); k++) v[k] = finite0((float)atof(a));
        g[got].fast = v[0], g[got].bump = v[3], g[got].grip = v[4], g[got].roll = v[5], got++;
    }
    free(b);
    return got;
}
static int has(const char *name, const char *part) { size_t i, n = strlen(part); for (i = 0; name[i]; i++) if (!_strnicmp(name + i, part, n)) return 1; return 0; }
static const char *tail8(const char *s) { size_t n = strlen(s); return n > 8 ? s + n - 8 : s; }
static void make_surfaces(const char *game, const char *folder, wr2_scenery *s)
{
    ground_line g[64]; const int n = surfaces(game, folder, g, 64); int i, k;
    if (!(s->surface = calloc((size_t)n + 1, sizeof *s->surface))) return;
    s->nsurfaces = n + 1;
    for (i = 0; i <= n; i++) {                           /* 0: whatever has no line, hard like a road */
        wr2_surface *q = &s->surface[i]; const ground_line *l = i ? &g[i - 1] : NULL; const char *name = l ? l->name : "asphalt";
        snprintf(q->name, sizeof q->name, "%s", name);
        q->grip = q->grip_rear = l && l->grip > 0 && l->grip < 4 ? sqrtf(l->grip) : 1;       /* theirs counts once, a wr2_surface's squared */
        q->roll = l && l->roll > 0 ? fminf(l->roll / 6, .2f) : 0;       /* their 0.3 on grass is near our 0.05 */
        q->marks = !l || l->fast >= 30 ? 1 : 2, q->dust = !l || l->fast < 30 ? 1.f : 0;      /* no line: 0, 6, 2.2, 0, 1, 0, which smokes */
        q->sounds = has(name, "gras") ? 1 : has(name, "sand") || has(name, "erde") || has(name, "kies") || has(name, "schnee") ? 2 : has(name, "asph") || has(name, "stras") || has(name, "beton") ? 0 : q->marks == 2 ? 2 : 0;
        q->made_of = has(name, "eitpl") || has(name, "eitpf") ? 1 : q->marks == 2 ? 2 : 0;
    }
    for (i = 0; i < 256; i++) {
        s->surface_of[i] = 0, s->mean[i][0] = s->mean[i][1] = s->mean[i][2] = 128;
        if (i >= s->ntex || s->tex[i][0] == '#') continue;
        if (has(s->tex[i], "CAUSTIC")) {                 /* the original's ray to the ground leaves these out */
            wr2_surface *a = realloc(s->surface, (size_t)(s->nsurfaces + 1) * sizeof *a);
            if (a) s->surface = a, a[s->nsurfaces] = a[0], a[s->nsurfaces].air = 1, s->surface_of[i] = (uint16_t)s->nsurfaces++;
            continue;
        }
        for (k = 0; k < n; k++) if (!_stricmp(tail8(g[k].name), tail8(s->tex[i]))) s->surface_of[i] = (uint16_t)(k + 1);
        if (s->surface_of[i] && s->surface[s->surface_of[i]].dust > 0) {
            wr2_picture p;
            if (picture(game, folder, s->tex[i], 0, &p)) wr2_mean_colour(&p, s->mean[i]);
            wr2_free_picture(&p);
        }
    }
}

typedef struct { float pos[3], light; } level_vert;
static int add_texture(wr2_scenery *s, const char *name)
{
    if (s->ntex == MAXTEX) return 0;
    memcpy(s->tex[s->ntex], name, strlen(name) < 31 ? strlen(name) : 31);                  /* the array starts empty */
    return s->ntex++;
}
static int add_material(wr2_scenery *s, int tex, int mode)
{
    int i;
    for (i = 0; i < s->nmats; i++) if (s->mat[i].tex[0] == tex && s->mat[i].mode == mode) return i;
    if (s->nmats == MAXTEX) return 0;
    s->mat[s->nmats].tex[0] = s->mat[s->nmats].tex[1] = s->mat[s->nmats].tex[2] = (uint16_t)tex, s->mat[s->nmats].mode = (uint16_t)mode;
    return s->nmats++;
}

/* the .LVL's faces -> vertices, parts, materials, textures. names: the .TXI's, ntex of them at the head of s->tex */
static int faces(wr2_scenery *s, const uint8_t *b, unsigned nv, unsigned nf, int mirrored, n2track_info *info)
{
    level_vert *v = calloc((size_t)nv + 1, sizeof *v); float (*smooth)[3] = calloc((size_t)nv + 1, sizeof *smooth); const uint8_t *fb = b + 12 + 16u * (size_t)nv;
    int *mat = malloc(((size_t)nf + 1) * sizeof *mat), *flat = calloc(65536, sizeof *flat), ntxi = s->ntex, keyed[256] = {0}, ok = 0, n = 0, m, k, q, j; unsigned i;
    if (!v || !smooth || !mat || !flat) goto out;
    for (i = 0; i < nv; i++) {
        const uint8_t *p = b + 12 + 16 * (size_t)i;
        v[i].light = (int16_t)le16(p) / 256.f;
        for (k = 0; k < 3; k++) v[i].pos[k] = lef(p + 4 + 4 * k);
        if (mirrored) v[i].pos[0] = -v[i].pos[0];
    }
    for (i = 0; i < nf; i++) {
        const uint8_t *f = fb + 48 * (size_t)i; const int flags = le16(f), count = le16(f + 20); int tex = le16(f + 2), mode = 32; float nn[3];
        mat[i] = -1, k = 0;
        if (count == 3 || count == 4) for (; k < count; k++) { const unsigned c = le16(f + 24 + 6 * k); if (c >= nv || !(sound_number(v[c].pos[0]) && sound_number(v[c].pos[1]) && sound_number(v[c].pos[2]))) break; }
        if (!k || k < count) { info->skipped++; continue; }  /* unused vertex slots are NaN */
        if ((flags & 0x20) && tex < ntxi && _stricmp(s->tex[tex], "chrome")) {
            if (flags & 0x2000) {                        /* the same picture with holes is another texture */
                mode = 208;
                if (!keyed[tex]) keyed[tex] = add_texture(s, s->tex[tex]) + 1;
                tex = keyed[tex] - 1;
            }
        } else {
            const unsigned c = le16(f + 4); char name[32];
            if (!flat[c]) snprintf(name, sizeof name, "#%04x", c), flat[c] = add_texture(s, name) + 1;
            tex = flat[c] - 1;
        }
        m = add_material(s, tex, mode), mat[i] = m, n += count - 2;
        if (flags & 0x100) {
            for (j = 0; j < 3; j++) nn[j] = finite0(lef(f + 8 + 4 * j));
            if (mirrored) nn[0] = -nn[0];
            for (k = 0; k < count; k++) for (j = 0; j < 3; j++) smooth[le16(f + 24 + 6 * k)][j] += nn[j];
        }
    }
    for (i = 0; i < nv; i++) unit(smooth[i]);
    s->nverts = 3 * n, s->npolys = n;
    s->vert = calloc((size_t)3 * n + 1, sizeof *s->vert), s->index = malloc(((size_t)3 * n + 1) * 4), s->part = calloc((size_t)s->nmats + 1, sizeof *s->part), s->block = calloc(1, sizeof *s->block);
    if (!s->vert || !s->index || !s->part || !s->block) goto out;
    for (i = 0; i < 3u * n; i++) s->index[i] = i;
    for (n = 0, m = 0; m < s->nmats; m++) {
        wr2_part *p = &s->part[s->nparts++];
        p->mat = m, p->poly = n, p->npoly = 0;
        for (i = 0; i < nf; i++) if (mat[i] == m) {
            const uint8_t *f = fb + 48 * (size_t)i; const int flags = le16(f), count = le16(f + 20); const float a = f[6] / 255.f, off = f[7] / 255.f; float nn[3], sun;
            for (j = 0; j < 3; j++) nn[j] = finite0(lef(f + 8 + 4 * j));
            if (mirrored) nn[0] = -nn[0];
            unit(nn), sun = dot(nn, s->sun), sun = sun < 0 ? -.3f * sun : sun;
            for (q = 2; q < count; q++, p->npoly++, n++) {
                int c3[3] = {0, q - 1, q}; float fn[3];
                face_normal(v[le16(f + 24)].pos, v[le16(f + 24 + 6 * (q - 1))].pos, v[le16(f + 24 + 6 * q)].pos, fn);
                if (dot(fn, nn) < 0) c3[1] = q, c3[2] = q - 1;       /* the game culls by the stored normal, not by the winding */
                for (j = 0; j < 3; j++) {
                    const uint8_t *c = f + 24 + 6 * c3[j]; const unsigned at = le16(c); wr2_vertex *d = &s->vert[3 * n + j]; const float *no = flags & 0x100 && dot(smooth[at], nn) > .5f ? smooth[at] : nn;
                    const float light = fminf(1, a * (flags & 0x100 ? v[at].light : sun * SUN_STRENGTH + SKY_LIGHT) + off);
                    memcpy(d->pos, v[at].pos, 12), d->uv[0] = ((int16_t)le16(c + 2) + 8) / 4096.f, d->uv[1] = ((int16_t)le16(c + 4) + 8) / 4096.f;
                    for (k = 0; k < 3; k++) d->normal[2 - k] = byte_of(no[k] * .5f + .5f);
                    {   /* ours: as much of the light as the sun can have given is left to the sun, so that cars throw shadows and the modern look
                         * has something to work with. Added up again it is what the file says */
                        const float by = SUN_STRENGTH * fmaxf(0, dot(no, s->sun)); float part = by > .06f ? (light - fmaxf(SKY_LIGHT, .3f * light)) / by : 0;
                        part = part < 0 ? 0 : part > 1 ? 1 : part;
                        /* both looks sharpen this value to (x - .4375) * 8, which is undone here */
                        d->shade = (uint8_t)(255 * (.4375f + (1 - part) / 8) + .5f), part = 1 - (d->shade / 255.f - .4375f) * 8, part = part < 0 ? 0 : part > 1 ? 1 : part;
                        d->light[0] = d->light[1] = d->light[2] = byte_of((light - by * part) / 2);
                    }
                }
            }
        }
    }
    ok = s->npolys > 0;
out:
    free(v), free(smooth), free(mat), free(flat);
    return ok;
}

/* ours: the bay of N.I.C.E. 1's Malta is part of the picture of its houses, a strip of water with a bank on each side. Those faces become water like
 * N.I.C.E. 2's CAUSTIC, over a bed 4 m deep; where a face shows a bank too, that stays below the water */
static int below(const wr2_vertex *v, const uint32_t *x, float px, float pz)
{
    const float *a = v[x[0]].pos, *b = v[x[1]].pos, *c = v[x[2]].pos, d = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2]), u = ((px - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (pz - a[2])) / d, w = ((b[0] - a[0]) * (pz - a[2]) - (px - a[0]) * (b[2] - a[2])) / d;
    return u >= 0 && w >= 0 && u + w <= 1;
}
/* the boats there: marked, so that the modern look lets them rise and fall */
static void boats(wr2_scenery *s, const wr2_part *p)
{
    int t, k;
    for (t = p->poly; t < p->poly + p->npoly; t++) {
        const uint32_t *q = s->index + 3 * (size_t)t; int in = 0;
        for (k = 0; k < 3; k++) { const wr2_vertex *v = &s->vert[q[k]]; in += v->uv[0] > .855f && v->uv[1] < .42f && v->pos[1] < 60; }
        for (k = 0; in == 3 && k < 3; k++) s->vert[q[k]].blend[0] = 255;
    }
}
static int bay(wr2_scenery *s)
{
    int i, k, t, n = 0, from = s->npolys, open = 0, m, hit; char name[32]; wr2_vertex *v; uint32_t *x; wr2_part *p;
    for (i = 0; i < s->nparts; i++) if (s->mat[s->part[i].mat].mode == 32 && (!_stricmp(s->tex[s->mat[s->part[i].mat].tex[0]], "Malta") || !_stricmp(s->tex[s->mat[s->part[i].mat].tex[0]], "Bonus"))) break;
    if (i == s->nparts) return 1;
    boats(s, &s->part[i]);
    if (!(v = realloc(s->vert, ((size_t)s->nverts + 3 * (size_t)s->part[i].npoly + 1) * sizeof *v))) return 0;
    s->vert = v;
    if (!(x = realloc(s->index, (3 * ((size_t)s->npolys + s->part[i].npoly) + 1) * sizeof *x))) return 0;
    s->index = x;
    if (!(p = realloc(s->part, ((size_t)s->nparts + 2) * sizeof *p))) return 0;
    s->part = p, p += i;
    for (t = 0; t < p->npoly; ) {
        uint32_t *q = x + 3 * (size_t)(p->poly + t); float lo = 1e9f, hi = -1e9f, top = -1e9f, least = 1e9f, area;
        for (k = 0; k < 3; k++) { const wr2_vertex *c = &v[q[k]]; lo = fminf(lo, c->pos[1]), hi = fmaxf(hi, c->pos[1]), least = fminf(least, c->uv[1]), top = fmaxf(top, c->uv[1]); }
        area = (v[q[1]].pos[0] - v[q[0]].pos[0]) * (v[q[2]].pos[2] - v[q[0]].pos[2]) - (v[q[2]].pos[0] - v[q[0]].pos[0]) * (v[q[1]].pos[2] - v[q[0]].pos[2]);
        if (hi - lo > 3 || least < .9f || !(fabsf(area) > 1)) { t++; continue; }
        for (k = 0; k < 3; k++) v[s->nverts] = v[q[k]], x[3 * (size_t)s->npolys + k] = (uint32_t)s->nverts++;
        s->npolys++, n++;
        if (top < .976f) {                               /* water alone: the last one of the part comes here */
            uint32_t *z = x + 3 * (size_t)(p->poly + --p->npoly);
            memcpy(q, z, 12), z[1] = z[2] = z[0], open++;
        } else t++;
    }
    if (!n) return 1;
    snprintf(name, sizeof name, BAY "%.20s", s->tex[s->mat[p->mat].tex[0]]), k = add_texture(s, name), m = add_material(s, k, 32);
    p = &s->part[s->nparts++], p->mat = m, p->poly = from, p->npoly = n;
    for (i = 0; i < s->nparts - 1 && open; i++) {
        if (_strnicmp(s->tex[s->mat[s->part[i].mat].tex[0]], "ground", 6)) continue;
        for (t = 3 * s->part[i].poly; t < 3 * (s->part[i].poly + s->part[i].npoly); t++) {
            float *a = v[x[t]].pos;
            if (a[1] < -3 || a[1] > 3) continue;
            for (hit = 0, k = 0; k < n && hit < 2; k++) { const uint32_t *q = x + 3 * (size_t)(from + k); if (below(v, q, a[0], a[2])) hit = fmaxf(v[q[0]].uv[1], fmaxf(v[q[1]].uv[1], v[q[2]].uv[1])) < .976f ? 1 : 2; }
            if (hit == 1) a[1] -= 40;
        }
    }
    return 1;
}

/* along: summed here. The file has the same sum in its own field, but not everywhere: zeros every few dozen points on some tracks, and reversed ones start above 0 */
static wr2_node *road(const uint8_t *b, unsigned nr, int mirrored, int swapped, n2track_info *info)
{
    wr2_node *t = calloc((size_t)nr + 1, sizeof *t); unsigned i; int k; float along = 0, way = 0, last[3] = {0}, was = 0;
    if (!t) return NULL;
    for (i = 0; i < nr; i++) {
        const uint8_t *p = b + 76 * (size_t)i; wr2_node *d = &t[i]; float pos[3], m[9], on[3], e[3];
        for (k = 0; k < 3; k++) pos[k] = finite0(lef(p + 4 * k));
        for (k = 0; k < 9; k++) m[k] = finite0(lef(p + 20 + 4 * k));
        if (mirrored) pos[0] = -pos[0], m[1] = -m[1], m[2] = -m[2], m[3] = -m[3], m[6] = -m[6];    /* right stays right */
        memcpy(d->pos, pos, 12), memcpy(d->m, m, 36);
        d->ideal = finite0(lef(p + 12)) * (swapped ? -1 : 1), d->ideal = fminf(fmaxf(d->ideal, -1000), 1000);
        {   const float file = finite0(lef(p + 16)); float e2[3];
            if (i) sub(pos, t[i - 1].pos, e2), way += sqrtf(dot(e2, e2)), info->bad_dist += fabsf(file - was - sqrtf(dot(e2, e2))) > 5;
            d->along = way, was = file, info->file_lap = fmaxf(info->file_lap, file);
        }
        for (k = 0; k < 3; k++) on[k] = pos[k] + m[3 * k] * d->ideal;
        if (i) sub(on, last, e), along += sqrtf(dot(e, e));
        d->along_ideal = along, memcpy(last, on, 12);
    }
    t[nr] = t[0];
    {   float e[3], on[3];
        sub(t[0].pos, t[nr - 1].pos, e), t[nr].along = way + sqrtf(dot(e, e)), info->file_lap += sqrtf(dot(e, e));
        for (k = 0; k < 3; k++) on[k] = t[0].pos[k] + t[0].m[3 * k] * t[0].ideal;
        sub(on, last, e), t[nr].along_ideal = along + sqrtf(dot(e, e));
    }
    return t;
}
/* the circle through the points two before, here and two behind; m, > 0 to the right */
static void radii(wr2_node *t, int n)
{
    int j;
    for (j = 0; j < n; j++) {
        const float *a = t[(j + n - 2) % n].pos, *b = t[j].pos, *c = t[(j + 2) % n].pos;
        const float x1 = b[0] - a[0], z1 = b[2] - a[2], x2 = c[0] - b[0], z2 = c[2] - b[2], x3 = c[0] - a[0], z3 = c[2] - a[2];
        const float turn = z1 * x2 - x1 * z2, sides = sqrtf((x1 * x1 + z1 * z1) * (x2 * x2 + z2 * z2)) * sqrtf(x3 * x3 + z3 * z3);
        const float r = fabsf(turn) > 1e-3f ? sides / (2 * turn) / 10 : 0;
        t[j].radius = fabsf(r) < 5000 ? r : 0;
    }
    t[n].radius = t[0].radius;
}
/* a loop seen from above is no bend, and before and in it and over a gap nobody is to brake: the least speed in m/s, not the same number twice as a row of
 * equal ones counts as none (rival.c). The borders there cannot be measured from above; the road of N.I.C.E. 1 is 21 m wide */
static void helped(const char *folder, const char *level, wr2_node *t, int n)
{
    signed char *zone = calloc((size_t)n + 1, 1); int *land = calloc((size_t)n + 1, sizeof *land), i, k;
    if (zone && land && n2track_zones && n2track_zones(folder, level, n, zone, land)) for (i = 0; i < n; i++) {
        if (zone[i] == 1 || zone[i] == 2) t[i].radius = 0, t[i].left = -900, t[i].right = 900, t[i].island = 0;
        for (k = 0; k < 40 && zone[(i + k) % n] != 1 && zone[(i + k) % n] != 2; k++) ;
        if (k < 40 && fabsf(t[i].radius) < 80) k = t[i].radius ? 40 : k;
        if (k < 40) t[i].speed[0] = 0, t[i].speed[1] = (uint8_t)(55 + (i & 1));
    }
    t[n].radius = t[0].radius, free(zone), free(land);
}
static void tunnels(const char *game, const char *folder, const char *level, wr2_node *t, int n)
{
    size_t size; char *b = (char *)read_in(game, &size, folder, "", level, ".txt"), *at = b, *l;
    while (b && (l = next_line(&at)) && strncmp(l, "#TUNN", 5)) ;
    while (b && (l = next_line(&at)) && *l != '#') {
        const char *x = field(&l), *y = field(&l); int from, to;
        if (!x || !y) break;
        from = atoi(x), to = atoi(y);
        if (to < from) break;
        for (from = from < 0 ? 0 : from; from < to && from < n; from++) t[from].tunnel = 1;
    }
    t[n].tunnel = t[0].tunnel;
    free(b);
}

static void objects(const char *game, const char *folder, wr2_scenery *s, const uint8_t *b, unsigned no, const uint8_t *shadow, unsigned ns, int mirrored, int swapped, n2track_info *info)
{
    int *verts = calloc((size_t)s->nkinds + 1, sizeof *verts); unsigned i; int k;
    s->obj = calloc((size_t)no + 1, sizeof *s->obj);
    if (!verts || !s->obj) { free(verts); return; }
    for (k = 0; k < s->nkinds; k++) {
        oif m; const char *name = s->kind[k]; const int plant = *name == '&';
        verts[k] = -1;
        if (oif_load(game, folder, name + plant, &m)) verts[k] = m.nverts, oif_free(&m);
        s->prop[k][0] = plant ? 3 : 0, s->prop[k][57] = plant && swapped;
    }
    for (i = 0; i < no; i++) {
        const uint8_t *p = b + 56 * (size_t)i; const int kind = le16(p + 54), first = le16(p + 52); wr2_object *o = &s->obj[s->nobjs]; float sum = 0; int ok, n;
        if (kind == 0xffff) continue;                    /* no mesh, in the original too */
        if (kind >= s->nkinds || verts[kind] < 0) { info->no_mesh++; continue; }
        for (k = 0; k < 3; k++) o->pos[k] = lef(p + 4 * k);
        o->size = lef(p + 12);
        for (k = 0; k < 9; k++) o->m[k] = finite0(lef(p + 16 + 4 * k));
        ok = o->size > 1e-3f && o->size < 1000;
        for (k = 0; k < 3; k++) ok &= sound_number(o->pos[k]);
        if (!ok) { memset(o, 0, sizeof *o); continue; }
        if (mirrored) o->pos[0] = -o->pos[0];            /* not the rotation: the original leaves it */
        o->kind = kind, o->angle = atan2f(o->m[6], o->m[8]), snprintf(o->name, sizeof o->name, "%s", s->kind[kind]);
        for (n = 0; n < verts[kind] && (unsigned)(first + n) < ns; n++) sum += (int16_t)le16(shadow + 2 * (size_t)(first + n)) / 256.f;
        o->shade = n && sum / n < .5f;                   /* the file has a value for each corner; we have one bit */
        s->nobjs++;
    }
    free(verts);
}

/* the sky's colour at the horizon: the middle rows of the sky ball's picture, half of it and half grey blue (opennice game/main.c add_sky) */
static void horizon(const char *game, const char *folder, float c[3])
{
    oif m; wr2_picture p; int i, k, x; double sum[3] = {0};
    for (k = 0; k < 3; k++) c[k] = .70f + .06f * k;
    if (!oif_load(game, folder, "SkyBall", &m)) return;
    for (i = 0; i < m.npolys && !((m.poly[i].flags & 0x30) && m.poly[i].tex >= 0 && m.poly[i].n); i++) ;
    if (i < m.npolys && picture(game, folder, m.tex[m.poly[i].tex], 0, &p)) {
        const int from = p.w * (p.h * 2 / 5), to = p.w * (p.h * 7 / 10);
        for (x = from; x < to; x++) for (k = 0; k < 3; k++) sum[k] += p.data[0][4 * x + 2 - k];         /* b g r a */
        for (k = 0; k < 3 && to > from; k++) c[k] = .55f * (float)(sum[k] / (to - from) / 255) + .45f * c[k];
        wr2_free_picture(&p);
    }
    oif_free(&m);
}

static int names(const uint8_t *b, size_t n, char (*to)[32], int most)
{
    int i;
    for (i = 0; i < most && 32 * ((size_t)i + 1) <= n && b[32 * i]; i++) memcpy(to[i], b + 32 * (size_t)i, 31), to[i][31] = 0;
    return i;
}

/* a face with holes in its picture that hangs across the road at the height of the cars (a corner of rock on Swiss 2 of N.I.C.E. 1): seen from one
 * side it would stop them all. In that game they drive through; here it is left out (as `curtain` in nice1/n1track.c does for opennice) */
static void open_road(wr2_scenery *s, const wr2_node *node, int n)
{
    int i, t, h, j;
    for (i = 0; i < s->nparts; i++) if (s->mat[s->part[i].mat].mode == 208) for (t = s->part[i].poly; t < s->part[i].poly + s->part[i].npoly; t++) {
        wr2_vertex *v = &s->vert[3 * t]; float e[3], f[3], c[3], l;
        for (j = 0; j < 3; j++) e[j] = v[1].pos[j] - v[0].pos[j], f[j] = v[2].pos[j] - v[0].pos[j];
        for (j = 0; j < 3; j++) c[j] = e[(j + 1) % 3] * f[(j + 2) % 3] - e[(j + 2) % 3] * f[(j + 1) % 3];
        l = sqrtf(dot(c, c));
        if (!(l > 0) || fabsf(c[1]) > .7f * l) continue;     /* lies rather than stands */
        for (h = 0; h + 1 < n; h++) {
            float d[3], w[3], x[3], det, u, r, at;
            for (j = 0; j < 3; j++) d[j] = node[h + 1].pos[j] - node[h].pos[j], w[j] = node[h].pos[j] + node[h].m[3 * j + 1] * 8 - v[0].pos[j];
            det = -dot(d, c);
            if (fabsf(det) < 1e-6f || (at = dot(w, c) / det) < 0 || at >= 1) continue;
            for (j = 0; j < 3; j++) x[j] = w[(j + 1) % 3] * d[(j + 2) % 3] - w[(j + 2) % 3] * d[(j + 1) % 3];
            u = dot(f, x) / det, r = -dot(e, x) / det;
            if (u < 0 || r < 0 || u + r > 1) continue;
            memcpy(v[1].pos, v[0].pos, 12), memcpy(v[2].pos, v[0].pos, 12);      /* no size: neither drawn nor met */
            break;
        }
    }
}

int n2track_line(const char *game, const char *level, int reversed, int mirrored, float (**xyz)[3])
{
    n2track_entry list[64]; char folder[24] = "", name[32] = ""; uint8_t *b; size_t n = 0, from; int i, k, nr = -1; const int count = n2track_list(game, list, 64);
    *xyz = NULL;
    for (i = 0; i < count; i++) if (!_stricmp(list[i].level, level)) strcpy(folder, list[i].folder), snprintf(name, sizeof name, "%s", list[i].level);
    if (!*folder) return 0;
    if (reversed) name[0] = 'R';
    if (n2track_way) nr = n2track_way(folder, name, xyz);
    if (nr < 0) {
        if (!(b = read_in(game, &n, folder, "", name, ".LVL"))) return 0;
        nr = n >= 12 ? (int)le16(b + 4) : 0, from = n >= 12 ? 12 + 16u * (size_t)le16(b) + 48u * (size_t)le16(b + 2) : 0;
        if (nr < 8 || from + 76u * (size_t)nr > n || !(*xyz = malloc((size_t)nr * sizeof **xyz))) { free(b); return 0; }
        for (i = 0; i < nr; i++) for (k = 0; k < 3; k++) (*xyz)[i][k] = finite0(lef(b + from + 76 * (size_t)i + 4 * k));
        free(b);
    }
    for (i = 0; mirrored && i < nr; i++) (*xyz)[i][0] = -(*xyz)[i][0];
    return nr;
}
int n2track_load(const char *game, const char *level, int reversed, int mirrored, wr2_scenery *s, wr2_node **node, int *nnodes, n2track_info *info, char *why, int nwhy)
{
    n2track_entry list[64]; n2track_info own; char folder[24] = "", name[32], shown[40]; uint8_t *b = NULL, *t = NULL, *o = NULL; size_t n = 0, nt = 0, no = 0, need;
    unsigned nv, nf, nr, nobj, ns, rs; const uint8_t *p; int i, k, count, swapped;
    reversed = reversed != 0, mirrored = mirrored != 0, swapped = reversed != mirrored;
    memset(s, 0, sizeof *s), *node = NULL, *nnodes = 0;
    if (!info) info = &own;
    memset(info, 0, sizeof *info);
    count = n2track_list(game, list, 64);
    for (i = 0; i < count; i++) if (!_stricmp(list[i].level, level)) strcpy(folder, list[i].folder), snprintf(name, sizeof name, "%s", list[i].level);
    if (!*folder) { snprintf(why, nwhy, "no track %s in Strecken.txt", level); return 0; }
    if (reversed) name[0] = 'R';
    snprintf(shown, sizeof shown, "%s%s", name, mirrored ? "-m" : "");
    snprintf(s->folder, sizeof s->folder, "%s/%s", game, folder), snprintf(s->name, sizeof s->name, "%s", shown);
    b = read_in(game, &n, folder, "", name, ".LVL"), t = read_in(game, &nt, folder, "", name, ".TXI"), o = read_in(game, &no, folder, "", name, ".OBI");
    if (!b || !t || !o || n < 12) { snprintf(why, nwhy, "files of the track %s missing", name); goto bad; }
    nv = le16(b), nf = le16(b + 2), nr = le16(b + 4), nobj = le16(b + 6), ns = le16(b + 8), rs = le16(b + 10);
    need = 12 + 16u * (size_t)nv + 48u * (size_t)nf + 76u * (size_t)nr + 56u * (size_t)nobj + 2u * (size_t)ns + (rs ? 2u * (size_t)nr : 0);
    if (need > n || nr < 8) { snprintf(why, nwhy, "%s.LVL is damaged", name); goto bad; }
    info->left = (int)(n - need), info->faces = (int)nf;
    s->tex = calloc(MAXTEX, sizeof *s->tex), s->mat = calloc(MAXTEX, sizeof *s->mat), s->kind = calloc(256, sizeof *s->kind), s->prop = calloc(256, sizeof *s->prop);
    if (!s->tex || !s->mat || !s->kind || !s->prop) { snprintf(why, nwhy, "out of memory"); goto bad; }
    s->ntex = names(t, nt, s->tex, 256), s->nkinds = names(o, no, s->kind, 256);
    memcpy(s->sun, SUN, sizeof SUN);
    if (mirrored) s->sun[0] = -s->sun[0];
    if (!faces(s, b, nv, nf, mirrored, info)) { snprintf(why, nwhy, "%s.LVL has no faces", name); goto bad; }
    if (!strncmp(level, "N1", 2) && !bay(s)) { snprintf(why, nwhy, "out of memory"); goto bad; }
    p = b + 12 + 16u * (size_t)nv + 48u * (size_t)nf;
    if (!(*node = road(p, nr, mirrored, swapped, info))) { snprintf(why, nwhy, "out of memory"); goto bad; }
    *nnodes = (int)nr + 1;
    if (!((*node)[nr].along > 100)) { snprintf(why, nwhy, "%s.LVL: no road", name); goto bad; }
    if (!strncmp(level, "N1", 2)) open_road(s, *node, (int)nr + 1);
    p += 76u * (size_t)nr;
    objects(game, folder, s, p, nobj, p + 56u * (size_t)nobj, ns, mirrored, swapped, info);
    make_surfaces(game, folder, s);
    if (!s->obj || !s->surface) { snprintf(why, nwhy, "out of memory"); goto bad; }
    radii(*node, (int)nr), tunnels(game, folder, name, *node, (int)nr);
    widths(s, *node, (int)nr, &info->no_width);
    helped(folder, name, *node, (int)nr);
    (*node)[nr].left = (*node)[0].left, (*node)[nr].right = (*node)[0].right;
    {   /* one block that holds everything */
        float lo[3] = {0}, hi[3] = {0}, r = 0; wr2_block *q = s->block;
        for (i = 0; i < s->nverts; i++) for (k = 0; k < 3; k++) { float v = s->vert[i].pos[k]; if (!i || v < lo[k]) lo[k] = v; if (!i || v > hi[k]) hi[k] = v; }
        for (k = 0; k < 3; k++) q->centre[k] = (lo[k] + hi[k]) / 2, r += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4;
        q->radius = sqrtf(r), q->npoly = s->npolys, q->nparts = s->nparts, q->nobj = (int16_t)(s->nobjs > 32767 ? 32767 : s->nobjs);
        s->nblocks = s->blocks_x = s->blocks_z = 1;
    }
    /* The original's light by day: sun 1.25, sky 0.15, white. Its sky is a ball (Objects/SkyBall.OIF) with a picture of the track's, which we
     * do not draw yet (no picture name, no table of haze); the colour far things go over into is taken from that picture */
    s->nskies = 1;
    for (k = 0; k < 3; k++) s->sky[0].sun[k] = SUN_STRENGTH, s->sky[0].ambient[k] = SKY_LIGHT;
    horizon(game, folder, s->sky[0].fog);
    free(b), free(t), free(o);
    return 1;
bad:
    free(b), free(t), free(o), n2track_free(s, *node), *node = NULL, *nnodes = 0;
    return 0;
}

void n2track_free(wr2_scenery *s, wr2_node *node)
{
    free(s->tex), free(s->kind), free(s->prop), free(s->block), free(s->part), free(s->mat), free(s->obj), free(s->vert), free(s->index), free(s->surface), free(s->sound), free(node);
    memset(s, 0, sizeof *s);
}
