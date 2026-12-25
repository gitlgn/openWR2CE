/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see video.h. AVI and FLI: from opennice (game/video.c, same owner); the file is read piece by piece, not held in memory.
 *
 * AVI: RIFF of chunks; "hdrl" describes the streams, "movi" holds the pictures (nndc) and the sound (nnwb) in order.
 * Cinepak: a picture is cut into strips, a strip has two code books (V1, V4) of 2 x 2 blocks (four brightnesses and two
 * colour values); each 4 x 4 block is one V1 entry at double size or four V4 entries. Changes since the last picture
 * are sent for the books and for the blocks.
 * FLI (N.I.C.E. 1's shop): 256 colours; a picture is a list of pieces: colours, whole lines in runs, changed lines in runs. */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "video.h"
#ifdef _WIN32
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mfobjects.h>
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#endif

#define STRIPS 32
#define LARGEST 2048                                     /* width and height */
#define CHUNK (8u << 20)                                 /* no picture or piece of sound of an AVI is longer */
#define MOST_CHUNKS 1000000
#define FAR_AHEAD 3.0                                    /* s; a jump further than this is sought, not read through */

typedef struct { Uint8 c[4][3]; } block;                 /* 2 x 2 points, red green blue */
typedef struct { block v1[256], v4[256]; } books;
typedef struct { Sint64 at; Uint32 len; } chunk;
typedef struct { chunk *c; int n, room; } chunks;
enum { OWN_AVI, OWN_FLI, OUTSIDE };

struct video {
    int kind, w, h, bad, ended, eof /* outside: the reader has no more */, have /* outside: a picture was had */;
    double fps, length, asked;
    Uint8 *rgba;
    /* pictures */
    SDL_IOStream *pf; chunks pic; int shown; Uint8 *buf; size_t nbuf;
    books *book; Uint8 *index, colour[768];              /* FLI: the picture in colour numbers */
    /* sound: what is read, then the change to 48000 */
    SDL_Mutex *lock; int sound, rate, channels, bits;
    SDL_IOStream *sf; chunks snd; int snext; Uint8 *sbuf; size_t sroom, shave, sat;
    float a[2], b[2]; double frac; int primed, last, done;
#ifdef _WIN32
    IMFSourceReader *pr, *sr; IMFSample *next; double cur_t, next_t, skip_to; int stride, ox, oy, fw, fh;
#else
    SDL_Process *pp, *sp; double pstart; long pframe; char *path;
#endif
};

static Uint32 u32(const Uint8 *b) { return b[0] | b[1] << 8 | b[2] << 16 | (Uint32)b[3] << 24; }
static int be16(const Uint8 *b) { return b[0] << 8 | b[1]; }
static Uint8 clip8(int v) { return (Uint8)(v < 0 ? 0 : v > 255 ? 255 : v); }
static void say(char *why, int n, const char *text) { if (why && n > 0) SDL_strlcpy(why, text, (size_t)n); }
static int get(SDL_IOStream *f, Sint64 at, void *to, size_t n) { return SDL_SeekIO(f, at, SDL_IO_SEEK_SET) == at && SDL_ReadIO(f, to, n) == n; }

static int add(chunks *s, Sint64 at, Uint32 len)
{
    if (s->n >= MOST_CHUNKS) return 0;
    if (s->n == s->room) {
        void *more = SDL_realloc(s->c, sizeof *s->c * (size_t)(s->room * 2 + 256));
        if (!more) return 0;
        s->c = more, s->room = s->room * 2 + 256;
    }
    s->c[s->n].at = at, s->c[s->n++].len = len;
    return 1;
}
static int fetch(SDL_IOStream *f, const chunk *c, Uint8 **buf, size_t *room)     /* 0 = too long or not readable */
{
    if (c->len > CHUNK) return 0;
    if (c->len + 1 > *room) {
        void *more = SDL_realloc(*buf, c->len + 1);
        if (!more) return 0;
        *buf = more, *room = c->len + 1;
    }
    return !c->len || get(f, c->at, *buf, c->len);
}

/* ---- Cinepak ---- */
static void read_book(block *b, int id, const Uint8 *p, const Uint8 *end)
{
    const int some = id & 1, grey = id & 4, n = grey ? 4 : 6;
    Uint32 flags = 0, mask = 0;
    int i, k;
    for (i = 0; i < 256; i++) {
        if (some && !(mask >>= 1)) {
            if (end - p < 4) return;
            flags = (Uint32)be16(p) << 16 | (Uint32)be16(p + 2), mask = 0x80000000u, p += 4;
        }
        if (some && !(flags & mask)) continue;
        if (end - p < n) return;
        for (k = 0; k < 4; k++) {
            const int y = p[k], u = grey ? 0 : (Sint8)p[4], v = grey ? 0 : (Sint8)p[5];
            b[i].c[k][0] = clip8(y + 2 * v), b[i].c[k][1] = clip8(y - u / 2 - v), b[i].c[k][2] = clip8(y + 2 * u);
        }
        p += n;
    }
}
static void put(video *v, int x, int y, const Uint8 *rgb)
{
    if (x < v->w && y < v->h) memcpy(v->rgba + 4 * ((size_t)y * (size_t)v->w + (size_t)x), rgb, 3);
}
static int read_blocks(video *v, const books *b, int id, const Uint8 *p, const Uint8 *end, int x0, int y0, int x1, int y1)
{
    Uint32 flags = 0, mask = 0;
    int x, y, k, i;
#define BIT(to) do { if (!(mask >>= 1)) { if (end - p < 4) return 0; flags = (Uint32)be16(p) << 16 | (Uint32)be16(p + 2), mask = 0x80000000u, p += 4; } to = (flags & mask) != 0; } while (0)
    for (y = y0; y < y1; y += 4)
        for (x = x0; x < x1; x += 4) {
            int there = 1, fine = 0;
            if (id & 1) BIT(there);                      /* else as in the last picture */
            if (!there) continue;
            if (!(id & 2)) BIT(fine);
            if (end - p < (fine ? 4 : 1)) return 0;
            for (i = 0; i < 16; i++) {
                const int px = i & 3, py = i >> 2;
                k = (px >> 1) | (py >> 1) << 1;          /* which quarter */
                put(v, x + px, y + py, fine ? b->v4[p[k]].c[(px & 1) | (py & 1) << 1] : b->v1[p[0]].c[k]);
            }
            p += fine ? 4 : 1;
        }
#undef BIT
    return 1;
}
static int cinepak(video *v, const Uint8 *p, int len)    /* 0 = damaged, what could be read is shown */
{
    const Uint8 *end = p + len;
    const int wide = (v->w + 3) & ~3, high = (v->h + 3) & ~3;
    int strips, i, y = 0, keep, good = 1;
    if (len == 0) return 1;                              /* the same picture again */
    if (len < 10) return 0;
    keep = !(p[0] & 1), strips = be16(p + 8), p += 10;
    if (strips > STRIPS) return 0;
    for (i = 0; i < strips; i++) {
        const Uint8 *stop;
        int size, y0, x0, y1, x1;
        if (end - p < 12 || (size = be16(p + 2)) < 12) return 0;
        stop = size > end - p ? end : p + size;
        y0 = be16(p + 4), x0 = be16(p + 6), y1 = be16(p + 8), x1 = be16(p + 10);
        if (y0 == 0) y0 = y, y1 += y;                    /* measured from the end of the last strip */
        if (y1 > high || x1 > wide) return 0;
        if (i > 0 && keep) v->book[i] = v->book[i - 1];
        for (p += 12; stop - p >= 4;) {
            const int id = p[0], n = be16(p + 2);
            const Uint8 *q = p + 4, *to = n > stop - p ? stop : p + n;
            if (n < 4) return 0;
            if ((id & 0xf0) == 0x20) read_book(id & 2 ? v->book[i].v1 : v->book[i].v4, id, q, to);
            else if ((id & 0xf0) == 0x30) good &= read_blocks(v, &v->book[i], id, q, to, x0, y0, x1, y1);
            p = to;
        }
        p = stop, y = y1;
    }
    return good;
}

/* ---- FLI ---- */
static int fli_colours(video *v, const Uint8 *p, const Uint8 *end)       /* 6 bits each */
{
    int n, at = 0, i;
    if (end - p < 2) return 0;
    for (n = p[0] | p[1] << 8, p += 2; n > 0; n--) {
        int count;
        if (end - p < 2) return 0;
        at += p[0], count = p[1] ? p[1] : 256, p += 2;
        if (end - p < 3 * count || at + count > 256) return 0;
        for (i = 0; i < 3 * count; i++) v->colour[3 * at + i] = (Uint8)((p[i] & 63) * 255 / 63);
        at += count, p += 3 * count;
    }
    return 1;
}
static int fli_lines(video *v, const Uint8 *p, const Uint8 *end, int whole)
{
    int y = 0, rows = v->h;
    if (!whole) {
        if (end - p < 4) return 0;
        y = p[0] | p[1] << 8, rows = p[2] | p[3] << 8, p += 4;
    }
    for (; rows > 0; rows--, y++) {
        int x = 0, n;
        Uint8 *to;
        if (end - p < 1 || y >= v->h) return 0;
        to = v->index + (size_t)y * (size_t)v->w;
        for (n = *p++; whole ? x < v->w : n > 0; n--) {
            int k, run;
            if (end - p < 2) return 0;
            if (!whole) x += *p++;
            k = (Sint8)*p++;
            run = whole ? k > 0 : k < 0, k = k < 0 ? -k : k;
            if (k == 0 && whole) return 0;
            if (x + k > v->w || end - p < (run ? (k > 0) : k)) return 0;
            if (run) { if (k) memset(to + x, *p++, (size_t)k); }
            else memcpy(to + x, p, (size_t)k), p += k;
            x += k;
        }
    }
    return 1;
}
static int fli_picture(video *v, const Uint8 *p, int len)     /* into colour numbers only */
{
    const Uint8 *end = p + len;
    int good = 1;
    while (end - p >= 6) {
        const Uint32 n = u32(p);
        const Uint8 *to = n < 6 || n > (size_t)(end - p) ? end : p + n;
        const int kind = p[4] | p[5] << 8;
        if (n < 6) return 0;
        if (kind == 11) good &= fli_colours(v, p + 6, to);
        else if (kind == 12 || kind == 15) good &= fli_lines(v, p + 6, to, kind == 15);
        else good = 0;                                   /* N1's files have no other */
        p = to;
    }
    return good;
}
static int fli_open(video *v, Sint64 size)
{
    Uint8 head[128], f[6];
    Sint64 o = 128;
    int all;
    if (!get(v->pf, 0, head, 128)) return 0;
    all = head[6] | head[7] << 8;                        /* one more follows: the way back to the first */
    v->w = head[8] | head[9] << 8, v->h = head[10] | head[11] << 8, v->fps = 15;       /* as opennice */
    while (v->pic.n < all && o + 16 <= size && get(v->pf, o, f, 6)) {
        const Uint32 len = u32(f);
        if (len < 16 || len > size - o) break;
        if (f[4] == 0xfa && f[5] == 0xf1 && !add(&v->pic, o + 16, len - 16)) break;
        o += len;
    }
    return 1;
}

/* ---- AVI ---- */
static int avi_open(video *v, Sint64 size)
{
    Sint64 p = 0;
    int stream = -1, vid = -1, aud = -1, chunks_seen = 0;
    double scale_fps = 0;
    Uint8 h[8], d[64];
    while (size - p >= 8 && get(v->pf, p, h, 8) && ++chunks_seen < 3 * MOST_CHUNKS) {
        Uint32 len = u32(h + 4);
        const Sint64 at = p + 8;
        /* lists are entered, not skipped: everything inside follows as if it stood here */
        if (!memcmp(h, "RIFF", 4) || !memcmp(h, "LIST", 4)) { p += 12; continue; }
        if (len > size - at) len = (Uint32)(size - at);
        if (h[0] >= '0' && h[0] <= '9' && h[1] >= '0' && h[1] <= '9') {
            const int s = (h[0] - '0') * 10 + h[1] - '0';
            if (s == vid && h[2] == 'd') add(&v->pic, at, len);
            else if (s == aud && h[2] == 'w') add(&v->snd, at, len);
        } else if (!memcmp(h, "avih", 4) && len >= 40 && get(v->pf, at, d, 40)) {
            v->fps = u32(d) ? 1e6 / u32(d) : 15, v->w = (int)u32(d + 32), v->h = (int)u32(d + 36);
        } else if (!memcmp(h, "strh", 4) && len >= 8 && get(v->pf, at, d, len < 28 ? len : 28)) {
            stream++;
            if (!memcmp(d, "vids", 4) && vid == -1) {
                vid = stream;
                if (len >= 28 && u32(d + 20) && u32(d + 24)) scale_fps = (double)u32(d + 24) / u32(d + 20);
            } else if (!memcmp(d, "auds", 4) && aud == -1)
                aud = stream;
        } else if (!memcmp(h, "strf", 4) && stream == vid && len >= 20 && get(v->pf, at, d, 20)) {
            if (SDL_strncasecmp((const char *)d + 16, "cvid", 4)) return 0;            /* the name in strh is wrong in some files */
        } else if (!memcmp(h, "strf", 4) && stream == aud && len >= 16 && get(v->pf, at, d, 16)) {
            v->channels = d[2] | d[3] << 8, v->rate = (int)u32(d + 4), v->bits = d[14] | d[15] << 8;
            if ((d[0] | d[1] << 8) != 1) aud = -2;       /* a sound format the clips do not have */
        }
        p = at + len + (len & 1);
    }
    if (scale_fps >= 1 && scale_fps <= 120) v->fps = scale_fps;
    v->sound = aud >= 0 && v->snd.n > 0 && (v->channels == 1 || v->channels == 2) && (v->bits == 8 || v->bits == 16) && v->rate >= 1000 && v->rate <= 192000;
    return vid >= 0;
}

static int own_open(video *v, const char *path, char *why, int nwhy)
{
    const Sint64 size = SDL_GetIOSize(v->pf);
    int ok = v->kind == OWN_AVI ? avi_open(v, size) : fli_open(v, size);
    if (!ok) return say(why, nwhy, v->kind == OWN_AVI ? "an AVI without Cinepak pictures" : "a damaged FLI"), 0;
    if (!(v->fps >= 1 && v->fps <= 120)) v->fps = 15;
    if (v->w <= 0 || v->h <= 0 || v->w > LARGEST || v->h > LARGEST || !v->pic.n) return say(why, nwhy, "no pictures in it"), 0;
    v->rgba = SDL_calloc((size_t)v->w * (size_t)v->h, 4);
    if (v->kind == OWN_FLI) v->index = SDL_calloc((size_t)v->w * (size_t)v->h, 1);
    else v->book = SDL_calloc(STRIPS, sizeof *v->book);
    if (!v->rgba || (v->kind == OWN_FLI ? !v->index : !v->book)) return say(why, nwhy, "out of memory"), 0;
    for (size_t i = 0; i < (size_t)v->w * (size_t)v->h; i++) v->rgba[4 * i + 3] = 255;
    v->length = v->pic.n / v->fps, v->shown = -1;
    if (v->sound && !(v->sf = SDL_IOFromFile(path, "rb"))) v->sound = 0;
    return 1;
}
static const Uint8 *own_at(video *v, double t, int *fresh)
{
    const int due = t * v->fps + 1e-6 >= v->pic.n ? v->pic.n - 1 : (int)(t * v->fps + 1e-6);
    int drawn = 0;
    if (due < v->shown) {                                /* back: from the first one again */
        v->shown = -1;
        if (v->index) memset(v->index, 0, (size_t)v->w * (size_t)v->h);
        else memset(v->book, 0, STRIPS * sizeof *v->book);
    }
    while (v->shown < due) {
        const chunk *c = &v->pic.c[++v->shown];
        int good = fetch(v->pf, c, &v->buf, &v->nbuf);
        if (good) good = v->index ? fli_picture(v, v->buf, (int)c->len) : cinepak(v, v->buf, (int)c->len);
        v->bad += !good, drawn = 1;
    }
    if (drawn && v->index)
        for (size_t k = 0; k < (size_t)v->w * (size_t)v->h; k++) memcpy(v->rgba + 4 * k, v->colour + 3 * v->index[k], 3);
    if (fresh) *fresh = drawn;
    v->ended = t >= v->length;
    return v->shown < 0 ? NULL : v->rgba;
}
static int pcm_byte(video *v)                            /* -1 = no more */
{
    while (v->sat >= v->shave) {
        const chunk *c;
        if (v->snext >= v->snd.n) return -1;
        c = &v->snd.c[v->snext++];
        v->sat = 0, v->shave = fetch(v->sf, c, &v->sbuf, &v->sroom) ? c->len : 0;
    }
    return v->sbuf[v->sat++];
}
static int own_frame(video *v, float out[2])
{
    int k;
    for (k = 0; k < v->channels; k++) {
        const int lo = pcm_byte(v), hi = v->bits == 16 ? pcm_byte(v) : 0;
        if (lo < 0 || hi < 0) return 0;
        out[k] = v->bits == 16 ? (float)(Sint16)(lo | hi << 8) / 32768.f : (float)(lo - 128) / 128.f;
    }
    if (v->channels == 1) out[1] = out[0];
    return 1;
}
static void own_seek(video *v, double t)
{
    Sint64 left = (Sint64)(t * v->rate) * v->channels * (v->bits / 8);
    v->sat = v->shave = 0;
    for (v->snext = 0; v->snext < v->snd.n && left >= v->snd.c[v->snext].len; v->snext++) left -= v->snd.c[v->snext].len;
    while (left-- > 0 && pcm_byte(v) >= 0) ;
}

#ifdef _WIN32
/* ---- Windows: two source readers, one for pictures, one for sound. The DLLs are missing on some editions, so looked for only now */
static struct {
    HRESULT (WINAPI *start)(ULONG, DWORD), (WINAPI *type)(IMFMediaType **), (WINAPI *attributes)(IMFAttributes **, UINT32), (WINAPI *open)(LPCWSTR, IMFAttributes *, IMFSourceReader **);
    int looked, ok;
} vid_mf;
static __declspec(thread) int vid_com;
static void com_here(void) { if (!vid_com) CoInitializeEx(NULL, COINIT_MULTITHREADED), vid_com = 1; }     /* "changed mode" does as well */
static int mf_there(void)
{
    if (!vid_mf.looked) {
        HMODULE a = LoadLibraryA("mfplat.dll"), b = LoadLibraryA("mfreadwrite.dll");
        vid_mf.looked = 1;
        if (a && b) {
            *(FARPROC *)&vid_mf.start = GetProcAddress(a, "MFStartup"), *(FARPROC *)&vid_mf.type = GetProcAddress(a, "MFCreateMediaType");
            *(FARPROC *)&vid_mf.attributes = GetProcAddress(a, "MFCreateAttributes"), *(FARPROC *)&vid_mf.open = GetProcAddress(b, "MFCreateSourceReaderFromURL");
            vid_mf.ok = vid_mf.start && vid_mf.type && vid_mf.attributes && vid_mf.open && SUCCEEDED(vid_mf.start(MF_VERSION, MFSTARTUP_LITE));
        }
    }
    return vid_mf.ok;
}
static IMFSourceReader *reader(const WCHAR *path, DWORD stream, const GUID *major, const GUID *sub, IMFMediaType **got)
{
    IMFSourceReader *r = NULL; IMFAttributes *a = NULL; IMFMediaType *t = NULL;
    if (FAILED(vid_mf.attributes(&a, 1))) return NULL;
    if (sub == &MFVideoFormat_RGB32) IMFAttributes_SetUINT32(a, &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    if (FAILED(vid_mf.open(path, a, &r))) r = NULL;
    IMFAttributes_Release(a);
    if (!r) return NULL;
    IMFSourceReader_SetStreamSelection(r, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE), IMFSourceReader_SetStreamSelection(r, stream, TRUE);
    if (SUCCEEDED(vid_mf.type(&t))) {
        IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, major), IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, sub);
        if (sub == &MFAudioFormat_PCM) IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        if (SUCCEEDED(IMFSourceReader_SetCurrentMediaType(r, stream, NULL, t)) && SUCCEEDED(IMFSourceReader_GetCurrentMediaType(r, stream, got))) {
            IMFMediaType_Release(t);
            return r;
        }
        IMFMediaType_Release(t);
    }
    IMFSourceReader_Release(r);
    return NULL;
}
static int outside_open(video *v, const char *path, char *why, int nwhy)
{
    const DWORD vs = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, as = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    WCHAR w[1024]; IMFMediaType *t = NULL; UINT64 size = 0, rate = 0; UINT32 stride = 0, sr = 0, ch = 0; MFVideoArea area; PROPVARIANT var;
    com_here();
    if (!mf_there()) return say(why, nwhy, "this Windows has no Media Foundation (install the media feature pack)"), 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024) || !(v->pr = reader(w, vs, &MFMediaType_Video, &MFVideoFormat_RGB32, &t))) return say(why, nwhy, "Windows cannot decode this film"), 0;
    IMFMediaType_GetUINT64(t, &MF_MT_FRAME_SIZE, &size), IMFMediaType_GetUINT64(t, &MF_MT_FRAME_RATE, &rate);
    v->fw = (int)(size >> 32), v->fh = (int)(size & 0xffffffffu), v->w = v->fw, v->h = v->fh;
    if (v->fw <= 0 || v->fh <= 0 || v->fw > 2 * LARGEST || v->fh > 2 * LARGEST) { IMFMediaType_Release(t); return say(why, nwhy, "a film of an unusable size"), 0; }
    v->stride = SUCCEEDED(IMFMediaType_GetUINT32(t, &MF_MT_DEFAULT_STRIDE, &stride)) ? (int)(INT32)stride : -4 * v->fw;       /* below 0 = bottom line first */
    if (SUCCEEDED(IMFMediaType_GetBlob(t, &MF_MT_MINIMUM_DISPLAY_APERTURE, (UINT8 *)&area, sizeof area, NULL))         /* what is to be seen of lines that are padded */
        && area.OffsetX.value >= 0 && area.OffsetY.value >= 0 && area.Area.cx > 0 && area.Area.cy > 0 && area.OffsetX.value + area.Area.cx <= v->fw && area.OffsetY.value + area.Area.cy <= v->fh)
        v->ox = area.OffsetX.value, v->oy = area.OffsetY.value, v->w = area.Area.cx, v->h = area.Area.cy;
    v->fps = (rate & 0xffffffffu) ? (double)(rate >> 32) / (double)(rate & 0xffffffffu) : 30;
    if (!(v->fps >= 1 && v->fps <= 120)) v->fps = 30;
    IMFMediaType_Release(t), t = NULL;
    PropVariantInit(&var);
    if (SUCCEEDED(IMFSourceReader_GetPresentationAttribute(v->pr, (DWORD)MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &var))) v->length = (double)var.uhVal.QuadPart / 1e7;
    if (!(v->rgba = SDL_calloc((size_t)v->w * (size_t)v->h, 4))) return say(why, nwhy, "out of memory"), 0;
    v->cur_t = -1;
    if ((v->sr = reader(w, as, &MFMediaType_Audio, &MFAudioFormat_PCM, &t)) != NULL) {
        IMFMediaType_GetUINT32(t, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &sr), IMFMediaType_GetUINT32(t, &MF_MT_AUDIO_NUM_CHANNELS, &ch), IMFMediaType_Release(t);
        v->rate = (int)sr, v->channels = (int)ch, v->bits = 16;
        v->sound = v->rate >= 1000 && v->rate <= 192000 && v->channels >= 1 && v->channels <= 8;
    }
    return 1;
}
static void seek(IMFSourceReader *r, double t)
{
    static const GUID none = {0};
    PROPVARIANT p; PropVariantInit(&p), p.vt = VT_I8, p.hVal.QuadPart = (LONGLONG)(t * 1e7);
    IMFSourceReader_SetCurrentPosition(r, &none, &p);
}
static IMFSample *sample(IMFSourceReader *r, DWORD stream, double *t)     /* NULL = the end */
{
    for (;;) {
        DWORD flags = 0; LONGLONG ts = 0; IMFSample *s = NULL;
        if (FAILED(IMFSourceReader_ReadSample(r, stream, 0, NULL, &flags, &ts, &s))
            || flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)) {
            if (s) IMFSample_Release(s);
            return NULL;
        }
        if (s) return *t = (double)ts / 1e7, s;
    }
}
static int rows(video *v, const BYTE *top, LONG pitch)
{
    int x, y;
    for (y = 0; y < v->h; y++) {
        const BYTE *p = top + (ptrdiff_t)(y + v->oy) * pitch + 4 * v->ox; Uint8 *to = v->rgba + 4 * (size_t)y * (size_t)v->w;
        for (x = 0; x < v->w; x++, p += 4, to += 4) to[0] = p[2], to[1] = p[1], to[2] = p[0], to[3] = 255;
    }
    return 1;
}
static int take(video *v, IMFSample *s)                  /* the sample's picture into rgba */
{
    IMFMediaBuffer *b = NULL; IMF2DBuffer *two = NULL; BYTE *p; LONG pitch; DWORD n = 0; int ok = 0;
    if (FAILED(IMFSample_ConvertToContiguousBuffer(s, &b))) return 0;
    if (SUCCEEDED(IMFMediaBuffer_QueryInterface(b, &IID_IMF2DBuffer, (void **)&two))) {       /* knows where the top line is */
        if (SUCCEEDED(IMF2DBuffer_Lock2D(two, &p, &pitch))) ok = rows(v, p, pitch), IMF2DBuffer_Unlock2D(two);
        IMF2DBuffer_Release(two);
    }
    if (!ok && SUCCEEDED(IMFMediaBuffer_Lock(b, &p, NULL, &n))) {
        const size_t line = (size_t)(v->stride < 0 ? -v->stride : v->stride);
        if (line >= 4 * (size_t)v->fw && (size_t)n >= line * (size_t)v->fh)
            ok = rows(v, v->stride < 0 ? p + line * (size_t)(v->fh - 1) : p, v->stride);
        IMFMediaBuffer_Unlock(b);
    }
    IMFMediaBuffer_Release(b);
    return ok;
}
static const Uint8 *outside_at(video *v, double t, int *fresh)
{
    const DWORD vs = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    IMFSample *pick = NULL;
    int drawn = 0;
    com_here();
    if (t < v->asked - .001 || t > v->asked + FAR_AHEAD) {
        if (v->next) IMFSample_Release(v->next), v->next = NULL;
        seek(v->pr, t), v->cur_t = -1, v->eof = 0;
    }
    if (!v->next && !v->eof && !(v->next = sample(v->pr, vs, &v->next_t))) v->eof = 1;
    while (v->next && (v->next_t <= t + 1e-4 || (v->cur_t < 0 && !pick))) {
        if (pick) IMFSample_Release(pick);
        pick = v->next, v->cur_t = v->next_t;
        if (!(v->next = sample(v->pr, vs, &v->next_t))) v->eof = 1;
    }
    if (pick) {
        if (take(v, pick)) drawn = 1; else v->bad++;
        IMFSample_Release(pick);
    }
    if (fresh) *fresh = drawn;
    v->have |= drawn, v->ended = v->eof && !v->next && t >= (v->cur_t < 0 ? 0 : v->cur_t + 1 / v->fps);
    return v->have ? v->rgba : NULL;
}
static int outside_frame(video *v, float out[2])
{
    while (v->sat >= v->shave) {
        const DWORD as = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
        IMFMediaBuffer *b = NULL; BYTE *p; DWORD n = 0; double t = 0;
        IMFSample *s = sample(v->sr, as, &t);
        v->sat = v->shave = 0;
        if (!s) return 0;
        if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(s, &b))) {
            if (SUCCEEDED(IMFMediaBuffer_Lock(b, &p, NULL, &n))) {
                if (n <= CHUNK && n > v->sroom) { void *more = SDL_realloc(v->sbuf, n); if (more) v->sbuf = more, v->sroom = n; }
                if (n <= v->sroom) memcpy(v->sbuf, p, n), v->shave = n - n % (2u * (unsigned)v->channels);
                IMFMediaBuffer_Unlock(b);
            }
            IMFMediaBuffer_Release(b);
        }
        IMFSample_Release(s);
        if (t < v->skip_to) {                            /* after a jump the reader begins before it */
            const size_t drop = (size_t)((v->skip_to - t) * v->rate) * 2 * (size_t)v->channels;
            v->sat = drop < v->shave ? drop : v->shave;
        }
    }
    {
        const Uint8 *p = v->sbuf + v->sat;
        out[0] = (float)(Sint16)(p[0] | p[1] << 8) / 32768.f;
        out[1] = v->channels > 1 ? (float)(Sint16)(p[2] | p[3] << 8) / 32768.f : out[0];     /* of more than two: front left and right */
        v->sat += 2u * (unsigned)v->channels;
    }
    return 1;
}
static void outside_seek(video *v, double t) { com_here(), seek(v->sr, t), v->sat = v->shave = 0, v->skip_to = t; }
static void outside_close(video *v)
{
    if (v->next) IMFSample_Release(v->next);
    if (v->pr) IMFSourceReader_Release(v->pr);
    if (v->sr) IMFSourceReader_Release(v->sr);
}
#else
/* ---- elsewhere: ffmpeg writes pictures into one pipe and sound into another; ffprobe says what is in the file */
static SDL_Process *run(const char *const *cmd)
{
    const SDL_PropertiesID q = SDL_CreateProperties(); SDL_Process *p;
    SDL_SetPointerProperty(q, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)cmd), SDL_SetNumberProperty(q, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetNumberProperty(q, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL), SDL_SetNumberProperty(q, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    p = SDL_CreateProcessWithProperties(q), SDL_DestroyProperties(q);
    return p;
}
static void end(SDL_Process **p) { if (*p) SDL_KillProcess(*p, true), SDL_WaitProcess(*p, true, NULL), SDL_DestroyProcess(*p), *p = NULL; }
static size_t pipe_read(SDL_Process *p, void *to, size_t n)     /* waits until all is there or the pipe ends */
{
    SDL_IOStream *o = p ? SDL_GetProcessOutput(p) : NULL; size_t got = 0; const Uint64 since = SDL_GetTicks();
    while (o && got < n) {
        const size_t k = SDL_ReadIO(o, (char *)to + got, n - got);
        got += k;
        if (!k) { if (SDL_GetIOStatus(o) != SDL_IO_STATUS_NOT_READY || SDL_GetTicks() - since > 10000) break; SDL_Delay(2); }
    }
    return got;
}
static int start(video *v, SDL_Process **p, double t, int pictures)
{
    char at[32], rate[32], file[1100];
    const char *pic[] = {"ffmpeg", "-nostdin", "-v", "quiet", "-ss", at, "-i", file, "-map", "0:v:0", "-r", rate, "-f", "rawvideo", "-pix_fmt", "rgba", "-", NULL};
    const char *snd[] = {"ffmpeg", "-nostdin", "-v", "quiet", "-ss", at, "-i", file, "-map", "0:a:0", "-f", "f32le", "-ac", "2", "-ar", "48000", "-", NULL};
    end(p);
    snprintf(at, sizeof at, "%.3f", t), snprintf(rate, sizeof rate, "%.5f", v->fps), snprintf(file, sizeof file, "file:%s", v->path);
    return (*p = run(pictures ? pic : snd)) != NULL;
}
static int outside_open(video *v, const char *path, char *why, int nwhy)
{
    char file[1100], *out, *s; size_t n = 0; int code = 1, num = 0, den = 0, audio = 0; SDL_Process *p;
    const char *cmd[] = {"ffprobe", "-v", "error", "-show_entries", "stream=codec_type,width,height,r_frame_rate:format=duration", "-of", "default=noprint_wrappers=1", file, NULL};
    snprintf(file, sizeof file, "file:%s", path);
    if (!(p = run(cmd))) return say(why, nwhy, "such films need ffmpeg and ffprobe installed"), 0;
    out = SDL_ReadProcess(p, &n, &code), SDL_DestroyProcess(p);
    if (!out || code) return SDL_free(out), say(why, nwhy, "ffprobe cannot read this film"), 0;
    if ((s = strstr(out, "width=")) != NULL) v->w = atoi(s + 6);
    if ((s = strstr(out, "height=")) != NULL) v->h = atoi(s + 7);
    if ((s = strstr(out, "codec_type=video")) != NULL && (s = strstr(s, "r_frame_rate=")) != NULL) sscanf(s + 13, "%d/%d", &num, &den);
    if ((s = strstr(out, "duration=")) != NULL) v->length = atof(s + 9);
    audio = strstr(out, "codec_type=audio") != NULL;
    SDL_free(out);
    v->fps = den ? (double)num / den : 30;
    if (!(v->fps >= 1 && v->fps <= 120)) v->fps = 30;
    if (v->w <= 0 || v->h <= 0 || v->w > 2 * LARGEST || v->h > 2 * LARGEST) return say(why, nwhy, "a film of an unusable size"), 0;
    if (!(v->path = SDL_strdup(path)) || !(v->rgba = SDL_calloc((size_t)v->w * (size_t)v->h, 4)) || !(v->buf = SDL_malloc((size_t)v->w * (size_t)v->h * 4))) return say(why, nwhy, "out of memory"), 0;
    v->pframe = -1;
    if (!start(v, &v->pp, 0, 1)) return say(why, nwhy, "such films need ffmpeg installed"), 0;
    if (audio) v->rate = VIDEO_RATE, v->channels = 2, v->sbuf = SDL_malloc(1 << 15), v->sound = v->sbuf && start(v, &v->sp, 0, 0);
    return 1;
}
static const Uint8 *outside_at(video *v, double t, int *fresh)
{
    const size_t size = (size_t)v->w * (size_t)v->h * 4;
    int drawn = 0; long due;
    if (t < v->asked - .001 || t > v->asked + FAR_AHEAD) start(v, &v->pp, t, 1), v->pstart = t, v->pframe = -1, v->eof = 0;
    due = (long)((t - v->pstart) * v->fps + 1e-6);
    while (v->pframe < due && !v->eof) {
        if (pipe_read(v->pp, v->buf, size) != size) { v->eof = 1; break; }
        v->pframe++, memcpy(v->rgba, v->buf, size), drawn = 1;
    }
    if (fresh) *fresh = drawn;
    v->have |= drawn, v->ended = v->eof;
    return v->have ? v->rgba : NULL;
}
static int outside_frame(video *v, float out[2])
{
    while (v->sat + 8 > v->shave) {
        v->sat = 0, v->shave = pipe_read(v->sp, v->sbuf, 1 << 13);
        if (v->shave < 8) return v->shave = 0;
    }
    memcpy(out, v->sbuf + v->sat, 8), v->sat += 8;
    return 1;
}
static void outside_seek(video *v, double t) { v->sat = v->shave = 0, start(v, &v->sp, t, 0); }
static void outside_close(video *v) { end(&v->pp), end(&v->sp), SDL_free(v->path); }
#endif

/* ---- the clip ---- */
video *video_open(const char *path, char *why, int nwhy)
{
    static const Uint8 asf[4] = {0x30, 0x26, 0xb2, 0x75};
    Uint8 head[12] = {0};
    video *v = SDL_calloc(1, sizeof *v);
    size_t n;
    int ok = 0;
    say(why, nwhy, "");
    if (!v) return say(why, nwhy, "out of memory"), NULL;
    if (!(v->lock = SDL_CreateMutex()) || !(v->pf = SDL_IOFromFile(path, "rb"))) { say(why, nwhy, "the file cannot be opened"); goto out; }
    n = SDL_ReadIO(v->pf, head, sizeof head);
    if (n == 12 && !memcmp(head, "RIFF", 4) && !memcmp(head + 8, "AVI ", 4)) v->kind = OWN_AVI, ok = own_open(v, path, why, nwhy);
    else if (n == 12 && head[4] == 0x11 && head[5] == 0xaf) v->kind = OWN_FLI, ok = own_open(v, path, why, nwhy);
    else if (n == 12 && !memcmp(head, asf, 4)) v->kind = OUTSIDE, SDL_CloseIO(v->pf), v->pf = NULL, ok = outside_open(v, path, why, nwhy);
    else say(why, nwhy, "not a kind of film known here");
out:
    if (ok) return v;
    video_close(v);
    return NULL;
}
void video_close(video *v)
{
    if (!v) return;
    if (v->kind == OUTSIDE) outside_close(v);
    if (v->pf) SDL_CloseIO(v->pf);
    if (v->sf) SDL_CloseIO(v->sf);
    if (v->lock) SDL_DestroyMutex(v->lock);
    SDL_free(v->pic.c), SDL_free(v->snd.c), SDL_free(v->buf), SDL_free(v->sbuf), SDL_free(v->rgba), SDL_free(v->book), SDL_free(v->index), SDL_free(v);
}
void video_size(const video *v, int *w, int *h) { *w = v->w, *h = v->h; }
double video_length(const video *v) { return v->length; }
double video_rate(const video *v) { return v->fps; }
int video_ended(const video *v) { return v->ended; }
int video_bad(const video *v) { return v->bad; }
int video_has_sound(const video *v) { return v->sound; }
const unsigned char *video_at(video *v, double t, int *fresh)
{
    const unsigned char *p;
    if (!(t > 0)) t = 0;
    if (t > 1e7) t = 1e7;
    p = v->kind == OUTSIDE ? outside_at(v, t, fresh) : own_at(v, t, fresh);
    v->asked = t;
    return p;
}
static int next_frame(video *v, float out[2]) { return v->kind == OUTSIDE ? outside_frame(v, out) : own_frame(v, out); }
int video_sound(video *v, float *stereo, int frames)
{
    const double step = (double)v->rate / VIDEO_RATE;
    int i = 0, k;
    if (!v->sound) return 0;
    SDL_LockMutex(v->lock);
    if (!v->primed && !v->done) {
        if (!next_frame(v, v->a)) v->done = 1;
        else if (!next_frame(v, v->b)) v->b[0] = v->a[0], v->b[1] = v->a[1], v->last = 1;
        v->primed = 1;
    }
    for (; i < frames && !v->done; i++) {                /* straight lines between the samples */
        for (k = 0; k < 2; k++) stereo[2 * i + k] = v->a[k] + (v->b[k] - v->a[k]) * (float)v->frac;
        for (v->frac += step; v->frac >= 1 && !v->done; v->frac -= 1) {
            if (v->last) { v->done = 1; break; }
            v->a[0] = v->b[0], v->a[1] = v->b[1];
            if (!next_frame(v, v->b)) v->b[0] = v->a[0], v->b[1] = v->a[1], v->last = 1;
        }
    }
    SDL_UnlockMutex(v->lock);
    return i;
}
void video_sound_seek(video *v, double t)
{
    if (!v->sound) return;
    if (!(t > 0)) t = 0;
    if (t > 1e7) t = 1e7;
    SDL_LockMutex(v->lock);
    v->primed = v->last = v->done = 0, v->frac = 0;
    if (v->kind == OUTSIDE) outside_seek(v, t); else own_seek(v, t);
    SDL_UnlockMutex(v->lock);
}
