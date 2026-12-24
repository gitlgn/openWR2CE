/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see music.h. A thread reads one piece after the other; .wav by SDL, all else by Windows itself (Media Foundation), elsewhere by an installed ffmpeg. */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "music.h"
#include "sound.h"
#ifdef _WIN32
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#endif
#define PIECES 256
#define AHEAD (SOUND_RATE * 8)                           /* bytes ready: a second */
typedef struct { char path[420]; int from; } piece;
static piece g_piece[PIECES]; static int g_n, g_there, g_which = MUSIC_WR2;
static int g_list[PIECES], g_nlist;                      /* the order they are played in */
static SDL_AudioStream *g_ready; static SDL_Thread *g_thread; static SDL_AtomicInt g_end, g_dry /* nothing can be played */; static float g_gain;

/* ---- which there are */
static int playable(const char *s)
{
    static const char *const kind[] = {".wav", ".mp3", ".wma", ".ogg", ".flac", ".m4a"}; const char *dot = strrchr(s, '.'); int i;
    for (i = 0; dot && i < (int)SDL_arraysize(kind); i++) if (!SDL_strcasecmp(dot, kind[i])) return 1;
    return 0;
}
static int SDLCALL by_name(const void *a, const void *b) { return SDL_strcasecmp(((const piece *)a)->path, ((const piece *)b)->path); }
static int g_deep;
static SDL_EnumerationResult SDLCALL one(void *from, const char *dir, const char *name)
{
    char path[420]; SDL_PathInfo i; const int n = snprintf(path, sizeof path, "%s%s", dir, name);
    if (g_n >= PIECES) return SDL_ENUM_SUCCESS;
    if (n < 0 || n >= (int)sizeof path || name[0] == '.' || !SDL_GetPathInfo(path, &i)) return SDL_ENUM_CONTINUE;
    if (i.type == SDL_PATHTYPE_DIRECTORY) { if (g_deep > 0) g_deep--, SDL_EnumerateDirectory(path, one, from), g_deep++; }
    else if (playable(name)) strcpy(g_piece[g_n].path, path), g_piece[g_n++].from = *(int *)from;
    return SDL_ENUM_CONTINUE;
}
static int folder(const char *dir, int from, int deep)   /* deep: its folders as well */
{
    const int was = g_n;
    g_deep = deep, SDL_EnumerateDirectory(dir, one, &from);
    if (g_n > was) SDL_qsort(g_piece + was, (size_t)(g_n - was), sizeof *g_piece, by_name), g_there |= from;
    return g_n > was;
}
static const char *quoted(const char *s, const char *key, char *out, int size)     /* "key" "value" in a file of Steam; behind it, NULL = no more */
{
    char want[40]; const char *a, *b; int n = 0;
    snprintf(want, sizeof want, "\"%s\"", key);
    if (!(s = strstr(s, want)) || !(a = strchr(s + strlen(want), '"')) || !(b = strchr(a + 1, '"'))) return NULL;
    for (a++; a < b && n + 1 < size; a++) if (a[0] != '\\' || a[1] != '\\') out[n++] = *a;
    return out[n] = 0, b + 1;
}
static int steam_at(const char *steam, int app, int from)
{
    static const char *const in[] = {"/WAV", "/wav", "/FLAC", "/flac", "/MP3", "/mp3", ""}; char path[700], lib[260], dir[120]; char *v, *m; const char *at; int i, ok = 0;
    snprintf(path, sizeof path, "%s/steamapps/libraryfolders.vdf", steam);
    if (!(v = SDL_LoadFile(path, NULL))) return 0;
    for (at = v; !ok && (at = quoted(at, "path", lib, sizeof lib));) {
        snprintf(path, sizeof path, "%s/steamapps/appmanifest_%d.acf", lib, app);
        if (!(m = SDL_LoadFile(path, NULL))) continue;
        if (quoted(m, "installdir", dir, sizeof dir) && dir[0] && !strstr(dir, "..")) for (i = 0; i < (int)SDL_arraysize(in) && !ok; i++) snprintf(path, sizeof path, "%s/steamapps/music/%s%s", lib, dir, in[i]), ok = folder(path, from, 0);
        SDL_free(m);
    }
    SDL_free(v);
    return ok;
}
static int steam(int app, int from)
{
#ifdef _WIN32
    char at[260]; DWORD n = sizeof at;
    return RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, NULL, at, &n) == ERROR_SUCCESS && steam_at(at, app, from);
#else
    char at[400]; const char *home = SDL_getenv("HOME");
    if (!home) return 0;
    snprintf(at, sizeof at, "%s/.local/share/Steam", home);
    if (steam_at(at, app, from)) return 1;
    snprintf(at, sizeof at, "%s/.steam/steam", home);
    return steam_at(at, app, from);
#endif
}
int music_find(const char *game, const char *nice2)
{
    char path[420];
    if (g_thread) return g_there;
    g_n = g_there = 0, snprintf(path, sizeof path, "%s/Music", game), folder(path, MUSIC_WR2, 0);
    if (nice2 && nice2[0]) snprintf(path, sizeof path, "%s/Music", nice2), folder(path, MUSIC_NICE2, 0);
    if (!(g_there & MUSIC_NICE2)) steam(1286440, MUSIC_NICE2);
    steam(1285980, MUSIC_NICE1);
    snprintf(path, sizeof path, "%s/MyMusic", game), folder(path, MUSIC_OWN, 1);
    return g_there;
}
int music_found(void) { return g_there; }

/* ---- reading a piece */
static int stopped(void) { return SDL_GetAtomicInt(&g_end); }
static int give(const void *b, int bytes)                /* waits until there is room; 0 = no more is wanted */
{
    const int most = 1 << 16; int n;
    for (; bytes > 0; bytes -= n, b = (const char *)b + n) {
        while (!stopped() && SDL_GetAudioStreamAvailable(g_ready) > AHEAD) SDL_Delay(10);
        if (stopped()) return 0;
        n = SDL_min(bytes, most);
        if (!SDL_PutAudioStreamData(g_ready, b, n)) return 0;
    }
    return 1;
}
static int read_wav(const char *path)
{
    SDL_AudioSpec in; Uint8 *b; Uint32 n; int ok;
    if (!SDL_LoadWAV(path, &in, &b, &n)) return 0;
    if ((ok = in.freq > 0 && in.channels > 0 && n > 0 && n < 0x7fffffff && SDL_SetAudioStreamFormat(g_ready, &in, NULL))) give(b, (int)n);
    SDL_free(b);
    return ok;
}
#ifdef _WIN32
static int read_other(const char *path)                  /* the DLLs are missing on some editions of Windows, so they are looked for only now */
{
    static HRESULT (WINAPI *start)(ULONG, DWORD), (WINAPI *type)(IMFMediaType **), (WINAPI *open)(LPCWSTR, IMFAttributes *, IMFSourceReader **); static int looked;
    const DWORD first = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM; WCHAR w[420]; IMFSourceReader *r = NULL; IMFMediaType *t = NULL; UINT32 rate = 0, ch = 0; int got = 0;
    if (!looked) {
        HMODULE a = LoadLibraryA("mfplat.dll"), b = LoadLibraryA("mfreadwrite.dll"); looked = 1;
        if (a && b) *(FARPROC *)&start = GetProcAddress(a, "MFStartup"), *(FARPROC *)&type = GetProcAddress(a, "MFCreateMediaType"), *(FARPROC *)&open = GetProcAddress(b, "MFCreateSourceReaderFromURL");
        if (start && (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED)) || FAILED(start(MF_VERSION, MFSTARTUP_LITE)))) start = NULL;
    }
    if (!start || !type || !open || !MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 420) || FAILED(open(w, NULL, &r))) return 0;
    IMFSourceReader_SetStreamSelection(r, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE), IMFSourceReader_SetStreamSelection(r, first, TRUE);
    if (SUCCEEDED(type(&t))) {                           /* 16 bits wanted; then asked what was agreed on */
        IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio), IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, &MFAudioFormat_PCM), IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        if (FAILED(IMFSourceReader_SetCurrentMediaType(r, first, NULL, t))) IMFMediaType_Release(t), t = NULL;
        else if (IMFMediaType_Release(t), t = NULL, SUCCEEDED(IMFSourceReader_GetCurrentMediaType(r, first, &t))) IMFMediaType_GetUINT32(t, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate), IMFMediaType_GetUINT32(t, &MF_MT_AUDIO_NUM_CHANNELS, &ch), IMFMediaType_Release(t);
    }
    if (rate && ch >= 1 && ch <= 8) {
        const SDL_AudioSpec in = {SDL_AUDIO_S16LE, (int)ch, (int)rate}; int go = SDL_SetAudioStreamFormat(g_ready, &in, NULL);
        while (go && !stopped()) {
            DWORD flags = 0, n = 0; IMFSample *s = NULL; IMFMediaBuffer *b = NULL; BYTE *p;
            if (FAILED(IMFSourceReader_ReadSample(r, first, 0, NULL, &flags, NULL, &s)) || flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)) go = 0;
            if (s && go && SUCCEEDED(IMFSample_ConvertToContiguousBuffer(s, &b))) {
                if (SUCCEEDED(IMFMediaBuffer_Lock(b, &p, NULL, &n))) got += n > 0, go = give(p, (int)(n - n % (2 * ch))), IMFMediaBuffer_Unlock(b);
                IMFMediaBuffer_Release(b);
            }
            if (s) IMFSample_Release(s);
        }
    }
    IMFSourceReader_Release(r);
    return got > 0;
}
#else
static int read_other(const char *path)
{
    const char *cmd[] = {"ffmpeg", "-nostdin", "-v", "quiet", "-i", path, "-vn", "-f", "f32le", "-ac", "2", "-ar", "48000", "-", NULL};
    const SDL_AudioSpec in = {SDL_AUDIO_F32LE, 2, 48000}; static char b[1 << 15]; int got = 0, keep = 0; SDL_Process *p; SDL_IOStream *o; const SDL_PropertiesID q = SDL_CreateProperties();
    SDL_SetPointerProperty(q, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, cmd), SDL_SetNumberProperty(q, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP), SDL_SetNumberProperty(q, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
    p = SDL_CreateProcessWithProperties(q), SDL_DestroyProperties(q);
    if (!p) return 0;
    if ((o = SDL_GetProcessOutput(p)) && SDL_SetAudioStreamFormat(g_ready, &in, NULL)) while (!stopped()) {
        const int n = (int)SDL_ReadIO(o, b + keep, sizeof b - (size_t)keep), all = keep + n;
        if (n <= 0) { if (SDL_GetIOStatus(o) == SDL_IO_STATUS_NOT_READY) { SDL_Delay(5); continue; } break; }
        got = 1, keep = all % 8;
        if (!give(b, all - keep)) break;
        memmove(b, b + all - keep, (size_t)keep);
    }
    SDL_KillProcess(p, true), SDL_WaitProcess(p, true, NULL), SDL_DestroyProcess(p);
    return got;
}
#endif

/* ---- one after the other: at random; what was played comes again after half of the others at the earliest, as in the original */
static void shuffle(void)
{
    int i, k;
    for (g_nlist = i = 0; i < g_n; i++) if (g_piece[i].from & g_which) g_list[g_nlist++] = i;
    for (i = g_nlist - 1; i > 0; i--) { const int o = g_list[i]; k = SDL_rand(i + 1), g_list[i] = g_list[k], g_list[k] = o; }
}
static int SDLCALL player(void *unused)
{
    (void)unused;
    while (!stopped()) {
        const int now = g_nlist ? g_list[0] : 0, back = g_nlist / 2 + (g_nlist > 1 ? SDL_rand(g_nlist - g_nlist / 2) : 0); const char *path = g_piece[now].path, *dot = strrchr(path, '.'); int ok;
        if (!g_nlist) { SDL_SetAtomicInt(&g_dry, 1); break; }
        ok = (dot && !SDL_strcasecmp(dot, ".wav") && read_wav(path)) || (!stopped() && read_other(path));
        if (ok || stopped()) memmove(g_list, g_list + 1, sizeof *g_list * (size_t)back), g_list[back] = now;
        else memmove(g_list, g_list + 1, sizeof *g_list * (size_t)--g_nlist), fprintf(stderr, "music: %s cannot be played\n", path);
        if (!stopped()) SDL_FlushAudioStream(g_ready);   /* the rest of it */
    }
    return 0;
}
static void stop(void)
{
    if (g_thread) SDL_SetAtomicInt(&g_end, 1), SDL_WaitThread(g_thread, NULL), g_thread = NULL;
    if (g_ready) SDL_ClearAudioStream(g_ready);
    SDL_SetAtomicInt(&g_end, 0), SDL_SetAtomicInt(&g_dry, 0);
}
static void start(void)
{
    static const SDL_AudioSpec to = {SDL_AUDIO_F32, 2, SOUND_RATE};
    if (g_thread || g_gain <= 0 || !(g_there & g_which)) return;
    if (!g_ready && !(g_ready = SDL_CreateAudioStream(&to, &to))) return;
    shuffle(), g_thread = SDL_CreateThread(player, "music", NULL);
}
void music_choose(int which)
{
    if (!(which & g_there)) which = MUSIC_WR2;
    if (which == g_which && g_thread) return;
    stop(), g_which = which, start();
}
void music_volume(int percent) { const float v = SDL_clamp(percent, 0, 100) / 100.f; g_gain = v * v * .66f; if (g_gain > 0) start(); else stop(); }       /* .66: the original's */
void music_close(void) { g_gain = 0, stop(); }
void music_mix(float *out, int frames, int wait)
{
    float b[512]; int n, i;
    if (!g_ready || !g_thread) return;
    while (wait && !SDL_GetAtomicInt(&g_dry) && SDL_GetAudioStreamAvailable(g_ready) < frames * 8) SDL_Delay(1);
    for (; frames > 0; frames -= n / 8, out += n / 4) {
        n = SDL_GetAudioStreamData(g_ready, b, SDL_min(frames * 8, (int)sizeof b));
        if (n < 8) return;
        for (i = 0; i < n / 4; i++) out[i] += b[i] * g_gain;
    }
}
