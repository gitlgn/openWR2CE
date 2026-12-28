/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see log.h. A crash's places are counted from the start of the program: build/openwr2ce.map of the same version tells the functions
 * (its column Rva+Base less 140000000). */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "log.h"
#include "version.h"

#define MARK "OPENWR2CE_LOG_ON"                          /* set for the programs this one starts */

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#pragma comment(lib, "user32.lib")
static int g_box;
static LONG WINAPI crashed(EXCEPTION_POINTERS *e)
{
    static volatile LONG once; CONTEXT c = *e->ContextRecord; DWORD64 base = (DWORD64)GetModuleHandleW(NULL); int i;
    if (InterlockedExchange(&once, 1)) return EXCEPTION_EXECUTE_HANDLER;
    fprintf(stderr, "CRASH %08lx, version " VERSION ", at", e->ExceptionRecord->ExceptionCode);
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_STACK_OVERFLOW) for (i = 0; i < 24 && c.Rip; i++) {
        DWORD64 from = 0, frame = 0; void *data = NULL; RUNTIME_FUNCTION *f = RtlLookupFunctionEntry(c.Rip, &from, NULL);
        if (from == base) fprintf(stderr, " %llx", c.Rip - base); else fprintf(stderr, " ?");
        if (f) RtlVirtualUnwind(UNW_FLAG_NHANDLER, from, c.Rip, f, &c, &data, &frame, NULL);
        else if (!i) c.Rip = *(DWORD64 *)c.Rsp, c.Rsp += 8;      /* a function without a frame, or a jump into nothing */
        else break;
    }
    fprintf(stderr, "\n"), fflush(stderr);
    if (g_box) MessageBoxW(NULL, L"openWR2CE has crashed. Where it happened is written in openwr2ce.log beside the program: please send that file with your report.", L"openWR2CE", MB_ICONERROR | MB_SETFOREGROUND);
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

int log_open(const char *path, int box)
{
    const int on = SDL_getenv(MARK) != NULL; char old[720]; FILE *f; SDL_Time t; SDL_DateTime d;
    snprintf(old, sizeof old, "%s.old", path);
    if (!on) SDL_RemovePath(old), SDL_RenamePath(path, old);
    if (!(f = fopen(path, "a"))) return 0;               /* first a try: a failed freopen would leave none at all */
    fclose(f);
    if (!freopen(path, "a", stderr) || !freopen(path, "a", stdout)) return 0;
    setvbuf(stderr, NULL, _IONBF, 0), setvbuf(stdout, NULL, _IONBF, 0);      /* two files on one: nothing may wait in either */
    SDL_setenv_unsafe(MARK, "1", 1);
#ifdef _WIN32
    g_box = box, SetUnhandledExceptionFilter(crashed);
#else
    (void)box;
#endif
    if (SDL_GetCurrentTime(&t) && SDL_TimeToDateTime(t, &d, true)) printf("%s%04d-%02d-%02d %02d:%02d:%02d ", on ? "\n" : "", d.year, d.month, d.day, d.hour, d.minute, d.second);
    if (on) printf("next part\n");
    else printf("openWR2CE " VERSION " on %s, %d cores, %d MB, SDL %d.%d.%d\n", SDL_GetPlatform(), SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM(), SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()), SDL_VERSIONNUM_MICRO(SDL_GetVersion()));
    return 1;
}
void log_settings(const char *ini)
{
    char *t = SDL_LoadFile(ini, NULL), *l, *rest = t;
    if (!t || SDL_getenv("OPENWR2CE_LOG_SET")) { SDL_free(t); return; }
    for (printf("settings:"); (l = SDL_strtok_r(rest, "\r\n", &rest)); rest = rest ? rest : "")
        if (strchr(l, '=') && strncmp(l, "folder=", 7) && strncmp(l, "nice", 4)) printf(" %s;", l); else if (!strncmp(l, "nice", 4)) printf(" %.5s %s;", l, strchr(l, '=') && strchr(l, '=')[1] ? "yes" : "no");
    printf("\n"), SDL_free(t), SDL_setenv_unsafe("OPENWR2CE_LOG_SET", "1", 1);
}
