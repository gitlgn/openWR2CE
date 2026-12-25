/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks the reader of films and the list of films, without a window or a sound card.
 * cl /O2 /Ideps\SDL3\include /Isrc tools\video.c src\video.c src\films.c deps\SDL3\lib\x64\SDL3.lib
 * or gcc -O2 -Isrc tools/video.c src/video.c src/films.c -lSDL3 -lm
 *   video all <folder> ...                   every .avi, .fli, .wmv below decoded completely, pictures and sound
 *   video films <wr2 or -> <nice2 or -> <nice1 or ->
 *   video bmp <clip> <seconds> <out.bmp>
 *   video start <clip> ...                   only the first 10 s, a jump forward and one back (long films)
 *   video damage <times> <scratch file> <clip> ...      random bytes changed or the end cut off */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "video.h"
#include "films.h"

static int faults;
static Uint32 rnd = 12345;
static Uint32 next(void) { return rnd ^= rnd << 13, rnd ^= rnd >> 17, rnd ^= rnd << 5; }

typedef struct { int pictures, bad, wrong; double sound, peak, rms; } result;
static void sound_for(video *v, int most /* frames, -1 = all */, result *r)
{
    static float s[2 * 4096];
    double sum = 0; long long all = 0; int n, i;
    while ((most < 0 || all < most) && (n = video_sound(v, s, 4096)) > 0) {
        for (i = 0; i < 2 * n; i++) {
            if (!(fabsf(s[i]) <= 1.01f)) r->wrong++;
            r->peak = fmax(r->peak, fabsf(s[i])), sum += s[i] * s[i];
        }
        all += n;
        if (all > (long long)VIDEO_RATE * 3600) { r->wrong++; break; }
    }
    r->sound = (double)all / VIDEO_RATE, r->rms = all ? sqrt(sum / (2. * all)) : 0;
}
static int decode(const char *path, result *r, char *why, int nwhy)
{
    video *v = video_open(path, why, nwhy);
    int i, n, fresh, w, h;
    memset(r, 0, sizeof *r);
    if (!v) return 0;
    video_size(v, &w, &h);
    n = (int)(video_length(v) * video_rate(v) + .5);
    for (i = 0; i < n; i++) {
        const unsigned char *p = video_at(v, (i + .5) / video_rate(v), &fresh);
        if (!p) { r->wrong++; break; }
        if (fresh) r->pictures++, r->wrong += p[4 * ((size_t)w * h) - 1] != 255;
    }
    video_at(v, video_length(v) + 1, NULL);
    r->wrong += !video_ended(v);
    r->bad = video_bad(v);
    sound_for(v, -1, r);
    video_close(v);
    return 1;
}
static int wanted(const char *s)
{
    const char *d = strrchr(s, '.');
    return d && (!SDL_strcasecmp(d, ".avi") || !SDL_strcasecmp(d, ".fli") || !SDL_strcasecmp(d, ".wmv"));
}
static void all(const char *dir)
{
    int i, count = 0, k, ok = 0, pictures = 0, bad = 0, silent = 0, apart = 0;
    char **list = SDL_GlobDirectory(dir, NULL, 0, &count);
    double seconds = 0;
    for (k = i = 0; list && i < count; i++) {
        char path[700], why[200]; result r;
        if (!wanted(list[i])) continue;
        snprintf(path, sizeof path, "%s/%s", dir, list[i]), k++;
        if (!decode(path, &r, why, sizeof why)) { printf("  %s: %s\n", list[i], why), faults++; continue; }
        video *v = video_open(path, why, sizeof why);
        const double len = video_length(v);
        seconds += len, silent += !video_has_sound(v);
        if (video_has_sound(v) && fabs(r.sound - len) > 1) printf("  %s: pictures %.1f s, sound %.1f s\n", list[i], len, r.sound), apart++;
        video_close(v);
        pictures += r.pictures, bad += r.bad;
        if (r.bad || r.wrong || !r.pictures) printf("  %s: %d pictures, %d bad, %d wrong\n", list[i], r.pictures, r.bad, r.wrong), faults++;
        else ok++;
    }
    SDL_free(list);
    printf("%s: %d clips, %d fine, %d pictures, %d bad, %.0f s, %d without sound, %d with sound and pictures over 1 s apart\n", dir, k, ok, pictures, bad, seconds, silent, apart);
    if (!k) faults++;
}
static int bmp(const char *path, double t, const char *out)
{
    char why[200]; int w, h;
    video *v = video_open(path, why, sizeof why);
    const unsigned char *p; SDL_Surface *s; int ok = 0;
    if (!v) return printf("%s: %s\n", path, why), 0;
    video_size(v, &w, &h);
    if ((p = video_at(v, t, NULL)) && (s = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, (void *)p, 4 * w))) ok = SDL_SaveBMP(s, out), SDL_DestroySurface(s);
    printf("%s: %dx%d, %.2f s, %.3f pictures a second, at %.2f %s\n", path, w, h, video_length(v), video_rate(v), t, ok ? "written" : "failed");
    video_close(v);
    return ok;
}
static void start(const char *path)
{
    char why[200]; int w, h, i, fresh, n = 0; result r = {0};
    Uint64 t0 = SDL_GetTicks();
    video *v = video_open(path, why, sizeof why);
    static float s[2 * VIDEO_RATE];
    const unsigned char *p = NULL;
    double half;
    if (!v) { printf("%s: %s\n", path, why), faults++; return; }
    video_size(v, &w, &h);
    printf("%s: %dx%d, %.1f s, %.3f a second, sound %d, opened in %d ms\n", path, w, h, video_length(v), video_rate(v), video_has_sound(v), (int)(SDL_GetTicks() - t0));
    t0 = SDL_GetTicks();
    for (i = 0; i < (int)(10 * video_rate(v)) && i < (int)(video_length(v) * video_rate(v)); i++) p = video_at(v, i / video_rate(v), &fresh), n += fresh;
    printf("  first 10 s: %d pictures in %d ms, picture %s\n", n, (int)(SDL_GetTicks() - t0), p ? "there" : "missing");
    if (!p || !n) faults++;
    t0 = SDL_GetTicks();
    sound_for(v, 10 * VIDEO_RATE, &r);
    printf("  its sound: %.1f s in %d ms, peak %.2f, rms %.3f, wrong %d\n", r.sound, (int)(SDL_GetTicks() - t0), r.peak, r.rms, r.wrong);
    half = video_length(v) / 2;
    t0 = SDL_GetTicks(), p = video_at(v, half, &fresh);
    printf("  jump to %.1f s: picture %s, fresh %d, %d ms\n", half, p ? "there" : "missing", fresh, (int)(SDL_GetTicks() - t0));
    if (!p || !fresh) faults++;
    video_sound_seek(v, half);
    t0 = SDL_GetTicks(), i = video_sound(v, s, VIDEO_RATE);
    printf("  sound there: %d frames in %d ms\n", i, (int)(SDL_GetTicks() - t0));
    if (video_has_sound(v) && i != VIDEO_RATE && half + 1 < video_length(v)) faults++;
    t0 = SDL_GetTicks(), p = video_at(v, 1, &fresh);
    printf("  back to 1 s: picture %s, fresh %d, %d ms\n", p ? "there" : "missing", fresh, (int)(SDL_GetTicks() - t0));
    if (!p || !fresh) faults++;
    video_close(v);
}
static void damage(int times, const char *scratch, const char *path)
{
    size_t size, n; int k, i, opened = 0;
    Uint8 *file = SDL_LoadFile(path, &size), *copy = file ? SDL_malloc(size) : NULL;
    if (!copy || size < 16) { printf("%s: not read\n", path), faults++; SDL_free(file), SDL_free(copy); return; }
    for (k = 0; k < times; k++) {
        char why[200]; result r;
        memcpy(copy, file, size), n = size;
        if (k % 4 == 3) n = next() % size;
        else for (i = 1 + next() % (k % 2 ? 8 : 400); i > 0; i--) {
            /* half of them in the head of the file, where the sizes stand */
            const size_t at = next() % (next() & 1 && n > 4096 ? 4096 : n);
            copy[at] = (next() & 3) ? (Uint8)next() : 0xff;
        }
        if (!SDL_SaveFile(scratch, copy, n)) { printf("cannot write %s\n", scratch), faults++; break; }
        opened += decode(scratch, &r, why, sizeof why);
    }
    printf("%s: %d damaged copies, %d still opened, no crash\n", path, k, opened);
    SDL_free(file), SDL_free(copy);
}
static void list(const char *wr2, const char *nice2, const char *nice1)
{
    films l = films_find(wr2, nice2, nice1);
    int i, k, n[FILM_GROUPS] = {0}, twice = 0, unopened = 0;
    for (i = 0; i < l.n; i++) {
        char why[200];
        video *v = video_open(l.f[i].path, why, sizeof why);
        if (!v) unopened++, printf("  %s: %s\n", l.f[i].path, why);
        video_close(v), n[l.f[i].group]++;
        for (k = 0; k < i; k++) twice += !SDL_strcasecmp(l.f[i].path, l.f[k].path);
        printf("  %d %-28.28s %-12s %4d  %s\n", l.f[i].game, films_group_name(l.f[i].group), l.f[i].name, l.f[i].said, l.f[i].title);
    }
    for (i = 0; i < FILM_GROUPS; i++) printf("%-30s %d\n", films_group_name(i), n[i]);
    printf("%d films, %d listed twice, %d not opened\n", l.n, twice, unopened);
    faults += twice + unopened + !l.n;
    if (nice2[0]) {
        static const char *const moment[] = {"pl1", "pl45", "pl8", "sieger", "looser", "spstar", "beend", "tipdtg", "allgem", "go", "m1|m23", "n2_intro"};
        for (i = 0; i < (int)SDL_arraysize(moment); i++) {
            const film *f = films_pick(&l, moment[i], 7);
            printf("pick %-10s %s\n", moment[i], f ? f->name : "none");
            faults += !f;
        }
        faults += films_pick(&l, "nothing", 1) != NULL;
    }
    films_free(&l);
}
int main(int argc, char **argv)
{
    int i;
    if (argc > 2 && !strcmp(argv[1], "all")) for (i = 2; i < argc; i++) all(argv[i]);
    else if (argc == 5 && !strcmp(argv[1], "films")) list(strcmp(argv[2], "-") ? argv[2] : "", strcmp(argv[3], "-") ? argv[3] : "", strcmp(argv[4], "-") ? argv[4] : "");
    else if (argc == 5 && !strcmp(argv[1], "bmp")) faults += !bmp(argv[2], atof(argv[3]), argv[4]);
    else if (argc > 2 && !strcmp(argv[1], "start")) for (i = 2; i < argc; i++) start(argv[i]);
    else if (argc > 4 && !strcmp(argv[1], "damage")) for (i = 4; i < argc; i++) damage(atoi(argv[2]), argv[3], argv[i]);
    else return printf("video all|films|bmp|start|damage ..., see the head of tools/video.c\n"), 2;
    if (faults) printf("%d faults\n", faults); else printf("all fine\n");
    return faults != 0;
}
