/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see find.h. Steam: steamapps/libraryfolders.vdf names the libraries, their games lie in steamapps/common. GOG.com: a key for each game. */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "find.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#pragma comment(lib, "advapi32.lib")
#endif

typedef struct { int (*is)(const char *); char *out; int size, ok; } search;
static int try_(search *s, const char *folder)
{
    if (!s->ok && (int)strlen(folder) < s->size && s->is(folder)) snprintf(s->out, (size_t)s->size, "%s", folder), s->ok = 1;
    return s->ok;
}
static SDL_EnumerationResult SDLCALL one(void *of, const char *dir, const char *name)
{
    char p[700];
    if (name[0] != '.' && snprintf(p, sizeof p, "%s%s", dir, name) < (int)sizeof p && try_(of, p)) return SDL_ENUM_SUCCESS;
    return SDL_ENUM_CONTINUE;
}
static int library(search *s, const char *steam, char *first, int size)      /* first: only where the first library's games lie */
{
    char p[700], lib[400]; char *v; const char *a; int i;
    snprintf(p, sizeof p, "%s/steamapps/libraryfolders.vdf", steam);
    if (!(v = SDL_LoadFile(p, NULL))) return 0;
    for (a = v; (a = strstr(a, "\"path\"")) && (a = strchr(a + 6, '"'));) {
        SDL_PathInfo info;
        for (a++, i = 0; *a && *a != '"' && i < (int)sizeof lib - 1; a++) if (a[0] != '\\' || a[1] != '\\') lib[i++] = *a;
        lib[i] = 0, snprintf(p, sizeof p, "%s/steamapps/common", lib);
        if (!SDL_GetPathInfo(p, &info) || info.type != SDL_PATHTYPE_DIRECTORY) continue;      /* a drive that is not there */
        if (first) { snprintf(first, (size_t)size, "%s", p), SDL_free(v); return 1; }
        SDL_EnumerateDirectory(p, one, s);
        if (s->ok) break;
    }
    SDL_free(v);
    return s && s->ok;
}
static int steam(search *s, char *first, int size)
{
#ifdef _WIN32
    wchar_t w[300]; char at[600]; DWORD n = sizeof w;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, NULL, w, &n) != ERROR_SUCCESS || !WideCharToMultiByte(CP_UTF8, 0, w, -1, at, sizeof at, NULL, NULL)) return 0;
    return library(s, at, first, size);
#else
    const char *home = SDL_getenv("HOME"); char at[600];
    if (!home) return 0;
    snprintf(at, sizeof at, "%s/.local/share/Steam", home);
    if (library(s, at, first, size)) return 1;
    snprintf(at, sizeof at, "%s/.steam/steam", home);
    return library(s, at, first, size);
#endif
}
#ifdef _WIN32
static int gog(search *s)
{
    HKEY k; wchar_t name[80], w[400]; char at[800]; DWORD i, n;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\GOG.com\\Games", 0, KEY_READ | KEY_WOW64_32KEY, &k) != ERROR_SUCCESS) return 0;
    for (i = 0; !s->ok; i++) {
        n = SDL_arraysize(name); if (RegEnumKeyExW(k, i, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        n = sizeof w; if (RegGetValueW(k, name, L"path", RRF_RT_REG_SZ, NULL, w, &n) == ERROR_SUCCESS && w[0] && WideCharToMultiByte(CP_UTF8, 0, w, -1, at, sizeof at, NULL, NULL)) try_(s, at);
    }
    RegCloseKey(k);
    return s->ok;
}
#endif
int find_game(int (*is)(const char *folder), char *out, int size)
{
    search s = {is, out, size, 0};
#ifdef _WIN32
    if (gog(&s)) return 1;
#endif
    return steam(&s, NULL, 0);
}
int find_steam(char *out, int size) { return steam(NULL, out, size); }
