/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the folders right inside a folder, by name. SDL_GlobDirectory will not do: it walks through everything below as well, and
 * gives nothing at all if a single folder down there cannot be read. */
#ifndef FOLDERS_H
#define FOLDERS_H
#include <SDL3/SDL.h>
#define FOLDER_NAME 32
typedef struct { char (*name)[FOLDER_NAME]; int n; } folders;
static SDL_EnumerationResult SDLCALL folders_one(void *into, const char *dir, const char *name)
{
    folders *f = into; void *more; (void)dir;
    if (strlen(name) >= FOLDER_NAME || strpbrk(name, "/\\.")) return SDL_ENUM_CONTINUE;           /* files have a dot, cars have none */
    if (f->n % 64 == 0) { if (!(more = SDL_realloc(f->name, (size_t)(f->n + 64) * FOLDER_NAME))) return SDL_ENUM_FAILURE; f->name = more; }
    SDL_strlcpy(f->name[f->n++], name, FOLDER_NAME);
    return SDL_ENUM_CONTINUE;
}
static int SDLCALL folders_by_name(const void *a, const void *b) { return SDL_strcasecmp(a, b); }
static folders folders_in(const char *dir)               /* free name with SDL_free; what was found before an error counts */
{
    folders f = {0};
    if (!SDL_EnumerateDirectory(dir, folders_one, &f)) fprintf(stderr, "%s cannot be read (completely): %s\n", dir, SDL_GetError());
    if (f.n) SDL_qsort(f.name, (size_t)f.n, FOLDER_NAME, folders_by_name);
    return f;
}
static inline folders folders_of(const char *game, const char *what)    /* "Autos" or "3DFelgen", with those of the "Synetic Pack" (DLC1, as wr2.c reads them) */
{
    char dir[700]; folders f; int i, n;
    snprintf(dir, sizeof dir, "%s/%s", game, what), f = folders_in(dir);
    snprintf(dir, sizeof dir, "%s/DLC1/%s", game, what);
    if (!SDL_GetPathInfo(dir, NULL)) return f;
    if (!SDL_EnumerateDirectory(dir, folders_one, &f)) fprintf(stderr, "%s cannot be read (completely): %s\n", dir, SDL_GetError());
    if (f.n) SDL_qsort(f.name, (size_t)f.n, FOLDER_NAME, folders_by_name);
    for (i = n = 0; i < f.n; i++) if (!n || SDL_strcasecmp(f.name[i], f.name[n - 1])) { if (i != n) memcpy(f.name[n], f.name[i], FOLDER_NAME); n++; }
    f.n = n;
    return f;
}
#endif
