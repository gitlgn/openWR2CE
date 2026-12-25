/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see music.h. A thread reads one piece after the other; .wav by SDL, all else by Windows itself (Media Foundation), elsewhere by an installed ffmpeg.
 * The reader is up to a second ahead of what is heard: where each piece begins in the stream is marked. g_lock guards what the reader, the mixer and the game share. */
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
#define OFFS 512                                         /* names of pieces switched off, those that are not there now too */
#define MARKS 32
#define BACK 32                                          /* pieces one can go back */
#define DUCK .4f                                         /* seconds from full to silent and back: our own, the original has no films over its music */
typedef struct { char path[420], title[128]; int from, name /* where the file name begins in the path */, bad /* cannot be played */; } piece;
typedef struct { Sint64 start, length /* frames, 0 = not known */; int piece; } mark;
typedef struct { int from; char name[256]; } off;
static piece g_piece[PIECES]; static int g_n, g_there, g_which = MUSIC_WR2;
static int g_list[PIECES], g_nlist;                      /* those of the lot, in the order they are played in */
static off g_off[OFFS]; static int g_noff;
static mark g_mark[MARKS]; static int g_nmark; static Sint64 g_taken;            /* frames the mixer has taken */
static int g_hist[BACK], g_nhist, g_last = -1, g_want = -1 /* to be read next, -1 = by lot */, g_on /* there is something to mix */, g_gen /* of the thread */, g_paused, g_steam = 1 /* tests: 0 */;
static SDL_AudioStream *g_ready; static SDL_Thread *g_thread; static SDL_AtomicInt g_end, g_dry /* nothing can be played */; static float g_gain, g_duck = 1, g_duck_to = 1;
static SDL_Mutex *g_lock; static SDL_InitState g_made;

static void lock(void)
{
    if (SDL_ShouldInit(&g_made)) g_lock = SDL_CreateMutex(), SDL_SetInitialized(&g_made, true);
    SDL_LockMutex(g_lock);
}
static void unlock(void) { SDL_UnlockMutex(g_lock); }
static int there(int i) { return i >= 0 && i < g_n; }

/* ---- which there are */
static int playable(const char *s)
{
    static const char *const kind[] = {".wav", ".mp3", ".wma", ".ogg", ".flac", ".m4a"}; const char *dot = strrchr(s, '.'); int i;
    if (strpbrk(s, "\r\n")) return 0;                    /* would break the lines that are saved */
    for (i = 0; dot && i < (int)SDL_arraysize(kind); i++) if (!SDL_strcasecmp(dot, kind[i])) return 1;
    return 0;
}
/* the file name without ending, "_" as blanks, and without a number in front that only counts: "01 - x", "3. x", "07_x", but not "99 x" */
static void tidy(char *to, int size, const char *name)
{
    const char *dot = strrchr(name, '.'), *s = name, *end = dot && dot > name ? dot : name + strlen(name); int n = 0, k;
    for (k = 0; k < 2; k++) {                             /* twice: disc and track */
        const char *p = s, *q; int digits, cut;
        while (p < end && *p >= '0' && *p <= '9') p++;
        digits = (int)(p - s);
        if (!digits || digits > 3 || p >= end) break;
        for (q = p; q < end && *q == ' '; q++) { }
        cut = (*s == '0' && strchr(" ._-)", *p)) || (*p == '-' && p + 1 < end && p[1] == '0') || (q < end && (*q == '_' || *q == ')' || ((*q == '.' || *q == '-') && q + 1 < end && (q[1] == ' ' || q[1] == '_'))));
        if (!cut) break;
        for (q = p; q < end && strchr(" ._-)", *q); q++) { }
        if (q >= end) break;                              /* nothing would be left */
        s = q;
    }
    for (; s < end && n + 1 < size; s++) { const char c = *s == '_' ? ' ' : *s; if (c != ' ' || (n && to[n - 1] != ' ')) to[n++] = c; }
    if (s < end && ((unsigned char)*s & 0xc0) == 0x80) { while (n && ((unsigned char)to[n - 1] & 0xc0) == 0x80) n--; if (n) n--; }      /* no half letter at the end */
    while (n && to[n - 1] == ' ') n--;
    to[n] = 0;
}
static int SDLCALL by_name(const void *a, const void *b)
{
    const piece *x = a, *y = b; int c = x->from - y->from;
    if (!c) c = SDL_strcasecmp(x->title, y->title);
    return c ? c : strcmp(x->path, y->path);
}
static int g_deep;
static SDL_EnumerationResult SDLCALL one(void *from, const char *dir, const char *name)
{
    char path[420]; SDL_PathInfo i; const int n = snprintf(path, sizeof path, "%s%s", dir, name);
    if (g_n >= PIECES) return SDL_ENUM_SUCCESS;
    if (n < 0 || n >= (int)sizeof path || name[0] == '.' || !SDL_GetPathInfo(path, &i)) return SDL_ENUM_CONTINUE;
    if (i.type == SDL_PATHTYPE_DIRECTORY) { if (g_deep > 0) g_deep--, SDL_EnumerateDirectory(path, one, from), g_deep++; }
    else if (playable(name)) {
        piece *p = &g_piece[g_n++];
        strcpy(p->path, path), p->from = *(int *)from, p->name = n - (int)strlen(name), p->bad = 0, tidy(p->title, sizeof p->title, name);
    }
    return SDL_ENUM_CONTINUE;
}
static int folder(const char *dir, int from, int deep)   /* deep: its folders as well */
{
    const int was = g_n;
    g_deep = deep, SDL_EnumerateDirectory(dir, one, &from);
    if (g_n > was) g_there |= from;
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
    g_n = g_there = g_nlist = g_nhist = g_nmark = 0, g_last = g_want = -1, snprintf(path, sizeof path, "%s/Music", game), folder(path, MUSIC_WR2, 0);
    if (nice2 && nice2[0]) snprintf(path, sizeof path, "%s/Music", nice2), folder(path, MUSIC_NICE2, 0);
    if (g_steam && !(g_there & MUSIC_NICE2)) steam(1286440, MUSIC_NICE2);
    if (g_steam) steam(1285980, MUSIC_NICE1);
    snprintf(path, sizeof path, "%s/MyMusic", game), folder(path, MUSIC_OWN, 1);
    if (g_n) SDL_qsort(g_piece, (size_t)g_n, sizeof *g_piece, by_name);
    return g_there;
}
int music_found(void) { return g_there; }

/* ---- the list: which are on or off (by source and file name, never by number) */
static const char *const g_source[] = {"wr2", "nice2", "nice1", "own"};
static int source(int from) { return from == MUSIC_WR2 ? 0 : from == MUSIC_NICE2 ? 1 : from == MUSIC_NICE1 ? 2 : 3; }
static int off_at(int from, const char *name)
{
    int k;
    for (k = 0; k < g_noff; k++) if (g_off[k].from == from && !strcmp(g_off[k].name, name)) return k;
    return -1;
}
static int is_off(int i) { return off_at(g_piece[i].from, g_piece[i].path + g_piece[i].name) >= 0; }
static void put_off(int from, const char *name)
{
    if (!name[0] || strlen(name) >= sizeof g_off->name || g_noff >= OFFS || off_at(from, name) >= 0) return;
    g_off[g_noff].from = from, strcpy(g_off[g_noff++].name, name);
}

/* ---- the choice by lot (all of these with the lock held) */
static void relist(void)                                 /* the list made to hold what may be played: what stays keeps its place, what is new comes anywhere */
{
    char in[PIECES] = {0}, may[PIECES]; int i, k, n = 0, any = 0;
    for (i = 0; i < g_n; i++) may[i] = (g_piece[i].from & g_which) && !g_piece[i].bad, any |= may[i] && !is_off(i);
    for (i = 0; any && i < g_n; i++) if (may[i] && is_off(i)) may[i] = 0;
    for (k = 0; k < g_nlist; k++) if (may[g_list[k]]) in[g_list[k]] = 1, g_list[n++] = g_list[k];
    for (i = 0; i < g_n; i++) if (may[i] && !in[i]) k = SDL_rand(n + 1), memmove(g_list + k + 1, g_list + k, sizeof *g_list * (size_t)(n - k)), g_list[k] = i, n++;
    g_nlist = n;
}
/* at random; what was played comes again after half of the others at the earliest, as in the original; never the same twice in a row */
static int pick(void)
{
    const int n = g_nlist, k = n > 1 && g_list[0] == g_last, back = n / 2 + (n > 1 ? SDL_rand(n - n / 2) : 0); int p;
    if (!n) return -1;
    p = g_list[k];
    memmove(g_list + k, g_list + k + 1, sizeof *g_list * (size_t)(n - 1 - k)), memmove(g_list + back + 1, g_list + back, sizeof *g_list * (size_t)(n - 1 - back)), g_list[back] = p;
    return g_last = p;
}
static void remember(int p)                              /* what was heard, not what was only read ahead */
{
    if (g_nhist && g_hist[g_nhist - 1] == p) return;
    if (g_nhist == BACK) memmove(g_hist, g_hist + 1, sizeof *g_hist * --g_nhist);
    g_hist[g_nhist++] = p;
}
static void put_mark(int p, Sint64 start, Sint64 length)
{
    const int was = g_nmark ? g_mark[g_nmark - 1].piece : -1;
    while (g_nmark && g_mark[g_nmark - 1].start >= start) g_nmark--;             /* of one that gave nothing */
    if (g_nmark == MARKS) memmove(g_mark, g_mark + 1, sizeof *g_mark * --g_nmark);
    if (!g_nmark && was != p) remember(p);               /* heard at once; the same piece again: noted already */
    g_mark[g_nmark].piece = p, g_mark[g_nmark].start = start, g_mark[g_nmark++].length = length;
}
static const mark *heard(void)
{
    while (g_nmark > 1 && g_mark[1].start <= g_taken) memmove(g_mark, g_mark + 1, sizeof *g_mark * --g_nmark), remember(g_mark[0].piece);
    return g_nmark ? g_mark : NULL;
}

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
static void begin(int p, double seconds)                 /* what is given from now on is this piece */
{
    const int ahead = SDL_GetAudioStreamAvailable(g_ready) / 8;
    lock(), put_mark(p, g_taken + SDL_max(ahead, 0), seconds > 0 && seconds < 1e6 ? (Sint64)(seconds * SOUND_RATE) : 0), unlock();
}
static int read_wav(int p)
{
    SDL_AudioSpec in; Uint8 *b; Uint32 n; int ok;
    if (!SDL_LoadWAV(g_piece[p].path, &in, &b, &n)) return 0;
    if ((ok = in.freq > 0 && in.channels > 0 && n > 0 && n < 0x7fffffff && SDL_SetAudioStreamFormat(g_ready, &in, NULL))) begin(p, (double)(n / SDL_AUDIO_FRAMESIZE(in)) / in.freq), give(b, (int)n);
    SDL_free(b);
    return ok;
}
#ifdef _WIN32
static int read_other(int p)                             /* the DLLs are missing on some editions of Windows, so they are looked for only now */
{
    static HRESULT (WINAPI *start)(ULONG, DWORD), (WINAPI *type)(IMFMediaType **), (WINAPI *open)(LPCWSTR, IMFAttributes *, IMFSourceReader **); static int looked;
    const char *path = g_piece[p].path; const DWORD first = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM; WCHAR w[420]; IMFSourceReader *r = NULL; IMFMediaType *t = NULL; UINT32 rate = 0, ch = 0; int got = 0;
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
        if (go) {
            PROPVARIANT v; double seconds = 0;
            memset(&v, 0, sizeof v);
            if (SUCCEEDED(IMFSourceReader_GetPresentationAttribute(r, (DWORD)MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &v)) && v.vt == VT_UI8) seconds = (double)v.uhVal.QuadPart * 1e-7;
            begin(p, seconds);
        }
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
static int read_other(int p_)                            /* ffmpeg does not say how long a piece is */
{
    const char *cmd[] = {"ffmpeg", "-nostdin", "-v", "quiet", "-i", g_piece[p_].path, "-vn", "-f", "f32le", "-ac", "2", "-ar", "48000", "-", NULL};
    const SDL_AudioSpec in = {SDL_AUDIO_F32LE, 2, 48000}; static char b[1 << 15]; int got = 0, keep = 0; SDL_Process *p; SDL_IOStream *o; const SDL_PropertiesID q = SDL_CreateProperties();
    SDL_SetPointerProperty(q, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, cmd), SDL_SetNumberProperty(q, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP), SDL_SetNumberProperty(q, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
    p = SDL_CreateProcessWithProperties(q), SDL_DestroyProperties(q);
    if (!p) return 0;
    if ((o = SDL_GetProcessOutput(p)) && SDL_SetAudioStreamFormat(g_ready, &in, NULL)) while (!stopped()) {
        const int n = (int)SDL_ReadIO(o, b + keep, sizeof b - (size_t)keep), all = keep + n;
        if (n <= 0) { if (SDL_GetIOStatus(o) == SDL_IO_STATUS_NOT_READY) { SDL_Delay(5); continue; } break; }
        if (!got) begin(p_, 0);
        got = 1, keep = all % 8;
        if (!give(b, all - keep)) break;
        memmove(b, b + all - keep, (size_t)keep);
    }
    SDL_KillProcess(p, true), SDL_WaitProcess(p, true, NULL), SDL_DestroyProcess(p);
    return got;
}
#endif

/* ---- one after the other */
static int SDLCALL player(void *unused)
{
    (void)unused;
    while (!stopped()) {
        int p, ok, before; const char *dot;
        lock();
        before = g_last;
        if ((p = g_want) < 0) p = pick();
        g_want = -1;
        unlock();
        if (p < 0) { SDL_SetAtomicInt(&g_dry, 1); break; }
        dot = strrchr(g_piece[p].path, '.');
        ok = (dot && !SDL_strcasecmp(dot, ".wav") && read_wav(p)) || (!stopped() && read_other(p));
        if (!ok && !stopped()) {
            lock(), g_piece[p].bad = 1, g_last = before, relist(), g_nhist -= g_nhist && g_hist[g_nhist - 1] == p, unlock();
            fprintf(stderr, "music: %s cannot be played\n", g_piece[p].path);
        }
        if (!stopped()) SDL_FlushAudioStream(g_ready);   /* the rest of it */
    }
    return 0;
}
static void stop(void)
{
    const mark *m;
    lock();
    if (g_on && (m = heard())) g_last = m->piece;       /* what was read ahead is forgotten */
    g_on = 0, g_gen++;
    unlock();
    if (g_thread) SDL_SetAtomicInt(&g_end, 1), SDL_WaitThread(g_thread, NULL), g_thread = NULL;
    if (g_ready) SDL_ClearAudioStream(g_ready);
    SDL_SetAtomicInt(&g_end, 0), SDL_SetAtomicInt(&g_dry, 0);
    lock(), g_nmark = 0, g_taken = 0, unlock();
}
static void start(void)
{
    static const SDL_AudioSpec to = {SDL_AUDIO_F32, 2, SOUND_RATE};
    SDL_AudioStream *a = g_ready; int p;
    if (g_thread || g_gain <= 0 || (g_want < 0 && !(g_there & g_which))) return;
    if (!a && !(a = SDL_CreateAudioStream(&to, &to))) return;
    lock();
    g_ready = a, relist();
    if ((p = g_want) < 0) p = pick();
    if (p >= 0) g_want = p, put_mark(p, 0, 0), g_on = 1;  /* what is to be heard is known at once */
    unlock();
    if (p >= 0 && !(g_thread = SDL_CreateThread(player, "music", NULL))) stop();
}
void music_choose(int which)
{
    if (!(which & g_there)) which = MUSIC_WR2;
    if (which == g_which && g_thread) return;
    stop(), lock(), g_which = which, g_want = -1, g_nlist = 0, unlock(), start();      /* mixed anew */
}
void music_volume(int percent)
{
    const float v = SDL_clamp(percent, 0, 100) / 100.f, gain = v * v * .66f;     /* .66: the original's */
    lock(), g_gain = gain, unlock();
    if (gain > 0) start(); else stop();
}
void music_close(void) { stop(), lock(), g_gain = 0, g_paused = 0, g_want = -1, unlock(); }

/* ---- the player */
int music_count(void) { return g_n; }
const char *music_title(int i) { return there(i) ? g_piece[i].title : ""; }
int music_from(int i) { return there(i) ? g_piece[i].from : 0; }
int music_allowed(int i)
{
    int on;
    if (!there(i)) return 0;
    lock(), on = !is_off(i), unlock();
    return on;
}
void music_allow(int i, int on)
{
    int k;
    if (!there(i)) return;
    lock();
    if (!on) put_off(g_piece[i].from, g_piece[i].path + g_piece[i].name);
    else if ((k = off_at(g_piece[i].from, g_piece[i].path + g_piece[i].name)) >= 0) memmove(g_off + k, g_off + k + 1, sizeof *g_off * (size_t)(--g_noff - k));
    relist();
    unlock();
}
int music_write(char *to, int size)
{
    int k, n = 0;
    if (size <= 0) return 0;
    lock();
    for (to[0] = 0, k = 0; k < g_noff; k++) {
        const int m = snprintf(to + n, (size_t)(size - n), "%s %s\n", g_source[source(g_off[k].from)], g_off[k].name);
        if (m < 0 || m >= size - n) { to[0] = 0, n = 0; break; }
        n += m;
    }
    unlock();
    return n;
}
void music_read(const char *text)
{
    lock();
    for (g_noff = 0; text && *text;) {
        const size_t len = strcspn(text, "\r\n"); int k;
        for (k = 0; k < 4; k++) {
            const size_t m = strlen(g_source[k]); char name[256];
            if (len <= m + 1 || len - m - 1 >= sizeof name || strncmp(text, g_source[k], m) || text[m] != ' ') continue;
            memcpy(name, text + m + 1, len - m - 1), name[len - m - 1] = 0, put_off(1 << k, name);
        }
        text += len, text += strspn(text, "\r\n");
    }
    relist();
    unlock();
}
int music_now(void)
{
    const mark *m; int p = -1, dry = SDL_GetAtomicInt(&g_dry);
    if (dry && SDL_GetAudioStreamAvailable(g_ready) >= 8) dry = 0;
    lock();
    if (g_on && !dry && (m = heard())) p = m->piece;
    unlock();
    return p;
}
void music_time(float *at, float *length)
{
    const mark *m;
    *at = *length = 0;
    lock();
    if (g_on && (m = heard())) *at = (float)(g_taken > m->start ? g_taken - m->start : 0) / SOUND_RATE, *length = (float)m->length / SOUND_RATE;
    unlock();
}
static void now_play(int p)                              /* at once; stopped or silent: it is the next */
{
    stop(), lock(), g_want = g_last = p, g_paused = 0, remember(p), unlock(), start();
}
void music_play(int i)
{
    if (!there(i)) return;
    lock(), g_piece[i].bad = 0, unlock();                /* tried again when asked for */
    now_play(i);
}
void music_skip(int by)
{
    int p = -1, now;
    if (!by) return;
    now = music_now();
    lock();
    if (by > 0) {
        if (now >= 0) g_last = now;                      /* not the one that is heard */
        if (!g_nlist) relist();
        p = pick();
    } else if (g_nhist) {                                /* the last of the history is what is heard; silent: it is one back already */
        g_nhist = SDL_max(by < -BACK ? 1 : g_nhist + (now >= 0 ? by : by + 1), 1), p = g_hist[g_nhist - 1];
        g_on = 0, g_gen++;                               /* the mixer adds nothing to the history from here on */
    }
    unlock();
    if (p >= 0) now_play(p);
}
void music_pause(int on) { lock(), g_paused = on != 0, unlock(); }
void music_duck(float to) { lock(), g_duck_to = to > 0 ? to < 1 ? to : 1 : 0, unlock(); }

void music_mix(float *out, int frames, int wait)
{
    float b[512], gain, d0, d1; int n, i, done = 0, gen, on; SDL_AudioStream *a;
    if (frames <= 0) return;
    lock();
    a = g_ready, on = g_on && !g_paused, gen = g_gen, gain = g_gain, d0 = g_duck;
    d1 = (float)frames / (SOUND_RATE * DUCK), g_duck = d1 = g_duck_to > d0 ? SDL_min(d0 + d1, g_duck_to) : SDL_max(d0 - d1, g_duck_to);
    unlock();
    if (!a || !on) return;
    while (wait && !SDL_GetAtomicInt(&g_dry) && SDL_GetAudioStreamAvailable(a) < frames * 8) SDL_Delay(1);
    for (; done < frames; done += n / 8) {
        n = SDL_GetAudioStreamData(a, b, SDL_min((frames - done) * 8, (int)sizeof b));
        if (n < 8) return;
        lock();
        if (gen == g_gen) g_taken += n / 8, heard();
        unlock();
        for (i = 0; i < n / 4; i++) out[2 * done + i] += b[i] * gain * (d0 + (d1 - d0) * (float)(done + i / 2) / frames);
    }
}
