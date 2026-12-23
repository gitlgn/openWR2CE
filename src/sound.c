/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see sound.h */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <stdio.h>
#include "sound.h"
static struct { Uint8 *data; Uint32 size; SDL_AudioStream *stream; } g_s[SOUNDS]; static float g_gain = 1;

void sound_open(const char *game)
{
    static const char *const file[SOUNDS] = {"FrontEnd/Daten/Sfx/Click", "FrontEnd/Daten/Sfx/SelectMain", "FrontEnd/Daten/Sfx/StartRace", "Sounds/cd_go", "Sounds/cd_one", "Sounds/cd_two", "Sounds/cd_three", "Sounds/waypoint"}; char path[420]; int i; SDL_AudioSpec f; SDL_AudioDeviceID d;
    if (g_s[0].stream || !SDL_InitSubSystem(SDL_INIT_AUDIO) || !(d = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL))) return;
    for (i = 0; i < SOUNDS; i++) {
        snprintf(path, sizeof path, "%s/%s.wav", game, file[i]);
        if (!SDL_LoadWAV(path, &f, &g_s[i].data, &g_s[i].size)) { fprintf(stderr, "%s is missing or damaged\n", path); continue; }
        if ((g_s[i].stream = SDL_CreateAudioStream(&f, NULL)) && !SDL_BindAudioStream(d, g_s[i].stream)) SDL_DestroyAudioStream(g_s[i].stream), g_s[i].stream = NULL;
    }
}
void sound_volume(int percent) { const float v = SDL_clamp(percent, 0, 100) / 100.f; g_gain = v * v; }
void sound_play(int which)
{
    SDL_AudioStream *s = which >= 0 && which < SOUNDS ? g_s[which].stream : NULL;
    if (!s || g_gain <= 0) return;
    SDL_SetAudioStreamGain(s, g_gain), SDL_ClearAudioStream(s), SDL_PutAudioStreamData(s, g_s[which].data, (int)g_s[which].size), SDL_FlushAudioStream(s);
}
