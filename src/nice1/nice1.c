/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see nice1.h */
#define _CRT_SECURE_NO_WARNINGS
#include "nice1.h"
#include "n1track.h"
#include "n1car.h"
#include "../alps4.h"
#include "../n2track.h"
#include "../nice2.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#pragma comment(lib, "advapi32")
#endif

static char g_nice2[300];

static void turn(char *p, char from, char to) { for (; *p; p++) if (*p == from) *p = to; }
uint8_t *n2d_load_file(const char *path, size_t *size)
{
    char p[600]; int n = 0; uint8_t *b, *o;
    snprintf(p, sizeof p, "%s", path), turn(p, '\\', '/'), *size = 0;
    if (!(b = wr2_load_file(p, &n))) return NULL;
    if ((o = realloc(b, (size_t)n + 1))) o[n] = 0, *size = (size_t)n; else free(b);
    return o;
}
int n2d_there(const char *path) { size_t n; uint8_t *b = n2d_load_file(path, &n); free(b); return b != NULL; }
uint8_t *n2d_load(const char *path, size_t *size)
{
    char p[300]; size_t n;
    snprintf(p, sizeof p, "%s", path), turn(p, '\\', '/');
    return g_nice2[0] ? n2track_read_game(g_nice2, p, size ? size : &n) : NULL;
}
int n2d_tga(const uint8_t *b, size_t n, n2d_image *out)  /* true colour only: more N.I.C.E. 1 does not have here */
{
    int w, h, bpp, x, y; size_t off;
    memset(out, 0, sizeof *out);
    if (n < 18) return 0;
    w = b[12] | b[13] << 8, h = b[14] | b[15] << 8, bpp = b[16], off = 18u + b[0];
    if (b[2] != 2 || b[1] || (bpp != 16 && bpp != 24 && bpp != 32) || !w || !h || w > 4096 || h > 4096 || off > n || (size_t)w * h * (bpp / 8) > n - off || !(out->rgba = malloc((size_t)w * h * 4))) return 0;
    for (out->w = w, out->h = h, y = 0; y < h; y++) for (x = 0; x < w; x++) {
        const uint8_t *s = b + off + ((size_t)(b[17] & 0x20 ? y : h - 1 - y) * w + x) * (bpp / 8); uint8_t *d = out->rgba + ((size_t)y * w + x) * 4;
        if (bpp == 16) { const unsigned c = s[0] | s[1] << 8; d[0] = (uint8_t)((c >> 10 & 31) << 3), d[1] = (uint8_t)((c >> 5 & 31) << 3), d[2] = (uint8_t)((c & 31) << 3); } else d[0] = s[2], d[1] = s[1], d[2] = s[0];
        d[3] = bpp == 32 ? s[3] : d[0] | d[1] | d[2] ? 255 : 0;
    }
    return 1;
}
/* not SDL_GlobDirectory, see folders.h. One folder after the other, as how their names are written is not known */
typedef struct { const char *want; char found[80]; char (*name)[12]; int n, most; } search;
static SDL_EnumerationResult SDLCALL one(void *into, const char *dir, const char *name)
{
    search *s = into; const size_t l = strcspn(name, "."); (void)dir;
    if (s->want) { if (SDL_strcasecmp(name, s->want)) return SDL_ENUM_CONTINUE; snprintf(s->found, sizeof s->found, "%s", name); return SDL_ENUM_SUCCESS; }
    if (s->n < s->most && l && l < 12 && !SDL_strcasecmp(name + l, ".tga")) snprintf(s->name[s->n++], 12, "%.*s", (int)l, name);
    return SDL_ENUM_CONTINUE;
}
int n2d_pictures(const char *dir, const char *sub, char (*name)[12], int most)
{
    char at[600], part[100], *p, *next; search s = {0};
    snprintf(at, sizeof at, "%s", dir), turn(at, '\\', '/'), snprintf(part, sizeof part, "%s", sub), turn(part, '\\', '/');
    for (p = part; p; p = next) {
        size_t l = strlen(at);
        if ((next = strchr(p, '/'))) *next++ = 0;
        s.want = p, s.found[0] = 0;
        if (!SDL_EnumerateDirectory(at, one, &s) && !s.found[0]) return 0;
        if (!s.found[0]) return 0;
        snprintf(at + l, sizeof at - l, "/%s", s.found);
    }
    s.want = NULL, s.name = name, s.most = most, SDL_EnumerateDirectory(at, one, &s);
    return s.n;
}
int n2d_gog(char *dir, int size)
{
#ifdef _WIN32
    DWORD n = (DWORD)size;
    return RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\GOG.com\\Games\\1575106987", "path", RRF_RT_REG_SZ, NULL, dir, &n) == ERROR_SUCCESS;
#else
    (void)dir, (void)size;
    return 0;
#endif
}

/* ---- behind the readers of N.I.C.E. 2 */
static uint8_t *track(const char *game, const char *path, size_t *size)
{
    char p[300], dir[24], level[24], title[64], last[24] = ""; uint8_t *b, *more; int i;
    snprintf(p, sizeof p, "%s", path), turn(p, '/', '\\');
    if (n1_is_track(p)) return n1_file(p, size);
    b = game[0] ? alps4_read(game, path, size) : NULL;
    if (strcmp(path, "Strecken.txt") || !n1_dir()[0]) return b;
    if (!b && !(*size = 0, b = calloc(1, 1))) return NULL;         /* the list of tracks: with those of N.I.C.E. 1 at its end */
    if (!(more = realloc(b, *size + 128 * N1_LEVELS + 1))) return b;
    for (b = more, i = 0; n1_level(i, dir, level, title); i++) {
        char l[140]; const int n = snprintf(l, sizeof l, "%s%s%s\r\n%s,%s", strcmp(dir, last) ? "\r\n#" : "", strcmp(dir, last) ? dir : "", "", level, title);
        memcpy(b + *size, l, (size_t)n), *size += (size_t)n, strcpy(last, dir);
    }
    b[*size] = 0;
    return b;
}
static uint8_t *car_file(const char *dir, const char *name, size_t *size)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s", dir, name), turn(p, '/', '\\');
    return n1_is_car(p) ? n1_car_file(p, size) : NULL;
}
void nice1_use(const char *nice1, const char *nice2)
{
    snprintf(g_nice2, sizeof g_nice2, "%s", nice2);
    if (strcmp(nice1, n1_dir()) || !nice1[0]) n1_set_dir(nice1);
    n1_set_plateau(2), n2track_read = track, nice2_read = car_file, n2track_zones = n1_zones, n2track_turbo = n1_turbo_road, n2track_way = n1_line;
}
const char *nice1_folder(void) { return n1_dir(); }
int nice1_is_game(const char *folder) { return n1_is_folder(folder); }
int nice1_cars(void) { return g_nice2[0] ? n1_cars() : 0; }
const char *nice1_car(int i) { return n1_car(i); }
