/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the files of World Racing 2. The formats are described in docs/formats.md. */
#define _CRT_SECURE_NO_WARNINGS
#include "wr2.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static FILE *open_file(const char *path)                  /* paths are UTF-8 everywhere */
{
    wchar_t w[600];
    return MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 600) ? _wfopen(w, L"rb") : NULL;
}
#else
#include <dirent.h>
#include <strings.h>
#include <unistd.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp

/* The game was made for Windows and spells its files now one way, now another. Folders are read once and remembered. */
typedef struct { char path[400]; char **name; int n; } folder;
static const char *spelled(const char *dir, const char *name)
{
    static folder f[64]; static int nf; folder *d; int i;
    for (i = 0; i < nf && strcmp(f[i].path, dir); i++) ;
    if (i == nf) {
        DIR *o = opendir(dir); struct dirent *e;
        if (!o) return NULL;
        if (nf == 64) for (i = 0, nf = 0; i < 64; i++) { while (f[i].n) free(f[i].name[--f[i].n]); free(f[i].name), f[i].name = NULL; }
        d = &f[nf++], snprintf(d->path, sizeof d->path, "%s", dir), d->n = 0, d->name = NULL;
        while ((e = readdir(o))) { char **g = d->n & 255 ? d->name : realloc(d->name, (d->n + 256) * sizeof *g); if (!g) break; d->name = g; if (!(g[d->n] = strdup(e->d_name))) break; d->n++; }
        closedir(o);
    } else d = &f[i];
    for (i = 0; i < d->n; i++) if (!strcasecmp(d->name[i], name)) return d->name[i];
    return NULL;
}
static int find(char *path, size_t size)                  /* puts the real spelling into path */
{
    char dir[600], *cut; const char *name;
    if (!access(path, F_OK)) return 1;
    if (!(cut = strrchr(path, '/')) || cut == path || !cut[1]) return 0;
    snprintf(dir, sizeof dir, "%.*s", (int)(cut - path), path);
    if (!find(dir, sizeof dir) || !(name = spelled(dir, cut + 1)) || strlen(dir) + strlen(name) + 2 > size) return 0;
    snprintf(path, size, "%s/%s", dir, name);
    return 1;
}
static FILE *open_file(const char *path)
{
    char p[600], *c;
    snprintf(p, sizeof p, "%s", path);
    for (c = p; *c; c++) if (*c == '\\') *c = '/';
    return find(p, sizeof p) ? fopen(p, "rb") : NULL;
}
#endif

/* Steam keeps the cars and rims of the "Synetic Pack" in a folder of their own, DLC1/Autos and DLC1/3DFelgen: looked at after the game's own */
static FILE *open_pack(const char *path)
{
    static const char *const part[] = {"/Autos/", "/3DFelgen/"}; char p[700]; const char *a, *at = NULL; int i, n;
    for (i = 0; i < 2; i++) for (a = path; (a = strstr(a, part[i])); a++) if (a > at || !at) at = a;
    if (!at) return NULL;
    n = snprintf(p, sizeof p, "%.*s/DLC1%s", (int)(at - path), path, at);
    return n > 0 && n < 600 ? open_file(p) : NULL;
}
static uint8_t *load(const char *path, int *n)
{
    FILE *f = open_file(path); uint8_t *b; long k;
    if (!f) f = open_pack(path);
    if (!f) return NULL;
    fseek(f, 0, SEEK_END), k = ftell(f), rewind(f);
    if (k < 0 || k > 0x7ffffff0) { fclose(f); return NULL; }
    b = malloc(k + 1);
    if (b && fread(b, 1, k, f) != (size_t)k) free(b), b = NULL;
    if (b) b[k] = 0, *n = k;
    fclose(f);
    return b;
}
uint8_t *wr2_load_file(const char *path, int *n) { return load(path, n); }
static int i32(const uint8_t *p) { int v; memcpy(&v, p, 4); return v; }
static float f32(const uint8_t *p) { float v; memcpy(&v, p, 4); return v; }
static int u16(const uint8_t *p) { return p[0] | p[1] << 8; }

/* LZSS with a window of 4096 bytes that starts empty; a pair names a place in the window, not a distance */
static int unpack(const uint8_t *s, int ns, uint8_t *d, int nd)
{
    uint8_t win[4096] = {0}; int at = 0xfee, i = 0, o = 0, bits = 0, left = 0;
    while (o < nd && i < ns) {
        if (!left) { bits = s[i++], left = 8; continue; }
        left--;
        if (bits & 1) d[o++] = win[at] = s[i++], at = (at + 1) & 4095;
        else {
            int from, len;
            if (i + 1 >= ns) break;
            from = s[i] | (s[i + 1] & 0xf0) << 4, len = (s[i + 1] & 15) + 3, i += 2;
            while (len-- && o < nd) d[o++] = win[at] = win[from], from = (from + 1) & 4095, at = (at + 1) & 4095;
        }
        bits >>= 1;
    }
    return o == nd;
}

int wr2_load_picture(const char *path, wr2_picture *p)
{
    int n, o = 16, w, h; uint8_t *b = load(path, &n);
    memset(p, 0, sizeof *p);
    if (!b) return 0;
    if (n < 24) { free(b); return 0; }
    p->w = w = i32(b + 4), p->h = h = i32(b + 8);
    while (o + 8 <= n && p->levels < 14 && w > 0 && h > 0) {
        int size = i32(b + o), packed = i32(b + o + 4), blocks = ((w + 3) / 4) * ((h + 3) / 4);
        int kind = size == w * h * 4 ? 4 : size == blocks * 16 ? 3 : size == blocks * 8 ? 1 : 0;
        o += 8;
        if (!kind || (p->kind && kind != p->kind) || size < 0 || packed < 0 || (packed ? packed : size) > n - o) break;
        if (!(p->data[p->levels] = malloc(size))) break;
        if (!packed) memcpy(p->data[p->levels], b + o, size);
        else if (!unpack(b + o, packed, p->data[p->levels], size)) { free(p->data[p->levels]), p->data[p->levels] = NULL; break; }
        p->kind = kind, p->size[p->levels++] = size, o += packed ? packed : size;
        if (w < 8 || h < 8) break;                       /* block pictures end at 4 */
        w /= 2, h /= 2;
    }
    free(b);
    return p->levels > 0;
}
int wr2_mean_colour(const wr2_picture *p, uint8_t rgb[3])
{
    uint32_t sum[3] = {0}, n = 0; const int l = p->levels - 1; int i, k;
    if (l < 0) return 0;
    if (p->kind == 4) for (i = 0; i + 4 <= p->size[l]; i += 4, n++) for (k = 0; k < 3; k++) sum[k] += p->data[l][i + 2 - k];
    else for (i = p->kind == 3 ? 8 : 0; i + 8 <= p->size[l]; i += p->kind == 3 ? 16 : 8) {       /* each corner of the palette as often as it is used */
        const uint8_t *b = p->data[l] + i; const int a = u16(b), d = u16(b + 2), x[3] = {a >> 11, a >> 5 & 63, a & 31}, y[3] = {d >> 11, d >> 5 & 63, d & 31}; const uint32_t bits = (uint32_t)i32(b + 4); int j;
        for (j = 0; j < 16; j++) {
            const int q = bits >> 2 * j & 3, four = p->kind == 3 || a > d, w = q == 0 ? 6 : q == 1 ? 0 : four ? q == 2 ? 4 : 2 : 3;
            if (q == 3 && !four) continue;
            for (n++, k = 0; k < 3; k++) sum[k] += (uint32_t)((x[k] * w + y[k] * (6 - w)) * 255 / (6 * (k == 1 ? 63 : 31)));
        }
    }
    for (k = 0; k < 3; k++) rgb[k] = (uint8_t)(n ? sum[k] / n : 0);
    return n > 0;
}
void wr2_smaller(wr2_picture *p)                         /* BGRA: all smaller sizes after the first */
{
    int w = p->w, h = p->h, x, y, k, c;
    for (k = 1; k < 14 && (w > 1 || h > 1); k++) {
        int w2 = w > 1 ? w / 2 : 1, h2 = h > 1 ? h / 2 : 1; const uint8_t *s = p->data[k - 1]; uint8_t *d = malloc((size_t)w2 * h2 * 4);
        if (!d) break;
        for (y = 0; y < h2; y++) for (x = 0; x < w2; x++) {
            int x0 = x * w / w2, y0 = y * h / h2, x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
            for (c = 0; c < 4; c++) d[(y * w2 + x) * 4 + c] = (uint8_t)((s[(y0 * w + x0) * 4 + c] + s[(y0 * w + x1) * 4 + c] + s[(y1 * w + x0) * 4 + c] + s[(y1 * w + x1) * 4 + c] + 2) / 4);
        }
        p->data[k] = d, p->size[k] = w2 * h2 * 4, p->levels = k + 1, w = w2, h = h2;
    }
}
/* .tga as in the menu: 24 or 32 bits, or 8 = how solid a white picture is */
int wr2_load_tga(const char *path, wr2_picture *p)
{
    int n, w, h, bpp, i, o; uint8_t *b = wr2_load_file(path, &n), *d;
    memset(p, 0, sizeof *p);
    if (!b) return 0;
    if (n < 18 || b[1] || (b[2] != 2 && b[2] != 3)) goto bad;
    w = b[12] | b[13] << 8, h = b[14] | b[15] << 8, bpp = b[16] / 8, o = 18 + b[0];
    if (!w || !h || w > 8192 || h > 8192 || (b[2] == 3 ? b[16] != 8 : b[16] != 24 && b[16] != 32) || n < o || w > (n - o) / bpp / h || !(d = malloc((size_t)w * h * 4))) goto bad;
    for (i = 0; i < w * h; i++) {
        const uint8_t *q = b + o + ((size_t)(b[17] & 0x20 ? i / w : h - 1 - i / w) * w + i % w) * bpp;
        if (bpp == 1) memset(d + 4 * i, 255, 3), d[4 * i + 3] = q[0]; else memcpy(d + 4 * i, q, 3), d[4 * i + 3] = bpp == 4 ? q[3] : 255;
    }
    free(b), p->w = w, p->h = h, p->kind = 4, p->levels = 1, p->data[0] = d, p->size[0] = w * h * 4;
    wr2_smaller(p);
    return 1;
bad:
    free(b);
    return 0;
}
void wr2_free_picture(wr2_picture *p) { int i; for (i = 0; i < p->levels; i++) free(p->data[i]); memset(p, 0, sizeof *p); }

static void colour(const char *s, float c[3]) { unsigned v = 0; sscanf(s, "%x", &v); c[0] = (v >> 16 & 255) / 255.f, c[1] = (v >> 8 & 255) / 255.f, c[2] = (v & 255) / 255.f; }

static void load_sky(wr2_scenery *s, const char *path)
{
    int n; char *b = (char *)load(path, &n), *l; wr2_sky *k = NULL;
    if (!b) return;
    for (l = strtok(b, "\r\n"); l; l = strtok(NULL, "\r\n")) {
        char key[32] = "", val[64] = "";
        if (l[0] == '#') { k = s->nskies < 32 ? &s->sky[s->nskies++] : NULL; if (k) k->shadow[3] = 192 / 255.f; continue; }
        if (!k || sscanf(l, "%31s %63[^\r\n]", key, val) < 2) continue;
        if (!_stricmp(key, "SkyTex")) strcpy(k->sky, val);
        else if (!_stricmp(key, "FogTab")) strcpy(k->fogtab, val);
        else if (!_stricmp(key, "FogCol")) colour(val, k->fog);
        else if (!_stricmp(key, "SunCol")) colour(val, k->sun);
        else if (!_stricmp(key, "AmbCol")) colour(val, k->ambient);
        else if (!_stricmp(key, "WlkAmb")) colour(val, k->puff[0]), k->puffs |= 1;
        else if (!_stricmp(key, "WlkSun")) colour(val, k->puff[1]), k->puffs |= 2;
        else if (!_stricmp(key, "CarShd")) { unsigned v = 0; sscanf(val, "%x", &v); colour(val, k->shadow), k->shadow[3] = (v >> 24) / 255.f; }
    }
    free(b);
}

int wr2_load_shade(const wr2_scenery *s, int weather, wr2_shade *m)
{
    char path[400]; uint8_t *b; int n = 0, i; float v[15];
    memset(m, 0, sizeof *m), snprintf(path, sizeof path, "%s/V%d/extra/ShdwMap.smp", s->folder, weather);
    if (!(b = load(path, &n))) return 0;
    if (n >= 68) m->w = i32(b), m->h = i32(b + 4), memcpy(v, b + 8, 60);
    if (n < 68 || m->w < 2 || m->h < 2 || m->w > 16384 || m->h > 16384 || 68 + 4ll * m->w * m->h > n || !(m->height = malloc((size_t)m->w * m->h * 4))) { free(b), memset(m, 0, sizeof *m); return 0; }
    for (i = 0; i < 3; i++) m->lo[i] = v[2 * i], m->step[i] = v[2 * i + 1];
    memcpy(m->m, v + 6, 36), memcpy(m->height, b + 68, (size_t)m->w * m->h * 4), free(b);
    return 1;
}
int wr2_shaded(const wr2_shade *m, const float pos[3])
{
    float c[3]; int i, x, z;
    if (!m->height) return 0;
    for (i = 0; i < 3; i++) { if (!m->step[i]) return 0; c[i] = (pos[0] * m->m[i] + pos[1] * m->m[3 + i] + pos[2] * m->m[6 + i] - m->lo[i]) / m->step[i]; }
    if (!(c[0] >= 0 && c[1] >= 0 && c[0] < m->w - 1 && c[1] < m->h - 1)) return 0;
    x = (int)c[0], z = (int)c[1], c[0] -= x, c[1] -= z;
    {
        const float *h = m->height + (size_t)z * m->w + x;
        return c[2] > (h[0] + (h[1] - h[0]) * c[0]) * (1 - c[1]) + (h[m->w] + (h[m->w + 1] - h[m->w]) * c[0]) * c[1] + m->step[0] / m->step[2];
    }
}

/* one array of the .qad after the other; keeps the reading inside the file */
static void *take(const uint8_t *b, int n, int *o, int count, int size)
{
    void *p;
    if (*o < 0 || count < 0 || (int64_t)count * size > n - *o) { *o = -1; return NULL; }
    if ((p = malloc((size_t)count * size + 1))) memcpy(p, b + *o, (size_t)count * size), *o += count * size; else *o = -1;
    return p;
}

int wr2_load_scenery(const char *game, const char *name, int weather, wr2_scenery *s, char *why, int nwhy)
{
    char path[400]; uint8_t *b, *v, *x; int n = 0, nv = 0, nx = 0, o = 64, i, k, page[65] = {0}, colli, lights;
    memset(s, 0, sizeof *s);
    snprintf(s->folder, sizeof s->folder, "%s/Scenarios/%s", game, name), snprintf(s->name, sizeof s->name, "%s", name);
    snprintf(path, sizeof path, "%s/V%d/%s.qad", s->folder, weather, name), b = load(path, &n);
    snprintf(path, sizeof path, "%s/V%d/%s.vtx", s->folder, weather, name), v = load(path, &nv);
    snprintf(path, sizeof path, "%s/V%d/%s.idx", s->folder, weather, name), x = load(path, &nx);
    if (!b || !v || !x || n < 64 || nv < 256 || nx < 4) { snprintf(why, nwhy, "files of the scenery missing: %s V%d", name, weather); goto bad; }
    s->blocks_x = i32(b + 8), s->blocks_z = i32(b + 12), s->nblocks = i32(b + 16), s->nparts = i32(b + 20), s->ntex = u16(b + 24);
    s->nkinds = i32(b + 28), s->npolys = i32(b + 32), s->nmats = i32(b + 36), s->nobjs = i32(b + 40), s->nsurfaces = i32(b + 44), colli = i32(b + 48), lights = 88 * u16(b + 52);
    s->tex = take(b, n, &o, s->ntex, 32); if (o > 0) o += 32 * u16(b + 26);
    s->kind = take(b, n, &o, s->nkinds, 32), s->prop = take(b, n, &o, s->nkinds, 116);
    s->block = take(b, n, &o, s->nblocks, sizeof *s->block); if (o > 0) o += colli;          /* the size counts its table of offsets */
    s->part = take(b, n, &o, s->nparts, sizeof *s->part), s->mat = take(b, n, &o, s->nmats, sizeof *s->mat), s->obj = take(b, n, &o, s->nobjs, sizeof *s->obj);
    if (o < 0 || s->nsurfaces < 0 || s->nsurfaces > 1000 || lights > n - o || 156 * s->nsurfaces + 512 > n - o - lights) { snprintf(why, nwhy, "%s.qad is damaged or of another kind", name); goto bad; }
    if (!(s->surface = calloc((size_t)s->nsurfaces + 1, sizeof *s->surface))) { snprintf(why, nwhy, "out of memory"); goto bad; }
    for (o += lights, i = 0; i < s->nsurfaces; i++, o += 156) {
        wr2_surface *q = &s->surface[i];
        snprintf(q->name, sizeof q->name, "%.63s", (const char *)b + o);
        q->grip = (int16_t)u16(b + o + 66) * .01f, q->grip_rear = (int16_t)u16(b + o + 68) * .01f, q->roll = (int16_t)u16(b + o + 70) * .01f, q->air = u16(b + o + 140) != 0, q->marks = u16(b + o + 74) & 3, q->dust = (int16_t)u16(b + o + 64) * .01f, q->sounds = (int16_t)u16(b + o + 72), q->made_of = (int16_t)u16(b + o + 142);
    }
    for (i = 0; i < 256; i++) s->surface_of[i] = u16(b + o + 2 * i);
    o += 512, s->nsounds = i32(b + 60);
    if (s->nsounds < 0 || s->nsounds > (n - o) / 68 || !(s->sound = calloc((size_t)s->nsounds + 1, sizeof *s->sound))) { snprintf(why, nwhy, "%s.qad is damaged or of another kind", name); goto bad; }
    for (i = 0; i < s->nsounds; i++, o += 68) {
        wr2_sound *q = &s->sound[i];
        for (k = 0; k < 3; k++) q->pos[k] = f32(b + o + 4 * k);
        snprintf(q->name, sizeof q->name, "%.31s", (const char *)b + o + 12), q->loud = u16(b + o + 44) * .01f, q->pitch = u16(b + o + 46) * .01f, q->radius = (float)u16(b + o + 48), q->how = u16(b + o + 50), q->pause[0] = u16(b + o + 52) * .1f, q->pause[1] = u16(b + o + 54) * .1f;
    }
    /* vertices lie in pages of up to 65536, so that 16 bits can name them */
    for (i = 0; i < 63; i++) page[i + 1] = page[i] + i32(v + 4 * i);
    s->nverts = page[63];
    if (s->nverts < 0 || nv < 256 + s->nverts * (int)sizeof(wr2_vertex) || s->npolys < 0 || s->npolys > (nx - 4) / 6) { snprintf(why, nwhy, "%s.vtx or .idx is damaged", name); goto bad; }
    s->vert = malloc((size_t)s->nverts * sizeof(wr2_vertex) + 1), s->index = calloc((size_t)s->npolys * 3 + 1, 4);
    if (!s->vert || !s->index) { snprintf(why, nwhy, "out of memory"); goto bad; }
    memcpy(s->vert, v + 256, (size_t)s->nverts * sizeof(wr2_vertex));
    for (i = 0; i < s->nblocks; i++) {
        const wr2_block *q = &s->block[i];
        if (q->page < 0 || q->page > 62 || q->poly < 0 || q->npoly < 0 || q->npoly > s->npolys - q->poly) { snprintf(why, nwhy, "%s.qad: block %d is damaged", name, i); goto bad; }
        for (k = 3 * q->poly; k < 3 * (q->poly + q->npoly); k++) {
            s->index[k] = page[q->page] + u16(x + 4 + 2 * k);
            if (s->index[k] >= (uint32_t)s->nverts) { snprintf(why, nwhy, "%s.idx names a missing vertex", name); goto bad; }
        }
    }
    for (i = 0; i < s->nparts; i++)
        if (s->part[i].mat < 0 || s->part[i].mat >= s->nmats || s->part[i].poly < 0 || s->part[i].npoly < 0 || s->part[i].npoly > s->npolys - s->part[i].poly) { snprintf(why, nwhy, "%s.qad: part %d is damaged", name, i); goto bad; }
    for (i = 0; i < s->ntex; i++) s->tex[i][31] = 0;
    for (i = 0; i < s->nkinds; i++) s->kind[i][31] = 0;
    free(b), free(v), free(x);
    snprintf(path, sizeof path, "%s/V%d/%s.lvl", s->folder, weather, name);
    s->sun[1] = 1;
    if ((b = load(path, &n))) { if (n >= 64) for (i = 0; i < 3; i++) s->sun[i] = f32(b + 48 + 4 * i); free(b); }
    snprintf(path, sizeof path, "%s/V%d/%s.sky", s->folder, weather, name), load_sky(s, path);
    for (i = 0; i < 256; i++) {                          /* the colour of dust and marks */
        const wr2_surface *q = s->surface_of[i] < s->nsurfaces ? &s->surface[s->surface_of[i]] : NULL; wr2_picture p;
        s->mean[i][0] = s->mean[i][1] = s->mean[i][2] = 128;
        if (i >= s->ntex || !q || (q->dust <= 0 && !(q->marks & 2))) continue;
        snprintf(path, sizeof path, "%s/All/Textures/%.31s.ptx", s->folder, s->tex[i]);
        if (wr2_load_picture(path, &p)) wr2_mean_colour(&p, s->mean[i]);
        wr2_free_picture(&p);
    }
    return 1;
bad:
    free(b), free(v), free(x);
    return 0;
}

static int load_tree(const uint8_t *b, int n, wr2_mesh *m)
{
    int nv, nl, ni, i, k, o = 16 + 128 + 48 + 60; const uint8_t *v, *l, *x;
    if (n < o || memcmp(b, "EERT", 4)) return 0;
    nv = i32(b + 4), nl = i32(b + 8), ni = i32(b + 12);
    if (nv < 0 || nl < 0 || nl > nv || ni < 0 || (int64_t)nv * 32 + (int64_t)nl * 16 + (int64_t)ni * 2 > n - o) return 0;
    v = b + o, l = v + 32 * nv, x = l + 16 * nl;
    m->nverts = nv, m->nindex = ni, m->vert = calloc(nv + 1, sizeof *m->vert), m->index = calloc(ni + 1, 4), m->part = calloc(6, sizeof *m->part);
    if (!m->vert || !m->index || !m->part) return 0;
    for (i = 0; i < nv; i++) {
        memcpy(m->vert[i].pos, v + 32 * i, 32);
        if (i < nl) { memcpy(m->vert[i].centre, l + 16 * i, 12); for (k = 0; k < 4; k++) m->vert[i].colour[k] = l[16 * i + 12 + k] / 255.f; }
        else m->vert[i].colour[0] = m->vert[i].colour[1] = m->vert[i].colour[2] = m->vert[i].colour[3] = 1;
    }
    for (i = 0; i < ni; i++) m->index[i] = u16(x + 2 * i) < nv ? u16(x + 2 * i) : 0;
    for (i = 0; i < 6; i++) {                            /* three steps of the trunk, three of the leaves (there four orders of drawing; the first will do) */
        wr2_mesh_part *p = &m->part[m->nparts]; const uint8_t *t = i < 3 ? b + 144 + 16 * i : b + 192 + 20 * (i - 3);
        p->first = i32(t + 8), p->count = 3 * i32(t + 12), p->leaves = i >= 3, p->cut = i >= 3, p->lod = i % 3;
        p->diffuse[0] = p->diffuse[1] = p->diffuse[2] = .5f;
        snprintf(p->tex, sizeof p->tex, "%.63s", (const char *)b + (i < 3 ? 16 : 80));
        if (p->count > 0 && p->first >= 0 && p->count <= ni - p->first) m->nparts++;
    }
    return 1;
}

/* a material's block in the .mtl text; every value stands for 16 paints, the first is taken */
static void material(const char *t, int id, wr2_mesh_part *p)
{
    char key[16]; const char *a, *e; unsigned c = 0x808080; int k[4] = {0};
    p->diffuse[0] = p->diffuse[1] = p->diffuse[2] = .5f;
    snprintf(key, sizeof key, "# 0x%04x", id);
    for (a = t; a && _strnicmp(a, key, strlen(key)); ) if ((a = strchr(a, '\n'))) a++;
    if (!a && (a = strstr(t, "\n# 0x"))) a = strstr(a + 1, "\n# 0x") ? NULL : a + 1;      /* three old models ask for a number that is not there (cow, boats): the only one there is */
    if (!a) return;
    if (!(e = strstr(a + 1, "\n# "))) e = a + strlen(a);
    while (a && a < e) {
        if (!strncmp(a, "Diffuse ", 8) && sscanf(a + 8, " 0x%x", &c) == 1) p->diffuse[0] = (c >> 16 & 255) / 255.f, p->diffuse[1] = (c >> 8 & 255) / 255.f, p->diffuse[2] = (c & 255) / 255.f;
        else if (!strncmp(a, "Tex1Name", 8)) sscanf(a + 8, " \"%63[^\"]", p->tex);
        else if (!strncmp(a, "MatClass", 8) && sscanf(a + 8, "%x %x %x %x", (unsigned *)&k[0], (unsigned *)&k[1], (unsigned *)&k[2], (unsigned *)&k[3]) == 4) p->cut = k[2] != 0;
        a = strchr(a, '\n'); if (a) a++;
    }
}

static int load_mox(const uint8_t *b, int n, const char *mtl, wr2_mesh *m)
{
    int nv, nt, nc, nm, np, i, k, j, vi, ti, ci, pi; float (*w)[16]; char *moved; int old; int64_t end;
    if (n < 32 || memcmp(b, "!XOM", 4)) return 0;
    old = u16(b + 6) == 1;                               /* from Mercedes-Benz World Racing: short parts, no hierarchy */
    nv = i32(b + 8), nt = i32(b + 12), nc = i32(b + 16), nm = i32(b + 20), np = i32(b + 24);
    if (nv < 0 || nt < 0 || nc < 0 || nm < 0 || np < 0) return 0;
    end = 32 + 40ll * nv + 6ll * nt + (old ? 12ll : 24ll) * nc;
    if (end > n) return 0;
    vi = 32, ti = vi + 40 * nv, ci = ti + 6 * nt, end += 336ll * nm;
    if (end + 196ll * np > n || old) np = 0;
    pi = np ? (int)end : 0;
    m->nverts = nv, m->nindex = 3 * nt, m->nparts = nc, m->vert = calloc(nv + 1, sizeof *m->vert), m->index = calloc(3 * nt + 1, 4), m->part = calloc(nc + 1, sizeof *m->part), m->joint = calloc(np + 1, sizeof *m->joint);
    w = calloc(np + 1, 64), moved = calloc(nv + 1, 1);
    if (!m->vert || !m->index || !m->part || !m->joint || !w || !moved) { free(w), free(moved); return 0; }
    for (i = 0; i < nv; i++) memcpy(m->vert[i].pos, b + vi + 40 * i, 32), m->vert[i].colour[0] = m->vert[i].colour[1] = m->vert[i].colour[2] = m->vert[i].colour[3] = 1;
    for (i = 0; i < 3 * nt; i++) m->index[i] = u16(b + ti + 2 * i) < nv ? u16(b + ti + 2 * i) : 0;
    for (i = 0; i < nc; i++) {
        const uint8_t *c = b + ci + (old ? 12 : 24) * i; wr2_mesh_part *p = &m->part[i];
        p->first = old ? u16(c + 4) : i32(c + 8), p->count = old ? u16(c + 6) : i32(c + 12), p->lod = -1;
        if (p->first < 0 || p->count < 0 || p->first > nt || p->count > nt - p->first) p->first = p->count = 0;
        p->first *= 3, p->count *= 3;
        p->mat = old ? u16(c + 2) : i32(c + 4);
        if (mtl) material(mtl, p->mat, p); else p->diffuse[0] = p->diffuse[1] = p->diffuse[2] = .5f;
    }
    for (i = 0; i < np; i++) {                           /* parts hang on each other; parents come first */
        const uint8_t *p = b + pi + 196 * i; float l[16]; int up = (int16_t)u16(p + 128), c0 = (int16_t)u16(p + 136), cn = (int16_t)u16(p + 138), r, c;
        memcpy(l, p + 64, 64);
        if (up >= 0 && up < i) for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) w[i][4 * r + c] = l[4 * r] * w[up][c] + l[4 * r + 1] * w[up][4 + c] + l[4 * r + 2] * w[up][8 + c] + l[4 * r + 3] * w[up][12 + c];
        else memcpy(w[i], l, 64);
        {   wr2_joint *q = &m->joint[m->njoints++]; int ok = 1;
            q->up = up >= 0 && up < i ? up : -1, q->type = u16(p + 162), q->flags = i32(p + 188), q->radius = f32(p + 152);
            for (r = 0; r < 3; r++) for (q->at[r] = w[i][12 + r], q->centre[r] = f32(p + 140 + 4 * r), ok &= fabsf(q->centre[r]) < 200, c = 0; c < 3; c++) q->axis[r][c] = w[i][4 * r + c];
            for (r = 0; r < 3; r++) for (c = 0; c < 2; c++) q->turn[r][c] = f32(p + 164 + 8 * r + 4 * c), ok &= fabsf(q->turn[r][c]) < 6.3f;
            if (!ok || !(q->radius >= 0 && q->radius < 200)) q->type = 0;
        }
        for (j = c0; j >= 0 && j < c0 + cn && j < nc; j++) snprintf(m->part[j].node, sizeof m->part[j].node, "%.31s", (const char *)p), m->part[j].joint = i;
        for (j = c0; j >= 0 && j < c0 + cn && j < nc; j++) for (k = m->part[j].first; k < m->part[j].first + m->part[j].count; k++) {
            wr2_mesh_vertex *q = &m->vert[m->index[k]]; float a[3], d[3];
            if (moved[m->index[k]]) continue;
            moved[m->index[k]] = 1, memcpy(a, q->pos, 12), memcpy(d, q->normal, 12);
            for (c = 0; c < 3; c++) q->pos[c] = a[0] * w[i][c] + a[1] * w[i][4 + c] + a[2] * w[i][8 + c] + w[i][12 + c], q->normal[c] = d[0] * w[i][c] + d[1] * w[i][4 + c] + d[2] * w[i][8 + c];
        }
    }
    free(w), free(moved);
    return 1;
}

int wr2_load_spots(const char *path, wr2_point *o, int most)
{
    int n, i, k, c, got = 0; int64_t at; uint8_t *b = load(path, &n);
    if (!b) return 0;
    if (n >= 32 && !memcmp(b, "!XOM", 4) && u16(b + 6) != 1) {
        for (at = 32, i = 0; i < 5; i++) { static const int size[5] = {40, 6, 24, 336, 196}; const int q = i32(b + 8 + 4 * i); at = q < 0 || at < 0 ? -1 : at + (int64_t)size[i] * q; }
        for (i = 0; at >= 32 && i < i32(b + 28) && got < most && at + 88 <= n; i++, at += 88) {
            const uint8_t *q = b + at; wr2_point *s = &o[got++];
            s->kind = i32(q), s->part = (int16_t)u16(q + 22), s->size[0] = f32(q + 4), s->size[1] = f32(q + 8), s->lit = f32(q + 12), s->colour[0] = q[18], s->colour[1] = q[17], s->colour[2] = q[16], s->colour[3] = q[19];
            for (k = 0; k < 3; k++) for (s->at[k] = f32(q + 72 + 4 * k), c = 0; c < 3; c++) s->m[k][c] = f32(q + 24 + 16 * k + 4 * c);
        }
    }
    free(b);
    return got;
}

void wr2_free_mesh(wr2_mesh *m) { free(m->vert), free(m->index), free(m->part), free(m->joint), memset(m, 0, sizeof *m); }
int wr2_load_model(const char *path, wr2_mesh *m)
{
    int n, ok; uint8_t *b = load(path, &n);
    memset(m, 0, sizeof *m);
    if (!b) return 0;
    if (!(ok = load_mox(b, n, NULL, m))) wr2_free_mesh(m);
    free(b);
    return ok;
}

int wr2_load_object(const wr2_scenery *s, int kind, wr2_mesh *m)
{
    char path[400]; const char *name = s->kind[kind]; int n, k, tree = !strncmp(name, "T\\", 2), ok; uint8_t *b, *t = NULL;
    memset(m, 0, sizeof *m);
    if (tree) name += 2;
    snprintf(path, sizeof path, "%s/All/Objects/%s.%s", s->folder, name, tree ? "tree" : "mox");
    if (!(b = load(path, &n))) return 0;
    if (!tree) snprintf(path, sizeof path, "%s/All/Objects/%s.mtl", s->folder, name), t = load(path, &k);
    ok = tree ? load_tree(b, n, m) : load_mox(b, n, (char *)t, m);
    free(b), free(t);
    return ok;
}

/* The ground under every tuft is looked up, so that its blades can follow the slope. */
#define FINE 64.f                                        /* dm; size of the squares in which triangles are looked up */
int wr2_load_grass(const wr2_scenery *s, int weather, int density, wr2_grass *g)
{
    char path[400]; uint8_t *b; const uint8_t *q, *cells; int size, i, k, nx, nz, *first = NULL, *list = NULL, pass; float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    memset(g, 0, sizeof *g), snprintf(path, sizeof path, "%s/V%d/%s.ro%d", s->folder, weather, s->name, density);
    if (!(b = load(path, &size))) return 0;
    k = size >= 64 ? i32(b + 8) : -1, g->ncells = size >= 64 ? i32(b + 20) : 0, g->n = size >= 64 ? i32(b + 24) : 0;
    if (k < 0 || k > 64 || g->ncells < 0 || g->n < 0 || 64 + 32ll * k + 8ll * g->ncells + 16ll * g->n > size) goto bad;
    cells = b + 64 + 32 * k, q = cells + 8 * g->ncells;
    memcpy(g->tex, b + 32, 32);
    for (i = 0; i < k && i < 4; i++) memcpy(g->uv[i], b + 68 + 32 * i, 16), memcpy(g->size[i], b + 84 + 32 * i, 8);
    g->tuft = malloc((size_t)g->n * sizeof *g->tuft + 1), g->cell = calloc(g->ncells + 1, sizeof *g->cell);
    if (!g->tuft || !g->cell) goto bad;
    for (i = 0; i < s->nverts; i++) { const float *v = s->vert[i].pos; if (v[0] < x0) x0 = v[0]; if (v[0] > x1) x1 = v[0]; if (v[2] < z0) z0 = v[2]; if (v[2] > z1) z1 = v[2]; }
    if (!(x1 > x0 && z1 > z0 && x1 - x0 < 1e5f && z1 - z0 < 1e5f)) goto bad;
    nx = (int)((x1 - x0) / FINE) + 1, nz = (int)((z1 - z0) / FINE) + 1;
    if (!(first = calloc((size_t)nx * nz + 2, sizeof *first))) goto bad;
    for (pass = 0; pass < 2; pass++) {                   /* count, then fill; first[] ends up as the start of each square */
        for (i = 0; i < s->npolys; i++) {
            const float *a = s->vert[s->index[3 * i]].pos, *c = s->vert[s->index[3 * i + 1]].pos, *d = s->vert[s->index[3 * i + 2]].pos; int l, r, t, u, x, z;
            float ux = c[0] - a[0], uy = c[1] - a[1], uz = c[2] - a[2], vx = d[0] - a[0], vy = d[1] - a[1], vz = d[2] - a[2], n1 = uz * vx - ux * vz, n0 = uy * vz - uz * vy, n2 = ux * vy - uy * vx;
            if (fabsf(n1) < .3f * sqrtf(n0 * n0 + n1 * n1 + n2 * n2)) continue;                              /* walls */
            l = (int)((fminf(a[0], fminf(c[0], d[0])) - x0) / FINE), r = (int)((fmaxf(a[0], fmaxf(c[0], d[0])) - x0) / FINE), t = (int)((fminf(a[2], fminf(c[2], d[2])) - z0) / FINE), u = (int)((fmaxf(a[2], fmaxf(c[2], d[2])) - z0) / FINE);
            for (z = t; z <= u; z++) for (x = l; x <= r; x++) if (pass) list[--first[z * nx + x + 1]] = i; else first[z * nx + x + 1]++;
        }
        if (!pass) { for (i = 0; i <= nx * nz; i++) first[i + 1] += first[i]; if (!(list = malloc((size_t)first[nx * nz] * sizeof *list + 1))) goto bad; }
    }
    /* after filling from the back, first[k + 1] is the start of square k */
    for (i = 0; i < g->n; i++) {
        wr2_tuft *t = &g->tuft[i]; int x, z, e, end; float best = 3, nor[3] = {0, 1, 0}; uint32_t c = q[16 * i + 14] | q[16 * i + 15] << 8;
        memcpy(t->pos, q + 16 * i, 12), x = (int)((t->pos[0] - x0) / FINE), z = (int)((t->pos[2] - z0) / FINE);
        if (x >= 0 && z >= 0 && x < nx && z < nz) for (k = z * nx + x, e = first[k + 1], end = k + 2 <= nx * nz ? first[k + 2] : first[k + 1]; e < end; e++) {
            const float *a = s->vert[s->index[3 * list[e]]].pos, *cc = s->vert[s->index[3 * list[e] + 1]].pos, *d = s->vert[s->index[3 * list[e] + 2]].pos;
            float ux = cc[0] - a[0], uy = cc[1] - a[1], uz = cc[2] - a[2], vx = d[0] - a[0], vy = d[1] - a[1], vz = d[2] - a[2], px = t->pos[0] - a[0], pz = t->pos[2] - a[2], det = ux * vz - uz * vx, m, n, y;
            if (fabsf(det) < 1e-6f) continue;
            m = (px * vz - pz * vx) / det, n = (ux * pz - uz * px) / det;
            if (m < -.001f || n < -.001f || m + n > 1.001f) continue;
            y = fabsf(a[1] + m * uy + n * vy - t->pos[1]);
            if (y < best) { float n0 = uy * vz - uz * vy, n1 = uz * vx - ux * vz, n2 = ux * vy - uy * vx, len = sqrtf(n0 * n0 + n1 * n1 + n2 * n2) * (n1 < 0 ? -1 : 1); best = y, nor[0] = n0 / len, nor[1] = n1 / len, nor[2] = n2 / len; }
        }
        t->look = (q[16 * i + 12] & 3) | (q[16 * i + 13] & 15) << 2 | (c & 0xfff) << 6 | (uint32_t)(63.5f + 63 * nor[0]) << 18 | (uint32_t)(63.5f + 63 * nor[2]) << 25;
    }
    for (i = 0; i < g->ncells; i++) {
        wr2_cell *c = &g->cell[i]; float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, r = 0;
        c->first = i32(cells + 8 * i), c->count = i32(cells + 8 * i + 4);
        if (c->first < 0 || c->count <= 0 || c->count > g->n - c->first) { c->count = 0; continue; }
        for (k = c->first; k < c->first + c->count; k++) for (pass = 0; pass < 3; pass++) lo[pass] = fminf(lo[pass], g->tuft[k].pos[pass]), hi[pass] = fmaxf(hi[pass], g->tuft[k].pos[pass]);
        for (k = 0; k < 3; k++) c->centre[k] = (lo[k] + hi[k]) / 2, r += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4;
        c->radius = sqrtf(r) + 12;
    }
    free(b), free(first), free(list);
    return 1;
bad:
    free(b), free(first), free(list), free(g->tuft), free(g->cell), memset(g, 0, sizeof *g);
    return 0;
}

int wr2_is_game(const char *folder)
{
    char p[600]; FILE *f;
    snprintf(p, sizeof p, "%s/Scenarios/Italien/V1/Italien.qad", folder), f = open_file(p);
    if (f) fclose(f);
    return f != NULL;
}

static uint8_t *track_file(const wr2_scenery *s, int weather, int track, int *size)
{
    char path[400]; uint8_t *b;
    snprintf(path, sizeof path, "%s/All/Tracks/%s_%02d.trk", s->folder, s->name, track);
    if ((b = load(path, size))) return b;
    snprintf(path, sizeof path, "%s/V%d/Tracks/%s_%02d.trk", s->folder, weather, s->name, track);
    return load(path, size);
}
wr2_node *wr2_load_track(const wr2_scenery *s, int weather, int track, int *n)
{
    int size, k; uint8_t *b = track_file(s, weather, track, &size); wr2_node *r = NULL;
    *n = 0;
    if (!b) return NULL;
    if (size > 16 && (k = i32(b)) > 1 && k <= (size - 16) / 76 && (r = malloc((size_t)k * 76))) memcpy(r, b + 16, (size_t)k * 76), *n = k;
    free(b);
    return r;
}
int wr2_load_boards(const wr2_scenery *s, int weather, int track, int nodes, wr2_bend **bend, int *nbends, wr2_board **board)
{
    int size, i, k, j, n[2], ok; uint8_t *b = track_file(s, weather, track, &size), *p;
    *nbends = 0, *bend = NULL, *board = NULL;
    if (!b) return 0;
    ok = size > 16 && (k = i32(b)) == nodes && k > 1 && k <= (size - 32) / 76 && i32(b + 16 + 76 * k) >= 0x10000;
    if (ok) {
        p = b + 16 + 76 * (size_t)k, size -= 32 + 76 * k, n[0] = i32(p + 4), n[1] = i32(p + 8), p += 16;
        ok = n[0] > 0 && n[1] > 0 && n[0] <= size / 12 && n[1] <= (size - 12 * n[0]) / 56 && (*bend = malloc((size_t)n[0] * sizeof **bend)) && (*board = malloc((size_t)n[1] * sizeof **board));
        for (i = 0; ok && i < n[0]; i++, p += 12) {
            wr2_bend *o = &(*bend)[i];
            o->from = p[0] | p[1] << 8, o->to = p[2] | p[3] << 8, o->first = p[4] | p[5] << 8, o->count = p[6] | p[7] << 8;
            ok = o->from < nodes && o->to < nodes && o->first + o->count <= n[1];
        }
        for (i = 0; ok && i < n[1]; i++, p += 56) {
            wr2_board *o = &(*board)[i];
            for (memcpy(o, p, 56), j = 0; j < 13; j++) ok &= fabsf(((const float *)o)[j]) < 1e6f;
        }
    }
    free(b);
    if (!ok) { free(*bend), free(*board), *bend = NULL, *board = NULL; return 0; }
    *nbends = n[0];
    return n[1];
}

wr2_zone *wr2_load_zones(const wr2_scenery *s, int *n)
{
    static const uint8_t more[17] = {0, 0, 0, 0, 4, 18, 0, 0, 4, 0, 0, 18, 0, 4, 0, 0, 0};       /* bytes behind the 70 that all have */
    char path[400]; int size, o, k; uint8_t *b; wr2_zone *z = NULL;
    *n = 0, snprintf(path, sizeof path, "%s/../../RaceDat/%s.trl", s->folder, s->name);
    if (!(b = load(path, &size))) return NULL;
    if ((z = calloc((size_t)size / 70 + 1, sizeof *z))) for (o = 0; o + 70 <= size; o += 70 + more[k]) {
        wr2_zone *q = &z[*n]; int i, ok = 1;
        if ((k = b[o] | b[o + 1] << 8) > 16 || size - o < 70 + more[k]) break;
        memset(q, 0, sizeof *q), q->kind = k, memcpy(q->at, b + o + 4, 24), memcpy(q->m, b + o + 34, 36), memcpy(q->value, b + o + 70, more[k] < 12 ? more[k] : 12);
        for (i = 0; i < 3; i++) q->size[i] *= 10, ok &= fabsf(q->at[i]) < 1e6f && fabsf(q->size[i]) < 1e6f;     /* the places are in dm, the sizes in m */
        for (i = 0; i < 9; i++) ok &= fabsf(q->m[i]) < 2;
        for (i = 0; i < 3; i++) ok &= fabsf(q->value[i]) < 1e6f;
        *n += ok;
    }
    free(b);
    if (!*n) free(z), z = NULL;
    return z;
}
int wr2_in_zone(const wr2_zone *z, const float pos[3])
{
    int i, k;
    for (i = 0; i < 3; i++) { float x = 0; for (k = 0; k < 3; k++) x += (pos[k] - z->at[k]) * z->m[3 * k + i]; if (!(x >= 0 && x < z->size[i])) return 0; }
    return 1;
}

/* Every triangle is tried: about a millisecond. Good for placing things, not for driving. */
int wr2_ground(const wr2_scenery *s, const float *place, float *y, float normal[3])
{
    int i, k, t, found = 0; float best = 1e9f;
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i]; int mode = s->mat[p->mat].mode & 0xf0;
        if (mode == 208 || mode == 224 || mode == 240) continue;       /* fences, water */
        for (t = 0; t < p->npoly; t++) {
            const uint32_t *x = s->index + 3 * (p->poly + t); const float *a = s->vert[x[0]].pos, *b = s->vert[x[1]].pos, *c = s->vert[x[2]].pos; float d, u, v, h, e[3], f[3], l;
            d = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2]);
            if (fabsf(d) < 1e-6f) continue;
            u = ((place[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (place[2] - a[2])) / d, v = ((b[0] - a[0]) * (place[2] - a[2]) - (place[0] - a[0]) * (b[2] - a[2])) / d;
            if (u < -1e-5f || v < -1e-5f || u + v > 1.00001f) continue;
            h = a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1]);
            if (fabsf(h - place[1]) >= best) continue;
            for (best = fabsf(h - place[1]), *y = h, found = 1, k = 0; k < 3; k++) e[k] = b[k] - a[k], f[k] = c[k] - a[k];
            normal[0] = e[1] * f[2] - e[2] * f[1], normal[1] = e[2] * f[0] - e[0] * f[2], normal[2] = e[0] * f[1] - e[1] * f[0], l = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
            if (normal[1] < 0) l = -l;
            for (k = 0; k < 3; k++) normal[k] /= l;
        }
    }
    return found;
}
