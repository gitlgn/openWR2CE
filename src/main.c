/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - viewer for the sceneries of World Racing 2.
 *   openwr2ce [game folder] [--scenery Italien] [--weather 1..3] [--sky 1..] [--track 1..32] [--node n]
 *             [--at x y z yaw pitch] [--size WxH] [--reach metres] [--shot file.bmp] [--bench frames, with --shot]
 *             [--look original|modern|sum of the numbers in draw.h] */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"

static const char *const g_names[] = {"Italien", "Egypten", "Hawaii", "Miami", "HHeimRing", "Testcenter"};

static void view_from(draw_view *v, float yaw, float pitch)
{
    v->fwd[0] = sinf(yaw) * cosf(pitch), v->fwd[1] = sinf(pitch), v->fwd[2] = cosf(yaw) * cosf(pitch);
    v->right[0] = cosf(yaw), v->right[1] = 0, v->right[2] = -sinf(yaw);
    v->up[0] = -sinf(yaw) * sinf(pitch), v->up[1] = cosf(pitch), v->up[2] = -cosf(yaw) * sinf(pitch);
}
/* above a point of the track, looking along it */
static int stand(const wr2_scenery *s, int weather, int track, int node, draw_view *v, float *yaw, float *pitch)
{
    int n; wr2_node *t = wr2_load_track(s, weather, track, &n); const float *a, *b;
    if (!t) return 0;
    node = ((node % n) + n) % n, a = t[node].pos, b = t[(node + 3) % n].pos;
    v->eye[0] = a[0], v->eye[1] = a[1] + 25, v->eye[2] = a[2], *yaw = atan2f(b[0] - a[0], b[2] - a[2]), *pitch = -.04f;
    free(t);
    return 1;
}

/* ---- the game's folder: asked for once, kept in openwr2ce.ini beside the program */
static char g_folder[300]; static int g_asked;
static const char *beside(const char *name) { static char p[600]; const char *b = SDL_GetBasePath(); snprintf(p, sizeof p, "%s%s", b ? b : "", name); return p; }
static void remember(int write)
{
    if (write) { char t[400]; snprintf(t, sizeof t, "[openwr2ce]\nfolder=%s\n", g_folder), SDL_SaveFile(beside("openwr2ce.ini"), t, strlen(t)); }
    else { char *t = SDL_LoadFile(beside("openwr2ce.ini"), NULL), *a = t ? strstr(t, "folder=") : NULL; if (a) a[7 + strcspn(a + 7, "\r\n")] = 0, snprintf(g_folder, sizeof g_folder, "%s", a + 7); SDL_free(t); }
}
static void SDLCALL chosen(void *w, const char *const *list, int filter) { (void)w, (void)filter; if (list && list[0]) snprintf(g_folder, sizeof g_folder, "%s", list[0]), g_asked = 2; else g_asked = 3; }
static int ask(SDL_Window *w)
{
    SDL_Event e;
    SDL_SetWindowTitle(w, "openWR2CE - choose the folder of World Racing 2 (with Scenarios in it)");
    for (;;) {
        for (g_asked = 1, SDL_ShowOpenFolderDialog(chosen, NULL, w, NULL, false); g_asked == 1; SDL_Delay(10)) while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) return 0;
        if (g_asked == 3) return 0;
        if (wr2_is_game(g_folder)) return 1;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "openWR2CE", "This is not the folder of World Racing 2: there is no Scenarios in it.", w);
    }
}
/* quiet: tests must never open a window or a dialog, whatever else goes wrong */
static int stop(int quiet, const char *why) { fprintf(stderr, "%s\n", why); if (!quiet) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "openWR2CE", why, NULL); return 1; }
static int by_size(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

int main(int argc, char **argv)
{
    static wr2_scenery s; static wr2_grass grass; char why[300] = "", title[400]; const char *scen = "Italien", *shot = NULL; int quiet = SDL_getenv("OPENWR2CE_QUIET") != NULL, i, w = 1600, h = 900, bench = 0, weather = 1, sky = 1, track = 1, node = 0, placed = 0, missing, next = -1, look = 0, quit = 0, picture = 0, frames = 0;
    float yaw = 0, pitch = 0, speed = 300, seconds = 0, told = 0; double gpu = 0; draw_view v = {0}; draw_count c; SDL_Window *win = NULL; Uint64 t0;
    v.tan_y = .52f, v.reach = 14000, remember(0);
    for (i = 1; i < argc; i++) quiet |= !strcmp(argv[i], "--shot");
    for (i = 1; i < argc; i++) {
        const char *a = argv[i]; int left = argc - 1 - i;
        if (a[0] != '-') snprintf(g_folder, sizeof g_folder, "%s", a);
        else if (!strcmp(a, "--scenery") && left) scen = argv[++i];
        else if (!strcmp(a, "--weather") && left) weather = atoi(argv[++i]);
        else if (!strcmp(a, "--sky") && left) sky = atoi(argv[++i]);
        else if (!strcmp(a, "--track") && left) track = atoi(argv[++i]);
        else if (!strcmp(a, "--node") && left) node = atoi(argv[++i]);
        else if (!strcmp(a, "--reach") && left) v.reach = (float)atof(argv[++i]) * 10, v.reach = SDL_max(v.reach, 10);
        else if (!strcmp(a, "--shot") && left) shot = argv[++i];
        else if (!strcmp(a, "--look") && left) a = argv[++i], v.look = !strcmp(a, "original") ? LOOK_ORIGINAL : !strcmp(a, "modern") ? LOOK_MODERN : atoi(a) & LOOK_MODERN;
        else if (!strcmp(a, "--bench") && left) bench = atoi(argv[++i]), bench = SDL_clamp(bench, 0, 10000);
        else if (!strcmp(a, "--size") && left) { if (sscanf(argv[++i], "%dx%d", &w, &h) != 2 || w < 16 || h < 16 || w > 8192 || h > 8192) return stop(quiet, "--size WxH"); }
        else if (!strcmp(a, "--at") && left >= 5) { int k; for (k = 0; k < 3; k++) v.eye[k] = (float)atof(argv[++i]); yaw = (float)atof(argv[++i]), pitch = (float)atof(argv[++i]), placed = 1; }
        else { snprintf(why, sizeof why, "unknown: %s", a); return stop(quiet, why); }
    }
    if (quiet && !shot) return stop(1, "quiet: --shot is missing");
    if (!quiet) {
        if (!SDL_Init(SDL_INIT_VIDEO)) return stop(1, SDL_GetError());
        if (!(win = SDL_CreateWindow("openWR2CE", w, h, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY))) return stop(0, SDL_GetError());
        SDL_GetWindowSizeInPixels(win, &w, &h);
    }
    if (!wr2_is_game(g_folder)) { if (quiet || !ask(win)) return stop(1, "folder of World Racing 2 not found"); remember(1); }
    t0 = SDL_GetTicksNS();
    if (!wr2_load_scenery(g_folder, scen, weather, &s, why, sizeof why)) return stop(quiet, why);
    if (!draw_init(win, w, h, why, sizeof why)) return stop(quiet, why);
    wr2_load_grass(&s, weather, 4, &grass);
    if (!draw_scenery(g_folder, &s, &grass, &missing)) return stop(quiet, "the scenery does not fit into the graphics card");
    free(s.vert), free(s.index), free(grass.tuft), free(grass.cell);
    if (!s.nskies) return stop(quiet, "the scenery has no sky");
    sky = SDL_clamp(sky, 1, s.nskies) - 1;
    printf("%s V%d: %d triangles, %d objects, %d files missing, loaded in %.0f ms on %s\n", s.name, weather, s.npolys, s.nobjs, missing, (SDL_GetTicksNS() - t0) / 1e6, draw_card());
    if (!placed) for (i = 0; i < 32 && !stand(&s, weather, track, node, &v, &yaw, &pitch); i++) track = track % 32 + 1;
    if (shot) {
        view_from(&v, yaw, pitch);
        if (bench) {
            double *ms = calloc(bench + 2, sizeof *ms); int n = 0;
            for (i = 0; ms && i < bench + 2; i++) { draw_frame(&v, sky, &c); if (c.gpu_ms > 0) ms[n++] = c.gpu_ms; if (!draw_picture(NULL)) return stop(1, "the graphics card is lost"); }
            if (n) qsort(ms, n, sizeof *ms, by_size), printf("graphics card: median %.2f ms, slowest 5 %% from %.2f ms, %d frames of %dx%d\n", ms[n / 2], ms[n * 95 / 100], n, w, h);
            free(ms);
        }
        draw_frame(&v, sky, &c), printf("at %.0f %.0f %.0f %.3f %.3f: %d triangles, %d objects, %d calls\n", v.eye[0], v.eye[1], v.eye[2], yaw, pitch, c.triangles, c.objects, c.calls);
        return draw_picture(shot) ? 0 : stop(1, "picture not written");
    }
    t0 = SDL_GetTicksNS();
    while (!quit) {
        SDL_Event e; float dt, go; int k, wheel = 0; const bool *key; Uint64 t1;
        while (SDL_PollEvent(&e)) switch (e.type) {
        case SDL_EVENT_QUIT: quit = 1; break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: if (e.window.data1 > 0) w = e.window.data1, h = e.window.data2, draw_resize(w, h); break;
        case SDL_EVENT_MOUSE_WHEEL: wheel += e.wheel.y > 0 ? 1 : e.wheel.y < 0 ? -1 : 0; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: look = 1, SDL_SetWindowRelativeMouseMode(win, true); break;
        case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_WINDOW_FOCUS_LOST: if (look) look = 0, SDL_SetWindowRelativeMouseMode(win, false); break;
        case SDL_EVENT_MOUSE_MOTION: if (look) yaw += e.motion.xrel * .0025f, pitch = SDL_clamp(pitch - e.motion.yrel * .0025f, -1.55f, 1.55f); break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat) break;
            if (e.key.key == SDLK_ESCAPE) quit = 1;
            else if (e.key.scancode >= SDL_SCANCODE_1 && e.key.scancode <= SDL_SCANCODE_6) next = e.key.scancode - SDL_SCANCODE_1;
            else if (e.key.key == SDLK_V) weather = weather % 3 + 1, next = 9;
            else if (e.key.key == SDLK_H) sky = (sky + 1) % s.nskies;
            else if (e.key.key == SDLK_G) v.look = v.look ? LOOK_ORIGINAL : LOOK_MODERN;
            else if (e.key.key == SDLK_P) picture = 1;
            else if (e.key.key == SDLK_T) for (i = 0; i < 32; i++) { track = track % 32 + 1; if (stand(&s, weather, track, 0, &v, &yaw, &pitch)) break; }
            break;
        }
        if (next >= 0) {                                 /* another scenery: the program starts anew */
            char at[5][32], size[32], wt[8], lk[8]; const char *cmd[24]; SDL_Process *p; float f[5]; int n = 0;
#ifdef _WIN32
            cmd[n++] = beside("openwr2ce.exe");
#else
            cmd[n++] = beside("openwr2ce");
#endif
            snprintf(size, sizeof size, "%dx%d", w, h), snprintf(wt, sizeof wt, "%d", next == 9 ? weather : 1), snprintf(lk, sizeof lk, "%d", v.look);
            cmd[n++] = g_folder, cmd[n++] = "--scenery", cmd[n++] = next == 9 ? s.name : g_names[next], cmd[n++] = "--weather", cmd[n++] = wt, cmd[n++] = "--size", cmd[n++] = size, cmd[n++] = "--look", cmd[n++] = lk;
            memcpy(f, v.eye, 12), f[3] = yaw, f[4] = pitch;
            if (next == 9) for (cmd[n++] = "--at", k = 0; k < 5; k++) snprintf(at[k], sizeof at[k], "%.4f", f[k]), cmd[n++] = at[k];
            cmd[n] = NULL, next = -1;
            if ((p = SDL_CreateProcess(cmd, false))) SDL_DestroyProcess(p), quit = 1;
        }
        t1 = SDL_GetTicksNS(), dt = (t1 - t0) / 1e9f, dt = SDL_min(dt, .1f), t0 = t1, v.time += dt;
        if (wheel) speed *= powf(1.25f, (float)wheel), speed = SDL_clamp(speed, 10, 20000);
        view_from(&v, yaw, pitch), key = SDL_GetKeyboardState(NULL), go = speed * dt * (key[SDL_SCANCODE_LSHIFT] || key[SDL_SCANCODE_RSHIFT] ? 5 : 1);
        for (k = 0; k < 3; k++) v.eye[k] += go * ((key[SDL_SCANCODE_W] - key[SDL_SCANCODE_S]) * v.fwd[k] + (key[SDL_SCANCODE_D] - key[SDL_SCANCODE_A]) * v.right[k] + (k == 1) * (key[SDL_SCANCODE_E] - key[SDL_SCANCODE_Q]));
        if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) { SDL_Delay(50); continue; }
        draw_frame(&v, sky, &c), frames++, seconds += dt, gpu = c.gpu_ms;
        if (picture) { char p[64]; SDL_DateTime d; SDL_Time now; picture = 0, SDL_GetCurrentTime(&now), SDL_TimeToDateTime(now, &d, true), snprintf(p, sizeof p, "shot-%02d%02d%02d.bmp", d.hour, d.minute, d.second), draw_picture(p); }
        else if (!draw_show()) return stop(0, "the graphics card is lost");
        if (seconds - told > .5f) {
            snprintf(title, sizeof title, "openWR2CE - %s V%d, sky %d - %.0f fps, card %.1f ms, %d objects - WASD QE fly, mouse button look, wheel speed (%.0f m/s), Shift fast, 1-6 scenery, V weather, H sky, G graphics, T track, P picture",
                     s.name, weather, sky + 1, frames / (seconds - told), gpu, c.objects, speed / 10);
            SDL_SetWindowTitle(win, title), told = seconds, frames = 0;
        }
    }
    return 0;
}
