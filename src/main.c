/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - viewer for the sceneries of World Racing 2.
 *   openwr2ce [game folder] [--scenery Italien] [--weather 1..3] [--sky 1..] [--track 1..32] [--node n]
 *             [--at x y z yaw pitch] [--size WxH] [--reach metres] [--shot file.bmp] [--bench frames, with --shot]
 *             [--look original|modern|sum of the numbers in draw.h]
 *             [--nice2 folder of N.I.C.E. 2 --car name] [--car @name: one of World Racing 2] [--paint n] [--orbit degrees distance height]
 *             [--ease 0 .. 100: World Racing 2's cars from simulation to arcade]
 *             [--place x y z yaw: the car there] [--drive: sit in it] [--pilot seconds: it drives that long along the track before the picture] */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "wr2car.h"
#include "drive.h"
#include "nice2.h"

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
static char g_folder[300], g_nice2[300]; static int g_asked, g_ease = 50 /* 0 simulation .. 100 arcade */;       /* World Racing 2, N.I.C.E. 2 */
static const char *beside(const char *name) { static char p[600]; const char *b = SDL_GetBasePath(); snprintf(p, sizeof p, "%s%s", b ? b : "", name); return p; }
static void remember(int write)
{
    if (write) { char t[700]; snprintf(t, sizeof t, "[openwr2ce]\nfolder=%s\nnice2=%s\nease=%d\n", g_folder, g_nice2, g_ease), SDL_SaveFile(beside("openwr2ce.ini"), t, strlen(t)); }
    else { char *t = SDL_LoadFile(beside("openwr2ce.ini"), NULL), *a = t ? strstr(t, "\nfolder=") : NULL, *b = t ? strstr(t, "\nnice2=") : NULL, *q = t ? strstr(t, "\nease=") : NULL; if (q) g_ease = atoi(q + 6), g_ease = SDL_clamp(g_ease, 0, 100); if (a) snprintf(g_folder, sizeof g_folder, "%.*s", (int)strcspn(a + 8, "\r\n"), a + 8); if (b) snprintf(g_nice2, sizeof g_nice2, "%.*s", (int)strcspn(b + 7, "\r\n"), b + 7); SDL_free(t); }
}
static void SDLCALL chosen(void *into, const char *const *list, int filter) { (void)filter; if (list && list[0]) snprintf(into, sizeof g_folder, "%s", list[0]), g_asked = 2; else g_asked = 3; }
static int ask(SDL_Window *w, int nice2)
{
    SDL_Event e; char to[300] = "";
    SDL_SetWindowTitle(w, nice2 ? "openWR2CE - choose the folder of N.I.C.E. 2 (with Autos in it)" : "openWR2CE - choose the folder of World Racing 2 (with Scenarios in it)");
    for (;;) {
        for (g_asked = 1, SDL_ShowOpenFolderDialog(chosen, to, w, NULL, false); g_asked == 1; SDL_Delay(10)) while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) return 0;
        if (g_asked == 3) return 0;
        if (nice2 ? nice2_is_game(to) : wr2_is_game(to)) { memcpy(nice2 ? g_nice2 : g_folder, to, sizeof to); return 1; }
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "openWR2CE", nice2 ? "This is not the folder of N.I.C.E. 2: there are no cars in Autos." : "This is not the folder of World Racing 2: there is no Scenarios in it.", w);
    }
}
/* ---- a car that stands on the track */
static float g_at[3], g_ahead[3];     /* where the car stands and looks */
static car g_car; static int g_model[5]; static float g_orbit[3] = {145, 63, 19};        /* where to look at it from: degrees from its nose to the right, distance, height */
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static void unit(float *a) { float l = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); int i; for (i = 0; i < 3; i++) a[i] /= l; }
static int take_car(void)                                /* into the graphics card, before the scenery */
{
    int i, pic[32];
    for (i = 0; i < g_car.npictures; i++) pic[i] = draw_texture(&g_car.picture[i]);
    for (i = 0; i < g_car.nmeshes; i++) if ((g_model[i] = draw_model(&g_car.mesh[i], pic)) < 0) return 0;
    return 1;
}
/* all four wheels on the ground; v: a look at it from the side behind */
static int park(const wr2_scenery *s, int weather, int track, int node, draw_view *v, float *yaw, float *pitch)
{
    int n, i, k, r; wr2_node *t = wr2_load_track(s, weather, track, &n); float ax[3][3] = {{0}}, at[3], foot[4][3]; draw_thing g[5];
    if (!t) return 0;
    node = ((node % n) + n) % n;
    for (k = 0; k < 3; k++) at[k] = t[node].pos[k], ax[2][k] = t[(node + 2) % n].pos[k] - at[k];
    free(t), ax[2][1] = 0, unit(ax[2]), ax[1][1] = 1, cross(ax[1], ax[2], ax[0]);
    for (r = 0; r < 3; r++) {                            /* the ground under the wheels gives the slope, the slope moves the wheels */
        float a[3], b[3], down = 0;
        for (i = 0; i < 4; i++) {
            const float *w = g_car.wheel[i].at; float y, nn[3];
            for (k = 0; k < 3; k++) foot[i][k] = at[k] + ax[0][k] * w[0] + ax[2][k] * w[2];
            foot[i][1] += 3;
            if (wr2_ground(s, foot[i], &y, nn) && fabsf(y - foot[i][1]) < 40) foot[i][1] = y; else foot[i][1] -= 3;
        }
        for (k = 0; k < 3; k++) a[k] = foot[0][k] + foot[1][k] - foot[2][k] - foot[3][k], b[k] = foot[1][k] + foot[3][k] - foot[0][k] - foot[2][k];
        unit(a), unit(b), cross(a, b, ax[1]), unit(ax[1]), memcpy(ax[2], a, 12), cross(ax[1], ax[2], ax[0]), unit(ax[0]);
        for (i = 0; i < 4; i++) { const float *w = g_car.wheel[i].at; for (k = 0; k < 3; k++) down += ax[1][k] * (foot[i][k] - at[k] - ax[0][k] * w[0] - ax[2][k] * w[2]) / 4; }
        for (k = 0; k < 3; k++) at[k] += ax[1][k] * down;
    }
    memcpy(g_at, at, 12), memcpy(g_ahead, ax[2], 12);
    memset(g, 0, sizeof g), g[0].model = g_model[0];
    for (k = 0; k < 3; k++) for (g[0].at[k][3] = at[k], i = 0; i < 3; i++) g[0].at[k][i] = ax[i][k];
    for (r = 0; r < 4; r++) {
        const car_wheel *w = &g_car.wheel[r]; float up = 0;
        for (k = 0; k < 3; k++) up += ax[1][k] * (foot[r][k] - at[k]);
        up += w->radius, g[r + 1].model = g_model[w->mesh];
        for (k = 0; k < 3; k++) for (g[r + 1].at[k][3] = at[k] + ax[0][k] * w->at[0] + ax[1][k] * up + ax[2][k] * w->at[2], i = 0; i < 3; i++) g[r + 1].at[k][i] = ax[i][k] * (w->mirrored && !i ? -1 : 1);
    }
    draw_things(g, 5);
    if (v) { float d[3]; for (k = 0; k < 3; k++) v->eye[k] = at[k] + (ax[2][k] * cosf(g_orbit[0] / 57.29578f) + ax[0][k] * sinf(g_orbit[0] / 57.29578f)) * g_orbit[1] + (k == 1) * g_orbit[2], d[k] = at[k] + (k == 1) * 6 - v->eye[k]; *yaw = atan2f(d[0], d[2]), *pitch = atan2f(d[1], sqrtf(d[0] * d[0] + d[2] * d[2])); }
    return 1;
}
/* ---- driving: steps of the same length, the picture in between; the camera follows */
static ground *g_ground; static loose *g_loose; static drive_pose g_pose[2]; static float g_rest, g_wheel, g_cam_y, g_turned[2]; static int g_seen; static SDL_Gamepad *g_pad;
static void show_car(const drive_pose *p)
{
    draw_thing g[5]; float at[5][3][4]; int i;
    for (drive_things(p, &g_car, at), i = 0; i < 5; i++) g[i].model = g_model[i ? g_car.wheel[i - 1].mesh : 0], memcpy(g[i].at, at[i], sizeof g[i].at);
    draw_things(g, 5);
}
static void chase(const drive_pose *p, float dt /* < 0 = at once */, draw_view *v, float *yaw, float *pitch)
{
    static float behind; float want = atan2f(p->axis[2][0], p->axis[2][2]), way = remainderf(want - behind, 6.2831853f), k = dt < 0 ? 1 : 1 - expf(-dt * 5), q = dt < 0 ? 1 : 1 - expf(-dt * 12), a[3], b[3], far = 60 + SDL_min(fabsf(p->speed), 60) * .25f; ground_hit h; int i;
    if (p->axis[1][1] > .2f) behind += way * k;          /* not while it rolls over */
    g_cam_y += (p->pos[1] - g_cam_y) * q, want = behind + g_turned[0];
    for (i = 0; i < 3; i++) a[i] = p->pos[i];
    a[1] = SDL_clamp(g_cam_y, a[1] - 6, a[1] + 6) + 11;
    b[0] = a[0] - sinf(want) * far * cosf(g_turned[1]), b[2] = a[2] - cosf(want) * far * cosf(g_turned[1]), b[1] = a[1] + 9 + far * sinf(g_turned[1]);
    if (ground_ray(g_ground, a, b, &h) && h.kind != GROUND_THING) for (i = 0; i < 3; i++) b[i] = a[i] + (b[i] - a[i]) * h.t * .9f;
    memcpy(v->eye, b, 12), b[1] -= 6;
    if (ground_ray(g_ground, a, b, &h) && h.kind != GROUND_THING && h.normal[1] > .5f) v->eye[1] = a[1] + (b[1] - a[1]) * h.t + 6;     /* not into a slope behind the car */
    *yaw = atan2f(a[0] - v->eye[0], a[2] - v->eye[2]), *pitch = atan2f(a[1] - 1 - v->eye[1], hypotf(a[0] - v->eye[0], a[2] - v->eye[2]));
}
static int sit(wr2_scenery *s, const char *code, char *why, int nwhy)
{
    static const drive_input none; int i;
    if (!g_ground && !(g_ground = ground_make(s))) { snprintf(why, nwhy, "no memory for the ground"); return 0; }
    if (!g_loose && (g_loose = loose_make(s))) drive_loose(g_loose);
    if (!drive_start(g_ground, code[0] == '@' ? g_folder : g_nice2, code, why, nwhy)) return 0;
    for (drive_place(g_at, g_ahead), i = 0; i < DRIVE_RATE / 2; i++) drive_step(&none, &g_pose[1]);       /* until it stands on its springs */
     g_pose[0] = g_pose[1], g_rest = g_wheel = g_turned[0] = g_turned[1] = 0, g_cam_y = g_pose[1].pos[1];
    return 1;
}
static float stick(int axis) { float x = g_pad ? SDL_GetGamepadAxis(g_pad, axis) / 32767.f : 0, a = (fabsf(x) - .1f) / .85f; return a <= 0 ? 0 : x < 0 ? -SDL_min(a, 1) : SDL_min(a, 1); }
static void driver(drive_input *in, float dt)            /* keys turn the steering wheel gradually, as in opennice */
{
    const bool *key = SDL_GetKeyboardState(NULL); float pad = stick(SDL_GAMEPAD_AXIS_LEFTX), want, most;
    want = (float)((key[SDL_SCANCODE_RIGHT] || key[SDL_SCANCODE_D]) - (key[SDL_SCANCODE_LEFT] || key[SDL_SCANCODE_A]));
    most = dt * (want == 0 || want * g_wheel < 0 ? 6 : 3), want -= g_wheel, g_wheel += SDL_clamp(want, -most, most);
    in->steer = g_wheel != 0 ? g_wheel : pad, in->pedal = stick(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) - stick(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    if (key[SDL_SCANCODE_UP] || key[SDL_SCANCODE_W]) in->pedal = 1;
    if (key[SDL_SCANCODE_DOWN] || key[SDL_SCANCODE_S]) in->pedal = -1;
    in->handbrake = key[SDL_SCANCODE_SPACE] || (g_pad && SDL_GetGamepadButton(g_pad, SDL_GAMEPAD_BUTTON_SOUTH));
}
/* the car's folder after this one, in the order of the alphabet; "" = none, the way back to the empty road. A car of World Racing 2 has a @ before its name */
static void next_car(char *code, int size, int own)
{
    char dir[600], best[32] = ""; const char *now = own ? code + (code[0] == '@') : code; char **l; int i, n = 0;
    if (own != (code[0] == '@')) now = "";
    snprintf(dir, sizeof dir, "%s/Autos", own ? g_folder : g_nice2);
    if ((l = SDL_GlobDirectory(dir, NULL, 0, &n))) for (i = 0; i < n; i++) if (strlen(l[i]) + 1 < sizeof best && !strpbrk(l[i], "/\\.") && SDL_strcasecmp(l[i], now) > 0 && (!best[0] || SDL_strcasecmp(l[i], best) < 0)) snprintf(best, sizeof best, "%s", l[i]);
    SDL_free(l), snprintf(code, size, "%s%s", own && best[0] ? "@" : "", best);
}
static int load_car(const char *code, int paint, char *why, int nwhy) { return code[0] == '@' ? wr2_load_car(g_folder, code + 1, paint, &g_car, why, nwhy) : nice2_load_car(g_nice2, code, paint, &g_car, why, nwhy); }
/* quiet: tests must never open a window or a dialog, whatever else goes wrong */
static int stop(int quiet, const char *why) { fprintf(stderr, "%s\n", why); if (!quiet) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "openWR2CE", why, NULL); return 1; }
static int by_size(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

int main(int argc, char **argv)
{
    static wr2_scenery s; static wr2_grass grass; char why[300] = "", title[400]; const char *scen = "Italien", *shot = NULL; int quiet = SDL_getenv("OPENWR2CE_QUIET") != NULL, i, w = 1600, h = 900, bench = 0, weather = 1, sky = 1, track = 1, node = 0, placed = 0, missing, next = -1, paint = 0, fresh = 0 /* look at the car that comes, do not stay */, look = 0, quit = 0, picture = 0, frames = 0, driving = 0, there = 0, pilot = 0;
    float back[6], yaw = 0, pitch = 0, speed = 300, seconds = 0, told = 0; double gpu = 0; char code[32] = ""; draw_view v = {0}; draw_count c; SDL_Window *win = NULL; Uint64 t0;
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
        else if (!strcmp(a, "--nice2") && left) snprintf(g_nice2, sizeof g_nice2, "%s", argv[++i]);
        else if (!strcmp(a, "--car") && left) snprintf(code, sizeof code, "%s", argv[++i]);
        else if (!strcmp(a, "--paint") && left) paint = atoi(argv[++i]);
        else if (!strcmp(a, "--orbit") && left >= 3) { int k; for (k = 0; k < 3; k++) g_orbit[k] = (float)atof(argv[++i]); }
        else if (!strcmp(a, "--place") && left >= 4) { int k; float f; for (k = 0; k < 3; k++) g_at[k] = (float)atof(argv[++i]); f = (float)atof(argv[++i]), g_ahead[0] = sinf(f), g_ahead[2] = cosf(f), there = 1; }
        else if (!strcmp(a, "--ease") && left) g_ease = atoi(argv[++i]), g_ease = SDL_clamp(g_ease, 0, 100);
        else if (!strcmp(a, "--drive")) driving = 1;
        else if (!strcmp(a, "--pilot") && left) pilot = atoi(argv[++i]), pilot = SDL_clamp(pilot, 0, 3600), driving = 1;
        else if (!strcmp(a, "--shot") && left) shot = argv[++i];
        else if (!strcmp(a, "--look") && left) a = argv[++i], v.look = !strcmp(a, "original") ? LOOK_ORIGINAL : !strcmp(a, "modern") ? LOOK_MODERN : atoi(a) & LOOK_MODERN;
        else if (!strcmp(a, "--bench") && left) bench = atoi(argv[++i]), bench = SDL_clamp(bench, 0, 10000);
        else if (!strcmp(a, "--size") && left) { if (sscanf(argv[++i], "%dx%d", &w, &h) != 2 || w < 16 || h < 16 || w > 8192 || h > 8192) return stop(quiet, "--size WxH"); }
        else if (!strcmp(a, "--at") && left >= 5) { int k; for (k = 0; k < 3; k++) v.eye[k] = (float)atof(argv[++i]); yaw = (float)atof(argv[++i]), pitch = (float)atof(argv[++i]), placed = 1; }
        else { snprintf(why, sizeof why, "unknown: %s", a); return stop(quiet, why); }
    }
    drive_ease(g_ease / 100.f);
    if (quiet && !shot) return stop(1, "quiet: --shot is missing");
    if (!quiet) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return stop(1, SDL_GetError());
        if (!(win = SDL_CreateWindow("openWR2CE", w, h, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY))) return stop(0, SDL_GetError());
        SDL_GetWindowSizeInPixels(win, &w, &h);
    }
    if (!wr2_is_game(g_folder)) { if (quiet || !ask(win, 0)) return stop(1, "folder of World Racing 2 not found"); remember(1); }
    t0 = SDL_GetTicksNS();
    if (!wr2_load_scenery(g_folder, scen, weather, &s, why, sizeof why)) return stop(quiet, why);
    if (!draw_init(win, w, h, why, sizeof why)) return stop(quiet, why);
    wr2_load_grass(&s, weather, 4, &grass);
    while (code[0] && !load_car(code, paint, why, sizeof why)) { if (quiet) return stop(1, why); fprintf(stderr, "%s\n", why), next_car(code, sizeof code, code[0] == '@'), paint = 0; }
    if (code[0] && !take_car()) return stop(quiet, "the car does not fit into the graphics card");
    if (!draw_scenery(g_folder, &s, &grass, &missing)) return stop(quiet, "the scenery does not fit into the graphics card");
    free(grass.tuft), free(grass.cell);
    if (!s.nskies) return stop(quiet, "the scenery has no sky");
    sky = SDL_clamp(sky, 1, s.nskies) - 1;
    printf("%s V%d: %d triangles, %d objects, %d files missing, loaded in %.0f ms on %s\n", s.name, weather, s.npolys, s.nobjs, missing, (SDL_GetTicksNS() - t0) / 1e6, draw_card());
    memcpy(back, g_at, 12), memcpy(back + 3, g_ahead, 12);
    for (i = 0; i < 32 && !(code[0] ? park(&s, weather, track, node, placed ? NULL : &v, &yaw, &pitch) : placed || stand(&s, weather, track, node, &v, &yaw, &pitch)); i++) track = track % 32 + 1;
    if (there) { memcpy(g_at, back, 12), memcpy(g_ahead, back + 3, 12); if (code[0] && !driving && sit(&s, code, why, sizeof why)) show_car(&g_pose[1]); }
    if (driving && !code[0]) driving = 0;
    if (driving && !there && !g_ahead[0] && !g_ahead[2]) driving = 0;    /* no track to stand on */
    if (driving && !sit(&s, code, why, sizeof why)) { if (quiet) return stop(1, why); fprintf(stderr, "%s\n", why), driving = 0; }
    if (driving && pilot && shot) {
        int n, k; wr2_node *way = wr2_load_track(&s, weather, track, &n); drive_pilot d; drive_input in = {0};
        if (!way) return stop(quiet, "no such track");
        for (drive_pilot_start(&d, way, n, &g_pose[1]), k = 0; k < pilot * DRIVE_RATE; k++) drive_pilot_think(&d, &g_pose[1], &in), drive_step(&in, &g_pose[1]), chase(&g_pose[1], 1.f / DRIVE_RATE, &v, &yaw, &pitch);
        free(way), printf("driven %d s: at %.0f %.0f %.0f, %.0f km/h, gear %d, put back %d times\n", pilot, g_pose[1].pos[0], g_pose[1].pos[1], g_pose[1].pos[2], g_pose[1].speed * 3.6f, g_pose[1].gear, g_pose[1].resets - 1);
    }
    if (driving) { if (g_loose) loose_show(g_loose, 1); show_car(&g_pose[1]); if (!placed) { if (!pilot) chase(&g_pose[1], -1, &v, &yaw, &pitch); } }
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
        SDL_Event e; float dt, go; int k, wheel = 0; const bool *key; Uint64 t1; char gear[12], mode[40];
        while (SDL_PollEvent(&e)) switch (e.type) {
        case SDL_EVENT_QUIT: quit = 1; break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: if (e.window.data1 > 0) w = e.window.data1, h = e.window.data2, draw_resize(w, h); break;
        case SDL_EVENT_MOUSE_WHEEL: wheel += e.wheel.y > 0 ? 1 : e.wheel.y < 0 ? -1 : 0; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: look = 1, SDL_SetWindowRelativeMouseMode(win, true); break;
        case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_WINDOW_FOCUS_LOST: if (look) look = 0, g_turned[0] = g_turned[1] = 0, SDL_SetWindowRelativeMouseMode(win, false); break;
        case SDL_EVENT_MOUSE_MOTION: if (look) { if (driving) g_turned[0] += e.motion.xrel * .004f, g_turned[1] = SDL_clamp(g_turned[1] + e.motion.yrel * .004f, -.1f, 1.3f); else yaw += e.motion.xrel * .0025f, pitch = SDL_clamp(pitch - e.motion.yrel * .0025f, -1.55f, 1.55f); } break;
        case SDL_EVENT_GAMEPAD_ADDED: if (!g_pad) g_pad = SDL_OpenGamepad(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_REMOVED: if (g_pad && e.gdevice.which == SDL_GetGamepadID(g_pad)) SDL_CloseGamepad(g_pad), g_pad = NULL; break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN: if (driving && e.gbutton.button == SDL_GAMEPAD_BUTTON_NORTH) drive_back(); break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat) break;
            if (e.key.key == SDLK_ESCAPE) quit = 1;
            else if (e.key.scancode >= SDL_SCANCODE_1 && e.key.scancode <= SDL_SCANCODE_6) next = e.key.scancode - SDL_SCANCODE_1;
            else if (e.key.key == SDLK_V) weather = weather % 3 + 1, next = 9;
            else if (e.key.key == SDLK_H) sky = (sky + 1) % s.nskies;
            else if (e.key.key == SDLK_G) v.look = v.look ? LOOK_ORIGINAL : LOOK_MODERN;
            else if (e.key.key == SDLK_P) picture = 1;
            else if (e.key.key == SDLK_M && code[0] == '@') g_ease = g_ease < 25 ? 50 : g_ease < 75 ? 100 : 0, drive_ease(g_ease / 100.f), remember(1), told = 0;
            else if (e.key.key == SDLK_R && driving) drive_back();
            else if ((e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) && code[0]) {
                if (driving) driving = 0, memcpy(g_at, g_pose[1].pos, 12), memcpy(g_ahead, g_pose[1].axis[2], 12), there = 1, show_car(&g_pose[1]);
                else if (g_ahead[0] || g_ahead[2]) { if ((driving = sit(&s, code, why, sizeof why))) chase(&g_pose[1], -1, &v, &yaw, &pitch); else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "openWR2CE", why, win); }
            }
            else if (e.key.key == SDLK_T) for (i = 0; i < 32; i++) { track = track % 32 + 1; node = 0; if (code[0] ? park(&s, weather, track, 0, &v, &yaw, &pitch) : stand(&s, weather, track, 0, &v, &yaw, &pitch)) { there = 0; if (driving && !(driving = sit(&s, code, why, sizeof why))) fprintf(stderr, "%s\n", why); if (driving) chase(&g_pose[1], -1, &v, &yaw, &pitch); break; } }
            else if (e.key.key == SDLK_C || e.key.key == SDLK_X || (e.key.key == SDLK_L && code[0]) || e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) {
                int own = e.key.key == SDLK_X || (code[0] == '@' && e.key.key == SDLK_L);
                if (!own && !nice2_is_game(g_nice2) && !(ask(win, 1) && (remember(1), 1))) break;
                if (e.key.key == SDLK_L) paint = (paint + 1) % SDL_max(g_car.npaints, 1); else { fresh = !code[0], paint = 0, next_car(code, sizeof code, own); }
                if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) driving = 1;       /* no car yet: fetch one and sit in it */
                next = 9;
            }
            break;
        }
        if (next >= 0) {                                 /* another scenery: the program starts anew */
            char at[5][32], pl[4][32], size[32], wt[8], lk[8], tr[12], nd[12], pt[12]; const char *cmd[48]; SDL_Process *p; float f[5]; int n = 0;
#ifdef _WIN32
            cmd[n++] = beside("openwr2ce.exe");
#else
            cmd[n++] = beside("openwr2ce");
#endif
            snprintf(size, sizeof size, "%dx%d", w, h), snprintf(wt, sizeof wt, "%d", next == 9 ? weather : 1), snprintf(lk, sizeof lk, "%d", v.look);
            cmd[n++] = g_folder, cmd[n++] = "--scenery", cmd[n++] = next == 9 ? s.name : g_names[next], cmd[n++] = "--weather", cmd[n++] = wt, cmd[n++] = "--size", cmd[n++] = size, cmd[n++] = "--look", cmd[n++] = lk;
            memcpy(f, v.eye, 12), f[3] = yaw, f[4] = pitch;
            if (code[0]) snprintf(pt, sizeof pt, "%d", paint), cmd[n++] = "--car", cmd[n++] = code, cmd[n++] = "--paint", cmd[n++] = pt;
            if (next == 9) snprintf(tr, sizeof tr, "%d", track), snprintf(nd, sizeof nd, "%d", node), cmd[n++] = "--track", cmd[n++] = tr, cmd[n++] = "--node", cmd[n++] = nd;
            if (next == 9 && !fresh && !driving) for (cmd[n++] = "--at", k = 0; k < 5; k++) snprintf(at[k], sizeof at[k], "%.4f", f[k]), cmd[n++] = at[k];
            if (next == 9 && code[0] && (driving || there) && !fresh) {
                float q[4]; memcpy(q, driving ? g_pose[1].pos : g_at, 12), q[3] = driving ? atan2f(g_pose[1].axis[2][0], g_pose[1].axis[2][2]) : atan2f(g_ahead[0], g_ahead[2]);
                for (cmd[n++] = "--place", k = 0; k < 4; k++) snprintf(pl[k], sizeof pl[k], "%.4f", q[k]), cmd[n++] = pl[k];
            }
            if (driving) cmd[n++] = "--drive";
            cmd[n] = NULL, next = -1;
            if ((p = SDL_CreateProcess(cmd, false))) SDL_DestroyProcess(p), quit = 1;
        }
        t1 = SDL_GetTicksNS(), dt = (t1 - t0) / 1e9f, dt = SDL_min(dt, .1f), t0 = t1, v.time += dt;
        if (wheel) speed *= powf(1.25f, (float)wheel), speed = SDL_clamp(speed, 10, 20000);
        if (driving) {
            drive_input in; drive_pose p;
            for (driver(&in, dt), g_rest += dt * DRIVE_RATE; g_rest >= 1; g_rest--) g_pose[0] = g_pose[1], drive_step(&in, &g_pose[1]);
            drive_between(&g_pose[0], &g_pose[1], g_rest, &p), show_car(&p); if (g_loose) loose_show(g_loose, g_rest);
            if (p.resets != g_seen) g_seen = p.resets, g_cam_y = p.pos[1], chase(&p, -1, &v, &yaw, &pitch); else chase(&p, dt, &v, &yaw, &pitch);
        }
        view_from(&v, yaw, pitch), key = SDL_GetKeyboardState(NULL), go = driving ? 0 : speed * dt * (key[SDL_SCANCODE_LSHIFT] || key[SDL_SCANCODE_RSHIFT] ? 5 : 1);
        for (k = 0; k < 3; k++) v.eye[k] += go * ((key[SDL_SCANCODE_W] - key[SDL_SCANCODE_S]) * v.fwd[k] + (key[SDL_SCANCODE_D] - key[SDL_SCANCODE_A]) * v.right[k] + (k == 1) * (key[SDL_SCANCODE_E] - key[SDL_SCANCODE_Q]));
        if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) { SDL_Delay(50); continue; }
        draw_frame(&v, sky, &c), frames++, seconds += dt, gpu = c.gpu_ms;
        if (picture) { char p[64]; SDL_DateTime d; SDL_Time now; picture = 0, SDL_GetCurrentTime(&now), SDL_TimeToDateTime(now, &d, true), snprintf(p, sizeof p, "shot-%02d%02d%02d.bmp", d.hour, d.minute, d.second), draw_picture(p); }
        else if (!draw_show()) return stop(0, "the graphics card is lost");
        if (seconds - told > (driving ? .2f : .5f)) {
            if (driving) snprintf(gear, sizeof gear, "%d", g_pose[1].gear), snprintf(mode, sizeof mode, code[0] == '@' ? "%s (M) - " : "", g_ease < 25 ? "simulation" : g_ease < 75 ? "middle" : "arcade"), snprintf(title, sizeof title, "%s - %.0f km/h, gear %s - %s%s V%d - %.0f fps, card %.1f ms - arrows or WASD, Space handbrake, R back on the road, mouse button look, Enter get out, T track, C car, X WR2 car, L paint, 1-6 scenery, V weather, H sky, G graphics, P picture",
                                  g_car.title, fabsf(g_pose[1].speed) * 3.6f, g_pose[1].gear < 0 ? "R" : gear, mode, s.name, weather, frames / (seconds - told), gpu);
            else snprintf(title, sizeof title, "openWR2CE - %s - %s V%d, sky %d - %.0f fps, card %.1f ms, %d objects - Enter drive, WASD QE fly, mouse button look, wheel speed (%.0f m/s), Shift fast, 1-6 scenery, V weather, H sky, G graphics, T track, C car, X WR2 car, L paint, P picture",
                          g_car.title[0] ? g_car.title : "no car", s.name, weather, sky + 1, frames / (seconds - told), gpu, c.objects, speed / 10);
            SDL_SetWindowTitle(win, title), told = seconds, frames = 0;
        }
    }
    return 0;
}
