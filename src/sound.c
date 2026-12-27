/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see sound.h. Distance and direction as in the original's own mixer; the pitch of what comes or goes is ours, simpler. */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sound.h"
#include "music.h"
#include "wr2.h"
#define SAMPLES 400
#define VOICES (SOUND_KEPT + 48)
#define BIT 256                                          /* frames in which loudness and pitch go over to new ones */
typedef struct { char file[300] /* with its folder: both older games have an Explo1 */; float *data /* one channel, a frame more than n */; int n, rate; } sample;
typedef struct { int sample /* 1 more, 0 = silent */, placed, plain /* of the menu */; double at; float loud, pitch, near, pos[3], vel[3], now[2], step; } voice;
static sample g_s[SAMPLES]; static int g_ns, g_own[SOUNDS]; static voice g_v[VOICES]; static int g_next;
static SDL_Mutex *g_lock; static float g_gain = 1, g_ear[3], g_right[3] = {1}, g_vel[3]; static int g_hold, g_open, g_card; static char g_game[320];

static void SDLCALL more(void *who, SDL_AudioStream *s, int need, int all)
{
    float b[2 * BIT]; int n; (void)who, (void)all;
    for (need /= (int)(2 * sizeof(float)); need > 0; need -= n) n = SDL_min(need, BIT), sound_mix(b, n), SDL_PutAudioStreamData(s, b, n * 2 * (int)sizeof(float));
}
void sound_open(const char *game, int card)
{
    static const char *const file[SOUNDS] = {"FrontEnd/Daten/Sfx/Click", "FrontEnd/Daten/Sfx/SelectMain", "FrontEnd/Daten/Sfx/StartRace", "Sounds/cd_go", "Sounds/cd_one", "Sounds/cd_two", "Sounds/cd_three", "Sounds/waypoint"};
    const SDL_AudioSpec out = {SDL_AUDIO_F32, 2, SOUND_RATE}; SDL_AudioStream *s; int i;
    if (g_open) return;
    if (!(g_lock = SDL_CreateMutex())) return;
    snprintf(g_game, sizeof g_game, "%s", game), g_open = 1, g_card = card;
    for (i = 0; i < SOUNDS; i++) g_own[i] = sound_load(file[i]);
    if (card && SDL_InitSubSystem(SDL_INIT_AUDIO) && (s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &out, more, NULL))) SDL_ResumeAudioStreamDevice(s);
}
void sound_volume(int percent) { const float v = SDL_clamp(percent, 0, 100) / 100.f; g_gain = v * v; }

int sound_rate(int s) { return s >= 0 && s < g_ns && g_s[s].rate > 0 ? g_s[s].rate : SOUND_RATE; }
int sound_load(const char *file) { return sound_load_from(g_game, file); }
int sound_load_from(const char *folder, const char *file)
{
    SDL_AudioSpec in, to = {SDL_AUDIO_F32, 1, 0}; Uint8 *b = NULL, *o = NULL, *whole; Uint32 n; int i, on, size = 0; char path[420];
    if (!g_open) return -1;
    snprintf(path, sizeof path, "%s/%s.wav", folder, file);
    for (i = 0; i < g_ns; i++) if (!SDL_strcasecmp(g_s[i].file, path)) return g_s[i].n > 1 ? i : -1;
    if (g_ns == SAMPLES || strlen(path) >= sizeof g_s->file) return -1;
    strcpy(g_s[g_ns].file, path), g_s[g_ns].n = 0;
    whole = wr2_load_file(path, &size);                  /* finds it however it is spelled */
    if (whole && SDL_LoadWAV_IO(SDL_IOFromConstMem(whole, (size_t)size), true, &in, &b, &n) && in.freq > 0 && (to.freq = in.freq) && SDL_ConvertAudioSamples(&in, b, (int)n, &to, &o, &on) && on / 4 > 1) {
        float *d = SDL_malloc((size_t)on + 4);
        if (d) memcpy(d, o, (size_t)on), d[on / 4] = d[0], g_s[g_ns].data = d, g_s[g_ns].rate = in.freq, g_s[g_ns].n = on / 4;
    } else fprintf(stderr, "%s is missing or damaged\n", path);
    free(whole), SDL_free(b), SDL_free(o);
    return g_ns++, g_s[g_ns - 1].n > 1 ? g_ns - 1 : -1;
}

int sound_make(const char *name, const float *data, int n)
{
    float *d; int i;
    if (!g_open || n < 2) return -1;
    for (i = 0; i < g_ns; i++) if (!strcmp(g_s[i].file, name)) return i;
    if (g_ns == SAMPLES || strlen(name) >= sizeof g_s->file || !(d = SDL_malloc(((size_t)n + 1) * sizeof *d))) return -1;
    memcpy(d, data, (size_t)n * sizeof *d), d[n] = d[0], strcpy(g_s[g_ns].file, name), g_s[g_ns].data = d, g_s[g_ns].rate = SOUND_RATE, g_s[g_ns].n = n;
    return g_ns++;
}
static void set(voice *v, int s, float loud, float pitch, const float *at, const float *vel, float near)
{
    int k;
    v->sample = s + 1, v->loud = loud, v->pitch = SDL_clamp(pitch, .02f, 16), v->placed = at != NULL, v->near = near;
    for (k = 0; at && k < 3; k++) v->pos[k] = at[k], v->vel[k] = vel ? vel[k] : 0;
}
void sound_keep(int n, int s, float loud, float pitch, const float *at, const float *vel, float near)
{
    voice *v = &g_v[n];
    if (!g_open || n < 0 || n >= SOUND_KEPT) return;
    if (!(loud > 0) || s < 0) { if (v->sample) v->loud = 0; return; }        /* the mixer lets it fade and forgets it then */
    SDL_LockMutex(g_lock);
    if (v->sample != s + 1) memset(v, 0, sizeof *v);
    set(v, s, loud, pitch, at, vel, near), SDL_UnlockMutex(g_lock);
}
static void once(int s, float loud, float pitch, const float *at, float near, int plain)
{
    voice *v = NULL; int i;
    if (!g_open || s < 0 || !(loud > 0)) return;
    SDL_LockMutex(g_lock);
    for (i = SOUND_KEPT; i < VOICES && !v; i++) if (!g_v[i].sample) v = &g_v[i];
    if (!v) v = &g_v[SOUND_KEPT + g_next++ % (VOICES - SOUND_KEPT)];
    memset(v, 0, sizeof *v), v->plain = plain, v->now[0] = v->now[1] = -1, set(v, s, loud, pitch, at, NULL, near), SDL_UnlockMutex(g_lock);
}
float sound_seconds(int s) { return s >= 0 && s < g_ns && g_s[s].rate > 0 ? (float)g_s[s].n / (float)g_s[s].rate : 0; }
void sound_once(int s, float loud, float pitch, const float *at, float near) { if (!g_hold) once(s, loud, pitch, at, near, 0); }
void sound_play(int which)
{
    int i;
    if (!g_open || which < 0 || which >= SOUNDS || g_own[which] < 0) return;
    SDL_LockMutex(g_lock);
    for (i = SOUND_KEPT; i < VOICES; i++) if (g_v[i].plain && g_v[i].sample == g_own[which] + 1) g_v[i].sample = 0;        /* from its start again */
    SDL_UnlockMutex(g_lock), once(g_own[which], 1, 1, NULL, 0, 1);
}
void sound_ear(const float at[3], const float right[3], const float vel[3])
{
    if (!g_open) return;
    SDL_LockMutex(g_lock), memcpy(g_ear, at, 12), memcpy(g_right, right, 12), memcpy(g_vel, vel, 12), SDL_UnlockMutex(g_lock);
}
void sound_hold(int on) { g_hold = on; }

static void hear(const voice *v, float *to, float *pitch)         /* how loud on either side */
{
    float d[3], l = 0, side = 0, away = 0, x; int k;
    *pitch = v->pitch, to[0] = to[1] = !v->plain && g_hold ? 0 : v->loud * g_gain * .8f;
    if (!v->placed) return;
    for (k = 0; k < 3; k++) d[k] = v->pos[k] - g_ear[k], l += d[k] * d[k];
    for (l = sqrtf(l), k = 0; k < 3; k++) if (l > 1e-3f) side += d[k] / l * g_right[k], away += d[k] / l * (v->vel[k] - g_vel[k]);
    x = v->near / (l + v->near), x *= x, side = SDL_clamp(side, -1, 1), side = asinf(side) / 3.14159265f;      /* half on either side ahead and behind, all on one side beside the ear */
    to[0] *= x * sqrtf(.5f - side), to[1] *= x * sqrtf(.5f + side), *pitch *= SDL_clamp(343 / SDL_max(343 + away, 100), .5f, 2.f);
}
/* far quicker than it was recorded: the mean of what a frame passes over, else the highest tones come back as wrong ones */
static float passed(const sample *s, double at, float step)
{
    const int n = SDL_min(2 + (int)step, 16); float x = 0; int i;
    for (i = 0; i < n; i++) { double a = at + (double)step * i / n; int k; if (a >= s->n) a = fmod(a, s->n); k = (int)a, x += s->data[k] + (s->data[k + 1] - s->data[k]) * (float)(a - k); }
    return x / n;
}
void sound_instead(int which, const float *data, int n, int rate)
{
    static int first[SOUNDS], kept; static float b[SOUND_RATE]; char name[64]; int i, k, m;
    if (!g_open || which < 0 || which >= SOUNDS) return;
    if (!kept) memcpy(first, g_own, sizeof first), kept = 1;
    if (!data || n < 2 || rate < 1000) { g_own[which] = first[which]; return; }
    for (m = (int)SDL_min((Sint64)n * SOUND_RATE / rate, SOUND_RATE), i = 0; i < m; i++) { const double at = (double)i * rate / SOUND_RATE; k = SDL_min((int)at, n - 2), b[i] = data[k] + (data[k + 1] - data[k]) * (float)(at - k); }
    snprintf(name, sizeof name, "menu/%d/%d/%d", which, n, (int)(data[n / 3] * 1e6f));
    if ((i = sound_make(name, b, m)) >= 0) g_own[which] = i;
}
static void (*g_beside)(float *, int);
void sound_beside(void (*mix_)(float *, int)) { if (g_open) SDL_LockMutex(g_lock), g_beside = mix_, SDL_UnlockMutex(g_lock); }
static void mix(float *out, int n)
{
    int i, j;
    memset(out, 0, sizeof *out * 2 * n);
    for (i = 0; i < VOICES; i++) {
        voice *v = &g_v[i]; const sample *s; float to[2], add[2], pitch, step, more;
        if (!v->sample) continue;
        s = &g_s[v->sample - 1], hear(v, to, &pitch), step = pitch * s->rate / SOUND_RATE;
        if (v->now[0] < 0) v->now[0] = to[0], v->now[1] = to[1];         /* a blow is loud at once */
        if (!(v->step > 0)) v->step = step;
        if (to[0] + to[1] + v->now[0] + v->now[1] < 1e-4f) { if (i >= SOUND_KEPT) v->at += (double)step * n; else if (!(v->loud > 0)) v->sample = 0; else v->at = fmod(v->at + (double)step * n, s->n); if (v->at >= s->n) v->sample = 0; continue; }
        for (add[0] = (to[0] - v->now[0]) / n, add[1] = (to[1] - v->now[1]) / n, more = (step - v->step) / n, j = 0; j < n; j++) {
            int k = (int)v->at; float x;
            if (k >= s->n) { if (i >= SOUND_KEPT) { v->sample = 0; break; } v->at = fmod(v->at, s->n), k = (int)v->at; }
            x = s->data[k] + (s->data[k + 1] - s->data[k]) * (float)(v->at - k);
            if (v->step > 1 && i < SOUND_KEPT) x += (passed(s, v->at, v->step) - x) * SDL_min(v->step - 1, 1);
            out[2 * j] += x * v->now[0], out[2 * j + 1] += x * v->now[1], v->now[0] += add[0], v->now[1] += add[1], v->at += v->step, v->step += more;
        }
    }
    music_mix(out, n, !g_card);
    if (g_beside) g_beside(out, n);
    for (i = 0; i < 2 * n; i++) { const float x = fabsf(out[i]); if (x > .7f) out[i] = (out[i] < 0 ? -1 : 1) * (.7f + .3f * tanhf((x - .7f) / .3f)); }        /* never beyond 1, without a crack */
}
void sound_mix(float *stereo, int frames)
{
    if (!g_open) { memset(stereo, 0, sizeof *stereo * 2 * frames); return; }
    SDL_LockMutex(g_lock);
    for (; frames > 0; frames -= BIT, stereo += 2 * BIT) mix(stereo, SDL_min(frames, BIT));
    SDL_UnlockMutex(g_lock);
}
