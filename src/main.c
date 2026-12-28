/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - viewer for the sceneries of World Racing 2.
 *   openwr2ce [game folder] [--scenery Italien] [--weather 1..3] [--sky 1..] [--track 1..32] [--node n]
 *             [--at x y z yaw pitch] [--size WxH] [--reach metres] [--shot file.bmp] [--bench frames, with --shot] [--walk frames dm, with --shot: so many more pictures, file.bmp.000 and on, the camera so far ahead from one to the next at 60 a second]
 *             [--look original|modern|sum of the numbers in draw.h]
 *             [--nice2 folder of N.I.C.E. 2 --car name] [--car @name: one of World Racing 2] [--paint n] [--orbit degrees distance height]
 *             [--ease 0 .. 100: World Racing 2's cars from simulation to arcade]
 *             [--damage 0 nothing breaks, 1 World Racing 2's cars do as in the original, 2 with more show] [--frail 0: those of N.I.C.E. 2 do not break] [--nitro % in the tank]
 *             [--soil percent: so dirty the cars are, --engine percent: so broken yours is, both with --shot]
 *             [--ram m/s: with --blind, head-on into a car of the traffic]
 *             [--traffic percent of World Racing 2's number of cars on the streets, 0 = none]
 *             [--street n: with --shot, a look at this car of the traffic]
 *             [--pipes: with --blind and --shot, the exhaust flames always on and large, seen from close behind; says how many pipes the car has]
 *             [--flames 0 the original's, 1 jet, 2 like a real car, 3 blue: at the exhaust, modern look] [--blur 0 none, 1 light, 2 strong: motion blur] [--rays 0 none, 1 shadows and light, 2 mirrors too: ray tracing] [--rain 0 dry, 1 light, 2 heavy, 3 changing, 4 coming, 5 clearing, 6 snow] [--wet 0|1: a wet road holds less] [--lot the number it changes by[:s it is already under way]] [--glass 0|1: drops on the glass before the eye]
 *             [--tune gears:springs:dampers:bars:lock:brakes, each -5 .. 5, :tyres 0 by the weather, 1 road, 2 rain, 3 snow]
 *             [--aids 0 | 1 | 2 brake assist, + 10 no traction control, + 100 all wheels driven] [--signals 1 horn + 2 headlights + 4 left + 8 right]
 *             [--rivals 0 .. 7: World Racing 2's cars like yours race you] [--strength 40 .. 100 percent, or 0 = as in the original: rubber band and more grip]
 *             [--career n[:k]: race k of mission n of the career, open or not; nothing of it is written]
 *             [--place x y z yaw: the car there] [--drive: sit in it] [--pilot seconds: it drives that long along the track before the picture]
 *             [--blind seconds steer: then so long at full throttle with the wheel held there, -1 .. 1; with an h behind it the handbrake is pulled for the first half second, with an n nitro burns after two, with a b it brakes in the last second, with an r all the time = drives backwards] [--wav file: what is to be heard meanwhile] */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dents.h"
#include "crash.h"
#include "drift.h"
#include "tricks.h"
#include "judge.h"
#include "moment.h"
#include "movers.h"
#include "folders.h"
#include "noise.h"
#include "draw.h"
#include "night.h"
#include "photo.h"
#include "wr2car.h"
#include "drive.h"
#include "adapt.h"
#include "log.h"
#include "find.h"
#include "version.h"
#include "arms.h"
#include "armlook.h"
#include "armshape.h"
#include "nice2.h"
#include "lan.h"
#include "lobby.h"
#include "menu.h"
#include "world.h"
#include "nice1/nice1.h"
#include "guests.h"
#include "race.h"
#include "traffic.h"
#include "gates.h"
#include "sound.h"
#include "music.h"
#include "camera.h"
#include "campaign.h"
#include "media.h"
#include "more.h"
#include "wr2rest.h"
#include "n2grass.h"
#include "n2pits.h"
#include "pages.h"
#include "controls.h"
#include "feel.h"
#include "film.h"
#define RIVALS (DRIVE_CARS - 1)

static const wr2_scenery *g_place;                       /* the one that is there */
static const char *const g_names[] = {"Italien", "Egypten", "Hawaii", "Miami", "HHeimRing", "Testcenter"};

static struct { int on; float yaw, pitch, right[3], up[3]; } g_tilted;            /* the last view from the car: that one leans with it */
static struct { float eye[3], fwd[3], right[3], up[3], tan_y; } g_sight;      /* where the picture is looking */
static void hang(const draw_view *v);
static void view_from(draw_view *v, float yaw, float pitch)
{
    v->fwd[0] = sinf(yaw) * cosf(pitch), v->fwd[1] = sinf(pitch), v->fwd[2] = cosf(yaw) * cosf(pitch);
    v->right[0] = cosf(yaw), v->right[1] = 0, v->right[2] = -sinf(yaw);
    v->up[0] = -sinf(yaw) * sinf(pitch), v->up[1] = cosf(pitch), v->up[2] = -cosf(yaw) * sinf(pitch);
    if (g_tilted.on && yaw == g_tilted.yaw && pitch == g_tilted.pitch) memcpy(v->right, g_tilted.right, 12), memcpy(v->up, g_tilted.up, 12);
    memcpy(g_sight.eye, v->eye, 12), memcpy(g_sight.fwd, v->fwd, 12), memcpy(g_sight.right, v->right, 12), memcpy(g_sight.up, v->up, 12), g_sight.tan_y = v->tan_y, hang(v);
}
/* the same thing keeps its number from frame to frame (draw.h): the cars, the traffic, what swings on a car, what lies about, the arrow */
enum { ID_CARS = 1, ID_TRAFFIC = ID_CARS + 5 * DRIVE_CARS, ID_PARTS = ID_TRAFFIC + 5 * TRAFFIC_MOST, ID_DRIVERS = ID_PARTS + CAR_JOINTS * DRIVE_CARS, ID_BITS = ID_DRIVERS + 2 * DRIVE_CARS, ID_ARROW = ID_BITS + CRASH_BITS, ID_OVER, ID_COUNT };
SDL_COMPILE_TIME_ASSERT(ids, (int)ID_COUNT <= (int)DRAW_IDS);
/* the arrow to the gate, as in the original (0x4dce36): it hangs 2 dm before the eye and .8 above its line of sight, .005 times as large as the model, upright, and points from the car to the gate.
 * Here HANG times as far and as large, which looks the same: we draw nothing so near. Our calm camera has a narrower lens: the same place in the picture */
#define HANG 2.f
static float g_hang[3]; static int g_hangs;
static void hang(const draw_view *v)
{
    const float k = HANG * (camera_ours ? v->tan_y / .75f : 1), *z = g_hang, l = hypotf(z[0], z[2]); float at[3][4]; int i;
    if (!g_hangs || l < 1e-4f) return;
    { const float x[3] = {z[2] / l, 0, -z[0] / l}, y[3] = {z[1] * x[2], z[2] * x[0] - z[0] * x[2], -z[1] * x[0]};
    for (i = 0; i < 3; i++) at[i][0] = x[i] * .005f * k, at[i][1] = y[i] * .005f * k, at[i][2] = z[i] * .005f * k, at[i][3] = v->eye[i] + v->up[i] * .8f * k + v->fwd[i] * 2 * HANG; }
    draw_hang(ID_ARROW, at);
}
/* above a point of the track, looking along it */
static int stand(const wr2_scenery *s, int weather, int track, int node, draw_view *v, float *yaw, float *pitch)
{
    int n; wr2_node *t = world_track(s, weather, track, &n); const float *a, *b;
    if (!t) return 0;
    node = ((node % n) + n) % n, a = t[node].pos, b = t[(node + 3) % n].pos;
    v->eye[0] = a[0], v->eye[1] = a[1] + 25, v->eye[2] = a[2], *yaw = atan2f(b[0] - a[0], b[2] - a[2]), *pitch = -.04f;
    free(t);
    return 1;
}

/* ---- the game's folder: asked for once, kept in openwr2ce.ini beside the program */
static char g_folder[300], g_nice2[300], g_nice1[300] /* "" = as nice1.c finds it */; static int g_asked, g_ease = 100 /* as in the original. */ /* 0 simulation .. 100 arcade */, g_strength = 80 /* of the opponents; 0 = as in the original */;       /* World Racing 2, N.I.C.E. 2 */
static const char *beside(const char *name) { static char p[600]; const char *b = SDL_GetBasePath(); snprintf(p, sizeof p, "%s%s", b ? b : "", name); return p; }
static struct { int extra[EXTRAS] /* EXTRA_... of menu.h */; int flames /* 0 .. 3 of effects_jet: how those of the exhaust look in the modern picture */, engines /* cars of N.I.C.E. sound like themselves */, arms /* weapons in single races */, slick /* a wet road holds less */, alike /* opponents of the same class */; char scenery[32], car[32]; int track, weather, rivals, modern, paint, sound, laps, dials, damage /* 0 = nothing breaks, 1 = as the original, 2 = more of it */, nitro, traffic, arrows, map, ideal, music, tunes /* MUSIC_... */, rain /* WEATHER_... */, glass, blur, rays /* 0 none, 1 shadows and light, 2 mirrors too */, full /* the whole screen */, inner /* % */, off /* LOOK_ bits */, view /* VIEW_... */, gears /* 0 by themselves, 1 by hand, 2 reverse too */, ghost /* 0 off, 1 when alone, 2 always */, mirror, miles, retro, tricks /* 0 off, 1 forgiving, 2 as in the original */, things /* of the track */, knock /* knock-out */, aid, loose, plus /* as in drive_input */, names /* of the opponents */; int others, delta, frail /* N.I.C.E. 2's cars break as well */; } g_last = {.extra = {[EXTRA_INTRO] = 1, [EXTRA_WATCH] = 1, [EXTRA_TIPS] = 1}, .flames = 2, .engines = 1, .alike = 1, .scenery = "Italien", .track = 1, .weather = 2, .rivals = 3, .sound = 75, .laps = 3, .dials = 1, .damage = 2, .traffic = 70, .arrows = GUIDE_CLASSIC, .map = 1, .music = 50, .tunes = MUSIC_WR2, .rain = WEATHER_DRY, .glass = 1, .blur = 1, .rays = 2, .inner = 100, .view = VIEW_NEAR, .plus = 1, .ghost = 1, .tricks = 1, .things = 1, .names = 1, .delta = 1, .frail = 1};      /* what was chosen in the menu, and the look */
static int lesser(int look) { draw_inner(g_last.inner / 100.f); return look & ~g_last.off & ~(g_last.blur ? 0 : LOOK_BLUR) & ~(g_last.rays > 1 ? 0 : g_last.rays ? LOOK_RAY_MIRROR : LOOK_RAYS); }      /* without what is switched off */
static int g_small[2];                                   /* the window's size while it does not fill the screen */
/* the whole screen or a window. Without a change of the screen's own resolution: as fast, and Alt+Tab stays quick */
static void whole(SDL_Window *win, int full)
{
    if (!win) return;
    if (full && !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)) SDL_GetWindowSize(win, &g_small[0], &g_small[1]);
    if (!SDL_SetWindowFullscreen(win, full != 0)) fprintf(stderr, "full screen: %s\n", SDL_GetError()); else g_last.full = full != 0;
}
static int look_of(int modern) { return !modern ? LOOK_ORIGINAL : lesser(LOOK_MODERN); }
static int fair(int s) { return s <= 0 ? 0 : SDL_clamp(s, 40, 100); }
static int hard(void);                                  /* what counts now: the setting, or what the career asks for */
static struct { int on, file /* of a file, not of this drive */, at, view, car, broken /* + 1: the step from which it went another way */; float speed, shown /* s: the help */; } g_film;       /* a replay runs */
static campaign_race g_camp /* .of = 0: the race is none of a campaign (campaign.h) */;
static int g_cup /* the race is one of a championship of one's own */, g_alone[13] /* the player's own settings of these */, *const g_cups[13] = {&g_last.knock, &g_last.others, &g_last.alike, &g_last.rain, &g_last.nitro, &g_last.arms, &g_last.frail, &g_last.traffic, &g_last.damage, &g_last.slick, &g_last.things, &g_ease, &g_strength};
static int g_lan_on; static uint8_t g_lan_signs[DRIVE_CARS] /* horn and lights of the other cars */;
static int g_dry /* a race of World Racing 2's career, whose weather is not the player's: only that is lent */;
static int lent(void) { return g_lan_on ? 13 : g_camp.of ? 8 : g_cup || g_dry ? 4 : 0; }
static int lent_from(void) { return g_dry && !g_lan_on && !g_camp.of && !g_cup ? 3 : 0; }
static int g_trial;                                      /* a test drive: back to the car afterwards */
static int g_attract;                                    /* a race only to be watched: nothing of it is kept, any key ends it */
static int g_band;                                       /* the opponents' rubber band, see drive_band */
static struct { int last[ADAPT_LAST], at /* the strength they led to: set by hand since, they count no more */, next /* for the next race, 0 = none */, from; float drove; int *shown; } g_adapt;      /* adapt.h */
static int next_strength(void) { return g_adapt.next && g_strength == g_adapt.from ? g_adapt.next : g_strength; }
static void adapted(void) { const int s = next_strength(); g_adapt.next = 0; if (s != g_strength) { g_strength = s; if (g_adapt.shown) *g_adapt.shown = s; } }      /* never while a drive goes on: its replay would not know */
static void adapt(void)                                  /* the results are there */
{
    const int old = g_strength ? g_strength : 80, drove = (int)(g_adapt.drove * 100 + .01f);
    if (g_adapt.drove <= 0 || g_attract) return;
    if (g_strength != g_adapt.at) memset(g_adapt.last, 0, sizeof g_adapt.last);
    g_adapt.from = g_strength, g_adapt.next = g_adapt.at = adapt_next(g_adapt.last, drove, old), g_adapt.drove = 0;
    printf("opponents: %d %% set, %d %% driven, next race %d %%\n", old, adapt_within(drove), g_adapt.next);
}
static void remember(int write)
{
    if (write && g_attract) return;
    if (g_film.file) return;                             /* its settings are not the player's */
    if (write) { int k; for (k = lent_from(); k < lent(); k++) { int v = *g_cups[k]; *g_cups[k] = g_alone[k], g_alone[k] = v; } }      /* what the championship has set is not the player's either */
    if (write) { char t[2800], extras[EXTRAS * 9]; int n, k; for (n = k = 0; k < EXTRAS; k++) n += snprintf(extras + n, sizeof extras - n, k ? " %d" : "%d", g_last.extra[k]); snprintf(t, sizeof t, "[openwr2ce]\nfolder=%s\nnice2=%s\nease=%d\nstrength=%d\nlook=%d\nlast=%s %d %d %d %s\npaint=%d\nsound=%d\nlaps=%d\ndials=%d\ndamage=%d\nnitro=%d\ntraffic=%d\narrows=%d\nmap=%d\nideal=%d\nmusic=%d\ntunes=%d\nrain=%d\nglass=%d\nblur=%d\nrays=%d\nfull=%d\ncrashes=%d\ninner=%d\noff=%d\nview=%d\ngears=%d\nghost=%d\nmirror=%d\nmiles=%d\ntricks=%d\nthings=%d\nknock=%d\naids=%d %d %d\nnames=%d\nothers=%d\nretro=%d\ngap=%d\nfrail=%d\narms=%d\nclass=%d\nengines=%d\nwet=%d\nflames=%d\nrules=2\nadapt=%d %d %d %d %d %d\nextra=%s\nnice1=%s\n", g_folder, g_nice2, g_ease, next_strength(), g_last.modern, g_last.scenery, g_last.track, g_last.weather, g_last.rivals, g_last.car[0] ? g_last.car : "-", g_last.paint, g_last.sound, g_last.laps, g_last.dials, g_last.damage, g_last.nitro, g_last.traffic, g_last.arrows, g_last.map, g_last.ideal, g_last.music, g_last.tunes, g_last.rain, g_last.glass, g_last.blur, g_last.rays, g_last.full, g_last.damage, g_last.inner, g_last.off, g_last.view, g_last.gears, g_last.ghost, g_last.mirror, g_last.miles, g_last.tricks, g_last.things, g_last.knock, g_last.aid, g_last.loose, g_last.plus, g_last.names, g_last.others, g_last.retro, g_last.delta, g_last.frail, g_last.arms, g_last.alike, g_last.engines, g_last.slick, g_last.flames, g_adapt.at, g_adapt.last[0], g_adapt.last[1], g_adapt.last[2], g_adapt.last[3], g_adapt.last[4], extras, g_nice1), n = (int)strlen(t), controls_write(t + n, (int)sizeof t - n), SDL_SaveFile(beside("openwr2ce.ini"), t, strlen(t)); }
    else { char *t = SDL_LoadFile(beside("openwr2ce.ini"), NULL), *a = t ? strstr(t, "\nfolder=") : NULL, *b = t ? strstr(t, "\nnice2=") : NULL, *q = t ? strstr(t, "\nease=") : NULL; if (q) g_ease = atoi(q + 6), g_ease = SDL_clamp(g_ease, 0, 100); q = t ? strstr(t, "\nstrength=") : NULL; if (q) g_strength = fair(atoi(q + 10)); q = t ? strstr(t, "\nadapt=") : NULL; if (q && sscanf(q + 7, "%d %d %d %d %d %d", &g_adapt.at, &g_adapt.last[0], &g_adapt.last[1], &g_adapt.last[2], &g_adapt.last[3], &g_adapt.last[4]) == 6) { int k; for (k = 0; k < ADAPT_LAST; k++) g_adapt.last[k] = SDL_clamp(g_adapt.last[k], 0, 100); } else memset(&g_adapt, 0, sizeof g_adapt); q = t ? strstr(t, "\nextra=") : NULL; if (q) { int k; for (q += 7, k = 0; k < EXTRAS && *q && *q != '\n'; k++) { char *e; const long x = strtol(q, &e, 10); if (e == q) break; g_last.extra[k] = (int)SDL_clamp(x, 0, 1000000), q = e; } g_last.extra[EXTRA_STYLE] %= 3, g_last.extra[EXTRA_BAND] %= 3, g_last.extra[EXTRA_INTRO] %= 3; } q = t ? strstr(t, "\nlook=") : NULL; if (q) g_last.modern = atoi(q + 6) != 0; q = t ? strstr(t, "\npaint=") : NULL; if (q) g_last.paint = SDL_clamp(atoi(q + 7), 0, 99); q = t ? strstr(t, "\nsound=") : NULL; if (q) g_last.sound = SDL_clamp(atoi(q + 7), 0, 100); q = t ? strstr(t, "\nlaps=") : NULL; if (q) g_last.laps = SDL_clamp(atoi(q + 6), 0, 99); q = t ? strstr(t, "\ndials=") : NULL; if (q) g_last.dials = atoi(q + 7), g_last.dials = SDL_clamp(g_last.dials, 0, 2); q = t ? strstr(t, "\ndamage=") : NULL; if (q && !atoi(q + 8)) g_last.damage = 0; q = t ? strstr(t, "\ncrashes=") : NULL; if (q) g_last.damage = atoi(q + 9), g_last.damage = SDL_clamp(g_last.damage, 0, 2); q = t ? strstr(t, "\ninner=") : NULL; if (q) g_last.inner = atoi(q + 7), g_last.inner = SDL_clamp(g_last.inner, 40, 100); q = t ? strstr(t, "\noff=") : NULL; if (q) g_last.off = atoi(q + 5) & LOOK_MODERN; q = t ? strstr(t, "\nnitro=") : NULL; if (q) g_last.nitro = SDL_clamp(atoi(q + 7), 0, 100); q = t ? strstr(t, "\ntraffic=") : NULL; if (q) g_last.traffic = SDL_clamp(atoi(q + 9), 0, 100); q = t ? strstr(t, "\narrows=") : NULL; if (q) g_last.arrows = SDL_clamp(atoi(q + 8), 0, 2); q = t ? strstr(t, "\nmap=") : NULL; if (q) g_last.map = atoi(q + 5) != 0; q = t ? strstr(t, "\nideal=") : NULL; if (q) g_last.ideal = SDL_clamp(atoi(q + 7), 0, 3); q = t ? strstr(t, "\nmusic=") : NULL; if (q) g_last.music = SDL_clamp(atoi(q + 7), 0, 100); q = t ? strstr(t, "\ntunes=") : NULL; if (q) g_last.tunes = atoi(q + 7) & MUSIC_ALL; q = t ? strstr(t, "\nlast=") : NULL; if (q && sscanf(q + 6, "%31s %d %d %d %31s", g_last.scenery, &g_last.track, &g_last.weather, &g_last.rivals, g_last.car) == 5) g_last.weather = SDL_clamp(g_last.weather, 1, 4), g_last.rivals = SDL_clamp(g_last.rivals, 0, 7); if (a) snprintf(g_folder, sizeof g_folder, "%.*s", (int)strcspn(a + 8, "\r\n"), a + 8); if (b) snprintf(g_nice2, sizeof g_nice2, "%.*s", (int)strcspn(b + 7, "\r\n"), b + 7); q = t ? strstr(t, "\nnice1=") : NULL; if (q) snprintf(g_nice1, sizeof g_nice1, "%.*s", (int)strcspn(q + 7, "\r\n"), q + 7); q = t ? strstr(t, "\nrain=") : NULL; if (q) g_last.rain = atoi(q + 6), g_last.rain = SDL_clamp(g_last.rain, 0, WEATHER_RAINS - 1); q = t ? strstr(t, "\nglass=") : NULL; if (q) g_last.glass = atoi(q + 7) != 0; q = t ? strstr(t, "\nblur=") : NULL; if (q) g_last.blur = atoi(q + 6), g_last.blur = SDL_clamp(g_last.blur, 0, 2); q = t ? strstr(t, "\nrays=") : NULL; if (q) g_last.rays = atoi(q + 6), g_last.rays = SDL_clamp(g_last.rays, 0, 2); q = t ? strstr(t, "\nfull=") : NULL; if (q) g_last.full = atoi(q + 6) != 0; q = t ? strstr(t, "\nview=") : NULL; if (q) g_last.view = atoi(q + 6), g_last.view = SDL_clamp(g_last.view, 0, VIEW_COUNT - 1); q = t ? strstr(t, "\ngears=") : NULL; if (q) g_last.gears = atoi(q + 7), g_last.gears = SDL_clamp(g_last.gears, 0, 2); q = t ? strstr(t, "\nothers=") : NULL; if (q) g_last.others = atoi(q + 8), g_last.others = SDL_clamp(g_last.others, 0, 2); q = t ? strstr(t, "\nnames=") : NULL; if (q) g_last.names = atoi(q + 7) != 0; q = t ? strstr(t, "\naids=") : NULL; if (q) { int x[3]; if (sscanf(q + 6, "%d %d %d", x, x + 1, x + 2) == 3) g_last.aid = SDL_clamp(x[0], 0, 2), g_last.loose = x[1] != 0, g_last.plus = x[2] != 0; } q = t ? strstr(t, "\nknock=") : NULL; if (q) g_last.knock = atoi(q + 7), g_last.knock = SDL_clamp(g_last.knock, 0, RACE_KINDS - 1); q = t ? strstr(t, "\nthings=") : NULL; if (q) g_last.things = atoi(q + 8) != 0; q = t ? strstr(t, "\ntricks=") : NULL; if (q) g_last.tricks = atoi(q + 8), g_last.tricks = SDL_clamp(g_last.tricks, 0, 2); q = t ? strstr(t, "\nmirror=") : NULL; if (q) g_last.mirror = atoi(q + 8) != 0; q = t ? strstr(t, "\nretro=") : NULL; if (q) g_last.retro = atoi(q + 7) != 0; q = t ? strstr(t, "\ngap=") : NULL; if (q) g_last.delta = atoi(q + 5) != 0; q = t ? strstr(t, "\nfrail=") : NULL; if (q) g_last.frail = atoi(q + 7) != 0; q = t ? strstr(t, "\narms=") : NULL; if (q) g_last.arms = atoi(q + 6) != 0; q = t ? strstr(t, "\nclass=") : NULL; if (q) g_last.alike = atoi(q + 7) != 0; q = t ? strstr(t, "\nengines=") : NULL; if (q) g_last.engines = atoi(q + 9) != 0; q = t ? strstr(t, "\nflames=") : NULL; if (q) g_last.flames = SDL_clamp(atoi(q + 8), 0, 3); q = t ? strstr(t, "\nwet=") : NULL; if (q) g_last.slick = atoi(q + 5) != 0; q = t ? strstr(t, "\nmiles=") : NULL; if (q) g_last.miles = atoi(q + 7) != 0; q = t ? strstr(t, "\nghost=") : NULL; if (q) g_last.ghost = atoi(q + 7), g_last.ghost = SDL_clamp(g_last.ghost, 0, 2);
        if (t && !strstr(t, "\nrules=")) g_ease = 100, g_last.plus = 1, g_last.view = g_last.view == VIEW_FAR ? VIEW_NEAR : g_last.view;      /* written before the start values became the original's */
        controls_read(t), SDL_free(t); }
    if (write) { int k; for (k = lent_from(); k < lent(); k++) { int v = *g_cups[k]; *g_cups[k] = g_alone[k], g_alone[k] = v; } }
}
/* the player: name, plate, what was driven and bought. A test keeps none unless it names a file */
static profile g_who; static char g_who_at[700];
static void who_file(int write)
{
    if (!g_who_at[0]) { if (!write) profile_new(&g_who), profile_set_name(&g_who, "", "OPENWR2"); return; }
    if (write) { if (!profile_save(&g_who, g_who_at)) fprintf(stderr, "%s cannot be written\n", g_who_at); }
    else if ((write = profile_load(&g_who, g_who_at)) < 1) { profile_set_name(&g_who, "", "OPENWR2"); if (write < 0) fprintf(stderr, "%s is damaged and stays as it is\n", g_who_at), g_who_at[0] = 0; }
}
static void SDLCALL chosen(void *into, const char *const *list, int filter) { (void)filter; if (list && list[0]) snprintf(into, sizeof g_folder, "%s", list[0]), g_asked = 2; else g_asked = 3; }
/* ---- the games: found by themselves (find.h), else a question that says what is wanted. which: 0 World Racing 2, 2 and 1 = N.I.C.E. */
static int is_game(int which, const char *f) { return which == 2 ? nice2_is_game(f) : which == 1 ? nice1_is_game(f) : wr2_is_game(f); }
static int german(void) { int n = 0, yes = 0; SDL_Locale **l = SDL_GetPreferredLocales(&n); if (l && n) yes = !strncmp(l[0]->language, "de", 2); SDL_free(l); return yes; }
static int look_for(int which)
{
    char *to = which == 2 ? g_nice2 : which == 1 ? g_nice1 : g_folder; const int ok = find_game(which == 2 ? nice2_is_game : which == 1 ? nice1_is_game : wr2_is_game, to, sizeof g_folder);
    printf("%s: %s\n", which == 2 ? "N.I.C.E. 2" : which == 1 ? "N.I.C.E. 1" : "World Racing 2", ok ? "found by itself" : "not found by itself");
    return ok;
}
/* the folder itself, the one above or one right in it: who picks "Scenarios" or "common" means the game */
static int meant(int which, char *f, int size)
{
    static const char *const in[] = {"World Racing 2", "World Racing 2 - Champion Edition"}; char t[300]; int i; char *e;
    if (is_game(which, f)) return 1;
    snprintf(t, sizeof t, "%s", f), e = strrchr(t, '/'); { char *q = strrchr(t, '\\'); if (q && (!e || q > e)) e = q; }
    if (e && e > t) { *e = 0; if (is_game(which, t)) { snprintf(f, (size_t)size, "%s", t); return 1; } }
    if (!which) for (i = 0; i < 2; i++) if (snprintf(t, sizeof t, "%s/%s", f, in[i]) < (int)sizeof t && is_game(0, t)) { snprintf(f, (size_t)size, "%s", t); return 1; }
    return 0;
}
static int ask(SDL_Window *w, int which)
{
    static const char *const name[3] = {"World Racing 2 - Champion Edition", "N.I.C.E. 1 (\"Have a N.I.C.E. day!\")", "N.I.C.E. 2 (BreakNeck)"}, *const inside[3] = {"Scenarios", "LvlMaps", "Autos"},
        *const shop[3] = {"https://store.steampowered.com/app/1301010/", "https://www.gog.com/en/game/have_a_nice_day", "https://www.gog.com/en/game/nice_2"};
    const int de = german(); int wrong = 0, hit; char text[1200], title[160], to[300], from[700] = ""; SDL_Event e; SDL_PropertiesID p;
    const SDL_MessageBoxButtonData button[3] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, which ? de ? "Abbrechen" : "Cancel" : de ? "Beenden" : "Quit"}, {0, 1, de ? "Spiel kaufen ..." : "Get the game ..."}, {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 2, de ? "Ordner w\xc3\xa4hlen ..." : "Choose folder ..."}};
    for (;;) {
        snprintf(text, sizeof text, de ? "%s%s wurde bei deinen Spielen von Steam und GOG nicht gefunden.\n\n%s\n\nSchon installiert? Dann \"Ordner w\xc3\xa4hlen\" und den Ordner des Spiels angeben. Es ist der, in dem der Ordner \"%s\" liegt%s.\n\nDas Spiel wird nur gelesen, nie ver\xc3\xa4ndert."
            : "%s%s was not found among your games from Steam and GOG.\n\n%s\n\nInstalled already? Then \"Choose folder\" and pick the game's folder. It is the one with the folder \"%s\" in it%s.\n\nThe game is only read, never changed.",
            wrong ? de ? "Das war nicht der richtige Ordner.\n\n" : "That was not the right folder.\n\n" : "", name[which],
            which ? de ? "Es ist nicht n\xc3\xb6tig, bringt aber seine Strecken, Autos und seine Karriere mit." : "It is not needed, but brings its tracks, cars and career." : de ? "openWR2CE ist eine neue Engine und enth\xc3\xa4lt kein Spiel. Du brauchst es installiert auf diesem Computer." : "openWR2CE is a new engine and contains no game. You need it installed on this computer.",
            inside[which], which ? "" : de ? ", bei Steam meist ...\\steamapps\\common\\World Racing 2" : ", with Steam usually ...\\steamapps\\common\\World Racing 2");
        { const SDL_MessageBoxData box = {wrong ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION, w, "openWR2CE", text, 3, button, NULL}; if (!SDL_ShowMessageBox(&box, &hit) || hit <= 0) return 0; }
        if (hit == 1) { SDL_OpenURL(shop[which]); wrong = 0; continue; }
        snprintf(title, sizeof title, de ? "%s: Ordner w\xc3\xa4hlen, in dem \"%s\" liegt" : "%s: choose the folder with \"%s\" in it", name[which], inside[which]);
        p = SDL_CreateProperties(), SDL_SetStringProperty(p, SDL_PROP_FILE_DIALOG_TITLE_STRING, title), SDL_SetPointerProperty(p, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, w);
        if (from[0] || find_steam(from, sizeof from)) SDL_SetStringProperty(p, SDL_PROP_FILE_DIALOG_LOCATION_STRING, from);
        for (to[0] = 0, g_asked = 1, SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER, chosen, to, p); g_asked == 1; SDL_Delay(10)) while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) return 0;
        SDL_DestroyProperties(p), wrong = 0;
        if (g_asked == 3) continue;                      /* back to what it is about */
        if (meant(which, to, sizeof to)) { memcpy(which == 2 ? g_nice2 : which == 1 ? g_nice1 : g_folder, to, sizeof to), nice1_use(g_nice1, g_nice2), guests_use(g_folder); return 1; }
        wrong = 1, snprintf(from, sizeof from, "%s", to);
    }
}
/* ---- a car that stands on the track */
static float g_at[3], g_ahead[3];     /* where the car stands and looks */
static car g_car; static int g_model[CAR_MESHES]; static float g_orbit[3] = {145, 63, 19};        /* where to look at it from: degrees from its nose to the right, distance, height */ static int g_pipes; /* --pipes */
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static void unit(float *a) { float l = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); int i; for (i = 0; i < 3; i++) a[i] /= l; }
static int g_street_signs[TRAFFIC_MOST]; static float g_street_siren[TRAFFIC_MOST]; static float g_seconds /* driven */, g_self /* a test: the computer drives the player's car, this well; not in a saved replay */; static int g_sits /* the drive has begun: all stand on their springs */;
static dents g_dents[DRIVE_CARS]; static flaps g_flaps[DRIVE_CARS]; static car_lamps g_lamps[DRIVE_CARS], g_kind_lamps[TRAFFIC_MOST];
static car g_other[RIVALS]; static int g_other_model[RIVALS][CAR_MESHES], g_rivals;
static int g_pics[32]; static int g_looks /* the look just now, bits of draw.h */;
static int g_frail = 1;                                 /* g_last.frail of this drive */
static int take_car(car *c, int *model)                                /* into the graphics card, before the scenery; its pictures' numbers are in g_pics then */
{
    int i, *pic = g_pics;
    for (i = 0; i < c->npictures; i++) pic[i] = draw_texture(&c->picture[i]);
    for (i = 0; i < c->nmeshes; i++) if ((model[i] = draw_model(&c->mesh[i], pic)) < 0) return 0;
    for (i = CAR_DRIVER; i < CAR_MESHES && c->nmeshes == 5; i++) model[i] = c->mesh[i].nverts ? draw_model(&c->mesh[i], pic) : -1;      /* cars alone have room for that */
    return 1;
}
/* ---- the traffic. Several cars of one kind share its model */
static car g_kind[TRAFFIC_MOST]; static int g_kind_pic[TRAFFIC_MOST][32], g_street_model[TRAFFIC_MOST][2] /* a body for each, for its dents; the wheel is that of its kind */; static dents g_street_dents[TRAFFIC_MOST]; static car_lamps g_street_lamps[TRAFFIC_MOST]; static int g_kind_of[TRAFFIC_MOST], g_street; static drive_pose g_street_pose[TRAFFIC_MOST][2]; static float g_street_stop[TRAFFIC_MOST];
static int armed(void); static float full_tank(void), tank_of(int car);
static int street_breaks(void) { return g_last.damage == 2 || armed(); }
static void take_traffic(const char *scenery, int percent)               /* before the scenery */
{
    char why[300]; int i, k, n = 0; const wr2_street_car *m, *o;
    wr2_streets_rings(g_last.extra[EXTRA_RINGS]);
    traffic_breaks(street_breaks()), g_street = traffic_open(g_folder, scenery, percent, why, sizeof why);
    if (why[0] && percent > 0) fprintf(stderr, "traffic: %s\n", why);
    for (i = 0; i < g_street; i++) {
        const wr2_traffic_data *d = traffic_facts(i, &m); car *c = &g_kind[n];
        for (g_kind_of[i] = -1, k = 0; k < i; k++) if (traffic_facts(k, &o), o == m) g_kind_of[i] = g_kind_of[k];
        if (k && g_kind_of[i] >= 0) { const int q = g_kind_of[i], own = street_breaks() ? draw_model(&g_kind[q].mesh[0], g_kind_pic[q]) : -1; g_street_model[i][1] = -1; for (k = 0; k < i; k++) if (g_kind_of[k] == q) { g_street_model[i][1] = g_street_model[k][1], g_street_model[i][0] = own < 0 ? g_street_model[k][0] : own; break; } g_street_lamps[i] = g_kind_lamps[q]; continue; }
        if (!wr2_load_street_car(g_folder, m->name, d->wheel, &d->body, c) || (street_breaks() ? dents_split(c, 3) : (void)0, !take_car(c, g_street_model[i]))) { fprintf(stderr, "traffic: %s cannot be shown\n", m->name), g_street = 0, traffic_close(); return; }
        memcpy(g_kind_pic[n], g_pics, sizeof g_pics);
        nice2_lamps(c, d->lamp, d->body.radius[0]);
        lamps_make(&g_kind_lamps[n], c->spot, c->nspots), g_street_lamps[i] = g_kind_lamps[n], g_kind_of[i] = n++;
    }
}
static int racers(traffic_racer *r);
static void street_step(int first)                       /* first: they are put on the streets */
{
    traffic_racer r[DRIVE_CARS]; const int n = racers(r); int i;
    if (!g_street) return;
    if (!first) traffic_step(r, n);
    for (i = 0; i < g_street; i++) { traffic_view v; traffic_look(i, &v), g_street_pose[i][0] = g_street_pose[i][1], g_street_pose[i][1] = v.pose, g_street_signs[i] = v.signs, g_street_siren[i] = v.siren; if (first || !v.there) g_street_pose[i][0] = v.pose; g_street_stop[i] = v.brakes ? SDL_min(1, g_street_stop[i] + 8.f / DRIVE_RATE) : SDL_max(0, g_street_stop[i] - 8.f / DRIVE_RATE); }
}
/* ---- shadows under cars, the original look (docs/formats.md): a blob for each, the shape as the sun sees it for the racing cars in the sun */
static wr2_shade g_shade; static int g_nosun /* rain: blobs alone */, g_blobpic; static float g_shady[DRIVE_CARS]; static Uint64 g_shaded_at;
static draw_blob g_blob[DRIVE_CARS + TRAFFIC_MOST]; static draw_cast g_cast[DRIVE_CARS]; static int g_nblob, g_ncast;
/* the blob of one car: g = its body and wheels as drawn. Its corners are the body's box, laid on the plane of the points the wheels stand on */
static void blob_under(const draw_thing *g, const car *c, int touching, float alpha)
{
    float p[4][3], mid[3], a[3], b[3], n[3], lo[3], hi[3]; int i, k; draw_blob *o;
    if (!(touching & 15) || alpha <= 0 || g_nblob >= (int)SDL_arraysize(g_blob) || (!g[0].at[0][0] && !g[0].at[1][0] && !g[0].at[2][0])) return;      /* in the air, or blinking */
    for (i = 0; i < 4; i++) for (k = 0; k < 3; k++) p[i][k] = g[i + 1].at[k][3] - g[0].at[k][1] * c->wheel[i].radius;
    for (k = 0; k < 3; k++) mid[k] = (p[0][k] + p[1][k] + p[2][k] + p[3][k]) / 4, a[k] = p[0][k] + p[1][k] - p[2][k] - p[3][k], b[k] = p[1][k] + p[3][k] - p[0][k] - p[2][k];
    unit(a), unit(b), cross(a, b, n), unit(n), cross(n, a, b), unit(b), draw_box(g[0].model, lo, hi), o = &g_blob[g_nblob++], o->alpha = alpha;
    for (i = 0; i < 4; i++) for (k = 0; k < 3; k++) o->at[i][k] = mid[k] + .1f * n[k] + b[k] * (i == 1 || i == 2 ? hi[0] : lo[0]) + a[k] * (i < 2 ? hi[2] : lo[2]);
}
/* a racing car: number i, its five things from g[first] on. The more of it stands in the shade, the more of its shadow is the blob */
static void car_shadow(draw_thing *g, int first, int i, const car *c, const drive_pose *p, float passed, int parked /* the eye is not placed yet */)
{
    float at[3], x, far = 0, s; int k; const float *eye = g_sight.eye;
    for (k = 0; k < 3; k++) at[k] = p->pos[k] + p->axis[1][k] * 6, x = p->pos[k] - eye[k], far += x * x;
    s = wr2_shaded(&g_shade, at) ? 1.f : 0.f;
    if (passed >= 0) { const float step = passed / (.6f - SDL_min(.4f, fabsf(p->speed) / 11)); s = SDL_clamp(s, g_shady[i] - step, g_shady[i] + step); }
    g_shady[i] = s;
    for (k = 0; k < 5; k++) g[first + k].shade = s;
    if (g_nosun || (!parked && far > 800.f * 800.f)) { blob_under(g + first, c, p->touching, .85f); return; }
    blob_under(g + first, c, p->touching, .85f * s);
    if (s < 1 && g_ncast < DRIVE_CARS) g_cast[g_ncast].thing = first, g_cast[g_ncast++].strength = 1 - s;
}
static void shade_five(draw_thing *g, const drive_pose *p)     /* a car of the traffic: no easing */
{
    float at[3]; int k;
    for (k = 0; k < 3; k++) at[k] = p->pos[k] + p->axis[1][k] * 6;
    for (k = 0; k < 5; k++) g[k].shade = (float)wr2_shaded(&g_shade, at);
}
/* what World Racing 2's paint mirrors: the scenery's own, else the one for all */
static void coats(const wr2_scenery *s, int weather)
{
    char path[600]; wr2_picture p; int ok = 0;
    if (!s->game) snprintf(path, sizeof path, "%s/V%d/extra/Env_Cube.tga", s->folder, weather), ok = wr2_load_tga(path, &p);
    if (!ok) snprintf(path, sizeof path, "%s/stdstuff/Env_Cube.tga", g_folder), ok = wr2_load_tga(path, &p);
    draw_coats(ok ? draw_texture(&p) : 0, g_nosun);
    if (ok) wr2_free_picture(&p);
}
/* how long since the last frame, s; < 0: so long that nothing is to be eased */
static float shade_time(void) { const Uint64 now = SDL_GetTicks(); const float t = g_shaded_at ? (now - g_shaded_at) / 1000.f : -1; g_shaded_at = now; return t > .5f ? -1 : t; }
static void show_shadows(void) { draw_shadows(g_blob, g_nblob, g_blobpic, g_cast, g_ncast); g_nblob = g_ncast = 0; }

/* all four wheels on the ground; v: a look at it from the side behind */
static int park(const wr2_scenery *s, int weather, int track, int node, draw_view *v, float *yaw, float *pitch)
{
    int n, i, k, r; wr2_node *t = world_track(s, weather, track, &n); float ax[3][3] = {{0}}, at[3], foot[4][3]; draw_thing g[5] = {0};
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
    { drive_pose q; memset(&q, 0, sizeof q), memcpy(q.pos, at, 12), memcpy(q.axis, ax, 36), q.touching = 15, g_nblob = g_ncast = 0, car_shadow(g, 0, 0, &g_car, &q, -1, 1), show_shadows(); }
    if (v) { float d[3]; for (k = 0; k < 3; k++) v->eye[k] = at[k] + (ax[2][k] * cosf(g_orbit[0] / 57.29578f) + ax[0][k] * sinf(g_orbit[0] / 57.29578f)) * g_orbit[1] + (k == 1) * g_orbit[2], d[k] = at[k] + (k == 1) * 6 - v->eye[k]; *yaw = atan2f(d[0], d[2]), *pitch = atan2f(d[1], sqrtf(d[0] * d[0] + d[2] * d[2])); }
    return 1;
}
/* ---- driving: steps of the same length, the picture in between; the camera follows */
static ground *g_ground; static loose *g_loose; static fell *g_fell; static water *g_water; static drive_pose g_pose[2]; static float g_rest, g_wheel, g_cam_y, g_turned[2]; static int g_seen; static SDL_Gamepad *g_pad;
static drive_pose g_poses[RIVALS][2];
static race g_race; static race_gate g_gate[GATES]; static int g_ngates; static float g_gold /* s */;
static car g_thing; enum { THING_FIRST, THING_GATE, THING_LAST, THING_ARROW, THING_OVER, THINGS }; static int g_thing_model[THINGS]; static float g_thing_side[THINGS][2] /* dm, the least and the most x of it */, g_thing_high /* of the gates */;
/* the mouse's arrow: never while driving, in the menu only while the mouse is what is used */
static int g_points = 1;
static void points(const SDL_Event *e)
{
    if ((e->type == SDL_EVENT_MOUSE_MOTION && (e->motion.xrel != 0 || e->motion.yrel != 0)) || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_WHEEL) g_points = 1;
    else if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e->type == SDL_EVENT_JOYSTICK_BUTTON_DOWN || (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && abs(e->gaxis.value) > 20000)) g_points = 0;
}
static void arrow(int on) { if (SDL_CursorVisible() != (on != 0)) on ? SDL_ShowCursor() : SDL_HideCursor(); }
/* the start light over the line, as in the original: two posts, a beam as wide as the road, a light in the middle of either half */
static struct { int on; float pos[3], m[9], left, right /* dm */; } g_line; enum { LIGHT_LEFT, LIGHT_RIGHT, LIGHT_BEAM, LIGHT_LAMPS, LIGHTS }; static int g_light_model[LIGHTS]; static wr2_point g_lamp[8]; static int g_nlamps;
static void on_line(float aside, float up, float at[3][4])
{
    int i, k;
    for (k = 0; k < 3; k++) for (at[k][3] = g_line.pos[k] + g_line.m[3 * k] * aside + (k == 1) * up, i = 0; i < 3; i++) at[k][i] = g_line.m[3 * k + i];
}
/* the street lamps of ours along the tracks of N.I.C.E. 1 (night.c): those around the car */
#define POSTS 48
static int g_night; static night_lamps g_fixed; static int g_post_model = -1;
static void post_model(void)
{
    static car c; int i, model[5];
    for (g_post_model = -1, i = 0; i < g_fixed.n && g_fixed.lamp[i].object != NIGHT_OURS; i++) ;
    if (g_night && i < g_fixed.n && arms_post(&c)) g_post_model = take_car(&c, model) ? model[0] : -1, car_free(&c), memset(&c, 0, sizeof c);
}
static int posts_of(const drive_pose *p, draw_thing *g)
{
    int i, k, n = 0;
    if (!g_night || g_post_model < 0 || !(g_looks & LOOK_CITY) || !(g_looks & LOOK_NIGHT)) return 0;
    for (i = 0; i < g_fixed.n && n < POSTS; i++) {
        const night_lamp *l = &g_fixed.lamp[i];
        if (l->object != NIGHT_OURS || hypotf(l->home[0] - p->pos[0], l->home[2] - p->pos[2]) > 7000) continue;
        g[n].model = g_post_model;
        for (k = 0; k < 3; k++) g[n].at[k][0] = k == 0 ? l->upright[2] : k == 2 ? -l->upright[0] : 0, g[n].at[k][1] = k == 1, g[n].at[k][2] = l->upright[k], g[n].at[k][3] = l->home[k];
        n++;
    }
    return n;
}
static int lights_of(draw_thing *g)
{
    int i, k, n = 0; const float l = g_line.left, r = g_line.right;
    if (!g_line.on) return 0;
    for (i = 0; i < 5; i++) {
        draw_thing *t = &g[n]; t->model = g_light_model[i > 3 ? LIGHT_LAMPS : i];
        if (t->model < 0) continue;
        on_line(i == LIGHT_LEFT ? l : i == LIGHT_RIGHT ? r : i == LIGHT_BEAM ? (l + r) / 2 : i == LIGHT_LAMPS ? l / 2 : r / 2, i < LIGHT_BEAM ? 0.f : 45.f, t->at), n++;
        if (i < LIGHT_BEAM) {                            /* the posts stand upright, whatever the road does */
            const float x = g_line.m[2], z = g_line.m[8], h = hypotf(x, z); if (h < 1e-3f) continue;
            for (k = 0; k < 3; k++) t->at[k][1] = (float)(k == 1); t->at[0][0] = t->at[2][2] = z / h, t->at[0][2] = x / h, t->at[2][0] = -x / h, t->at[1][0] = t->at[1][2] = 0;
        } else if (i == LIGHT_BEAM) for (k = 0; k < 3; k++) t->at[k][0] *= (r - l) / 80;
    }
    return n;
}
static void line_lamps(const draw_view *v)               /* two more on each side with 3, 2 and 1; out at the start */
{
    const int lit = g_race.on && g_race.wait > 0 && g_race.count <= 3 ? 2 * (4 - g_race.count) : 0; int i, j, k, q; float at[3][4], a[3], ahead[3];
    for (i = 0; g_line.on && i < 2; i++) for (on_line((i ? g_line.right : g_line.left) / 2, 45, at), j = 0; j < lit && j < g_nlamps; j++) {
        const wr2_point *s = &g_lamp[j]; const uint8_t c[4] = {s->colour[0], s->colour[1], s->colour[2], 255};
        for (k = 0; k < 3; k++) for (a[k] = at[k][3], ahead[k] = 0, q = 0; q < 3; q++) a[k] += at[k][q] * s->at[q], ahead[k] += at[k][q] * s->m[2][q];
        effects_lamp(a, ahead, s->size[0], c, 1, v->eye, v->right, v->up, v->tan_y);
    }
}
/* the gates, and the arrow to the one to come; hang() gives it its place */
static int seen_again(void);
static int gates_of(const drive_pose *p, draw_thing *g)
{
    int i, k, n = 0; float to[3], l;
    g_hangs = 0;
    if (!g_race.on || !g_ngates || g_race.car[0].there) return 0;
    /* all of them, those behind too. On a track two posts just inside of the borders; across country one in the way, at the start and the end two, 8 m apart */
    for (i = 0; i < g_ngates; i++) {
        const race_gate *q = &g_gate[i]; const int track = q->half > 0, what = track ? THING_GATE : i == g_ngates - 1 ? THING_LAST : i ? THING_GATE : THING_FIRST, two = track || what != THING_GATE; int side;
        for (side = two ? -1 : 0; side <= 1; side += two ? 2 : 3, n++) {
            const float half = track ? q->half : 40, off = side < 0 ? -half - g_thing_side[what][0] : side ? half - g_thing_side[what][1] : 0;
            for (g[n].model = g_thing_model[what], k = 0; k < 9; k++) g[n].at[k / 3][k % 3] = q->m[k];
            for (k = 0; k < 3; k++) g[n].at[k][3] = q->pos[k] + q->m[3 * k] * off - (track && k == 1 ? 15 : 0);
        }
    }
    if (g_race.at < g_ngates) {                          /* a second arrow turns over the gate to come */
        const race_gate *q = &g_gate[g_race.at]; const float t = g_race.time, s = sinf(2 * t) * .4f, c = cosf(2 * t) * .4f;
        g[n].model = g_thing_model[THING_OVER], g[n].id = ID_OVER, g[n].at[0][0] = c, g[n].at[0][2] = s, g[n].at[1][1] = .4f, g[n].at[2][0] = -s, g[n].at[2][2] = c;
        for (k = 0; k < 3; k++) g[n].at[k][3] = q->pos[k];
        g[n].at[1][3] += SDL_max(50.f, g_thing_high) + 30 + 25 * sinf(4 * t) - (q->half > 0 ? 15 : 0), n++;
    }
    if (g_race.at < g_ngates) {
        for (k = 0; k < 3; k++) to[k] = g_gate[g_race.at].pos[k] - p->pos[k];
        l = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (l < 150) to[1] *= l / 150;                   /* near by it turns to where the car is heading */
        for (k = 0; k < 3; k++) to[k] += 30 * p->axis[2][k];
        l = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (l > .01f && !g_film.on && !seen_again() && g_thing_model[THING_ARROW] >= 0) {
            for (k = 0; k < 3; k++) g_hang[k] = to[k] / l, g[n].at[k][k] = .001f, g[n].at[k][3] = p->pos[k];
            g[n].model = g_thing_model[THING_ARROW], g[n].id = ID_ARROW, g[n].sign = 1, g_hangs = 1, n++;
        }
    }
    for (i = 0; i < n; i++) if (g[i].model < 0) g[i--] = g[--n];
    return n;
}
/* signs over the zones that mend and fill up: a wrench, a bottle, a tap; they turn, and stay when used */
static wr2_zone *g_zones; static int g_nzones, g_one_sign; static float g_pits[3] /* the one sign over them, on a track of N.I.C.E. 2 */; static int g_sign_model[3] = {-1, -1, -1};
static float full_tank(void);
static void sign_models(void)
{
    static const char *const name[3] = {"schlussel", "nitro", "hahn"}; int i, model[5];
    for (i = 0; i < 3; i++) g_sign_model[i] = wr2_load_thing(g_folder, name[i], &g_thing) && take_car(&g_thing, model) ? model[0] : -1, car_free(&g_thing);
}
#define SIGNS 8
static int signs_of(const drive_pose *p, draw_thing *g)
{
    static const float ahead[3] = {.66f, .5f, .33f}; int i, k, n = 0; const float s = sinf(g_seconds) * 1.5f, c = cosf(g_seconds) * 1.5f;
    for (i = 0; i < g_nzones && n < SIGNS; i++) {
        const wr2_zone *z = &g_zones[i]; const int w = z->kind == 7 ? 0 : z->kind == 8 ? 1 : z->kind == 15 ? 2 : -1; float at[3];
        if ((g_one_sign && i) || w < 0 || g_sign_model[w] < 0 || (w && full_tank() <= 0)) continue;
        for (k = 0; k < 3; k++) at[k] = z->at[k] + z->m[3 * k] * .5f * z->size[0] + z->m[3 * k + 1] * .3f * z->size[1] + z->m[3 * k + 2] * ahead[w] * z->size[2];
        if (g_one_sign) at[0] = g_pits[0], at[1] = g_pits[1] + 25, at[2] = g_pits[2];
        { const float far_ = hypotf(at[0] - p->pos[0], at[2] - p->pos[2]); if (far_ > 5000 || (g_one_sign && far_ < 150)) continue; }     /* under a roof it would hang before the eyes */
        for (memset(&g[n], 0, sizeof *g), g[n].model = g_sign_model[w], g[n].sign = 1, k = 0; k < 3; k++) g[n].at[k][3] = at[k];
        g[n].at[0][0] = g[n].at[2][2] = c, g[n].at[0][2] = s, g[n].at[2][0] = -s, g[n++].at[1][1] = 1.5f;
    }
    return n;
}
/* the tyres one can see: as they hold, or as the weather that is seen asks for while they make no difference. Ours, only in the modern look */
static int tread_of(int car)
{
    const weather *w = weather_now(); const int on = drive_tyres(car), want = car < DRIVE_CARS ? drive_wants(car) : 0;
    return on ? on : want ? want : tyres_for(w->wet + w->white, w->white > w->wet ? 1.f : 0.f);
}
static int things_of(const drive_pose *p, const car *c, const int *model, int id, draw_thing *g)
{
    float at[5][3][4]; int i, k; const int gone = fmodf(p->safe, .5f) > .3f;           /* put back: it blinks for as long as it touches nobody */
    for (drive_things(p, c, at), i = 0; i < 5; i++) { g[i].model = model[i ? c->wheel[i - 1].mesh : 0], g[i].id = id + i, g[i].tread = !i ? 0 : id < ID_TRAFFIC ? tread_of(id ? (id - ID_CARS) / 5 : 0) : weather_now()->white > .5f ? TYRES_SNOW : 0, memcpy(g[i].at, at[i], sizeof g[i].at); if (gone) for (k = 0; k < 9; k++) g[i].at[k / 3][k % 3] = 0; }
    if (id && arms_on()) { const float s = arms_size(id < ID_TRAFFIC ? (id - ID_CARS) / 5 : DRIVE_CARS + (id - ID_TRAFFIC) / 5); if (s < 1) for (i = 0; i < 5; i++) for (k = 0; k < 12; k++) g[i].at[k / 4][k % 4] = k % 4 < 3 ? g[i].at[k / 4][k % 4] * s : p->pos[k / 4] + (g[i].at[k / 4][3] - p->pos[k / 4]) * s; }
    return 5;
}
static int racers(traffic_racer *r)
{
    int i, k;
    for (i = 0; i <= g_rivals; i++) { const drive_pose *p = i ? &g_poses[i - 1][1] : &g_pose[1]; const car *c = i ? &g_other[i - 1] : &g_car; memcpy(r[i].pos, p->pos, 12), memcpy(r[i].ahead, p->axis[2], 12), r[i].front = c->wheel[0].at[2] + 8, r[i].rear = 8 - c->wheel[2].at[2]; for (k = 0; k < 3; k++) r[i].vel[k] = p->axis[2][k] * p->speed; }
    return i;
}
/* ---- what the cars leave behind */
static int g_fxpic[EFFECT_KINDS]; static wr2_mesh g_flame, g_board; static int g_ideal_model = -1; static wr2_streets g_streets /* for the map */; static float g_stop[DRIVE_CARS] /* how bright the brake lights are */;
static void effect_pictures(void)
{
    static const char *const name[EFFECT_KINDS] = {[EFFECT_MARK] = "skid1", [EFFECT_STONE] = "stone", [EFFECT_SMOKE] = "particle1", [EFFECT_SPARK] = "spark", [EFFECT_FLAME] = "Textures/flame", [EFFECT_GLOW] = "lensflare"}; char path[400]; int i; wr2_picture p;
    for (i = 0; i < EFFECT_KINDS; i++) if (name[i]) { snprintf(path, sizeof path, "%s/stdstuff/%s.ptx", g_folder, name[i]); if (wr2_load_picture(path, &p)) g_fxpic[i] = draw_texture(&p), wr2_free_picture(&p); }
    snprintf(path, sizeof path, "%s/stdstuff/carshdw.ptx", g_folder);
    if (wr2_load_picture(path, &p)) g_blobpic = draw_texture(&p), wr2_free_picture(&p);
    snprintf(path, sizeof path, "%s/stdstuff/flame.MOX", g_folder);
    if (!wr2_load_model(path, &g_flame)) memset(&g_flame, 0, sizeof g_flame);
    snprintf(path, sizeof path, "%s/stdstuff/Leuchtpfeil.MOX", g_folder);
    if (!wr2_load_model(path, &g_board)) memset(&g_board, 0, sizeof g_board);
    { int model[5]; if (wr2_load_thing(g_folder, "IDEALOBP", &g_thing) && take_car(&g_thing, model)) g_ideal_model = model[0]; car_free(&g_thing); }
    { static const char *const part[LIGHTS] = {"startampel/traeger_l", "startampel/traeger_r", "startampel/traeger_m", "startampel/Ampel"}; int model[5];
        for (i = 0; i < LIGHTS; i++) g_light_model[i] = wr2_load_thing(g_folder, part[i], &g_thing) && take_car(&g_thing, model) ? model[0] : -1, car_free(&g_thing); }
    snprintf(path, sizeof path, "%s/stdstuff/startampel/Ampel.MOX", g_folder), g_nlamps = g_light_model[LIGHT_LAMPS] < 0 ? 0 : wr2_load_spots(path, g_lamp, SDL_arraysize(g_lamp));
}
static void spot_at(const drive_pose *p, const wr2_point *s, float size, float at[3][4])          /* place on it -> world */
{
    int i, k, r;
    for (r = 0; r < 3; r++) for (at[r][3] = p->pos[r], k = 0; k < 3; k++) for (at[r][3] += p->axis[k][r] * s->at[k], at[r][k] = 0, i = 0; i < 3; i++) at[r][k] += p->axis[i][r] * s->m[k][i] * size;
}
static void traces(void)                                 /* after each step */
{
    static int burst[DRIVE_CARS], gear[DRIVE_CARS]; static float g_ring[DRIVE_CARS]; const float dt = 1.f / DRIVE_RATE; int i, j, k, n;
    for (i = 0; i <= g_rivals; i++) {
        const car *c = i ? &g_other[i - 1] : &g_car; const drive_pose *p = i ? &g_poses[i - 1][1] : &g_pose[1]; const wr2_damage *h = drive_damage(i); drive_wheel w[4]; drive_scrape s[4]; float at[3][4], a[3], b[3];
        if ((n = drive_wheels(i, w, s)) < 0) continue;
        effects_wheels(i, w, dt);
        for (j = 0; j < n; j++) effects_scrape(i, &s[j], c->paint, dt);
        for (j = 0; j < 4; j++) if (w[j].burst && !(burst[i] >> j & 1)) { for (k = 0; k < 3; k++) a[k] = p->axis[0][k] * (j & 1 ? 1 : -1), b[k] = p->axis[2][k]; effects_burst(w[j].at, a, b, p->speed); }
        for (burst[i] = 0, j = 0; j < 4; j++) burst[i] |= w[j].burst << j;
        if (h && h->motor > 90) for (j = 0; j < c->nspots; j++) if (c->spot[j].kind == (p->pace > 5 ? 1 : 16)) { spot_at(p, &c->spot[j], 1, at); for (k = 0; k < 3; k++) a[k] = at[k][3]; effects_engine(i, a, h, dt); break; }
        { float vel[3]; int touches; water_splash q; const water_swim *m = drive_swims(i, &q, &touches);
            for (k = 0; k < 3; k++) vel[k] = p[0].resets != p[-1].resets ? 0 : (p[0].pos[k] - p[-1].pos[k]) * .1f * DRIVE_RATE, a[k] = p->pos[k] + p->axis[1][k] * 8 + p->axis[2][k] * c->wheel[0].at[2] * .95f;
            for (j = 0; j < c->nspots; j++) if (c->spot[j].kind == 16) { spot_at(p, &c->spot[j], 1, at); for (k = 0; k < 3; k++) a[k] = at[k][3]; break; }
            effects_burn(i, a, vel, h, m->in && m->level > a[1] - 2, dt);
            if (touches) effects_hull((const float (*)[2])q.line, q.n, m->level, p->pos, vel, q.hard, dt);
            if (touches == 2 && q.hard > 1) effects_splash(q.at, vel, q.hard, q.size);
            if (touches && (g_ring[i] -= dt) <= 0) weather_ring(q.at[0], q.at[2], SDL_clamp(.3f + q.hard * .12f, .3f, 1.f)), g_ring[i] = .16f;
            if (m->in && m->under > .5f) { for (k = 0; k < 3; k++) b[k] = p->pos[k]; b[1] = m->level, effects_bubbles(b, m->under * SDL_clamp(1.6f - m->deep * .012f, 0, 1), dt); }
            if (m->in && m->deep > 2) effects_wash(i, (m->deep - 1.9f) * .1f * dt); }
        if (drive_washed(i)) effects_wash(i, dt);
        effects_exhaust(i, p->boost || g_pipes, p->rpm / (c->max_revs > 0 ? c->max_revs : 7000), p->gear != gear[i], dt), gear[i] = p->gear;
        g_stop[i] = p->brakes ? SDL_min(1, g_stop[i] + 8 * dt) : SDL_max(0, g_stop[i] - 8 * dt);
    }
    for (i = 0; i < g_street; i++) {                     /* a wreck of the traffic smokes and burns, too */
        const wr2_damage *h = traffic_damage(i); const drive_pose *p = &g_street_pose[i][1]; const car *c = &g_kind[g_kind_of[i]]; float a[3], vel[3];
        if (!p->resets || !h->on) continue;
        for (k = 0; k < 3; k++) a[k] = p->pos[k] + p->axis[1][k] * 8 + p->axis[2][k] * c->wheel[0].at[2] * .95f, vel[k] = p->axis[2][k] * p->speed;
        effects_burn(DRIVE_CARS + i, a, vel, h, 0, dt);
    }
    { drive_bang b[32]; n = drive_fresh(b, 32); for (i = 0; i < n; i++) if (b[i].what == BANG_KICK && b[i].hard > 9) effects_leaves(b[i].at, 3, (int)SDL_min(b[i].hard * .5f, 14), 1); }
    if (g_fell) {
        fell_bang b[16]; fell_step(g_fell, g_ground, dt), n = fell_bangs(g_fell, b, 16);
        for (i = 0; i < n; i++) {
            const wr2_object *o = &g_place->obj[b[i].obj]; float at[3];
            for (k = 0; k < 3; k++) at[k] = b[i].what == 2 ? b[i].at[k] : o->pos[k] + (k == 1) * SDL_min(b[i].size * 3, 90);
            if (b[i].tree) effects_leaves(at, SDL_clamp(b[i].size, 6, 40), (int)(b[i].what ? 70 : SDL_min(b[i].hard * 2, 30)), 0);
            if (b[i].what == 1) memcpy(at, o->pos, 12), at[1] += 3, effects_leaves(at, 3, 40, 1);
            if (b[i].what || b[i].hard > 6) drive_banged(BANG_TREE, 0, b[i].at, b[i].what == 2 ? 10 + b[i].hard : b[i].hard);
        }
    }
    effects_step(dt);
}
static void lamps(const car *c, const car_lamps *m, const drive_pose *q, float stop, int signs /* 1 left, 2 right, 4 headlights up */, float siren, const draw_view *v)
{
    int j, k; lamp_state now = {0};
    now.stop = stop, now.reverse = q->gear < 0, now.left = signs & 1, now.right = signs >> 1 & 1, now.siren = siren, now.flash = signs >> 2 & 1, lamps_car(m, q->pos, q->axis, &now);
    for (j = 0; j < c->nspots; j++) {
        const wr2_point *s = &c->spot[j]; float a[3], ahead[3], size = s->size[0], level = 1, turn, at[3][4];
        if (s->kind < 2 || s->kind > 9 || s->kind == 7 || (s->kind == 5 && !(signs & 1)) || (s->kind == 6 && !(signs & 2)) || (s->kind >= 8 && siren <= 0) || (s->kind == 4 && q->gear >= 0) || lamps_dead(m, s)) continue;
        if (s->kind == 2 && signs & 4) size *= 2.2f;
        if (s->kind == 3) { if (size > 0) size += (s->size[1] - size) * stop; else size = s->size[1], level = stop; }
        for (spot_at(q, s, 1, at), k = 0; k < 3; k++) a[k] = at[k][3], ahead[k] = at[k][2];
        if (s->kind >= 8 && !(level = lamps_flash(s->kind, s->size[1], s->lit, siren, &turn))) continue;
        if (s->kind == 9) for (k = 0; k < 3; k++) ahead[k] = at[k][2] * cosf(turn) + at[k][0] * sinf(turn);
        { uint8_t colour[4]; memcpy(colour, s->colour, 4); if (s->kind >= 8) colour[3] = 255, size *= 1.6f;      /* the models give these no glare */
        effects_lamp(a, ahead, size, colour, level, v->eye, v->right, v->up, v->tan_y); }
    }
}
/* at night: the lamps that stand along the streets. The nearest light something up, all shine */
/* somebody is ahead whom the high beam of the player's car would blind */
static int dazzles(void)
{
    const drive_pose *me = &g_pose[1]; int i;
    for (i = 0; i < g_rivals + g_street; i++) {
        const drive_pose *q = i < g_rivals ? &g_poses[i][1] : &g_street_pose[i - g_rivals][1]; const float d[3] = {q->pos[0] - me->pos[0], q->pos[1] - me->pos[1], q->pos[2] - me->pos[2]}, z = d[0] * me->axis[2][0] + d[1] * me->axis[2][1] + d[2] * me->axis[2][2], x = d[0] * me->axis[0][0] + d[1] * me->axis[0][1] + d[2] * me->axis[0][2];
        if ((i < g_rivals || q->resets) && z > 20 && z < 1600 && fabsf(x) < 40 + z * .22f) return 1;
    }
    return 0;
}
static int g_signals /* what the driver does: horn 1, headlights 2, indicators 4 left, 8 right */, g_shown /* the same in the last step: also of a replay */;
static int fixed_lamps(const draw_view *v, const lamp *cars, int n, const lamp **all)
{
    static const float power[NIGHT_KINDS] = {95, 14, 1500, 2.2f, 1.2f, 90, 190, 60}; static lamp o[LAMPS]; night_choice c[LAMPS]; int i, k, got; static const float look[3] = {0, -1, 0}; static float high = 1;
    { static float then; const float dt = SDL_clamp(v->time - then, 0, .1f); then = v->time, high = SDL_clamp(high + (dazzles() && !(g_shown & 2) ? -dt : dt) / .35f, 0, 1); }
    n = SDL_min(n, 64), memcpy(o, cars, (size_t)n * sizeof *o);
    for (i = 0; i < n && night_by_day != 2; i++) if (o[i].beam) { const float *p = g_pose[1].pos, *a = o[i].at; if (hypotf(a[0] - p[0], a[2] - p[2]) < 35 && fabsf(a[1] - p[1]) < 25) o[i].reach += 1800 * high; }
    g_fixed.without = night_by_day || v->look & LOOK_CITY ? 0 : 1 << NIGHT_CITY | 1 << NIGHT_POST, g_fixed.without |= v->day & DAY_TUNNELS ? 0 : 1 << NIGHT_TUNNEL, got = night_pick(&g_fixed, g_place, v->eye, v->fwd, c, SDL_min(LAMPS - n, g_fixed.n && g_fixed.lamp[0].kind >= NIGHT_CITY ? 40 : 56));
    for (i = 0; i < got; i++) {
        const night_lamp *l = &g_fixed.lamp[c[i].lamp]; lamp *q = &o[n]; const float much = (night_by_day == 1 ? 2.2f : night_by_day ? 1.5f : 1) * power[l->kind] * c[i].weight * night_shine(l, v->time) * (l->kind == NIGHT_POST ? l->reach * l->reach / 176400 : 1); float a[3] = {1, 0, 0}, s;
        if (much <= 0) continue;
        memset(q, 0, sizeof *q), n++, memcpy(q->at, l->pos, 12), memcpy(q->dir, l->kind == NIGHT_LANTERN ? look : l->dir, 12), q->reach = l->reach * (l->kind == NIGHT_STREET ? 1.25f : 1), q->glass = l->size, q->view = -1, q->cone = l->cone > -.99f ? l->cone - 1.001f : -2.0f;
        if (fabsf(q->dir[0]) > .9f) a[0] = 0, a[2] = 1;
        for (s = a[0] * q->dir[0] + a[2] * q->dir[2], k = 0; k < 3; k++) q->right[k] = a[k] - s * q->dir[k], q->colour[k] = l->colour[k] * much;
        for (s = sqrtf(q->right[0] * q->right[0] + q->right[1] * q->right[1] + q->right[2] * q->right[2]), k = 0; k < 3; k++) q->right[k] /= s;
    }
    for (i = 0; i < g_fixed.n; i++) {                    /* seen from below and from the side they glow too */
        static const float glow[NIGHT_KINDS] = {22, 14, 60, 9, 7, 0, 22, 0}; const night_lamp *l = &g_fixed.lamp[i]; float d[3], s; uint8_t colour[4];
        if (l->kind == NIGHT_CITY || l->kind == NIGHT_TUNNEL || (g_fixed.without >> l->kind & 1)) continue;            /* its picture or its glass shows it */
        for (k = 0; k < 3; k++) d[k] = v->eye[k] - l->pos[k];
        if ((s = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2])) > 9000 || s < 1 || night_shine(l, v->time) <= 0 || night_down(g_place, l)) continue;
        for (k = 0; k < 3; k++) d[k] /= s, colour[k] = (uint8_t)(255 * powf(l->colour[k], 1 / 2.2f));
        { const float to = d[0] * l->dir[0] + d[1] * l->dir[1] + d[2] * l->dir[2]; colour[3] = 255, effects_lamp(l->pos, d, glow[l->kind], colour, l->cone < -.99f ? .8f : SDL_clamp(.35f + to, .12f, 1.f), v->eye, v->right, v->up, v->tan_y); }
    }
    *all = o;
    return n;
}
static int fire_lamps(const lamp *l, int n, const lamp **all)          /* fires and sparks light up what is around them */
{
    static lamp o[LAMPS]; effect_light f[8]; int i; const int m = effects_lights(f, 8);
    if (!m) return n;
    for (n = SDL_min(n, LAMPS - m), memcpy(o, l, (size_t)n * sizeof *o), i = 0; i < m; i++) { lamp *q = &o[n++]; memset(q, 0, sizeof *q), memcpy(q->at, f[i].at, 12), memcpy(q->colour, f[i].colour, 12), q->reach = f[i].reach, q->right[0] = 1, q->dir[1] = -1, q->glass = 4, q->cone = -2, q->view = -1; }
    *all = o;
    return n;
}
static void shrunk(drive_pose *q, int body) { const float s = arms_on() ? arms_size(body) : 1; int k; if (s < 1) for (k = 0; k < 9; k++) q->axis[k / 3][k % 3] *= s; }         /* its lamps go with it */
static wr2_mesh_vertex g_tracer[24]; static int g_tracers /* its corners; 0 = the shots of the guns are things like the others */;
static void tracers(float level);
static void show_effects(const draw_view *v, int driving)
{
    drive_pose q; int first[EFFECT_KINDS + 1], i, j; float at[3][4];
    lamps_begin(v->eye, v->fwd, (1 - SDL_clamp(v->night, 0.f, 1.f)) * (v->look & LOOK_RAIN && v->air ? 1 - SDL_max(SDL_min(v->air->rain * 3, 1), SDL_min((v->air->wet + v->air->white) * 2, 1)) : 1));
    for (i = 0; driving && i <= g_rivals; i++) {
        const car *c = i ? &g_other[i - 1] : &g_car;
        drive_between(i ? &g_poses[i - 1][0] : &g_pose[0], i ? &g_poses[i - 1][1] : &g_pose[1], g_rest, &q), shrunk(&q, i);
        for (j = 0; j < c->nspots; j++) if (c->spot[j].kind == 1) { const float big[2] = {5, 6}; spot_at(&q, &c->spot[j], 1, at), effects_flame(i, &g_flame, g_pipes && c->spot[j].size[1] < 10 ? big : c->spot[j].size, (const float (*)[4])at, v->eye); }
        { const int signs = i ? g_lan_signs[i] : g_shown; lamps(c, &g_lamps[i], &q, g_stop[i], drive_damage(i) && drive_damage(i)->dead ? fmodf(g_seconds, 1) < .5f ? 3 : 0 : (fmodf(g_seconds, 1) < .5f ? signs >> 2 & 3 : 0) | (signs & 2) << 1, 0, v); }
    }
    for (i = 0; i < g_street; i++) if (g_street_pose[i][1].resets) drive_between(&g_street_pose[i][0], &g_street_pose[i][1], g_rest, &q), shrunk(&q, DRIVE_CARS + i), lamps(&g_kind[g_kind_of[i]], &g_street_lamps[i], &q, g_street_stop[i], g_street_signs[i], g_street_siren[i], v);
    line_lamps(v);
    { const lamp *l; const lamp_view *w; int nw; int n = lamps_end(&l, &w, &nw); if ((v->night > 0 && v->look & LOOK_NIGHT) || (night_by_day && v->look && v->day & DAY_TUNNELS)) n = fixed_lamps(v, l, n, &l); if (v->look & LOOK_CRASH) n = fire_lamps(l, n, &l); draw_lamps(l, n, w, nw); }
    tracers(v->look == LOOK_ORIGINAL ? 1 : .35f);          /* the modern look makes what gives light five times as bright */
    if (!g_photo.on) { static guide_light l[400]; const int n = guide_lights(v->eye, l, SDL_arraysize(l)); for (i = 0; i < n; i++) effects_board(&g_board, (const float (*)[4])l[i].at, l[i].colour); }
    if (!g_photo.on && driving && g_last.ideal > 1) { static guide_piece l[GUIDE_STRIP]; const int n = guide_strip(l, GUIDE_STRIP, g_last.ideal > 2); for (i = 0; i < n; i++) effects_strip((const float (*)[3])l[i].at, l[i].along, (const uint8_t (*)[4])l[i].colour); }
    { const effect_corner *o = effects_show(v->eye, v->right, v->up, (g_rest - 1) / DRIVE_RATE, first); draw_effects(o, first, g_fxpic); }
}
static int parts_of(const car *c, int i, int body, draw_thing *g, int at); static int bits_of(draw_thing *g);
/* the best lap drives along. Its clock is that of the lap */
static char g_ghosts[600];                               /* the folder, "" = none */
static float lap_time(void) { return g_race.time + (g_rest - 1) / DRIVE_RATE - g_race.car[0].since; }
static int lap_counts(void) { return g_ghosts[0] && g_race.on && !g_ngates && !g_film.on && !g_race.car[0].there && g_race.wait <= 0; }
static int ghost_runs(void) { return lap_counts() && g_last.ghost && (g_last.ghost > 1 || !g_rivals); }
static int ghost_there(drive_pose *p) { return ghost_runs() && ghost_at(lap_time(), p); }
static struct { int at /* the third it is in */, done /* 1 .. 3, 0 = none */, rated; float since, lost /* s of the lap, behind the best one, when it began */, time, behind, shown; int sure /* lost is known */, near /* the way of the best lap is beside it */; float gap; } g_third;
static void third(int done, float now, float behind, int rated) { g_third.done = done, g_third.time = now - g_third.since, g_third.behind = behind - g_third.lost, g_third.rated = rated && g_third.sure, g_third.sure = rated, g_third.shown = 4, g_third.since = now, g_third.lost = behind; }
static void ghosts(void)                                 /* after each step */
{
    static int laps; const race_car *c = &g_race.car[0]; drive_spot q; const float best = ghost_best();
    if (!g_ghosts[0] || !g_race.on || g_ngates || g_film.on || g_race.wait > 0) { laps = 0; if (!g_film.on) memset(&g_third, 0, sizeof g_third); return; }
    g_third.shown -= 1.f / DRIVE_RATE;
    if (c->laps > laps) { if (g_third.at == 2) third(3, c->last, best > 0 ? c->last - best : 0, best > 0); g_third.at = 0, g_third.since = g_third.lost = 0, g_third.sure = 1, ghost_done(c->last); }
    if (!g_race.time) g_third.sure = 1;
    laps = c->laps, g_third.near = 0;
    if (c->there) return;
    g_third.near = ghost_gap(g_pose[1].pos, g_race.time - c->since, &g_third.gap);      /* in every step, or it would lose its way */
    ghost_add(&g_pose[1], g_race.time - c->since);
    if (g_third.at < 2 && drive_where(0, &q) && q.laps == c->laps && q.lap > 1 && q.along > q.lap * (g_third.at + 1) / 3 && q.along < q.lap * (g_third.at + 1.5f) / 3) third(++g_third.at, g_race.time - c->since, g_third.near ? g_third.gap : 0, g_third.near);
}
static int g_behind;                                     /* looks back */
/* who sits in the cars; g[5 * i] is car i. In one's own seat there is no head before the eye */
static int people_of(const drive_pose *p, draw_thing *g, int at)
{
    static wr2_mesh_vertex *now[DRIVE_CARS]; static float held[DRIVE_CARS]; int i, k, n = 0;
    for (i = 0; i <= g_rivals; i++) {
        const car *c = i ? &g_other[i - 1] : &g_car; const int *model = i ? g_other_model[i - 1] : g_model; const float steer = SDL_clamp(i ? g_poses[i - 1][1].steer : p->steer, -.45f, .45f);
        if (c->nmeshes != 5 || !c->mesh[CAR_DRIVER].nverts) continue;
        if (c->hold[0] && fabsf(steer - held[i]) > .004f && (now[i] || (now[i] = malloc(sizeof **now * c->mesh[CAR_DRIVER].nverts)))) held[i] = steer, wr2_driver_turns(c, steer, now[i]), draw_shape(model[CAR_DRIVER], now[i]);
        for (k = CAR_DRIVER; k < CAR_MESHES; k++) if (model[k] >= 0 && !(!i && k == CAR_HEAD && !g_film.on && !g_photo.on && g_last.view == VIEW_INSIDE && !g_behind)) g[at + n] = g[5 * i], g[at + n].model = model[k], g[at + n].id = ID_DRIVERS + 2 * i + k - CAR_DRIVER, g[at + n].without = 0, g[at + n++].dirt = 0;
    }
    return n;
}
/* ---- weapons (arms.c): what they do to the cars, how it looks and sounds */
static int old_track(const char *name) { if (!SDL_strncasecmp(name, "n2_", 3)) name += 3; return !SDL_strncasecmp(name, "N1", 2) || !SDL_strncasecmp(name, "R1", 2); }      /* of N.I.C.E. 1 */
static int g_sandy;                                      /* a desert of N.I.C.E. 1; also while one only flies about */
static int n1_car_rules(const car *c) { return !drive_n1old && ((g_place && old_track(g_place->name)) || !SDL_strncmp(c->code, "N1", 2)); }      /* a race or a car of N.I.C.E. 1 */
static int g_shape[ARMLOOK_ALL]; static float g_mount[DRIVE_CARS][ARMLOOK_ALL - ARMS_ALL][3];       /* what each car carries of it, and where */
static int g_gun;                                        /* the player's machine gun fires */
static int g_first_arm = -1, g_fires /* steps between two shots */;                             /* for tests */
static void take_arms(const char *track)                 /* before the scenery, after the cars */
{
    static car c; int i, k, model[5]; const int original = !g_last.extra[EXTRA_OWN_ARMS], old = old_track(track);
    for (g_tracers = 0, i = 0; i < ARMLOOK_ALL; i++) {
        int there = original && (i < ARMS_ALL || old) && armed() && armlook_model(g_nice2, nice1_folder(), old, i, &c);
        if (there && (i == ARM_GATLING || i == ARM_NAILGUN) && c.mesh[0].nverts <= (int)SDL_arraysize(g_tracer) && c.npictures) {   /* a picture that is added as light: not a thing */
            memcpy(g_tracer, c.mesh[0].vert, c.mesh[0].nverts * sizeof *g_tracer), g_tracers = c.mesh[0].nverts, g_fxpic[EFFECT_SHOT] = draw_texture(&c.picture[0]);
            g_shape[i] = -1, car_free(&c), memset(&c, 0, sizeof c); continue;
        }
        there = there || (i < ARMS_ALL && arms_shape(i, &c));
        g_shape[i] = there && take_car(&c, model) ? model[0] : -1, car_free(&c), memset(&c, 0, sizeof c);
    }
    for (i = 0; i <= g_rivals; i++) for (k = ARMS_ALL; k < ARMLOOK_ALL; k++) armlook_mount(i ? &g_other[i - 1] : &g_car, k, g_mount[i][k - ARMS_ALL]);
}
/* N.I.C.E. 1's cars show their machine gun and their mines; body = the car's own thing, things = all five of each racer */
static int carried_of(draw_thing *g, const draw_thing *things)
{
    int i, k, r, n = 0, shots[ARMS_ALL];
    for (i = 0; arms_on() && i <= g_rivals; i++) {
        arms_left(i, shots);
        for (k = ARMS_ALL; k < ARMLOOK_ALL; k++) {
            const float *at = g_mount[i][k - ARMS_ALL];
            if (g_shape[k] < 0 || (k == ARMLOOK_GUN ? shots[ARM_GATLING] < 0 : k == ARMLOOK_RACK ? shots[ARM_MINE] < 0 : shots[ARM_MINE] <= 0)) continue;
            g[n] = things[5 * i], g[n].model = g_shape[k], g[n].id = 0, g[n].only = 0, g[n].without = 0, g[n].dirt = 0;
            for (r = 0; r < 3; r++) g[n].at[r][3] += g[n].at[r][0] * at[0] + g[n].at[r][1] * at[1] + g[n].at[r][2] * at[2];
            n++;
        }
    }
    return n;
}
static void tracers(float level)                         /* the guns' shots, among the effects */
{
    static arms_shot q[ARMS_SHOTS]; int i, k, r; const int m = g_tracers ? arms_shots(q, ARMS_SHOTS) : 0;
    for (i = 0; i < m; i++) if (q[i].kind == ARM_GATLING || q[i].kind == ARM_NAILGUN) {
        float at[3][4];
        for (k = 0; k < 3; k++) for (at[k][3] = q[i].pos[k], r = 0; r < 3; r++) at[k][r] = q[i].axis[r][k];
        effects_shot(g_tracer, g_tracers, (const float (*)[4])at, level);
    }
}
static int shots_of(draw_thing *g)
{
    static arms_shot q[ARMS_SHOTS]; int i, k, r, n = 0; const int m = arms_shots(q, ARMS_SHOTS);
    for (i = 0; i < m; i++) if (g_shape[q[i].kind] >= 0) {
        const int flat = q[i].kind == ARM_OIL || q[i].kind == ARM_NAILS || q[i].kind == ARM_BALLS, gun = q[i].kind == ARM_GATLING || q[i].kind == ARM_NAILGUN; const float s = flat ? SDL_min(1, .2f + q[i].age) * SDL_min(1, .05f + q[i].left) : 1;        /* it spreads, and shrinks again */
        for (k = 0; k < 3; k++) for (g[n].at[k][3] = q[i].pos[k] + (flat ? .15f * (i % 4) * q[i].axis[1][k] : 0), r = 0; r < 3; r++) g[n].at[k][r] = q[i].axis[r][k] * s;
        g[n].model = g_shape[q[i].kind], g[n].sign = gun, g[n++].id = 0;
    }
    return n;
}
static int arms_bodies(arms_body *b)
{
    int i, k;
    memset(b, 0, ARMS_BODIES * sizeof *b);
    for (i = 0; i < DRIVE_CARS + g_street; i++) {
        const int street = i >= DRIVE_CARS, j = i - DRIVE_CARS; const drive_pose *p = street ? g_street_pose[j] : i ? g_poses[i - 1] : g_pose; const car *c = street ? &g_kind[g_kind_of[j]] : i ? &g_other[i - 1] : &g_car; arms_body *q = &b[i]; const wr2_damage *h; drive_spot at;
        if (street ? !p[1].resets : i > g_rivals) continue;
        memcpy(q->pos, p[1].pos, 12), memcpy(q->axis, p[1].axis, 36), h = street ? traffic_damage(j) : drive_damage(i);
        for (k = 0; k < 3; k++) q->vel[k] = p[1].resets != p[0].resets ? 0 : (p[1].pos[k] - p[0].pos[k]) * .1f * DRIVE_RATE;
        q->hi[0] = c->wheel[1].at[0] + 1.5f, q->hi[1] = 13, q->hi[2] = c->wheel[0].at[2] + 8, q->lo[0] = -q->hi[0], q->lo[1] = 0, q->lo[2] = c->wheel[2].at[2] - 8, q->mass = 1300;
        q->old = !street && n1_car_rules(c);
        q->there = p[1].safe <= 0, q->tank = p[1].nitro > 0 ? 1.f : full_tank() > 0 && !(g_camp.of && g_camp.once) ? 1.f : 0.f;
        if (h) q->out = h->dead, q->flat = ((h->burst & 5) == 5 ? 1 : 0) | ((h->burst & 10) == 10 ? 2 : 0), q->hurt = h->total;
        if (street) q->out |= traffic_stopped(j);
        else { if (g_race.on) q->out |= g_race.car[i].dropped != 0, q->finished = g_race.car[i].there; if (drive_where(i, &at)) q->along = at.laps * at.lap + at.along; }
    }
    return DRIVE_CARS + g_street;
}
static void kits(void)                                   /* who has a repair set left: the pit lane's stops ask */
{
    int i, left[ARMS_ALL];
    for (i = 0; i <= g_rivals; i++) arms_left(i, left), drive_who(i), drive_n1kit(left[ARM_REPAIR] > 0);
    drive_who(0);
}
static void arms_begin(void)                             /* once all cars stand in their places */
{
    int i; const int hot = g_race.on && g_last.knock >= RACE_DEATH;
    if (!armed()) return;
    arms_start(g_ground, DRIVE_CARS, !g_race.on || g_first_arm >= 0 ? 0 : hot ? 8.f : 15.f, g_race.on && g_race.kind == RACE_RUSH, g_race.on && g_race.kind == RACE_DEATH), g_armed = 1, noise_arms(g_nice2);
    if (g_place && old_track(g_place->name)) arms_n1(1, 1);        /* on a track of N.I.C.E. 1 its two weapons come on top */
    if (g_camp.of) for (i = 0; i <= g_rivals; i++) if (g_camp.car[i].load[0] != -2) arms_load(i, g_camp.car[i].load);
    for (i = 1; i <= g_rivals; i++) arms_self(i, g_race.on);
    if (g_self > 0) arms_self(0, 1);
    if (g_first_arm >= 0) arms_give(0, g_first_arm);
    kits();
}
static struct { int seen[TRAFFIC_MOST], last[TRAFFIC_MOST]; } g_felled;
static void weapons(const drive_input *in)               /* after all have moved */
{
    static arms_body b[ARMS_BODIES]; const arms_hit *h; const arms_news *q; static arms_shot s[ARMS_SHOTS]; drive_spot at; int i, k, n; static int turn;
    if (g_race.on && g_race.kind == RACE_RUSH) for (i = 0; i < g_street; i++) {       /* who has stopped it: by a weapon, or by running into it */
        const drive_pose *p = &g_street_pose[i][1]; const int down = traffic_stopped(i); int who = arms_struck(DRIVE_CARS + i); float best = 150 * 150;
        if (p->resets != g_felled.last[i]) g_felled.last[i] = p->resets, g_felled.seen[i] = 0;
        if (!down || g_felled.seen[i]) continue;
        for (g_felled.seen[i] = 1, k = 0; who < 0 && k <= g_rivals; k++) { const float *o = k ? g_poses[k - 1][1].pos : g_pose[1].pos, x = o[0] - p->pos[0], z = o[2] - p->pos[2]; if (x * x + z * z < best) best = x * x + z * z, who = k; }
        if (who >= 0 && who < g_race.cars && g_race.wait <= 0 && !g_race.won) { g_race.car[who].score++; if (!who) sound_play(SOUND_GATE); }
    }
    if (!arms_on()) return;
    if (in && !(g_self > 0)) arms_fire(0, in->fire, in->arm);
    n = arms_bodies(b), arms_step(b, n, g_race.on ? g_race.time : 1e4f, drive_where(0, &at) ? at.lap : 0, 1.f / DRIVE_RATE);
    for (n = arms_hits(&h), i = 0; i < n; i++) {
        noise_hit(h[i].what, !h[i].by, !h[i].body);
        if (h[i].body < DRIVE_CARS) { if (h[i].body <= g_rivals) drive_who(h[i].body), h[i].what == ARM_DEFLECTOR ? drive_spare(1) : (void)0, h[i].heal > 0 ? drive_heal(h[i].heal) : drive_struck(h[i].at, h[i].dv, h[i].keeps, h[i].spin, h[i].hurt * (g_camp.of && g_camp.fierce ? 2.5f : 1), h[i].flat, h[i].mends); }
        else traffic_struck(h[i].body - DRIVE_CARS, h[i].at, h[i].dv, h[i].keeps, h[i].what == ARM_GATLING ? 3 : h[i].what == ARM_NAILGUN ? 1 : h[i].hurt * (h[i].what == ARM_GRENADE ? 10 : 5), h[i].what == ARM_MISSILE || h[i].what == ARM_MINE || h[i].flat);
    }
    for (i = 0; i <= g_rivals; i++) drive_who(i), drive_spare(0);
    kits();
    { static int mends[DRIVE_CARS]; for (i = 0; i <= g_rivals; i++) if (mends[i] != arms_mending(i)) { const wr2_damage *d = drive_damage(i); mends[i] = arms_mending(i), printf("repair set: car %d %s at %.1f %% damage\n", i, mends[i] ? "starts" : "is done", d ? d->total : 0); } }
    drive_who(0);
    for (n = arms_told(&q), i = 0; i < n; i++) {
        static const float none[3]; const float *v = q[i].body >= 0 ? b[q[i].body].vel : none;
        if (q[i].what == ARMS_BOOM) effects_blast(q[i].at, v), effects_crash(1, q[i].at, v, 12, (const float[3]){.4f, .37f, .33f});
        else if (q[i].what == ARMS_SPARK) effects_crash(1, q[i].at, v, 4.5f, (const float[3]){.4f, .38f, .35f});
        else if (q[i].what == ARMS_ZAP || q[i].what == ARMS_CUT) { effects_zap(q[i].at, 12, 60); if (q[i].kind == ARM_EMP && q[i].body >= DRIVE_CARS) traffic_struck(q[i].body - DRIVE_CARS, q[i].at, none, .3f, 5, 1); }
        noise_arm(q[i].what, q[i].kind, q[i].at, !q[i].body);
    }
    for (n = arms_shots(s, ARMS_SHOTS), turn++, i = 0; i < n; i++) if (s[i].kind == ARM_MISSILE || s[i].kind == ARM_EMP) { float p[3], v[3]; for (k = 0; k < 3; k++) p[k] = s[i].pos[k] - s[i].axis[2][k] * 6, v[k] = -8 * s[i].axis[2][k]; effects_trail(p, v, !((turn + i) & 1)); }
    for (i = 0; i < DRIVE_CARS + g_street; i++) if (b[i].there && !((turn + i) % 3) && arms_spell(i)) { const drive_hex *x = arms_spell(i); float p[3]; if (x->dead || x->steer < 0 || x->gas < 1 || x->brake < 1) for (k = 0; k < 3; k++) p[k] = b[i].pos[k] + b[i].axis[1][k] * 9; else continue; effects_zap(p, 14, x->dead ? 4 : 1); }
    { arms_view l; arms_look(0, &l), noise_chased(l.chased, 1.f / DRIVE_RATE), g_gun = l.arm == ARM_GATLING && l.count && in && in->fire && !l.wait; }
}
static void show_car(const drive_pose *p)
{
    static draw_thing g[7 * DRIVE_CARS + 2 * GATES + 7 + 8 + 5 * TRAFFIC_MOST + GUIDE_LINE + CAR_JOINTS * DRIVE_CARS + CRASH_BITS + SIGNS + ARMS_SHOTS + (ARMLOOK_ALL - ARMS_ALL) * DRIVE_CARS + POSTS]; drive_pose q; int i, n; memset(g, 0, sizeof g), n = things_of(p, &g_car, g_model, ID_CARS, g);
    const int dirty = g_looks & LOOK_DIRT;
    const float passed = shade_time(); g_nblob = g_ncast = 0, car_shadow(g, 0, 0, &g_car, p, passed, 0);
    for (i = 0; i < g_rivals; i++) drive_between(&g_poses[i][0], &g_poses[i][1], g_rest, &q), n += things_of(&q, &g_other[i], g_other_model[i], ID_CARS + 5 * (i + 1), g + n), car_shadow(g, n - 5, i + 1, &g_other[i], &q, passed, 0);
    for (i = 0; dirty && i < 5 * (g_rivals + 1); i++) g[i].dirt = effects_dirt(i / 5), g[i].snowed = effects_snowed(i / 5);
    for (i = 0; dirty && i < n; i++) if (g[i].id >= ID_TRAFFIC && g[i].id < ID_PARTS) g[i].snowed = .6f * weather_now()->white;      /* those have been on their way for long */
    for (i = 0; i <= g_rivals; i++) n += parts_of(i ? &g_other[i - 1] : &g_car, i, 5 * i, g, n);
    n += people_of(p, g, n);
    n += bits_of(g + n);
    for (i = 0; i < g_street; i++) if (g_street_pose[i][1].resets) drive_between(&g_street_pose[i][0], &g_street_pose[i][1], g_rest, &q), n += things_of(&q, &g_kind[g_kind_of[i]], g_street_model[i], ID_TRAFFIC + 5 * i, g + n), blob_under(g + n - 5, &g_kind[g_kind_of[i]], q.touching, 216 / 255.f), shade_five(g + n - 5, &q);
    n += shots_of(g + n), n += carried_of(g + n, g);
    n += posts_of(p, g + n);
    if (g_photo.on) { draw_things(g, n), show_shadows(); return; }        /* what only shows the way is not in the world */
    n += signs_of(p, g + n);
    if (ghost_there(&q)) for (memcpy(q.spring, p->spring, sizeof q.spring), i = things_of(&q, &g_car, g_model, 0, g + n); i--; n++) g[n].id = 0, g[n].sign = 2;
    n += gates_of(p, g + n), n += lights_of(g + n);
    if (g_last.ideal == 1 && g_ideal_model >= 0) { static float at[GUIDE_LINE][3][4]; const int m = guide_line(at); for (i = 0; i < m; i++) g[n].model = g_ideal_model, g[n].sign = 1, memcpy(g[n++].at, at[i], sizeof at[i]); }
    draw_things(g, n), show_shadows();
    if (g_hangs) { draw_view v = {0}; memcpy(v.eye, g_sight.eye, 12), memcpy(v.fwd, g_sight.fwd, 12), memcpy(v.up, g_sight.up, 12), v.tan_y = g_sight.tan_y, hang(&v); }
}
static float g_aside[2];            /* looks back; the stick, smoothed */
static void chase(const drive_pose *p, float dt /* < 0 = at once */, draw_view *v, float *yaw, float *pitch)
{
    camera_look o; const float turned[2] = {g_turned[0] + g_aside[0], g_turned[1] + g_aside[1]}; camera_ours = g_last.extra[EXTRA_CAMERA];
    camera_follow(p, dt, camera_can(g_last.view) ? g_last.view : VIEW_FAR, g_behind, turned, g_ground, g_water, &o);
    *yaw = atan2f(o.fwd[0], o.fwd[2]), *pitch = asinf(SDL_clamp(o.fwd[1], -1.f, 1.f));
    memcpy(v->eye, o.eye, 12), v->tan_y = v->look == LOOK_ORIGINAL && camera_ours && g_last.view < VIEW_INSIDE ? .52f : o.tan_y;
    g_tilted.on = 1, g_tilted.yaw = *yaw, g_tilted.pitch = *pitch, memcpy(g_tilted.right, o.right, 12), memcpy(g_tilted.up, o.up, 12);
}
/* what the driving mirror shows: from above the boot, a little down. 1 = there is one */
static int look_back(const draw_view *v, int w, int h)
{
    static draw_view b; const drive_pose *p = &g_pose[1]; drive_pose q; float s[3], back = g_car.wheel[2].at[2]; int k, mw, mh; camera_look o;
    if (!g_last.mirror || g_film.on || g_behind || !menu_mirror(w, h, &mw, &mh)) { draw_mirror(NULL, 0, 0); return 0; }
    drive_between(&g_pose[0], p, g_rest, &q), b = *v;
    for (k = 0; k < 3; k++) b.eye[k] = q.pos[k] + q.axis[1][k] * 11 + q.axis[2][k] * (back - 6), s[k] = -q.axis[2][k];
    camera_axes(atan2f(s[0], s[2]), asinf(SDL_clamp(s[1], -1.f, 1.f)) - .03f, &o);
    memcpy(b.fwd, o.fwd, 12), memcpy(b.right, o.right, 12), memcpy(b.up, o.up, 12), b.tan_y = .13f;
    draw_mirror(&b, mw, mh);
    return 1;
}
/* ---- the opponents: World Racing 2's cars that are about as fast as this one */
static char g_other_code[RIVALS][32], g_other_name[RIVALS][24]; static front_driver g_people[32]; static int g_npeople, g_people_from;
static const char *rival_name(int i) { return (g_last.names || g_camp.of || g_lan_on) && g_other_name[i][0] ? g_other_name[i] : g_other[i].title; }
static int g_rival_from /* the next ones stand behind so many */, g_other_paint[RIVALS]; static int g_nicer;                                      /* the next opponents are of N.I.C.E. 2 */
static int take_rival(int at, const char *code, int paint)              /* 1; 0 = not that car, -1 = no more room */
{
    at += g_rival_from;
    char why[300]; const front_driver *w = g_npeople ? &g_people[(g_people_from + at) % g_npeople] : NULL;
    snprintf(g_other_name[at], sizeof g_other_name[0], "%s", w ? w->name : ""), wr2_plate(w ? w->plate : 1 + at % 12, w ? w->plate_text : "WR2"), wr2_dress(NULL, NULL, 1);
    if (!(g_nicer ? nice2_load_car(g_nice2, code, paint, &g_other[at], why, sizeof why) : wr2_load_car(g_folder, code, paint, &g_other[at], why, sizeof why))) { fprintf(stderr, "%s\n", why); return 0; }
    if (g_nicer && (g_frail || armed())) dents_split(&g_other[at], 2.5f);
    snprintf(g_other_code[at], sizeof g_other_code[0], g_nicer ? "%.30s" : "@%.30s", code);
    g_other_paint[at] = paint, lamps_make(&g_lamps[at + 1], g_other[at].spot, g_other[at].nspots);
    return take_car(&g_other[at], g_other_model[at]) ? 1 : -1;
}
static int g_alike;                                      /* the next opponents are of the car's own class, as far as there are any */
static int g_rough;                                      /* ours: the track leads over rocks (kind 4 of the original's table): only cars for that get through, whatever the player drives */
static int rough(const char *scenery, int track, menu_choice *m)
{
    const wr2_front *f; int i;
    if (!track || !menu_load(g_folder, g_nice2, m)) return 0;
    for (f = menu_front(), i = 0; i < f->ntracks; i++) if (!f->track[i].way && f->track[i].number == track && f->track[i].scenery > 0 && f->track[i].scenery < 7 && !SDL_strcasecmp(front_scenery[f->track[i].scenery], scenery)) return f->track[i].kind == 4;
    return 0;
}
/* across the games: 1 = made for racing, 2 = road, 4 = off the road, 9 = buses, lorries, karts and the like; how: 0 = only that game's own number */
static int class_of(int nice, const char *code, int own, int both)
{
    if (!nice) return both && own == 3 ? 2 : own;
    { float lo[3], hi[3]; char *t = nice2_drive_text(g_nice2, code, lo, hi), *a = t ? strstr(t, "#KLAS") : NULL; int k = 0; if (a) a += 5, a += strspn(a, "\"| \t\r\n"), k = atoi(a); free(t); return !both || !k ? k : k == 4 ? 1 : k == 7 ? 4 : k <= 3 ? 2 : 9; }
}
#define OTHER_CLASS 10.f                                 /* only when there are no more of its own */
static folders wr2_codes(void) { folders l = folders_of(g_folder, "Autos"); char twin[16][32]; int i, n = wr2_car_twins(g_folder, twin, 16); for (i = 0; i < n; i++) folders_one(&l, "", twin[i]); return l; }
static int find_wr2(const char *code, int want)
{
    char why[300]; folders l; int i, k, got = 0; wr2_car_data mine, d; float *off;
    if (code[0] != '@' || !wr2_car_facts(g_folder, code + 1, &mine, why, sizeof why)) return 0;
    l = wr2_codes(), off = SDL_calloc((size_t)l.n + 1, sizeof *off);
    for (i = 0; off && i < l.n; i++) off[i] = strlen(l.name[i]) + 2 < sizeof g_other_code[0] && SDL_strcasecmp(l.name[i], code + 1) && wr2_car_facts(g_folder, l.name[i], &d, why, sizeof why) ? fabsf(logf(d.to_100 / mine.to_100)) + fabsf(logf(d.top_speed / mine.top_speed)) + ((g_rough || g_alike) && d.klass != (g_rough ? 4 : mine.klass) ? OTHER_CLASS : 0) : 1e9f;
    while (l.n && off && got < want) {
        for (k = 0, i = 1; i < l.n; i++) if (off[i] < off[k]) k = i;
        if (!(off[k] < 1e8f)) break;
        off[k] = 1e9f, i = take_rival(got, l.name[k], got % 3);
        if (i < 0) break;
        got += i;
    }
    SDL_free(l.name), SDL_free(off);
    return got;
}
/* the same out of both games (others: 1 = N.I.C.E. 2, 2 = by turns), by how soon a car is at 100 km/h */
typedef struct { char code[32]; float off; int nice; } candidate;
static int by_off(const void *a, const void *b) { const candidate *x = a, *y = b; return x->off < y->off ? -1 : x->off > y->off ? 1 : SDL_strcmp(x->code, y->code); }
static void loads(float part);
static int find_rivals(const char *code, int want, int others)
{
    char dir[600], why[300]; candidate *c = NULL; int n = 0, i, k, got = 0; wr2_car_data d; float mine = 0; const int own = code[0] == '@', kin = code[0] == '~' && (!others || !nice2_is_game(g_nice2)) /* they among themselves */; int k1, k2;
    if (others && !nice2_is_game(g_nice2)) others = 0;
    if (own && !others) return find_wr2(code, want);
    if (own ? wr2_car_facts(g_folder, code + 1, &d, why, sizeof why) : 1) mine = own ? d.to_100 : drive_nice2_to_100(g_nice2, code);
    if (mine <= 0) return 0;
    k1 = class_of(!own, code, own ? d.klass : 0, 0), k2 = class_of(!own, code, own ? d.klass : 0, 1);
    for (k = 0; k < 2; k++) {                            /* first those of World Racing 2 */
        folders l; candidate *more;
        if (kin ? !k : (!k && others == 1) || (k && !others)) continue;
        snprintf(dir, sizeof dir, "%s/Autos", k ? g_nice2 : g_folder), l = kin ? (folders){0} : k ? folders_in(dir) : wr2_codes();
        if (kin) { const int all = guests(nice2_is_game(g_nice2) ? g_nice2 : NULL); for (i = 0; i < all; i++) folders_one(&l, dir, guest(i)); }
        if (k && !kin) for (i = 0; i < nice1_cars(); i++) folders_one(&l, dir, nice1_car(i));
        if ((more = SDL_realloc(c, ((size_t)n + (size_t)l.n + 1) * sizeof *c))) for (c = more, i = 0; i < l.n; i++) {
            float s;
            loads((k + (float)i / l.n) * .35f);
            if (strlen(l.name[i]) + 2 >= sizeof c->code || (k != own && !SDL_strcasecmp(l.name[i], code + own))) continue;
            s = k ? drive_nice2_to_100(g_nice2, l.name[i]) : wr2_car_facts(g_folder, l.name[i], &d, why, sizeof why) ? d.to_100 : 0;
            if (s > 0) snprintf(c[n].code, sizeof c->code, "%s", l.name[i]), c[n].nice = k, c[n].off = fabsf(logf(s / mine)), c[n].off += g_rough ? class_of(k, l.name[i], k ? 0 : d.klass, 1) == 4 ? 0 : OTHER_CLASS : g_alike && class_of(k, l.name[i], k ? 0 : d.klass, k == own) != (k == own ? k2 : k1) ? OTHER_CLASS : 0, n++;
        }
        SDL_free(l.name);
    }
    if (n) qsort(c, n, sizeof *c, by_off);
    while (got < want) {
        const int turn = kin ? 1 : others == 2 ? !(got & 1) : others; int r;
        for (i = 0; i < n && (c[i].off > 1e8f || c[i].nice != turn); i++) ;
        if (i == n) for (i = 0; i < n && c[i].off > 1e8f; i++) ;
        if (i == n) break;
        loads(.7f + .3f * got / want), c[i].off = 1e9f, g_nicer = c[i].nice, r = take_rival(got, c[i].code, got % 3), g_nicer = 0;
        if (r < 0) break;
        got += r;
    }
    SDL_free(c);
    return got;
}
static moment g_moment; static struct { int due, on, at; float rest; drive_pose now[MOMENT_CARS][2]; } g_again /* great moments, see again_watch */; static int seen_again(void) { return g_again.on; } static judge g_judge; static judge_line g_line_said; static tricks g_tricks; static int g_taken /* places won by overtaking */;
static int g_go, g_laps /* 0 = no race */, g_wr2 /* this car is of that game */; static float g_max_revs; static int g_rev_dial, g_kmh_dial, g_mph_dial;
/* ---- the career: its race under way, and what it wants to know of the drive */
static career g_career; static career_task g_task; static int g_on /* the race is one of the career */, g_free /* ... but driven alone, the career knows nothing of it */, g_keep = 1 /* it may be written */; static struct { int fast; float held, way; } g_did;
static void career_file(int write)
{
    static char t[20000]; char *b; const char *from = SDL_getenv("OPENWR2CE_CAREER"); int n;       /* only read, for tests */
    if (write) { if (g_keep && (n = career_save(&g_career, t, sizeof t)) > 0 && !SDL_SaveFile(beside("openwr2ce-career.txt"), t, n)) fprintf(stderr, "the career could not be written: %s\n", SDL_GetError()); return; }
    b = g_keep || from ? SDL_LoadFile(from ? from : beside("openwr2ce-career.txt"), NULL) : NULL;
    if (!career_load(&g_career, menu_front(), b)) { if (b && g_keep) SDL_RenamePath(beside("openwr2ce-career.txt"), beside("openwr2ce-career-damaged.txt")); career_new(&g_career, menu_front()); }
    SDL_free(b);
}
static int g_lap_points; static int g_places[DRIVE_CARS] /* where each car starts, from 1 on; [0] = 0: as usual */;
static float camp_strength(int i) { return SDL_clamp(g_camp.car[i].strength, 40, 100) / 100.f; }
static void camp_parts(int i)
{
    const campaign_car *c = &g_camp.car[i]; float by[5]; int k;
    for (k = 0; k < 5; k++) by[k] = c->times[k] ? c->times[k] / 1000.f : 1;
    if (c->times[0]) drive_nice2_times(by); else drive_nice2_parts(c->part);
}
static void camp_take(const campaign_race *r)            /* its rules instead of the player's settings, until the program starts anew */
{
    int i;
    for (i = 0; i < 8; i++) g_alone[i] = *g_cups[i];
    g_camp = *r, g_last.knock = r->kind, g_last.others = 1, g_last.alike = 0, g_last.rain = r->rain, g_last.nitro = r->nitro, g_last.arms = r->arms, g_last.frail = r->breaks, g_last.traffic = 0;
}
static int hard(void) { if (g_camp.of) return 0;
    if (g_on && g_task.soft) { const int s = g_strength ? g_strength : 80; return fair(s - s * 15 / 100); }      /* the original's middle setting; before what the race names, which is a stand-in there */
    return g_on && g_task.r.strength > 0 ? fair(g_task.r.strength) : g_strength; }
static int camp_rivals(void)
{
    int i, n = 0, k;
    for (i = 1; i < g_camp.cars; i++) {
        const campaign_car *c = &g_camp.car[i];
        loads((float)i / g_camp.cars), g_nicer = 1, k = take_rival(n, c->car, c->paint); if (!k) k = take_rival(n, g_camp.car[0].car, n % 3);
        g_nicer = 0; if (k <= 0) break;
        snprintf(g_other_name[n], sizeof g_other_name[0], "%s", c->name), n++;
    }
    for (memset(g_places, 0, sizeof g_places), i = 0, k = 0; i <= n; i++) k |= 1 << g_camp.car[i].grid;
    if (n && k == (2 << (n + 1)) - 2) for (i = 0; i <= n; i++) g_places[i] = g_camp.car[i].grid;
    return n;
}
static int career_rivals(void)
{
    const front_race *r = &g_task.r; int i, n = 0, k; const int want = r->open ? 0 : r->cars - 1;
    if (r->same == 2) { char c[34]; snprintf(c, sizeof c, "@%s", r->car); return find_rivals(c, want, 0); }
    for (i = 0; i < want; i++) { const char *c = r->same == 1 || !r->other[i % 5][0] ? r->car : r->other[i % 5]; if ((k = take_rival(n, c, (i + 1) % 6)) < 0) break; n += k; }
    return n;
}
static void gate_models(void)
{
    static const char *const name[THINGS] = {"CHECKPOINT_start", "CHECKPOINT1", "CHECKPOINT_finish", "Pfeil1", "Pfeil2"}; int i, k, model[5];
    for (i = 0; i < THINGS; i++) {
        g_thing_model[i] = wr2_load_thing(g_folder, name[i], &g_thing) && take_car(&g_thing, model) ? model[0] : -1;
        for (g_thing_side[i][0] = g_thing_side[i][1] = 0, k = 0; g_thing_model[i] >= 0 && k < g_thing.mesh[0].nverts; k++) g_thing_side[i][0] = SDL_min(g_thing_side[i][0], g_thing.mesh[0].vert[k].pos[0]), g_thing_side[i][1] = SDL_max(g_thing_side[i][1], g_thing.mesh[0].vert[k].pos[0]), g_thing_high = i < THING_ARROW ? SDL_max(g_thing_high, g_thing.mesh[0].vert[k].pos[1]) : g_thing_high;
        car_free(&g_thing);
    }
}
/* a way of gates outside the career: the place in the table of its races */
static void alone(int race)
{
    memset(&g_task, 0, sizeof g_task), g_task.r = menu_front()->race[race], g_task.index = race, g_task.gold = menu_front()->gold[race], g_task.of = 1, g_on = g_free = 1;
    g_task.r.cars = g_task.r.start = 1, g_task.r.init = 0, g_task.r.traffic = g_last.traffic;
}
/* where the player starts, and how much later than the first; the others take the places that are left */
/* a championship of one's own, beside the career */
/* the set-ups of all cars; the career drives them as built */
static setup_book g_book; static setup g_tuned /* of this drive */;
static void book_file(int write)
{
    static char t[SETUP_CARS * 60], old[sizeof t]; char *b; int n;
    if (!write) { b = g_keep ? SDL_LoadFile(beside("openwr2ce-setups.txt"), NULL) : NULL; if (g_keep) setup_read(&g_book, b); SDL_free(b), setup_write(&g_book, old, sizeof old); return; }
    if (!g_keep || (n = setup_write(&g_book, t, sizeof t)) <= 0 || !strcmp(t, old)) return;
    if (!SDL_SaveFile(beside("openwr2ce-setups.txt"), t, n)) fprintf(stderr, "the set-ups could not be written: %s\n", SDL_GetError()); else strcpy(old, t);
}
static setup tuned(const char *code, setup *others)      /* a replay says how it was */
{
    setup s = {{0}}; int bits;
    memset(others, 0, sizeof *others);
    if (g_film.on || g_film.file) { bits = film_from()->there >> 1, setup_from(&s, bits); if (!bits) others->at[SET_TYRES] = TYRES_ROAD; }
    else if (!g_on && !g_camp.of) s = setup_of(&g_book, code);
    return s;
}
static series g_series;
static void series_file(int write)
{
    char t[3000], *b; int n;
    if (write) { if (g_keep && (n = series_save(&g_series, t, sizeof t)) > 0 && !SDL_SaveFile(beside("openwr2ce-series.txt"), t, n)) fprintf(stderr, "the championship could not be written: %s\n", SDL_GetError()); return; }
    b = g_keep ? SDL_LoadFile(beside("openwr2ce-series.txt"), NULL) : NULL;
    if (!series_load(&g_series, b)) { if (b) SDL_RenamePath(beside("openwr2ce-series.txt"), beside("openwr2ce-series-damaged.txt")); series_new(&g_series); }
    SDL_free(b);
}
static int places_bits(void) { int i, v = 0; if (g_places[0]) for (i = 0; i <= g_rivals; i++) v |= (g_places[i] - 1) << (6 + 3 * i); return v; }
static void places_from(int things)                      /* of a replay */
{
    int i, seen = 0;
    memset(g_places, 0, sizeof g_places);
    if (!(things >> 6) || g_on) return;
    for (i = 0; i <= g_rivals; i++) g_places[i] = 1 + (things >> (6 + 3 * i) & 7), seen |= 1 << g_places[i];
    if (seen != (2 << (g_rivals + 1)) - 2) memset(g_places, 0, sizeof g_places);        /* two on one place, or behind the last */
}
static void series_result(void)                          /* the race is over */
{
    int place[DRIVE_CARS], i;
    for (i = 0; i < g_race.cars; i++) place[i] = g_race.car[i].place;
    series_settle(&g_series, place, g_race.cars);
    for (i = 1; i < g_race.cars; i++) snprintf(g_series.car_[i].name, sizeof g_series.car_[i].name, "%.23s", rival_name(i - 1));
    series_file(1);
}
static float late_at(int place) { const front_race *r = &g_task.r; return (r->lead_from ? place >= r->lead_from ? r->lead : 0 : (place - 1) * r->lead) / 10.f; }
static void measure(const drive_pose *p)
{
    if (g_race.wait > 0 || g_race.car[0].there) return;
    g_did.way += p->pace / DRIVE_RATE;                   /* the original's way to count: half a second on all wheels at that speed, then five until the next */
    if (p->speed * 3.6f < g_task.r.fast || !g_task.r.fast) g_did.held = 0; else if (p->touching == 15 && (g_did.held += 1.f / DRIVE_RATE) >= .5f) g_did.held = -4.5f, g_did.fast++;
}
/* the race is over for the career as soon as nothing that counts can still happen */
static int settled(void)
{
    int want[GOALS], i, next = g_race.car[0].place + 1; career c = g_career; const front_race *n; float need = 4;
    if (!g_on || !g_race.car[0].there || g_race.out) return g_race.after > need;
    career_limits(&g_task, g_gold, want);
    if (want[GOAL_AHEAD] >= 0) { need = SDL_max(need, want[GOAL_AHEAD] / 10.f + 1); if (g_task.r.place) next = SDL_max(next, g_task.r.place + 1); }
    for (n = menu_front()->race, i = 1; i < menu_front()->nraces; i++) if (n[i].mission == c.now && n[i].init == 4 && n[i].order == g_task.r.order + 1) need = 60;
    for (i = 0; i < g_race.cars; i++) if (g_race.car[i].place == next && g_race.car[i].there) need = 4;
    return g_race.after > need;
}
/* points for drifts, of the player's car; only on a track */
static drift g_drift; static float g_drifted /* s: how long the last one is still shown */;
static void drifts(void)
{
    static float was[3]; static int resets; const drive_pose *p = &g_pose[1]; drive_noise n; drive_spot at; drift_look q; int k; const int jump = p->resets != resets;
    if (!drive_sounds(0, &n) || !drive_where(0, &at)) { g_drift.state = 0, g_drift.points = 0; return; }
    for (q.sideways = 0, k = 0; k < 3; k++) q.sideways += jump ? 0 : (n.vel[k] - was[k]) * DRIVE_RATE * p->axis[0][k], q.vel[k] = n.vel[k], was[k] = n.vel[k];
    memcpy(q.right, p->axis[0], 12), memcpy(q.up, p->axis[1], 12), memcpy(q.forward, p->axis[2], 12), memcpy(q.track, at.ahead, 12), q.grip = n.grip, q.off = at.offset, q.calm = jump ? 0 : drive_calm(0), resets = p->resets;
    g_drifted = fmaxf(0, g_drifted - 1.f / DRIVE_RATE);
    if (drift_step(&g_drift, &q, 1.f / DRIVE_RATE)) g_drifted = 3;
}
/* overtaking, two wheels, jumps, and several at once; of the player's car */
static void does_tricks(void)
{
    static const char *const name[] = {"", "overtaking", "drift", "two wheels", "jump"};
    const drive_pose *p = &g_pose[1]; tricks_in q = {0}; drive_spot at; int i;
    if (!g_last.tricks || (g_race.on && g_race.wait > 0)) return;
    memcpy(q.pos, p->pos, 12), q.up[1] = 1, q.speed = p->speed, q.touching = p->touching, q.body = p->scraping, q.resets = p->resets, q.safe = p->safe;
    q.wall = drive_clear(0, BANG_WALL) <= 0, q.car = drive_clear(0, BANG_CAR) <= 0 || p->met > 0;
    q.place = g_race.on ? g_race.car[0].place : 0, q.race = !g_race.on || !g_race.car[0].there;           /* just driving about counts too: ours */
    if (g_race.on && !g_ngates && drive_where(0, &at)) q.route = 1, q.off = fabsf(at.offset) * 10, q.angle = acosf(SDL_clamp(p->axis[2][0] * at.ahead[0] + p->axis[2][1] * at.ahead[1] + p->axis[2][2] * at.ahead[2], -1.f, 1.f));
    q.drift_state = g_drift.state, q.drift_points = g_drift.points, q.drift_count = g_drift.count, q.drift_last = g_drift.last;
    g_tricks.gentle = g_last.tricks < 2, tricks_step(&g_tricks, &q, 1.f / DRIVE_RATE);
    if (g_tricks.ev.drop_drift) g_drift.state = 0, g_drift.points = g_drift.time = 0;
    if (g_film.on) return;
    for (i = 0; i < g_tricks.ev.nbanked; i++) if (g_tricks.ev.banked[i].kind != TRICK_DRIFT) printf("trick: %s %.1f at %.1f s\n", name[g_tricks.ev.banked[i].kind], g_tricks.ev.banked[i].value, g_race.time);
    for (i = 0; i < g_tricks.ev.nbanked; i++) if (g_race.on && g_tricks.ev.banked[i].kind == TRICK_OVERTAKE) g_taken += (int)g_tricks.ev.banked[i].value;
    if (g_tricks.ev.closed) printf("trick: %d at once\n", g_tricks.ev.closed);      /* no sound: the beep of a waypoint seconds later was taken for something else */
}
static void say(int number, const char *before, const char *after)
{
    char t[200];
    if (!menu_front()->text[number]) return;             /* started past the menu: the game's words are not read yet */
    snprintf(t, sizeof t, "%s%s%s", before, menu_front()->text[number], after), judge_say(&g_line_said, menu_small(t));
}
static judge_car judged(int car, const drive_spot *at)
{
    const drive_pose *p = car ? &g_poses[car - 1][1] : &g_pose[1]; judge_car c; drive_noise n = {0}; int k;
    drive_sounds(car, &n), memcpy(c.pos, p->pos, 12), memcpy(c.ahead, p->axis[2], 12), memcpy(c.vel, n.vel, 12), c.speed = p->speed, c.side = at->offset;
    for (c.with = 0, k = 0; k < 3; k++) c.with += p->axis[2][k] * at->ahead[k];
    return c;
}
/* what the player did wrong, and the line that says it and what went well */
static void judging(void)
{
    static const short error[] = {0, 553, 553, 554, 555}, cut[] = {0, 563, 564, 564, 565}, unfair[] = {0, 566, 566, 567, 568}, drifted[] = {0, 556, 556, 556, 557, 557, 558, 558, 559, 560, 561};
    static int drifts_; drive_blow b[32]; drive_spot at[2] = {{0}}; judge_in q = {0}; int i, new_[JUDGE_KINDS]; const int n = drive_blows(b, 32); char t[40]; const drive_pose *p = &g_pose[1];
    judge_moves(&g_line_said, 1.f / DRIVE_RATE, menu_letter, MENU_LINE);
    if (g_film.on || (g_race.on && (g_race.wait > 0 || g_race.car[0].there))) return;
    for (i = 0; i < g_tricks.ev.nbanked && g_last.tricks; i++) {
        const int kind = g_tricks.ev.banked[i].kind; const float v = g_tricks.ev.banked[i].value;
        if (kind == TRICK_OVERTAKE) snprintf(t, sizeof t, "%dx ", (int)v), say(562, t, "");
        if (kind == TRICK_TWO) snprintf(t, sizeof t, " %.1f %.20s", v, menu_front()->text[TRICK_TEXT_SECONDS]), say(TRICK_TEXT_TWO, "", t);
        if (kind == TRICK_JUMP && v >= 5) snprintf(t, sizeof t, " %.1f %.20s", v, menu_front()->text[TRICK_TEXT_METRES]), say(TRICK_TEXT_JUMP, "", t);
    }
    if (g_drift.count > drifts_ && (i = judge_grade(g_drift.last)) > 0) say(drifted[i], "", "");
    drifts_ = g_drift.count;
    if (!g_race.on) return;                              /* points are taken off in races only */
    if (!g_last.extra[EXTRA_NO_LINE]) { const wr2_damage *h = drive_damage(0); noise_radio(g_race.car[0].place, g_race.still ? g_race.still : g_race.cars, h && h->on ? fmaxf(h->motor, fmaxf(h->springs, h->body)) / 100 : 0, h && h->dead, 1.f / DRIVE_RATE); }
    q.track = !g_ngates && drive_where(0, &at[0]), q.resets = p->resets, q.speed = p->speed, q.pace = p->pace, q.beyond = drive_beyond(0), q.along = at[0].along, q.lap = at[0].lap, q.due = drive_due;
    for (i = 0; i < n; i++) {
        const int other = b[i].car ? b[i].car : b[i].other;
        if (b[i].what == BANG_WALL ? !b[i].car && !g_task.r.open : !b[i].car && b[i].other < 0) judge_wall(&g_judge, b[i].hard, p->speed);
        else if (b[i].what == BANG_CAR && (!b[i].car || !b[i].other) && other > 0 && other < DRIVE_CARS && drive_where(other, &at[1])) { const judge_car me = judged(0, &at[0]), it = judged(other, &at[1]); judge_met(&g_judge, other, b[i].hard, &me, &it); }
    }
    if (!judge_step(&g_judge, &q, 1.f / DRIVE_RATE, new_)) return;
    printf("%.1f s: points off: errors %d, short cut %d, unfair %d\n", g_race.time, new_[JUDGE_ERROR], new_[JUDGE_CUT], new_[JUDGE_UNFAIR]);
    if (new_[JUDGE_ERROR]) say(error[SDL_min(new_[JUDGE_ERROR], 4)], "", "");
    if (new_[JUDGE_CUT]) say(cut[SDL_min(new_[JUDGE_CUT], 4)], "", "");
    if (new_[JUDGE_UNFAIR]) say(unfair[SDL_min(new_[JUDGE_UNFAIR], 4)], "", "");
}
static void show_tricks(menu_show *s)
{
    int i;
    if (!g_last.tricks) return;
    for (i = 0; i < g_tricks.n; i++) {
        const trick *t = &g_tricks.e[i]; const float v = fabsf(t->value);
        if (t->kind == TRICK_DRIFT || (t->state != TRICK_RUNNING && t->left <= 0) || (t->kind == TRICK_JUMP && v < 5) || (t->kind == TRICK_TWO && v < .5f) || v <= 0) continue;     /* a mere hop is not worth a word */
        s->trick[s->ntricks].kind = t->kind, s->trick[s->ntricks].value = t->value, s->trick[s->ntricks++].solid = t->state == TRICK_RUNNING ? 1 : SDL_min(t->left, 1);
    }
    if (g_tricks.combo_time > 0 && abs(g_tricks.combo) > 1) s->combo = g_tricks.combo;
}
static void settle(void)
{
    career_drive d; career_verdict v; int i; const int mission = g_career.now;
    { const wr2_damage *q = drive_damage(0); memset(&d, 0, sizeof d), d.damage = q ? q->total : 0; }
    d.cars = g_race.cars, d.out = g_race.out || !g_race.car[0].there, d.time = g_race.car[0].time, d.best = g_race.car[0].best, d.after = g_race.after, d.fast = g_did.fast, d.drifts = g_drift.total, d.average = d.time > 0 ? g_did.way / d.time * 3.6f : 0;
    for (i = 0; i < g_race.cars; i++) d.place[i] = g_race.car[i].place, d.time_at[g_race.car[i].place] = g_race.car[i].there ? g_race.car[i].time : 0;
    career_settle(&g_career, menu_front(), &g_task, g_gold, &d, &v), career_file(1), menu_verdict(&v, &g_task, mission), menu_open(MENU_VERDICT);
}
static struct { float way /* m */, top; int steps, first; } g_drove; static campaign_drive g_came /* of it; taken when the race is over, before anyone watches the replay */;
static void camp_result(void) { campaign_done(&g_camp, &g_came); }
static void camp_ends(void)
{
    campaign_drive *d = &g_came; const wr2_damage *h = drive_damage(0); int i;
    memset(d, 0, sizeof *d);
    for (i = 0; i < g_race.cars; i++) d->place[i] = g_race.car[i].place, d->time_of[i] = g_race.car[i].there ? g_race.car[i].time : 0;
    d->lap_points = g_lap_points, d->laps = g_race.car[0].laps, d->out = g_race.out || (h && h->dead) ? 1 : !g_race.car[0].there && !g_race.car[0].dropped ? 2 : 0, d->won = g_race.won > 0, d->km = g_drove.way / 1000, d->time = g_race.car[0].time, d->best = g_race.car[0].best;
    if (h && h->on) { const float w[6] = {h->motor, h->worst_tyre, h->brakes, h->springs, h->body, h->gearbox}; for (i = 0; i < 6; i++) d->worn[i] = (int)(w[i] + .5f); } else memcpy(d->worn, g_camp.worn, sizeof d->worn);
    if (arms_on()) arms_left(0, d->shots); else for (i = 0; i < ARMS_ALL; i++) d->shots[i] = -1;
    for (i = 0; i < g_race.cars; i++) {
        const wr2_damage *q = drive_damage(i); d->of[i].out = q && q->dead ? 1 : 0, d->of[i].best = g_race.car[i].best, d->of[i].hurt = q ? q->total : 0, d->of[i].tank = SDL_max(0, i ? g_poses[i - 1][1].nitro : g_pose[1].nitro);
        if (arms_on()) arms_left(i, d->of[i].shots); else memcpy(d->of[i].shots, g_camp.car[i].load, sizeof d->of[i].shots);
    }
}                      /* in this race, not in a replay of it */
static void drove(const char *code, const char *scenery, int track)                       /* the results are there: into the player's file */
{
    static const int fast[6] = {12, 10, 8, 4, 2, 0}; const race_car *c = &g_race.car[0]; const wr2_damage *h = drive_damage(0); profile_race r = {0}; char at[64]; int i, better = 0;
    snprintf(at, sizeof at, g_ngates ? "%s-G%d" : "%s-%d", scenery, track);
    for (i = 1; i < g_race.cars; i++) if (g_race.car[i].best > 0 && g_race.car[i].best < c->best) better++;
    r.car = code + (code[0] == '@'), r.track = at, r.career = g_on && !g_free, r.drift_goal = r.career && g_task.r.drifts > 0, r.finished = c->there && !g_race.out && !c->dropped, r.place = c->place;
    r.seconds = c->there ? c->time : g_race.time, r.km = g_drove.way / 1000, r.damage = h ? h->total : 0, r.top_speed = g_drove.top;
    if (g_race.cars > 1) r.lead = g_drove.steps ? 100 * g_drove.first / g_drove.steps : 0, r.best_lap = c->best > 0 ? fast[SDL_min(better, 5)] : 0;
    r.misfortune = g_judge.points[JUDGE_ERROR], r.cheating = g_judge.points[JUDGE_CUT], r.fairness = g_judge.points[JUDGE_UNFAIR], r.drifts = g_drift.count, r.drift_points = g_drift.total;
    if (g_last.tricks) r.overtaking = g_taken * 10, r.two_count = g_tricks.twos, r.two_tenths = g_tricks.two_sum, r.jump_count = g_tricks.jumps, r.jump_metres = (float)g_tricks.jump_sum, r.combo_count = g_tricks.combos, r.combo_sum = g_tricks.combo_total;
    r.alone = g_race.cars == 1;                          /* no place to win; laps and the makers' time pay instead */
    if (r.alone && g_ngates && g_gold > 0 && r.finished) { const int gold = (int)(g_gold * 10 + .5f), t = (int)(c->time * 10); r.extra[1] = (t <= gold ? gold : 2 * gold - t) / 100, r.extra[2] = t <= gold ? (gold - t) / 10 : 0; }
    else if (r.alone && !g_ngates) r.extra[0] = c->laps;
    adapt(), profile_drove(&g_who, &r), who_file(1);
}
static float full_tank(void) { return g_camp.of && g_camp.endless ? 0 : (g_on ? g_task.r.nitro : g_last.nitro) / 100.f; }      /* what the race gives */
static float tank_of(int car) { return g_camp.of && g_camp.once && !g_camp.endless ? g_camp.car[car].tank / 100.f : full_tank(); }        /* what this car starts with */
static struct { int car; float left /* s it is still shown */; } g_news;
static int armed(void) { return g_camp.of ? g_camp.arms : !g_on && (g_last.arms || (g_rivals && g_laps && g_last.knock >= RACE_DEATH)); }      /* who dropped out last */
/* when each car came past every fiftieth metre, for the gaps in the list of drivers; only for the display */
enum { MARKS = 256 };
static struct { float at[DRIVE_CARS][MARKS] /* s */, time, list /* 10 = it begins to come in */, rest /* s without it */, burst /* s the word of a burst tyre still stands */, lap; int mark[DRIVE_CARS], tyres; } g_gaps;
static void passing(const drive_spot *at)
{
    int i; const wr2_damage *q = drive_damage(0); const float dt = 1.f / DRIVE_RATE;
    if (g_race.wait > 0 || g_race.time < g_gaps.time) memset(&g_gaps, 0, sizeof g_gaps), g_gaps.rest = 15;
    if (q && q->on) { if (q->burst & ~g_gaps.tyres) g_gaps.burst = 3; g_gaps.tyres = q->burst; }
    g_gaps.time = g_race.time, g_gaps.lap = at[0].lap, g_gaps.burst = SDL_max(g_gaps.burst - dt, 0);
    if (g_gaps.list > 0) g_gaps.list = SDL_max(g_gaps.list - dt, 0), g_gaps.rest = 0; else if ((g_gaps.rest += dt) > 20) g_gaps.list = 10;       /* the original's times */
    for (i = 0; i < g_race.cars; i++) {
        const int m = (int)SDL_clamp(g_race.car[i].way / 50, 0, 1e8); int k;
        for (k = SDL_max(g_gaps.mark[i] + 1, m - MARKS + 1); k <= m; k++) g_gaps.at[i][k % MARKS] = g_race.time;
        g_gaps.mark[i] = SDL_max(m, g_gaps.mark[i]);
    }
}
static void list_of_drivers(menu_show *s)                /* how far each is behind the player, or ahead (< 0) */
{
    int order[DRIVE_CARS], i, k, n; const char *name;
    if (g_race.cars < 2 || g_ngates) return;
    for (race_order(&g_race, order), s->nrows = g_race.cars, s->list = g_gaps.list, i = 0; i < g_race.cars; i++) {
        const int who = order[i]; const race_car *c = &g_race.car[who], *me = &g_race.car[0]; const int m = SDL_min(g_gaps.mark[who], g_gaps.mark[0]), last = SDL_max(g_gaps.mark[who], g_gaps.mark[0]); const double ahead = me->way - c->way;
        name = who ? rival_name(who - 1) : g_who.name[0] ? g_who.name : g_car.title;
        for (n = k = 0; name[k] && n < 3; k++) if ((unsigned char)name[k] > 32 && (unsigned char)name[k] < 128) s->row[i].name[n++] = name[k];
        if (!who) s->own = i;
        s->row[i].there = c->dropped || c->wreck ? 2 : c->there != 0;
        if (g_gaps.lap > 1 && fabs(ahead) >= g_gaps.lap) s->row[i].laps = (int)(ahead / g_gaps.lap);
        if (who && m > 0 && last - m < MARKS) {          /* at the last mark both have passed; it grows while the one behind does not reach the next */
            const int front = ahead > 0 ? 0 : who, back = ahead > 0 ? who : 0; float gap = g_gaps.at[back][m % MARKS] - g_gaps.at[front][m % MARKS];
            if (last > m) gap = SDL_max(gap, g_race.time - g_gaps.at[front][(m + 1) % MARKS]);
            s->row[i].gap = back ? SDL_max(gap, 0) : -SDL_max(gap, .001f), s->row[i].timed = 1;
        }
    }
}
static void referee(void)
{
    static int laps[DRIVE_CARS];
    drive_spot at[DRIVE_CARS]; float speed[DRIVE_CARS]; int i, what;
    for (i = 0; i < g_race.cars; i++) if (!drive_where(i, &at[i])) { if (!g_ngates) return; memset(&at[i], 0, sizeof at[i]); } else speed[i] = i ? g_poses[i - 1][1].speed : g_pose[1].speed;
    what = race_step(&g_race, at, speed, 1.f / DRIVE_RATE), passing(at);
    if (g_race.beat > 0) campaign_lap(g_race.beat), g_race.beat = 0;
    if (g_race.car[0].laps > laps[0] && !g_gaps.list) g_gaps.list = 10;
    if (g_ngates) { const int k = race_through(&g_race, g_pose[1].pos, 1.f / DRIVE_RATE); if (k == RACE_GATE) sound_play(SOUND_GATE); if (k) what = k; }
    if ((what == RACE_FINISH || what == RACE_OUT) && g_band == 3 && !g_film.on && !g_film.file && g_race.cars > 1) g_adapt.drove = drive_level();
    for (i = 0; i < g_race.cars; i++) if (g_race.car[i].there || g_race.car[i].dropped) drive_done(i);
    for (i = 1; i < g_race.cars; i++) if (race_goes(&g_race, i)) drive_who(i), drive_go(!g_race.car[i].dropped);
    g_news.left -= 1.f / DRIVE_RATE;
    if (g_race.fell >= 0 && !g_film.on) printf("%.1f s: car %d dropped out, %d left\n", g_race.time, g_race.fell, g_race.still);
    if (g_race.fell > 0) g_news.car = g_race.fell, g_news.left = 4;
    if (g_on) measure(&g_pose[1]);
    if (!g_film.on && g_race.on && g_race.wait <= 0 && !g_race.car[0].there) g_drove.way += g_pose[1].pace / DRIVE_RATE, g_drove.top = SDL_max(g_drove.top, g_pose[1].speed * 3.6f), g_drove.steps++, g_drove.first += g_race.car[0].place == 1;
    if (g_race.car[0].laps > laps[0]) g_lap_points += g_race.cars + 1 - g_race.car[0].place;
    for (i = 0; i < g_race.cars; i++) { const int n = g_race.car[i].laps; if (n > laps[i] && n < g_race.laps && full_tank() > 0 && !(g_camp.of && g_camp.once)) drive_who(i), drive_nitro(full_tank(), 1); laps[i] = n; }      /* each lap fills it up */
    drive_who(0);
    if (what == RACE_COUNT && g_race.count <= 3) sound_play(SOUND_GO + g_race.count);
    if (what == RACE_FINISH || what == RACE_OUT) sound_play(SOUND_SELECT), drive_self(!g_task.r.open && !g_race.car[0].dropped ? .6f : 0, 0);       /* it rolls on by itself */
}

/* the map: gates to come, the others, this car */
static const guide_map *map_now(void)
{
    static guide_map m; static const uint8_t car[4] = {64, 255, 64, 255}, rival[4] = {255, 64, 64, 255}, fox[4] = {255, 190, 40, 255}, street[4] = {192, 120, 48, 255}; drive_pose q; int i;
    drive_between(&g_pose[0], &g_pose[1], g_rest, &q), guide_map_begin(&m, q.pos, q.axis[2]);
    for (i = SDL_min(g_race.at + 3, g_ngates) - 1; g_race.on && !g_race.car[0].there && i >= g_race.at; i--) { const uint8_t c[4] = {255, 255, 255, (uint8_t)(255 - 75 * (i - g_race.at))}; guide_map_spot(&m, g_gate[i].pos, GUIDE_CROSS, 9, c); }
    for (i = 0; i < g_street; i++) if (g_street_pose[i][1].resets) drive_between(&g_street_pose[i][0], &g_street_pose[i][1], g_rest, &q), guide_map_spot(&m, q.pos, GUIDE_DOT, 7, street);
    for (i = 0; i < g_rivals; i++) drive_between(&g_poses[i][0], &g_poses[i][1], g_rest, &q), guide_map_spot(&m, q.pos, GUIDE_DOT, g_race.on && g_race.fox == i + 1 ? 12.f : 9.f, g_race.on && g_race.fox == i + 1 ? fox : rival);
    drive_between(&g_pose[0], &g_pose[1], g_rest, &q), guide_map_spot(&m, q.pos, GUIDE_DOT, 9, car);
    return &m;
}
static void guide(void)                                  /* after each step */
{
    const drive_pose *p = &g_pose[1]; drive_noise q; float vel[3], grip = 1; int k;
    if (drive_sounds(0, &q)) memcpy(vel, q.vel, 12), grip = q.grip; else for (k = 0; k < 3; k++) vel[k] = p->axis[2][k] * p->speed;
    guide_step(p->pos, p->axis[2], vel, grip, g_last.arrows, 1.f / DRIVE_RATE);
}
static const char *lan_said(void);
static void fill(menu_show *s, int full)
{
    int i, order[DRIVE_CARS]; const race_car *c = &g_race.car[0]; const drive_pose *p = &g_pose[1];
    memset(s, 0, sizeof *s), s->count = -1, s->dials = g_last.dials, s->gear = p->gear, s->kmh = p->speed * 3.6f, s->revs = p->rpm, s->max_revs = g_max_revs, s->dial = g_rev_dial, s->kmh_dial = g_kmh_dial, s->mph_dial = g_mph_dial, s->view = g_behind ? -1 : camera_can(g_last.view) ? g_last.view : VIEW_FAR, s->held = p->held, s->up = g_wr2 ? p->up : p->gear > 0 && p->rpm > .93f * g_max_revs, s->clock = g_seconds, s->most = -1, s->nitro = full_tank() > 0 || p->turbine ? p->nitro : -1, s->boost = p->boost;
    { const wr2_damage *q = drive_damage(0); if (q) s->heat = q->heat; if (q && q->on) { const float part[6] = {q->motor, q->gearbox, q->springs, q->body, q->brakes, q->worst_tyre}, felt[6] = {q->bad_motor, q->bad_gearbox, q->bad_springs, q->bad_body, q->bad_brakes, wr2_damage_felt(q->worst_tyre)};
        const float flat = !q->burst ? 0.f : q->burst == 15 ? 100.f : 99.f;      /* cars of N.I.C.E. have one wear for all tyres: one cut by a weapon is not in it */
        memcpy(s->part, part, sizeof part), memcpy(s->felt, felt, sizeof felt), s->hurts = 1, s->wreck = q->dead, s->damage = (int)q->total;
        if (flat > s->part[5]) s->part[5] = flat, s->felt[5] = wr2_damage_felt(flat);
        if (q->fade > q->bad_brakes && q->brake_heat > 90) s->felt[4] = .99f, s->part[4] = 99.9f; } }
    s->said = lan_said();
    s->mirror = g_last.mirror && !g_behind ? g_night ? .25f : 1 : 0, s->miles = g_last.miles, s->hot = p->hot;
    s->drift = (int)g_drift.points, s->drifted = g_drifted > 0 ? g_drift.last : 0, s->drifts = g_drift.total, show_tricks(s);
    if (!g_last.extra[EXTRA_NO_LINE]) s->ticker = g_line_said.text, s->ticker_x = g_line_said.x, s->ticker_solid = g_line_said.solid;
    if (!g_race.on || !g_race.car[0].there) guide_turn(&s->turn);
    for (i = 0; g_last.arrows && i < g_nzones; i++) if (g_zones[i].kind == 9 && wr2_in_zone(&g_zones[i], p->pos) && p->axis[2][0] * g_zones[i].m[2] + p->axis[2][1] * g_zones[i].m[5] + p->axis[2][2] * g_zones[i].m[8] <= 0) {      /* a jump comes */
        static const guide_arrow jump = {GUIDE_JUMP, 1, {1, 0, 0}};
        s->turn = jump, s->turn.shown = fmodf(g_seconds, 1) < .5f ? 1.f : 0;
    }
    if (g_last.map) s->map = map_now();
    if (arms_on()) {
        arms_view a; arms_look(0, &a), s->arm = a.full > 0 || a.count ? a.arm + 1 : 0 /* it has none at all */, s->deflector = a.deflector, s->arm_name = arms_name(a.arm), s->arm_count = a.count, s->arm_full = a.full, s->arm_busy = a.busy, s->arm_wait = a.wait, s->chased = a.chased;
        if (s->arm && a.aims && !a.wait) { float d[3], z = 0, x = 0, y = 0; for (i = 0; i < 3; i++) d[i] = (a.target >= 0 ? a.at[i] : p->pos[i] + p->axis[1][i] * 9 + p->axis[2][i] * 600) - g_sight.eye[i], z += d[i] * g_sight.fwd[i], x += d[i] * g_sight.right[i], y += d[i] * g_sight.up[i]; if (z > 1) s->aim = a.target >= 0 ? 2 : 1, s->aim_at[0] = x / z / g_sight.tan_y, s->aim_at[1] = y / z / g_sight.tan_y; }
    }
    if (!g_race.on) return;
    if (!g_last.extra[EXTRA_NO_OFF] && !g_ngates && g_race.wait <= 0 && !g_race.car[0].there && g_race.kind < RACE_DEATH) {
        static int away; guide_astray o; float x = 0, z = 0;
        away = guide_off(p->pos, &o) && (o.beyond > 8 || (away && o.beyond > 2));       /* not at every kerb */
        for (i = 0; i < 3; i++) x += (o.to[i] - p->pos[i]) * p->axis[0][i], z += (o.to[i] - p->pos[i]) * p->axis[2][i];
        if (away) s->beyond = o.beyond, s->back = atan2f(x, z), s->elsewhere = o.other;
    }
    s->cars = g_race.cars, s->place = c->place, s->lap = c->laps + 1, s->laps = g_race.laps, s->there = c->there, s->last = c->last, s->best = c->best, s->time = c->there ? c->time : g_race.time;
    if (g_last.delta && lap_counts()) s->gap = g_third.near, s->behind = g_third.gap;
    if (g_last.delta && g_third.done && g_third.shown > 0) s->third = g_third.done, s->part_time = g_third.time, s->rated = g_third.rated, s->part_behind = g_third.behind;
    s->lap_time = c->there ? c->last : g_race.time - c->since, s->burst = g_gaps.burst > 0, list_of_drivers(s);
    if (g_race.out) s->there = c->dropped ? 3 : 2;
    s->kind = g_race.kind, s->won = g_race.won, s->fled = g_race.fled > 0 ? RACE_CAUGHT - g_race.fled : 0, s->hunters = g_race.fox >= 0 ? RACE_HEAD - (g_race.time - g_race.wait + g_race.late[0]) : 0, s->score = c->score, s->limit_left = RACE_LIMIT - g_race.time;
    if (g_race.knock || g_race.kind == RACE_DEATH) s->still = g_race.still + (c->dropped != 0); if (g_news.left > 0 && g_news.car <= g_rivals) s->news = rival_name(g_news.car - 1);
    s->target = g_camp.of && !g_film.on && !g_film.file ? campaign_limit() : 0;
    s->task = g_on, s->gate = g_race.at, s->gates = g_ngates, s->left = g_race.timed ? g_race.left : 0;
    if (g_on) { int want[GOALS]; career_limits(&g_task, g_gold, want), s->average_asked = SDL_max(want[GOAL_AVERAGE], 0), s->average = g_race.time > .5f ? g_did.way / g_race.time * 3.6f : 0, s->fast_asked = SDL_max(want[GOAL_FAST], 0), s->fast_done = g_did.fast, s->drifts_asked = want[GOAL_DRIFTS] > 0 ? want[GOAL_DRIFTS] : 0, s->most = s->hurts ? want[GOAL_DAMAGE] : -1, s->gold = g_task.r.open && want[GOAL_GOLD] > 0 ? want[GOAL_GOLD] / 10.f : 0, s->limit = want[GOAL_TIME] > 0 ? want[GOAL_TIME] / 10.f : 0; }
    if (g_race.count < 99 && (g_race.wait > 0 || g_race.time < 1)) s->count = g_race.count, s->count_left = SDL_clamp(g_race.wait > 0 ? g_race.wait - (g_race.count - 1) : 1 - g_race.time, 0, 1);
    if (g_last.retro && !g_race.car[0].there && g_race.count < 99) s->light = g_race.wait > 0 ? g_race.count <= 3 : g_race.time < 1.5f ? 2 : 0;       /* N.I.C.E. 1: red for three seconds, green for one and a half */
    if (full) for (race_order(&g_race, order), i = 0; i < g_race.cars; i++) { const race_car *k = &g_race.car[order[i]]; s->line[i].name = order[i] ? rival_name(order[i] - 1) : g_last.names && g_who.name[0] ? g_who.name : g_car.title, s->line[i].time = k->there && (order[i] || !g_race.out) ? k->time : 0, s->line[i].best = k->best, s->nlines++; if (!order[i]) s->mine = i; }
}
static void breaks(int who, dents *d, car_lamps *l_, const wr2_damage *h, const drive_pose *p, const float vel[3], int seen, uint64_t broken)       /* lamps and windows of a car that new blows have hit, and what flies about then */
{
    static const float glass[3] = {.72f, .82f, .84f}; int j, k, m; float at[3];
    for (j = SDL_max(h->blows < seen ? 0 : seen, h->blows - WR2_BLOWS); j < h->blows; j++) {
        const wr2_blow *b = &h->blow[j % WR2_BLOWS]; float dust[3] = {.52f, .49f, .45f}; ground_hit q; float to[3];
        for (m = 0; m < 3; m++) at[m] = p->pos[m] + p->axis[0][m] * b->at[0] + p->axis[1][m] * (b->at[1] + h->high) + p->axis[2][m] * b->at[2], to[m] = at[m] - (m == 1) * 30;
        if (g_ground && ground_ray(g_ground, at, to, &q) && q.tex >= 0 && q.tex < 256) for (m = 0; m < 3; m++) dust[m] = .25f + .6f * g_place->mean[q.tex][m] / 255.f;
        effects_crash(who, at, vel, b->hard * .05f, dust);
        for (k = 0; k < l_->n; k++) {
            car_lamp *l = &l_->l[k]; const float half[3] = {l->size, l->size * .7f, .5f};
            const float x = l->at[0] - b->at[0], y = l->at[1] - h->high - b->at[1], z = l->at[2] - b->at[2];
            if (l->broken || (dents_deep(b, h->high, l->at) <= .2f && (b->hard < 160 || x * x + y * y + z * z > b->hard * b->hard / 900))) continue;       /* hard ones reach further than in the original */
            for (l->broken = 1, m = 0; m < 3; m++) at[m] = p->pos[m] + p->axis[0][m] * l->at[0] + p->axis[1][m] * l->at[1] + p->axis[2][m] * l->at[2];
            effects_shards(at, p->axis, half, vel, l->colour, 7), drive_banged(BANG_GLASS, 0, at, b->hard * .05f);
        }
    }
    for (j = 0; j < d->nglass; j++) if ((d->broken & ~broken) >> j & 1) {
        const dents_glass *g = &d->glass[j]; const float big = g->half[0] + g->half[1] + g->half[2];
        for (k = 0; k < 3; k++) at[k] = p->pos[k] + p->axis[0][k] * g->at[0] + p->axis[1][k] * g->at[1] + p->axis[2][k] * g->at[2];
        effects_shards(at, p->axis, g->half, vel, glass, (int)SDL_min(8 + big * 6, 90)), drive_banged(BANG_GLASS, 0, at, 3 + big * 2);
    }
}
static void bodywork(void)                               /* what the blows of this step did to the bodies, what swings on them and what lies about */
{
    crash_car box[DRIVE_CARS + TRAFFIC_MOST]; crash_bang bang[16]; int i, k, n = 0; const int strong = g_last.damage != 1;
    for (drive_lively(strong), crash_strong = loose_strong = strong, i = 0; i <= g_rivals; i++) {
        const wr2_damage *h = drive_damage(i); const car *c = i ? &g_other[i - 1] : &g_car; const drive_pose *p = i ? g_poses[i - 1] : g_pose; dents *d = &g_dents[i]; flaps *f = &g_flaps[i]; const int seen = d->seen; const uint64_t broken = d->broken; float vel[3];
        for (k = 0; k < 3; k++) vel[k] = p[1].resets != p[0].resets ? 0 : (p[1].pos[k] - p[0].pos[k]) * .1f * DRIVE_RATE;
        memcpy(box[n].pos, p[1].pos, 12), memcpy(box[n].axis, p[1].axis, 36), memcpy(box[n].vel, vel, 12), box[n].hi[0] = c->wheel[1].at[0] + 1.5f, box[n].hi[1] = 13, box[n].hi[2] = c->wheel[0].at[2] + 8, box[n].lo[0] = -box[n].hi[0], box[n].lo[1] = 0, box[n].lo[2] = c->wheel[2].at[2] - 8, n++;
        if (!h || (!d->n && (!h->blows || !dents_make(d, c)))) continue;
        if (h->blows < seen) flaps_clear(f), lamps_hit(&g_lamps[i], NULL, 0);
        if (dents_follow(d, h, c->wheel[0].at[2], c->wheel[2].at[2], f->gone, strong)) draw_shape(i ? g_other_model[i - 1][0] : g_model[0], d->now);
        flaps_hurt(f, c, d->moved, wr2_rules.flaps), memset(d->moved, 0, sizeof d->moved);
        breaks(i, d, &g_lamps[i], h, &p[1], vel, seen, broken);
        flaps_step(f, c, i, p[1].pos, p[1].axis, p[1].resets != p[0].resets, h->body, 1.f / DRIVE_RATE), lamps_torn(&g_lamps[i], f->open | f->gone);
    }
    for (i = 0; i < g_street; i++) if (g_street_pose[i][1].resets) {
        const drive_pose *p = g_street_pose[i]; const car *c = &g_kind[g_kind_of[i]]; crash_car *b = &box[n++];
        for (memcpy(b->pos, p[1].pos, 12), memcpy(b->axis, p[1].axis, 36), k = 0; k < 3; k++) b->vel[k] = p[1].resets != p[0].resets ? 0 : (p[1].pos[k] - p[0].pos[k]) * .1f * DRIVE_RATE;
        b->hi[0] = c->wheel[1].at[0] + 1.5f, b->hi[1] = 14, b->hi[2] = c->wheel[0].at[2] + 9, b->lo[0] = -b->hi[0], b->lo[1] = 0, b->lo[2] = c->wheel[2].at[2] - 9;
        {   /* their dents, like those of the racers */
            const wr2_damage *h = traffic_damage(i); dents *d = &g_street_dents[i]; const int seen = d->seen; const uint64_t broken = d->broken;
            if (!h->on || (!d->n && (!h->blows || !dents_make(d, c)))) continue;
            if (h->blows < seen || p[1].resets != p[0].resets) lamps_hit(&g_street_lamps[i], NULL, 0);
            if (dents_follow(d, h, c->wheel[0].at[2], c->wheel[2].at[2], 0, 1)) draw_shape(g_street_model[i][0], d->now);
            breaks(DRIVE_CARS + i, d, &g_street_lamps[i], h, &p[1], b->vel, seen, broken);
        }
    }
    if (g_ground) bits_step(g_ground, box, n, 1.f / DRIVE_RATE);
    for (n = bits_bangs(bang, 16), i = 0; i < n; i++) drive_banged(BANG_PART, 0, bang[i].at, bang[i].hard);
}
static int parts_of(const car *c, int i, int body, draw_thing *g, int at)       /* of one car: what swings is drawn on its own; g[body] is the car, more from at on. How many */
{
    const flaps *f = &g_flaps[i]; int j, k, r, n = 0; float m[3][4], (*b)[4] = g[body].at;
    if (!(g[body].without = f->open | f->gone)) return 0;
    for (j = 0; j < c->njoints; j++) if (f->open >> j & 1) {
        draw_thing *t = &g[at + n++];
        for (flaps_place(f, c, j, m), k = 0; k < 3; k++) for (t->at[k][3] = b[k][3], r = 0; r < 4; r++) t->at[k][r] = (r == 3 ? b[k][3] : 0) + b[k][0] * m[0][r] + b[k][1] * m[1][r] + b[k][2] * m[2][r];
        t->model = g[body].model, t->dirt = g[body].dirt, t->only = j + 1, t->without = 0, t->id = ID_PARTS + CAR_JOINTS * i + j;
    }
    return n;
}
static int bits_of(draw_thing *g)
{
    int i, n = 0, who, joint;
    for (i = 0; i < CRASH_BITS; i++) if (bits_show(i, (1 - g_rest) / DRIVE_RATE, g[n].at, &who, &joint) && who <= g_rivals) g[n].model = who ? g_other_model[who - 1][0] : g_model[0], g[n].only = joint + 1, g[n].id = ID_BITS + i, g[n++].without = 0;
    return n;
}
static void mend(int all) { int i; for (drive_breaks(g_on || g_last.damage || armed() || (g_camp.of && g_camp.breaks)), i = all ? g_rivals : 0; i >= 0; i--) drive_who(i), drive_repair(), drive_nitro(tank_of(i), 0); }
static void turn_back(void) { drive_back(); if (!g_race.on) mend(0); }        /* in a race the damage stays; just driving about, this is also the garage */
static int g_paint, g_kept /* this drive's replay is in a file */; static struct { wr2_scenery *s; const char *code; int weather, track; } g_sat;       /* what the last drive began with */
/* the weather of this drive. Two of them: what is seen, and what the tyres feel, which has to go the same way in a replay whatever is chosen to be seen there */
static weather_course g_sky, g_felt, g_kept_sky; static int g_kept_felt[2], g_sky_step, g_sky_seed = -1, g_slick /* the tyres feel it */; static float g_sky_from, g_idle /* s, as long as nobody drives */;
static float sky_clock(void) { return g_sky_step / (float)DRIVE_RATE + g_sky_from; }
static void sky_begin(float whole)                       /* a drive that will take about so long, s; also a replay's */
{
    if (g_film.on || g_film.file) {
        const int w = film_from()->weather, said = (w >> 4 & 7) | (w >> 24 & 1) << 3;
        weather_plan(&g_felt, said ? said - 1 : 0, w >> 8 & 0xffff, whole), g_slick = w >> 7 & 1;
        weather_plan(&g_sky, g_last.rain, w >> 8 & 0xffff, whole);
    } else {
        const int seed = (g_sky_seed >= 0 ? g_sky_seed : (int)(SDL_GetPerformanceCounter() >> 7)) & 0xffff;
        weather_plan(&g_sky, g_last.rain, seed, whole), g_felt = g_sky, g_slick = g_last.slick && (g_looks & LOOK_RAIN || g_lan_on) && !g_on;
    }
    g_sky_step = 0, g_idle = 0;
}
static void sky_now(int seen, float dt)                  /* for each picture; what was changed in the menu or with a key takes effect */
{
    static const float dry[WEATHER_PARTS]; float o[WEATHER_PARTS]; const int same = g_film.on || g_film.file;
    if (g_last.rain != g_sky.kind) { if (same) weather_plan(&g_sky, g_last.rain, g_sky.seed, g_sky.whole); else weather_turn(&g_sky, g_last.rain, g_sky.seed, sky_clock() + g_idle); }
    if (!same && g_sat.s) {
        const int slick = g_last.slick && (seen || g_lan_on) && !g_on;
        if (slick != g_slick || (slick && g_felt.kind != g_sky.kind)) film_stop(), g_slick = slick;       /* no step can say that */
        if (g_felt.kind != g_sky.kind) g_felt = g_sky;
    }
    if (!g_sat.s) g_idle += dt;
    weather_at(&g_sky, sky_clock() + g_idle, o), weather_set(seen ? o : dry);
}
static void sky_step(void)
{
    float o[WEATHER_PARTS] = {0};
    if (g_slick) weather_at(&g_felt, sky_clock(), o);
    drive_wet(g_slick ? o[1] : -1, o[3], weather_puddle_in), traffic_wet(g_slick ? o[1] : -1, o[3]), g_sky_step++;
}
/* ---- a race between computers (lan.h). Each reckons its own car, the host the computer drivers too; the others' cars run along by the same physics and are drawn to where their computers say they are */
static struct { int on, alone /* the host has gone: this computer drives on by itself */, step /* so many since the start */, shown /* the result */, over /* the others know that this one is through */; int seat[DRIVE_CARS] /* of each car here */, foreign[DRIVE_CARS], tune[DRIVE_CARS]; char said[80]; float left /* s it is shown */; } g_lan;
static void lan_say(const char *name, const char *what) { snprintf(g_lan.said, sizeof g_lan.said, "%.30s %s", name, what), g_lan.left = 5; }
static void lan_rules_take(const menu_choice *m)         /* the host's, instead of one's own, until the program starts anew */
{
    const lan_rules *q = lan_race(); int i; (void)m;
    for (i = 0; i < 13; i++) g_alone[i] = *g_cups[i];
    g_lan.on = g_lan_on = 1, g_last.knock = g_last.arms = g_last.traffic = 0, g_last.rain = q->rain, g_last.nitro = q->nitro, g_last.frail = q->frail, g_last.damage = q->damage, g_last.slick = q->slick, g_last.things = q->things, g_ease = q->ease, g_strength = fair(q->strength), g_sky_seed = q->seed;
}
/* the cars of all, in the order of the seats but for the own one, which is always the first here. 1 = all is known */
static int lan_line_up(const char *code, SDL_Window *win)
{
    int i, k; const int host = lan_hosts(); (void)win;
    g_npeople = wr2_load_drivers(g_folder, g_people, (int)SDL_arraysize(g_people)), g_people_from = 0, memset(g_places, 0, sizeof g_places);
    while (!host && !lan_all_known()) { SDL_Event e; lan_poll(); if (lan_phase() == LAN_OFF) return 0; while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) return 0; SDL_Delay(5); }
    for (g_lan.seat[0] = lan_me(), g_rivals = 0, i = 0; i < lan_cars(); i++) {
        const lan_seat *s = &lan_seats()[i]; int own = s->car[0] == '@', r;
        if (i == lan_me()) continue;
        lan_poll(), g_nicer = !own, r = g_nicer && !nice2_is_game(g_nice2) ? 0 : take_rival(g_rivals, s->car + own, s->paint);
        if (!r) fprintf(stderr, "%s: that car is not here, another one stands for it\n", s->car), g_nicer = code[0] != '@', r = take_rival(g_rivals, code + !g_nicer, s->paint);
        g_nicer = 0;
        if (r <= 0) return 0;
        snprintf(g_other_name[g_rivals], sizeof g_other_name[0], "%s", s->name), g_lan.tune[g_rivals + 1] = s->human ? s->tune : 0, g_lan.seat[++g_rivals] = i, g_lan.foreign[g_rivals] = 1;
    }
    if (host) {
        lan_seat o[LAN_SEATS]; const int want = SDL_min(lan_race()->rivals, DRIVE_CARS - 1 - g_rivals), got = want > 0 ? (g_rival_from = g_rivals, g_alike = g_last.alike, find_rivals(code, want, g_last.others)) : 0;
        for (memset(o, 0, sizeof o), k = 0; k < got; k++) snprintf(o[k].car, sizeof o[k].car, "%s", g_other_code[g_rivals + k]), snprintf(o[k].name, sizeof o[k].name, "%s", g_other_name[g_rivals + k]), o[k].paint = g_other_paint[g_rivals + k], g_lan.seat[g_rivals + 1 + k] = lan_cars() + k;
        lan_others(o, got), g_rivals += got, g_rival_from = 0;
    }
    for (i = 0; i <= g_rivals; i++) g_places[i] = lan_seats()[g_lan.seat[i]].place;
    return 1;
}
static void lan_listen(void)                             /* before a step: what is new of the others */
{
    int i;
    if (!g_lan.on || !g_sits) return;
    for (i = 1; i <= g_rivals; i++) if (g_lan.foreign[i]) {
        lan_car c; drive_state s = {{0}}; int step;
        if (lan_lost(g_lan.seat[i])) { drive_who(i), drive_foreign(0), drive_self(.8f, 0), drive_go(1), g_lan.foreign[i] = 0, g_race.told &= ~(1 << i), lan_say(g_other_name[i - 1], "has left"); continue; }
        if (!lan_hear(g_lan.seat[i], &c, &step)) continue;
        memcpy(s.pos, c.pos, 12), memcpy(s.axis, c.axis, sizeof s.axis), memcpy(s.vel, c.vel, 12), memcpy(s.spin, c.spin, 12), memcpy(s.part, c.part, sizeof s.part), memcpy(s.tyre, c.tyre, sizeof s.tyre);
        s.along = c.along, s.safe = c.safe, s.laps = c.laps, s.resets = c.resets, s.dead = c.dead, s.burst = c.burst, s.wants.steer = c.steer, s.wants.gas = c.gas, s.wants.brake = c.brake, s.wants.nitro = c.nitro, s.wants.hand = c.hand, s.wants.boost = c.boost, s.wants.gear = c.gear;
        drive_who(i), drive_told(&s, (g_lan.step - step) / (float)DRIVE_RATE), g_lan_signs[i] = c.signs;
        if (g_race.on) race_told(&g_race, i, c.done, c.there, c.out, c.time, c.last, c.best);
    }
    drive_who(0);
}
static void lan_report(void)                             /* after a step: where the cars reckoned here are */
{
    int i;
    if (!g_lan.on || !g_sits) return;
    if (g_lan.left > 0) g_lan.left -= 1.f / DRIVE_RATE;
    ++g_lan.step;
    if (SDL_getenv("OPENWR2CE_LAN_LOG") && g_lan.step % 30 == 0) for (i = 0; i <= g_rivals; i++) { const drive_pose *p = i ? &g_poses[i - 1][1] : &g_pose[1]; printf("lan %d %d %d %.2f %.2f %.2f %.1f %d %d\n", g_lan.step, g_lan.seat[i], g_lan.foreign[i], p->pos[0], p->pos[1], p->pos[2], p->speed, p->resets, g_race.car[i].place); }     /* for tests: the same car, step by step, on all computers */
    if (!(g_lan.step & 1) || g_lan.alone) return;
    for (i = 0; i <= g_rivals; i++) if (!g_lan.foreign[i]) {
        lan_car c = {{0}}; drive_state s; const race_car *r = &g_race.car[i];
        drive_who(i), drive_tell(&s);
        memcpy(c.pos, s.pos, 12), memcpy(c.axis, s.axis, sizeof c.axis), memcpy(c.vel, s.vel, 12), memcpy(c.spin, s.spin, 12), memcpy(c.part, s.part, sizeof c.part), memcpy(c.tyre, s.tyre, sizeof c.tyre);
        c.along = s.along, c.safe = s.safe, c.laps = s.laps, c.resets = s.resets, c.dead = s.dead, c.burst = s.burst, c.steer = s.wants.steer, c.gas = s.wants.gas, c.brake = s.wants.brake, c.nitro = s.wants.nitro, c.hand = s.wants.hand, c.boost = s.wants.boost, c.gear = s.wants.gear;
        if (g_race.on) c.done = r->laps, c.there = r->there, c.out = i ? r->wreck : g_race.out, c.time = r->time, c.last = r->last, c.best = r->best;
        c.signs = i ? 0 : g_shown;
        lan_tell(g_lan.seat[i], &c, g_lan.step);
    }
    drive_who(0);
}
static int lan_racing(void) { return g_lan.on && !g_lan.alone; }
/* for each picture: what the network brought, and how many steps are due by the clock that all share */
static int lan_due(float *rest)
{
    double t; int n;
    lan_poll();
    if (lan_phase() == LAN_OFF) { if (lan_racing()) g_lan.alone = 1, lan_say("The host", "has left"); return -1; }
    if ((t = lan_clock()) < 0) { *rest = 1; return 0; }
    n = (int)floor(t) - g_lan.step;
    if (n > 10 * DRIVE_RATE) g_lan.step += n - DRIVE_RATE, n = DRIVE_RATE;       /* it was asleep */
    *rest = n < 0 ? 1 : (float)(t - floor(t));
    return SDL_clamp(n, 0, 2 * DRIVE_RATE);
}
static const char *lan_said(void)                        /* the word to the driver just now */
{
    static char t[160]; int i, n = 0, bits;
    if (!g_lan.on) return NULL;
    if (g_lan.left > 0) return g_lan.said;
    if (!lan_racing()) return NULL;
    if (lan_phase() == LAN_LOADS) { for (bits = lan_missing(), n = snprintf(t, sizeof t, "Waiting for "), i = 0; i < LAN_SEATS; i++) if (bits >> i & 1) n += snprintf(t + n, sizeof t - (size_t)n, "%s%.20s", n > 12 ? ", " : "", lan_seats()[i].name), n = SDL_min(n, (int)sizeof t - 1); return t; }
    if (g_race.on && g_race.car[0].there) { for (i = 1; i <= g_rivals; i++) if (g_lan.foreign[i] && lan_seats()[g_lan.seat[i]].human && !g_race.car[i].there && !g_race.car[i].wreck) n += snprintf(t + n, sizeof t - (size_t)n, "%s%.20s", n ? ", " : "Still driving: ", g_other_name[i - 1]), n = SDL_min(n, (int)sizeof t - 1); if (n) return t; }
    return NULL;
}
static void step_all(const drive_input *in)              /* one step: this car first, then the others in their order */
{
    drive_input held = {.handbrake = !film_rolls()}; int i;      /* a replay of version 3 knew no handbrake here */
    drive_lively(g_last.damage != 1), crash_strong = loose_strong = g_last.damage != 1;      /* before the step: else the very first one of the program goes without, and its replay differs (the swell of the water) */
    sky_step(), lan_listen();
    if (g_self > 0 && g_sits) { drive_who(0); if (g_seconds <= 0) drive_self(g_self, 0); drive_go((!g_race.on || g_race.wait <= 0) && !g_race.car[0].dropped); }
    if (in) held.by_hand = in->by_hand;
    if (in && in->reset) turn_back();
    g_shown = in ? (in->horn != 0) | (in->flash != 0) << 1 | (in->signs & 3) << 2 : 0, noise_horn(g_shown & 1);
    if (g_race.on && (g_race.wait > 0 || (g_race.car[0].there && (g_task.r.open || g_race.car[0].dropped)))) in = &held;
    if (!g_race.on && !g_go && in && (in->pedal > .3f || in->pedal < -.3f)) for (g_go = 1, i = 1; i <= g_rivals; i++) drive_who(i), drive_go(1);      /* they start as soon as the player does */
    for (i = 0; i <= g_rivals; i++) { drive_pose *p = i ? g_poses[i - 1] : g_pose; p[0] = p[1], drive_who(i), drive_hexed = arms_spell(i), drive_hold(!film_loose() && (g_race.on ? g_race.wait > 0 && !race_goes(&g_race, i) : i && !g_go)), drive_step(i ? NULL : in, &p[1]); }
    drive_hexed = NULL, street_step(0), weapons(in), bodywork(), drive_who(0), g_race.on && g_race.car[0].there ? (void)(g_drift.state = 0, g_drift.points = 0) : drifts(), does_tricks(), judging(), g_seconds = fmodf(g_seconds + 1.f / DRIVE_RATE, 3600);
    if (g_race.on && !g_race.car[0].there && drive_damage(0) && drive_damage(0)->dead && !(drive_who(0), drive_spared())) race_lost(&g_race), sound_play(SOUND_SELECT);
    traces(), guide(), movers_step(1.f / DRIVE_RATE);
    if (g_race.on) { for (i = 1; i <= g_rivals; i++) if (g_race.kind >= RACE_FLEE && drive_damage(i) && drive_damage(i)->dead) race_wreck(&g_race, i); referee(); }
    ghosts(), lan_report();
}
static int place_of(int *lap)                            /* in the race; 0 = there is none */
{
    drive_spot a, b; int i, n = 1;
    if (!g_rivals || !drive_where(0, &a)) return 0;
    for (i = 1; i <= g_rivals; i++) if (drive_where(i, &b)) n += b.laps * b.lap + b.along > a.laps * a.lap + a.along;
    *lap = SDL_max(a.laps + 1, 1);
    return n;
}
static wr2_object *g_as_it_was;                          /* the scenery's objects before anything was knocked over */
static void tidy(wr2_scenery *s) { drive_zones(NULL, 0), free(g_zones), g_zones = NULL, g_nzones = g_one_sign = 0; if (g_fell) drive_trees(NULL, NULL), fell_free(g_fell), g_fell = NULL, ground_drop(g_ground, -1); if (g_loose && g_as_it_was) drive_loose(NULL), loose_free(g_loose), g_loose = NULL, memcpy(s->obj, g_as_it_was, (size_t)s->nobjs * sizeof *s->obj); }
/* the weather around the eye, after it has moved: wind, rain, what lands on the glass */
static void air(float dt, draw_view *v, float wide, int driving)
{
    static float was[3], speed; static double turn; const drive_pose *p = &g_pose[1]; float up[3], l = 0, ahead = 0, side = 0; int k, open = 1; ground_hit h; const double now = atan2(p->axis[2][0], p->axis[2][2]);
    g_looks = v->look, effects_rich(v->look & LOOK_CRASH), effects_jet(v->look ? g_last.flames : 0);
    if (!(dt > 0)) return;
    sky_now((v->look & LOOK_RAIN) != 0, dt), weather_sand((float)g_sandy), weather_step(dt);
    for (k = 0; k < 3; k++) { const float m = (v->eye[k] - was[k]) / dt; v->moves[k] += (m - v->moves[k]) * SDL_min(1, dt * 8), l += m * m, up[k] = v->eye[k] + (k == 1) * 600, was[k] = v->eye[k]; }
    if (l > 2000.f * 2000) memset(v->moves, 0, sizeof v->moves);       /* it was put somewhere else */
    if (driving) {
        ahead = SDL_clamp((p->speed - speed) / dt, -15, 15), side = SDL_clamp((float)remainder(now - turn, 6.283185307) / dt * p->speed, -15, 15), speed = p->speed, turn = now;
        open = !g_ground || !ground_ray(g_ground, v->eye, up, &h) || h.kind == GROUND_THING;
        if (g_last.glass) { static float hit; for (hit += dt * 9 * SDL_min(effects_spray(v->eye), 12); hit >= 1; hit--) weather_splash(1); }
    } else speed = 0, turn = now;
    { static float a, s; const float k_ = SDL_min(1, dt * 6); a += (ahead - a) * k_, s += (side - s) * k_, weather_glass(dt, wide, driving ? fabsf(p->speed) : 0, a, s, open); }
    v->shutter = .005f * g_last.blur;
    if (!g_last.glass) weather_wipe();
    noise_sheltered(!open), v->air = weather_now(), v->ndrops = weather_drops(&v->drop);
}
static void hear_race(float dt)                          /* what N.I.C.E. 1's sounds need to know */
{
    noise_race r = {0}; arms_view a; const int armed = arms_on();
    if (armed) arms_look(0, &a);
    r.arm = armed && (a.count || a.full > 0) ? a.arm : -1, r.gun = armed && g_gun, r.knife = arms_working(0, ARM_SLICER), r.sucker = arms_working(0, ARM_GROUND), r.mending = arms_working(0, ARM_REPAIR);
    r.waiting = g_race.on && g_race.wait > 0, r.place = g_race.on && g_race.car[0].there ? g_race.car[0].place : 0;
    noise_n1(&r, dt);
}
/* a step's sound into a file, for tests; v NULL = that was all */
static void tape(const char *name, draw_view *v, float yaw, float pitch)
{
    static FILE *f; static uint32_t n; static float b[2 * SOUND_RATE / DRIVE_RATE]; static int16_t o[2 * SOUND_RATE / DRIVE_RATE]; int i;
    if (v && name) {
        if (!f && !(f = fopen(name, "wb"))) return;
        if (!n) fwrite(o, 1, 44, f);
        view_from(v, yaw, pitch), noise_follow(1.f / DRIVE_RATE, g_rivals + 1, v->eye, v->right), hear_race(1.f / DRIVE_RATE), sound_mix(b, SOUND_RATE / DRIVE_RATE);
        for (i = 0; i < 2 * SOUND_RATE / DRIVE_RATE; i++) o[i] = (int16_t)(b[i] * 32767);
        fwrite(o, sizeof o, 1, f), n += sizeof o;
    } else if (f) {
        const uint32_t h[11] = {0x46464952, n + 36, 0x45564157, 0x20746d66, 16, 0x00020001, SOUND_RATE, SOUND_RATE * 4, 0x00100004, 0x61746164, n};
        rewind(f), fwrite(h, 1, 44, f), fclose(f), f = NULL;
    }
}
static int g_things /* those of the track stand there */;
static void help(const wr2_scenery *s, int n)              /* after drive_track with n points */
{
    signed char *zone; int *land;
    if (s->game != 2 || n < 9) return;
    zone = SDL_calloc((size_t)n, 1), land = SDL_calloc((size_t)n, sizeof *land);
    if (zone && land && world_help(s, n - 1, zone, land)) drive_help(zone, land, n - 1);
    SDL_free(zone), SDL_free(land);
}
static int sit(wr2_scenery *s, const char *code, int weather, int track, char *why, int nwhy)
{
    static const drive_input none; setup others; int i, n = 0, sky_nodes = 0; wr2_node *way = NULL; const front_race *r = g_on ? &g_task.r : NULL; float late[DRIVE_CARS] = {0}; int start = r ? SDL_min(r->start, g_rivals + 1) : g_places[0] && g_places[0] <= g_rivals + 1 ? g_places[0] : g_rivals && g_last.knock == RACE_FLEE ? 1 : g_rivals && g_last.knock == RACE_CHASE ? 2 : g_rivals + 1;
    if (!g_film.on && !g_film.file) adapted();
    if (!g_ground && !(g_ground = ground_make(s))) { snprintf(why, nwhy, "no memory for the ground"); return 0; }
    if (!g_as_it_was && (g_as_it_was = malloc((size_t)s->nobjs * sizeof *s->obj + 1))) memcpy(g_as_it_was, s->obj, (size_t)s->nobjs * sizeof *s->obj);
    if (!g_loose && (g_loose = loose_make(s))) drive_loose(g_loose);
    if (!g_fell && (g_fell = fell_make(s))) drive_trees(g_fell, g_ground);
    if (!g_water && (g_water = water_make(s))) drive_water(g_water);
    g_place = s;
    if (!g_zones && !s->game) g_zones = wr2_load_zones(s, &g_nzones), g_nzones = g_zones ? g_nzones : 0, drive_zones(g_zones, g_nzones);
    else if (!g_zones && s->game == 2 && g_nice2[0]) g_zones = n2pits_zones(g_nice2, s->name + (SDL_strncasecmp(s->name, "n2_", 3) ? 0 : 3), track, &g_nzones, NULL, g_pits), g_nzones = g_zones ? g_nzones : 0, g_one_sign = g_nzones > 0, drive_zones(g_zones, g_nzones);
    arms_stop(), g_armed = 0, drive_breaks(g_on || g_last.damage || armed() || (g_camp.of && g_camp.breaks)), drive_nice2_breaks(g_camp.of ? g_camp.breaks : g_frail || armed()), drive_who(0), g_race.on = 0, g_wr2 = code[0] == '@', g_max_revs = 7000, g_rev_dial = 0;
    { wr2_car_data d; char w[200]; if (g_wr2 && wr2_car_facts(g_folder, code + 1, &d, w, sizeof w)) g_max_revs = d.max_revs, g_rev_dial = d.dial, g_kmh_dial = d.kmh_dial, g_mph_dial = d.mph_dial; else g_kmh_dial = code[0] == '~' ? 3 : 7, g_mph_dial = code[0] == '~' ? 1 : 4; }      /* ours: the other games' cars have none, 180 for buses and the like, 320 for the rest */
    if (!drive_start(g_ground, code[0] == '@' ? g_folder : g_nice2, code, why, nwhy)) return 0;
    { drive_noise q; if (!g_wr2 && drive_sounds(0, &q) && q.top > 1000) g_max_revs = q.top * 1.02f; }      /* it shifts a little above */
    if (g_camp.of) camp_parts(0);
    g_tuned = tuned(code, &others), drive_tune(&g_tuned), drive_self(0, 0);
    if (!g_film.on) g_adapt.drove = 0, memset(&g_drove, 0, sizeof g_drove), g_taken = 0, judge_clear(&g_judge);
    memset(&g_line_said, 0, sizeof g_line_said), moment_clear(&g_moment), noise_radio(0, 0, 0, 0, -1), g_again.due = g_again.on = 0;
    g_line.on = 0, g_ngates = 0, g_gold = 0, memset(&g_did, 0, sizeof g_did), memset(&g_drift, 0, sizeof g_drift), g_drifted = 0, tricks_clear(&g_tricks);
    if (r && r->open) g_ngates = gates_way(g_folder, s->name, r->number, g_gate, &g_gold);
    if (r && r->open) {                                  /* on the first gate */
        drive_track(NULL, 0), g_rivals = 0;
        if (!g_ngates) { snprintf(why, nwhy, "the way of gates %s %d is missing or damaged", s->name, r->number); return 0; }
        drive_place(g_gate[0].pos, g_gate[0].ahead);
    } else if ((g_rivals || g_laps) && (way = world_track(s, weather, track, &n)) && drive_track(way, n)) {
        help(s, n), sky_nodes = n;
        for (i = 1; i <= g_rivals; i++) { drive_who(i); if (!drive_start(g_ground, g_other_code[i - 1][0] == '@' ? g_folder : g_nice2, g_other_code[i - 1], why, nwhy)) { drive_who(0), free(way); return 0; } if (g_camp.of) camp_parts(i); if (g_lan.on) { setup theirs; setup_from(&theirs, g_lan.tune[i]), drive_tune(&theirs); } else drive_tune(&others); n = !r && g_places[0] ? g_places[i] : i < start ? i : i + 1, late[i] = r ? late_at(n) : race_late(g_last.knock, n), drive_grid(n - 1, r && n == 1 ? (float)r->lead_metres : 0), drive_self(g_camp.of ? camp_strength(i) : hard() ? hard() / 100.f : .8f, !g_camp.of && !hard() && !g_lan.on), drive_foreign(g_lan.foreign[i]), drive_look(&g_poses[i - 1][1]); }
        g_line.on = 1, memcpy(g_line.pos, way[0].pos, 12), memcpy(g_line.m, way[0].m, 36), g_line.left = way[0].left / 10.f, g_line.right = way[0].right / 10.f;
        drive_who(0), drive_grid(start - 1, r && start == 1 ? (float)r->lead_metres : 0), late[0] = r ? late_at(start) : g_rivals ? race_late(g_last.knock, start) : 0;
    } else { if (s->game == 2 && !way && (way = world_track(s, weather, track, &n)) && drive_track(way, n)) help(s, n); else drive_track(NULL, 0); g_rivals = 0, drive_place(g_at, g_ahead); }
    if (r && way && r->mode >= 4) { int nodes; free(way), way = world_track(s, weather, track, &nodes), g_ngates = way ? gates_track(g_folder, s->name, r->number, way, nodes, g_gate, &g_gold) : 0; }
    drive_n1old = (g_film.on || g_film.file) && film_old();
    if (way && s->game == 2 && old_track(s->name) && !drive_n1old) {
        unsigned char *mask = SDL_calloc((size_t)n, 1);
        if (mask && world_turbo(s, n - 1, mask)) {
            int k, got = 0;
            for (drive_n1turbo(mask, n - 1), k = 0; k < n - 1; k++) got += mask[k];
            printf("turbine of N.I.C.E. 1: computer drivers use it on %d of %d points\n", got, n - 1);
        }
        SDL_free(mask);
    }
    if (s->game == 2 && old_track(s->name)) {            /* N.I.C.E. 1's own pit lane: right of the road before the line; the other way round it is left behind it */
        const int back = (track - 1) & 1, side = (back ? -1 : 1) * (track > 2 ? -1 : 1); const int got = drive_n1pits(side, back);
        if (got) printf("pit lane of N.I.C.E. 1: %s of the road %s the line, ground 24 m out at %d of 25 points\n", side > 0 ? "right" : "left", back ? "behind" : "before", got);
    }
    for (i = 1; i <= g_rivals; i++) drive_who(i), drive_go(0);
    guide_clear();
    if (!r || !r->open) {                                /* also when just driving about; the track itself may be missing then */
        int nodes = 0, nbends, nboards; wr2_node *t = world_track(s, weather, track, &nodes); wr2_bend *bend; wr2_board *board;
        nboards = t && !s->game ? wr2_load_boards(s, weather, track, nodes, &bend, &nbends, &board) : 0;
        if (t) drive_line(t, nodes), guide_track(t, nodes, nboards ? bend : NULL, nboards ? nbends : 0, nboards ? board : NULL, nboards);
        if (nboards) free(bend), free(board);
        free(t);
    }
    if (!g_streets.nstreets && !s->game) { char w[300]; if (!wr2_load_streets(g_folder, s->name, &g_streets, w, sizeof w)) memset(&g_streets, 0, sizeof g_streets); }
    guide_streets(g_streets.nstreets ? &g_streets : NULL);
    drive_who(0), drive_look(&g_pose[1]), drive_with(g_street ? &traffic_strangers : NULL);
    if (g_street) { traffic_racer t[DRIVE_CARS]; traffic_breaks(street_breaks()), traffic_start(g_ground, r ? r->number : track, t, racers(t)), street_step(1); }
    {   /* how long will it take? By the length of the track, at 35 m/s */
        float whole = g_laps ? 240.f : 300.f; int k;
        if (way && g_laps && !g_ngates) { for (whole = 0, k = 1; k < sky_nodes; k++) whole += hypotf(way[k].pos[0] - way[k - 1].pos[0], way[k].pos[2] - way[k - 1].pos[2]); whole *= (g_rivals && g_last.knock == RACE_KNOCK && !r ? g_rivals : g_laps) / 350.f; }
        sky_begin(whole);
    }
    for (drive_who(0), free(way), g_go = g_sits = 0, i = 0; i < DRIVE_RATE / 2; i++) step_all(&none);          /* until all stand on their springs */
    for (i = 0; i < g_rivals; i++) g_poses[i][0] = g_poses[i][1];
    mend(1), g_lap_points = 0; if (g_camp.of && g_camp.breaks) { float w[6]; for (i = 0; i < 6; i++) w[i] = (float)SDL_clamp(g_camp.worn[i], 0, 99); drive_who(0), drive_worn(w); }
    g_seconds = 0, g_sky_step = 0, g_sits = 1, movers_start(g_ground), effects_clear(), bits_clear(-1);
    for (i = 0; i < DRIVE_CARS; i++) flaps_clear(&g_flaps[i]), lamps_hit(&g_lamps[i], NULL, 0);
    g_news.left = 0;
    if (g_laps && (way || g_ngates)) {
        const int kind = r ? r->mode == 7 ? RACE_KNOCK : RACE_LAPS : g_rivals ? g_last.knock : RACE_LAPS, knock = kind == RACE_KNOCK;
        race_start(&g_race, g_rivals + 1, knock && !r ? g_rivals : g_laps, late), race_kind(&g_race, kind);
        if (g_camp.of && !g_film.on && !g_film.file) race_bar(&g_race, campaign_record());
    }
    drive_n1laps(g_race.on ? g_race.laps : 0);
    arms_begin();
    /* each game's own rule on its own tracks; not where the opponents are no racers, and not between computers, where there is more than one player */
    g_band = g_film.on || g_film.file ? film_from()->knock >> 3 : !g_last.extra[EXTRA_BAND] || g_lan.on || (g_race.on && g_race.kind != RACE_LAPS && g_race.kind != RACE_KNOCK) ? 0 : g_last.extra[EXTRA_BAND] == 2 && !g_camp.of ? (g_on && (g_task.r.strength > 0 || g_task.soft) ? 0 /* the race names how strong they are: the original's neither changes in it nor after it */ : 3) : s->game ? 2 : 1, drive_band(g_band, g_race.on && !g_ngates ? g_race.laps : 0);
    if (g_band == 3) { for (i = 1; i <= g_rivals; i++) drive_who(i), drive_self(hard() ? hard() / 100.f : .8f, 1); drive_who(0); }
    if (g_race.on && g_ngates) race_gates(&g_race, g_gate, g_ngates, r->open, r->mode >= 4 ? r->total / 10.f : -1);
    g_sat.s = s, g_sat.code = code, g_sat.weather = weather, g_sat.track = track;
    if (!g_film.on && !g_film.file) {
        film_start f = {0}; char path[700];
        snprintf(f.scenery, sizeof f.scenery, "%s", s->name), snprintf(f.car, sizeof f.car, "%s", code), f.paint = g_paint, f.track = track, f.weather = (g_night ? 4 : weather) | ((g_felt.kind + 1) & 7) << 4 | (g_felt.kind + 1) >> 3 << 24 | g_slick << 7 | (g_felt.seed & 0xffff) << 8, f.laps = g_laps, f.rivals = g_rivals, f.nitro = g_last.nitro, f.traffic = g_street ? g_last.traffic : 0;
        f.there = 1 | setup_bits(&g_tuned) << 1, memcpy(f.at, g_at, 12), memcpy(f.ahead, g_ahead, 12), f.ease = g_ease, f.strength = g_strength, f.damage = g_last.damage, f.things = g_things | g_last.others << 1 | g_frail << 3 | (g_last.arms && !g_on) << 4 | g_last.alike << 5 | (g_on ? 0 : places_bits()), f.knock = (g_on ? 0 : g_last.knock) | g_band << 3, f.on = g_camp.of ? 3 : g_on ? 1 + (g_task.soft != 0) : 0; if (g_on) f.race = g_task.r; film_begin(&f), film_race_is(&g_camp), g_kept = 0;
        if (g_ghosts[0] && g_race.on && !g_ngates) snprintf(path, sizeof path, "%s/%s-%d-%s-%d%s%s.ghost", g_ghosts, s->name, track, code[0] == '@' ? code + 1 : code, code[0] == '@' ? g_ease : 0, full_tank() > 0 ? "n" : "", setup_plain(&g_tuned) ? "" : "s"), ghost_open(path);
        if (g_lan.on) film_stop(), g_lan.step = 0;       /* what the others did is not in it */
    }
    g_pose[0] = g_pose[1], g_rest = g_turned[0] = g_turned[1] = 0;
    return 1;
}
static void driver(drive_input *in)
{
    const float brake = controls_value(DO_BRAKE);
    in->steer = controls_steer(&in->hand), in->pedal = brake > .04f ? -brake : controls_value(DO_GAS), in->gas = controls_value(DO_GAS), in->handbrake = controls_value(DO_HAND) > .5f, in->nitro = controls_value(DO_NITRO) > .5f, in->by_hand = g_last.gears;
    in->shift += controls_hit(DO_UP) - controls_hit(DO_DOWN), in->shift = SDL_clamp(in->shift, -1, 1), in->fire = g_armed && controls_value(DO_FIRE) > .5f, in->arm += controls_hit(DO_NEXT) - controls_hit(DO_BEFORE), in->arm = g_armed ? SDL_clamp(in->arm, -1, 1) : 0, in->reset |= controls_hit(DO_RESET);
    {                                                    /* the same once more = off, as in the original */
        const int now = g_signals >> 2, want = controls_hit(DO_WARN) ? 3 : controls_hit(DO_LEFTWARD) ? 1 : controls_hit(DO_RIGHTWARD) ? 2 : 0;
        g_signals = (controls_value(DO_HORN) > .5f) | (controls_value(DO_FLASH) > .5f) << 1 | (!want ? now : want == now ? 0 : want) << 2;
    }
}
/* the car's folder after this one, in the order of the alphabet; "" = none, the way back to the empty road. A car of World Racing 2 has a @ before its name */
static void next_car(char *code, int size, int own)
{
    char dir[600], best[32] = ""; const char *now = own ? code + (code[0] == '@') : code; folders l; int i;
    if (own != (code[0] == '@')) now = "";
    snprintf(dir, sizeof dir, "%s/Autos", own ? g_folder : g_nice2);
    if ((l = own ? wr2_codes() : folders_in(dir)).n > 1) SDL_qsort(l.name, (size_t)l.n, FOLDER_NAME, folders_by_name);
    for (i = 0; i < l.n; i++) if (strlen(l.name[i]) + 1 < sizeof best && SDL_strcasecmp(l.name[i], now) > 0) { snprintf(best, sizeof best, "%s", l.name[i]); break; }
    if (!own) for (i = 0; i < nice1_cars(); i++) if (SDL_strcasecmp(nice1_car(i), now) > 0 && (!best[0] || SDL_strcasecmp(nice1_car(i), best) < 0)) snprintf(best, sizeof best, "%s", nice1_car(i));
    if (!own && !g_last.extra[EXTRA_NO_GUESTS]) { const int all = guests(nice2_is_game(g_nice2) ? g_nice2 : NULL); for (i = 0; i < all; i++) if (SDL_strcasecmp(guest(i), now) > 0 && (!best[0] || SDL_strcasecmp(guest(i), best) < 0)) snprintf(best, sizeof best, "%s", guest(i)); }
    SDL_free(l.name), snprintf(code, size, "%s%s", own && best[0] ? "@" : "", best);
}
static const char *g_rims_, *g_vinyl_;                    /* for tests */
static int load_car(const char *code, int paint, char *why, int nwhy)
{
    const profile_car *own = code[0] == '@' ? profile_car_of(&g_who, code + 1) : NULL;
    const char *rims = g_rims_ ? g_rims_ : own && profile_may(&g_who, PROFILE_RIM, own->name, own->rim) ? own->rim : NULL, *vinyl = g_vinyl_ ? g_vinyl_ : own && profile_may(&g_who, PROFILE_VINYL, own->name, own->vinyl) ? own->vinyl : NULL;
    wr2_plate(g_who.plate, g_who.plate_text), wr2_dress(rims, vinyl, 1);
    return code[0] == '@' ? wr2_load_car(g_folder, code + 1, paint, &g_car, why, nwhy) : nice2_load_car(g_nice2, code, paint, &g_car, why, nwhy);
}
/* quiet: tests must never open a window or a dialog, whatever else goes wrong */
static int stop(int quiet, const char *why) { fprintf(stderr, "%s\n", why); if (!quiet) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "openWR2CE", why, NULL); return 1; }
static void harder(int strength) { int k; if (strength == g_strength) return; for (g_strength = strength, k = 1; k <= g_rivals; k++) drive_who(k), drive_self(g_camp.of ? camp_strength(k) : hard() ? hard() / 100.f : .8f, !g_camp.of && (!hard() || g_band == 3)); drive_who(0); }
/* ---- a step that is written down, and replays: the drive is reckoned once more from what the driver did */
static uint8_t where_all(void) { uint8_t c = film_check(0, &g_pose[1]); int i; for (i = 0; i < g_rivals; i++) c = film_check(c, &g_poses[i][1]); return c; }
static void lan_until(int step) { float rest; if (g_lan.on) while (!lan_due(&rest) || (lan_racing() && g_lan.step >= lan_clock())) SDL_Delay(1); (void)step; }      /* for tests: not before that step is due */
static int leaves(const float a[3], const float b[3]);
/* great moments (moment.h): seen again at once while the drive waits */
static drive_pose *again_car(int i) { return i >= DRIVE_CARS ? g_street_pose[i - DRIVE_CARS] : i ? g_poses[i - 1] : g_pose; }
static int again_there(int i) { return i >= DRIVE_CARS ? i - DRIVE_CARS < g_street : i <= g_rivals; }
static void again_watch(void)                            /* after each step of a live drive */
{
    static int blows; const drive_pose *at[MOMENT_CARS], *a = &g_pose[0], *b = &g_pose[1]; const wr2_damage *h = drive_damage(0); moment_in q = {0}; float t = 0; int i, k;
    for (i = 0; i < MOMENT_CARS; i++) at[i] = again_there(i) ? &again_car(i)[1] : NULL;
    moment_keep(at, MOMENT_CARS);
    if (g_last.extra[EXTRA_NO_MOMENT] || g_lan.on || g_attract || (g_race.on && (g_race.wait > 0 || g_race.car[0].there))) return;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) t += a->axis[i][k] * b->axis[i][k];
    q.touching = b->touching, q.spin = a->resets == b->resets ? acosf(SDL_clamp((t - 1) / 2, -1.f, 1.f)) * DRIVE_RATE : 0;
    if (h) { if (h->blows < blows) blows = 0; for (i = SDL_max(blows, h->blows - WR2_BLOWS); i < h->blows; i++) q.hit = fmaxf(q.hit, h->blow[i % WR2_BLOWS].hard); blows = h->blows; }
    for (i = 0; i < g_tricks.ev.nbanked; i++) if (g_tricks.ev.banked[i].kind == (g_tricks.ev.praise == TRICK_PRAISE_TWO ? TRICK_TWO : TRICK_JUMP)) q.much = g_tricks.ev.banked[i].value;
    if (g_last.tricks) switch (g_tricks.ev.praise) {
        case TRICK_PRAISE_DRIFT: if (moment_drift(g_drift.last, g_drift.total, g_drift.count)) q.great = MOMENT_DRIFT, q.much = (float)g_drift.last; break;
        case TRICK_PRAISE_TWO: q.great = MOMENT_TWO; break;
        case TRICK_PRAISE_JUMP: q.great = MOMENT_JUMP;
    }
    if ((k = moment_step(&g_moment, &q, 1.f / DRIVE_RATE))) { static const char *const name[] = {"", "drift", "two wheels", "jump", "crash"}; g_again.due = k, printf("%.1f s: a great moment, %s\n", g_race.time, name[k]); }
}
static void again_show(void)                             /* puts all cars where they were */
{
    int i, k, n = moment_kept();
    for (i = 0; i < MOMENT_CARS; i++) if (again_there(i)) for (k = 0; k < 2; k++) again_car(i)[k] = *moment_pose(SDL_clamp(g_again.at - 1 + k, 0, n - 1), i);
}
static int again_begin(void)
{
    int i;
    if (moment_kept() < 2 * DRIVE_RATE) return g_again.due = 0;
    for (i = 0; i < MOMENT_CARS; i++) if (again_there(i)) memcpy(g_again.now[i], again_car(i), sizeof g_again.now[i]);
    camera_leaves = leaves, g_film.car = 0, g_film.view = g_again.due == MOMENT_TWO ? VIEW_COUNT + 1 : VIEW_COUNT, g_again.due = 0, g_again.on = 1, g_again.at = 1, g_again.rest = g_rest, g_rest = 0;
    return again_show(), 1;
}
static void again_ends(void)
{
    int i;
    for (g_again.on = 0, g_rest = g_again.rest, i = 0; i < MOMENT_CARS; i++) if (again_there(i)) memcpy(again_car(i), g_again.now[i], sizeof g_again.now[i]);
}
static void live(drive_input *in) { static int n; if (g_fires) in->fire = n++ % g_fires * 2 < g_fires; in->aid = g_last.aid, in->loose = g_last.loose, in->plus = g_last.plus, in->horn = g_signals & 1, in->flash = g_signals >> 1 & 1, in->signs = g_signals >> 2 & 3, film_round(in), step_all(in), film_add(in, g_ease, g_strength, g_last.damage, where_all()), again_watch(); }
static int film_step_on(void)                            /* 0 = that was all */
{
    drive_input in; int ease, strength, damage; uint8_t check;
    if (!film_get(g_film.at, &in, &ease, &strength, &damage, &check)) return 0;
    if (ease != g_ease) g_ease = ease, drive_ease(ease / 100.f);
    harder(strength);
    if (damage != g_last.damage) g_last.damage = damage, mend(1);
    step_all(&in), g_film.at++;
    if (check != where_all() && !g_film.broken) g_film.broken = g_film.at, fprintf(stderr, "replay: goes another way from %.1f s on\n", (float)g_film.at / DRIVE_RATE);
    return 1;
}
static int leaves(const float a[3], const float b[3]) { return g_fell && fell_leaves(g_fell, a, b); }
static int film_rewind(char *why, int nwhy)
{
    const film_start *f = film_from();
    memcpy(g_at, f->at, 12), memcpy(g_ahead, f->ahead, 12), g_ease = f->ease, g_strength = f->strength, g_last.damage = f->damage, drive_ease(g_ease / 100.f), g_film.at = 0;
    tidy(g_sat.s);
    return sit(g_sat.s, g_sat.code, g_sat.weather, g_sat.track, why, nwhy);
}
static struct { race r; drift d; tricks t; int fast; float held, way, seconds; } g_real;        /* how the race really ended, should the replay go another way */
static int film_play(char *why, int nwhy)
{
    if (!film_length()) return 0;
    if (!g_film.file) g_real.r = g_race, g_real.d = g_drift, g_real.t = g_tricks, g_real.fast = g_did.fast, g_real.held = g_did.held, g_real.way = g_did.way;
    g_kept_sky = g_sky, g_kept_felt[0] = g_slick, g_kept_felt[1] = g_last.rain;
    camera_leaves = leaves, g_film.on = 1, g_film.view = VIEW_COUNT, g_film.car = g_film.broken = 0, g_film.speed = 1, g_film.shown = 6;
    return film_rewind(why, nwhy);
}
static void film_to(int step)
{
    char why[300];
    step = SDL_clamp(step, 0, film_length());
    if (step < g_film.at && !film_rewind(why, sizeof why)) { fprintf(stderr, "%s\n", why); return; }
    while (g_film.at < step && film_step_on()) ;
    g_rest = 1;
}
static void film_over(void)                              /* now is now again */
{
    film_to(film_length()), g_film.on = 0, camera_car(&g_car);
    if (!g_film.file) g_sky = g_felt = g_kept_sky, g_slick = g_kept_felt[0], g_last.rain = g_kept_felt[1];
    if (g_film.broken) g_real.r.on = g_race.on, g_race = g_real.r, g_drift = g_real.d, g_tricks = g_real.t, g_did.fast = g_real.fast, g_did.held = g_real.held, g_did.way = g_real.way;
}
static const drive_pose *film_pose(int before) { return g_film.car && g_film.car <= g_rivals ? &g_poses[g_film.car - 1][!before] : &g_pose[!before]; }
static void film_look(float dt, draw_view *v, float *yaw, float *pitch)
{
    camera_look o; drive_pose p; float vel[3]; const float turned[2] = {g_turned[0] + g_aside[0], g_turned[1] + g_aside[1]}; int k; const drive_pose *a = film_pose(1), *b = film_pose(0);
    drive_between(a, b, g_rest, &p);
    for (k = 0; k < 3; k++) vel[k] = a->resets == b->resets ? (b->pos[k] - a->pos[k]) * DRIVE_RATE * .1f : 0;
    if (g_film.view < VIEW_COUNT) camera_follow(&p, dt, camera_can(g_film.view) ? g_film.view : VIEW_FAR, g_behind, turned, g_ground, g_water, &o); else if (g_film.view == VIEW_COUNT) camera_tv(&p, vel, dt, g_ground, g_water, &o); else camera_round(&p, dt, g_ground, &o);
    *yaw = atan2f(o.fwd[0], o.fwd[2]), *pitch = asinf(SDL_clamp(o.fwd[1], -1.f, 1.f)), memcpy(v->eye, o.eye, 12), v->tan_y = o.tan_y;
    g_tilted.on = 1, g_tilted.yaw = *yaw, g_tilted.pitch = *pitch, memcpy(g_tilted.right, o.right, 12), memcpy(g_tilted.up, o.up, 12);
}
/* keys and buttons while it runs; 1 = something jumped, 2 = leave */
static int film_key(const SDL_Event *e)
{
    static const float speeds[] = {.125f, .25f, .5f, 1, 2, 4, 8}; static float last = 1; SDL_Keycode k = e->type == SDL_EVENT_KEY_DOWN ? e->key.key : 0; int i;
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_SOUTH: k = SDLK_SPACE; break; case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_START: k = SDLK_ESCAPE; break; case SDL_GAMEPAD_BUTTON_BACK: k = SDLK_TAB; break; case SDL_GAMEPAD_BUTTON_NORTH: k = SDLK_C; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: k = SDLK_LEFT; break; case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: k = SDLK_RIGHT; break; case SDL_GAMEPAD_BUTTON_DPAD_UP: k = SDLK_UP; break; case SDL_GAMEPAD_BUTTON_DPAD_DOWN: k = SDLK_DOWN; break; }
    if (!k) return 0;
    g_film.shown = 4;
    for (i = 0; i < 6 && speeds[i] < (g_film.speed > 0 ? g_film.speed : last); i++) ;
    if (k == SDLK_ESCAPE) return 2;
    if (k == SDLK_SPACE) { if (g_film.speed > 0) last = g_film.speed, g_film.speed = 0; else if (g_film.at < film_length()) g_film.speed = last; }
    else if (k == SDLK_UP || k == SDLK_DOWN) g_film.speed = speeds[SDL_clamp(i + (k == SDLK_UP ? 1 : -1), 0, 6)];
    else if (k == SDLK_LEFT || k == SDLK_RIGHT) { film_to(g_film.at + (k == SDLK_LEFT ? -10 : 10) * DRIVE_RATE); return 1; }
    else if (k == SDLK_TAB || k == SDLK_V) { do g_film.view = (g_film.view + 1) % (VIEW_COUNT + 2); while (!camera_can(g_film.view < VIEW_COUNT ? g_film.view : VIEW_FAR)); return 1; }
    else if (k == SDLK_C) { g_film.car = (g_film.car + 1) % (g_rivals + 1), camera_car(g_film.car ? &g_other[g_film.car - 1] : &g_car); return 1; }
    return 0;
}
static void film_show(menu_show *s)
{
    static const char *const view[] = {"Far", "Near", "Driver", "Bonnet", "Bumper", "Television", "Round the car"}; static char t[200]; const int a = g_film.at / DRIVE_RATE, b = film_length() / DRIVE_RATE;
    memset(s, 0, sizeof *s);
    snprintf(t, sizeof t, "%d:%02d / %d:%02d   %s%s%s   %s", a / 60, a % 60, b / 60, b % 60, view[g_film.view], g_film.speed == 1 ? "" : g_film.speed == 0 ? "   Paused" : g_film.speed == .125f ? "   1/8" : g_film.speed == .25f ? "   1/4" : g_film.speed == .5f ? "   1/2" : g_film.speed == 2 ? "   2 x" : g_film.speed == 4 ? "   4 x" : "   8 x", g_film.file && g_film.broken ? "   Not as recorded any more" : "", g_film.car && g_film.car <= g_rivals ? g_other[g_film.car - 1].title : g_car.title);
    s->dials = g_last.dials, s->clock = (float)g_film.at / DRIVE_RATE, s->film = t, s->done = (float)g_film.at / SDL_max(film_length(), 1), s->help = g_film.shown > 0 ? "Space pause   Left, Right 10 s   Up, Down speed   Tab view   C car   Esc end" : NULL;
}
static void again_said(menu_show *s) { memset(s, 0, sizeof *s), s->film = "Replay", s->clock = (float)g_again.at / DRIVE_RATE, s->done = (float)g_again.at / SDL_max(moment_kept(), 1), s->help = "Any key: go on"; }
/* ---- photo mode */
static char g_said[160]; static float g_saying;          /* s that is shown */
static void photo_open(const draw_view *v, float yaw, float pitch) { photo_begin(v->eye, yaw, pitch, v->tan_y), g_photo.tilt = SDL_clamp(asinf(SDL_clamp(-v->right[1] / SDL_max(cosf(pitch), .2f), -1.f, 1.f)), -1.5f, 1.5f), draw_inner(1), g_saying = 0; if (fabsf(g_photo.tilt) < .02f) g_photo.tilt = 0; }
static float photo_view(const draw_view *v, draw_view *o)        /* what its camera sees */
{
    camera_look q; drive_pose p; const float *car;
    drive_between(film_pose(1), film_pose(0), g_rest, &p), car = p.pos, *o = *v, o->focus = photo_see(car, &q), o->wide = g_photo.wide, o->gain = g_photo.gain, o->tan_y = q.tan_y, o->look &= ~(LOOK_DROPS | LOOK_BLUR), o->ndrops = 0;
    memcpy(o->eye, q.eye, 12), memcpy(o->right, q.right, 12), memcpy(o->up, q.up, 12), memcpy(o->fwd, q.fwd, 12), memset(o->moves, 0, sizeof o->moves);
    return o->focus;
}
static void photo_show(menu_show *s, float focus) { memset(s, 0, sizeof *s), s->done = -1, s->film = photo_line(focus), s->help = g_saying > 0 ? g_said : photo_help(); }
/* the frame just drawn goes into the folder pictures */
static void keep_picture(void)
{
    char dir[600], p[700]; SDL_DateTime d; SDL_Time now; int n = 0;
    SDL_GetCurrentTime(&now), SDL_TimeToDateTime(now, &d, true), snprintf(dir, sizeof dir, "%s", beside("pictures")), SDL_CreateDirectory(dir);
    do snprintf(p, sizeof p, n ? "%s/%04d-%02d-%02d %02d.%02d.%02d %d.bmp" : "%s/%04d-%02d-%02d %02d.%02d.%02d.bmp", dir, d.year, d.month, d.day, d.hour, d.minute, d.second, n); while (++n < 100 && (SDL_GetPathInfo(p, NULL) || (memcpy(p + strlen(p) - 3, "png", 3), SDL_GetPathInfo(p, NULL))));
    memcpy(p + strlen(p) - 3, "bmp", 3), g_saying = 4;
    if (!draw_picture(p)) { snprintf(g_said, sizeof g_said, "The picture could not be written"); return; }
#if SDL_VERSION_ATLEAST(3, 4, 0)
    { SDL_Surface *s = SDL_LoadBMP(p); char q[700]; snprintf(q, sizeof q, "%.*spng", (int)strlen(p) - 3, p); if (s && SDL_SavePNG(s, q)) remove(p), memcpy(p, q, sizeof p); SDL_DestroySurface(s); }
#endif
    snprintf(g_said, sizeof g_said, "Saved: pictures/%.100s", p + strlen(dir) + 1);
}
static char g_films[600];                                /* the folder they are kept in */
static int newest(const void *a, const void *b) { return -strcmp(a, b); }
static void film_list(menu_choice *m)                    /* the newest first: their names begin with the date */
{
    int n = 0, i, k; char (*all)[48]; char **f = SDL_GlobDirectory(g_films, "*.replay", 0, &n);
    m->nfilms = 0;
    if (f && n > 0 && (all = SDL_calloc((size_t)n, sizeof *all))) {
        for (i = k = 0; i < n; i++) if (strlen(f[i]) < sizeof *all + 7) snprintf(all[k++], sizeof *all, "%.*s", (int)strlen(f[i]) - 7, f[i]);
        for (qsort(all, (size_t)k, sizeof *all, newest), i = 0; i < k && i < (int)SDL_arraysize(m->film); i++) memcpy(m->film[m->nfilms++], all[i], sizeof *all);
        SDL_free(all);
    }
    SDL_free(f);
}
static int by_track(const void *a, const void *b)
{
    const char *x = *(const char *const *)a, *y = *(const char *const *)b, *p = strchr(x, '-'), *q = strchr(y, '-'); const int k = p && q ? SDL_strncasecmp(x, y, (size_t)SDL_max(p - x, q - y)) : 0;
    return k ? k : p && q && atoi(p + 1) != atoi(q + 1) ? atoi(p + 1) - atoi(q + 1) : SDL_strcasecmp(x, y);
}
static void record_list(menu_choice *m)                  /* the fastest lap on each track, from the ghosts' names: scenery-track-car-slider, n behind it with nitro */
{
    int n = 0, i, k; char **f;
    m->nrecords = 0;
    if (!g_ghosts[0] || !(f = SDL_GlobDirectory(g_ghosts, "*.ghost", 0, &n))) return;
    for (qsort(f, (size_t)n, sizeof *f, by_track), i = 0; i < n; i++) {
        char path[700], name[100], *a, *b, *c; const int most = (int)SDL_arraysize(m->record); float t; int track;
        if (strlen(f[i]) >= sizeof name) continue;
        snprintf(name, sizeof name, "%s", f[i]);
        if (!(a = strchr(name, '-')) || !(b = strchr(a + 1, '-')) || (c = strrchr(name, '-')) <= b) continue;
        *a = *b = *c = 0, track = atoi(a + 1), snprintf(path, sizeof path, "%s/%s", g_ghosts, f[i]);
        if (strlen(name) >= 32 || strlen(b + 1) >= 31 || (t = ghost_time(path)) <= 0) continue;
        for (k = 0; k < m->nrecords && (m->record[k].track != track || SDL_strcasecmp(m->record[k].scenery, name)); k++) ;
        if (k == most || (k < m->nrecords && m->record[k].time <= t)) continue;
        if (k == m->nrecords) m->nrecords++;
        snprintf(m->record[k].scenery, sizeof m->record[k].scenery, "%s", name), m->record[k].track = track, m->record[k].time = t;
        snprintf(m->record[k].car, sizeof m->record[k].car, "%s", b + 1);
    }
    SDL_free(f);
}
static int film_keep(void)
{
    SDL_DateTime d; SDL_Time now; char path[900]; const film_start *f = film_from();
    SDL_GetCurrentTime(&now), SDL_TimeToDateTime(now, &d, true), SDL_CreateDirectory(g_films);
    snprintf(path, sizeof path, "%s/%02d-%02d-%02d %02d.%02d %s %d %.12s.replay", g_films, d.year % 100, d.month, d.day, d.hour, d.minute, f->scenery, f->track, f->car[0] == '@' ? f->car + 1 : f->car);
    return film_save(path);
}
/* ---- the program starts anew for another scenery and for the menu: the window of the old one stays until the new one has a picture. A file says so, the new one takes it away */
#define LEAVING beside("openwr2ce-leaving.tmp")
#ifdef _WIN32
#define PROGRAM "openwr2ce.exe"
#else
#define PROGRAM "openwr2ce"
#endif
static SDL_Window *g_unseen; static int g_first;         /* still hidden: nothing to show yet; shown, but the first picture is not in it */
/* right before the first picture. Not clear as glass instead: Windows takes no pictures for a window that cannot be seen, and drawing would wait for ever */
static void appears(int *w, int *h)
{
    SDL_Window *win = g_unseen;
    if (!win) return;
    g_unseen = NULL, g_first = 1, SDL_ShowWindow(win);
    if (g_last.full) SDL_SyncWindow(win); else SDL_GetWindowSize(win, &g_small[0], &g_small[1]);
    SDL_RaiseWindow(win);
    if (SDL_GetWindowSizeInPixels(win, w, h) && draw_card()[0]) draw_resize(*w, *h);
}
/* before it: as large as it is going to be, so that its pictures are read and made while it is still hidden; then draw once and draw_picture(NULL) */
static int unseen(int *w, int *h)
{
    SDL_Rect r;
    if (g_unseen && g_last.full && SDL_GetDisplayBounds(SDL_GetDisplayForWindow(g_unseen), &r) && r.w > 0) *w = r.w, *h = r.h, draw_resize(r.w, r.h);
    return g_unseen != NULL;
}
static int shown(void)
{
    const int ok = draw_show();
    if (g_first) g_first = 0, SDL_RemovePath(LEAVING);
    return ok;
}
static void stays(const char *const *cmd, int w, int h, int picture)
{
    char self[600]; const char *all[73]; int n; for (n = 0; n < 72 && cmd[n]; n++) all[n] = cmd[n];
    all[n] = NULL, snprintf(self, sizeof self, "%s", cmd[0]), all[0] = self;             /* beside() has one place for all it says */
    const int flag = SDL_SaveFile(LEAVING, "", 0); const Uint64 from = SDL_GetTicks(); SDL_Process *p; int code; SDL_Event e; SDL_PathInfo i;
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0"), controls_rest(), sound_hold(1), music_close();
    if ((p = SDL_CreateProcess(all, false))) {
        while (flag && SDL_GetTicks() - from < 10000 && SDL_GetPathInfo(LEAVING, &i) && !SDL_WaitProcess(p, false, &code)) {
            while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) goto over;
            if (picture) { menu_loading(w, h, 0, -1), draw_plain(); if (!draw_show()) break; }
            SDL_Delay(15);
        }
        SDL_Delay(60);
over:   SDL_DestroyProcess(p);
    }
    if (flag) SDL_RemovePath(LEAVING);
}
/* ---- while it loads: a picture that goes on, so that the window is never taken for dead (Windows paints over those) */
static struct { int on, test, w, h, tip, times; Uint64 last, longest; float from, to, part; } g_loads;
static void loads(float part)                            /* 0 .. 1 of the stage */
{
    const Uint64 now = SDL_GetTicks();
    if (!g_loads.on) return;
    g_loads.part = SDL_max(g_loads.part, g_loads.from + (g_loads.to - g_loads.from) * SDL_clamp(part, 0, 1));
    if (now - g_loads.last < 50) return;
    if (g_loads.last) g_loads.longest = SDL_max(g_loads.longest, now - g_loads.last);
    if (!g_loads.test) SDL_PumpEvents();
    menu_loading(g_loads.w, g_loads.h, g_loads.tip, g_loads.part), draw_plain(), g_loads.times++, g_loads.last = SDL_GetTicks();
    if (g_loads.test) draw_picture(NULL); else shown();
}
static void loads_stage(float to) { g_loads.from = g_loads.part = SDL_max(g_loads.part, g_loads.to), g_loads.to = to, loads(0); }
/* the menu before anything is loaded; 1 = drive, 0 = leave, -1 = the card is lost */
/* Alt+Enter or F11, everywhere */
static int screen_key(SDL_Window *win, const SDL_Event *e)
{
    if (e->type != SDL_EVENT_KEY_DOWN || !(e->key.key == SDLK_F11 || ((e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER) && e->key.mod & SDL_KMOD_ALT))) return 0;
    if (!e->key.repeat) whole(win, !g_last.full), remember(1);
    return 1;
}
static void settings(SDL_Window *win, menu_choice *m)              /* all but the damage: that has to be mended */
{
    if (g_camp.of) m->nitro = g_last.nitro, m->arms = g_last.arms, m->frail = g_last.frail, m->damage = g_last.damage, m->rain = g_last.rain, m->alike = g_last.alike;       /* those are the race's */
    if (g_lan.on) m->nitro = g_last.nitro, m->arms = g_last.arms, m->frail = g_last.frail, m->damage = g_last.damage, m->rain = g_last.rain, m->slick = g_last.slick, m->things = g_last.things, m->ease = g_ease, m->strength = g_strength;      /* the host's */
    memcpy(g_last.extra, m->extra, sizeof g_last.extra), noise_around(100 - g_last.extra[EXTRA_QUIET]), g_ease = m->ease, g_last.modern = m->modern, g_last.sound = m->sound, g_last.dials = m->dials, g_last.arrows = m->arrows, g_last.map = m->map, g_last.ideal = m->ideal, g_last.music = m->music, g_last.tunes = m->tunes, g_last.rain = m->rain, g_last.glass = m->glass, g_last.blur = m->blur, g_last.inner = m->inner, g_last.off = m->off, g_last.rays = m->rays < 0 ? g_last.rays : m->rays, g_last.view = m->view, g_last.gears = m->gears, g_last.ghost = m->ghost, g_last.mirror = m->mirror, g_last.miles = m->miles, g_last.retro = m->retro, g_last.delta = m->delta, g_last.frail = m->frail, g_last.arms = m->arms, g_last.slick = m->slick, g_last.alike = m->alike, noise_engines(g_last.engines = m->engines), g_last.flames = m->flames, g_last.tricks = m->tricks, g_last.things = m->things, g_last.aid = m->aid, g_last.loose = m->loose, g_last.plus = m->plus, g_last.names = m->names;
    who_file(1), book_file(1);
    if (g_last.nitro != m->nitro) film_stop();           /* no step can say that */
    g_last.nitro = m->nitro, whole(win, m->full), remember(1);
}
/* what belongs to the controls: 1 = the event is used up */
static int hands(SDL_Event *e)
{
    const int was = controls_listening();
    if (!controls_event(e)) return 0;
    if (was && !controls_listening()) remember(1), sound_play(SOUND_CLICK);
    return 1;
}
static void menu_wears(void)                             /* its language and style: once, when it is first to be seen */
{
    static int done;
    if (!done) done = 1, more_open(g_folder), more_language(), menu_style(menu_now()->extra[EXTRA_STYLE]);
}
static void pieces(int write)                            /* the pieces of music that are off, one a line */
{
    char path[600], *t; snprintf(path, sizeof path, "%s", beside("openwr2ce-music.txt"));
    if (!write) { if ((t = SDL_LoadFile(path, NULL))) music_read(t), SDL_free(t); return; }
    if (!g_keep || !(t = SDL_malloc(65536))) return;
    { const int n = music_write(t, 65536); if (n > 0) SDL_SaveFile(path, t, (size_t)n); else SDL_RemovePath(path); }
    SDL_free(t);
}
static void pieces_kept(void) { pieces(1); }
static int pause_(menu_choice *m, const draw_view *v)     /* 0 = there is no menu */
{
    memcpy(m->extra, g_last.extra, sizeof m->extra), m->rain = g_last.rain, m->glass = g_last.glass, m->view = g_last.view, m->gears = g_last.gears, m->ghost = g_last.ghost, m->mirror = g_last.mirror, m->miles = g_last.miles, m->retro = g_last.retro, m->delta = g_last.delta, m->frail = g_last.frail, m->arms = g_last.arms, m->slick = g_last.slick, m->alike = g_last.alike, m->engines = g_last.engines, m->flames = g_last.flames, m->tricks = g_last.tricks, m->things = g_last.things, m->aid = g_last.aid, m->loose = g_last.loose, m->plus = g_last.plus, m->names = g_last.names, m->full = g_last.full, m->blur = g_last.blur, m->inner = g_last.inner, m->off = g_last.off, m->rays = draw_can_trace() ? g_last.rays : -1, m->ease = g_ease, m->strength = g_strength, m->modern = v->look != LOOK_ORIGINAL;
    m->films = film_length() > 0 && film_whole(), m->kept = g_kept, g_turned[0] = g_turned[1] = 0;
    if (!menu_load(g_folder, g_nice2, m)) return 0;
    menu_wears(), menu_open(MENU_PAUSE), sound_play(SOUND_CLICK);
    return 1;
}
static int choose(SDL_Window *win, int *w, int *h, menu_choice *m)
{
    SDL_Event e; int r; Uint64 calm = SDL_GetTicks();
    if (unseen(w, h)) menu_draw(*w, *h, 0), draw_plain(), draw_picture(NULL), appears(w, h);
    for (;;) {
        if (menu_page() != MENU_MAIN || !m->extra[EXTRA_WATCH]) calm = SDL_GetTicks();
        else if (SDL_GetTicks() - calm > 60000) { calm = SDL_GetTicks(); if (more_attract()) return 1; }
        while (SDL_PollEvent(&e)) {
            if (e.type >= SDL_EVENT_KEY_DOWN && e.type < SDL_EVENT_CLIPBOARD_UPDATE && e.type != SDL_EVENT_JOYSTICK_AXIS_MOTION && e.type != SDL_EVENT_GAMEPAD_SENSOR_UPDATE && e.type != SDL_EVENT_GAMEPAD_AXIS_MOTION && e.type != SDL_EVENT_JOYSTICK_UPDATE_COMPLETE && e.type != SDL_EVENT_GAMEPAD_UPDATE_COMPLETE && e.type != SDL_EVENT_JOYSTICK_BATTERY_UPDATED) calm = SDL_GetTicks();
            if (hands(&e)) continue;
            controls_as_key(&e);
            if (e.type == SDL_EVENT_QUIT) { lan_leave(0); return 0; }
            if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && e.window.data1 > 0) *w = e.window.data1, *h = e.window.data2, draw_resize(*w, *h);
            if (screen_key(win, &e)) { m->full = g_last.full; continue; }
            r = menu_event(&e);
            if (m->changed) m->changed = 0, career_file(1), series_file(1);
            if (r == MENU_QUIT) { lan_leave(0); return 0; }
            if (r == MENU_CHANGED) g_last.damage = m->damage, g_strength = m->strength, settings(win, m);
            if (r == MENU_NICE2 || r == MENU_NICE1) {    /* its cars, tracks and pages are read at the start: so once more from there */
                if (ask(win, r == MENU_NICE2 ? 2 : 1)) { const char *cmd[] = {beside(PROGRAM), g_folder, "--menu", "nice", NULL}; remember(1), lan_leave(0), stays(cmd, *w, *h, 1); return 0; }
            } else if (r == MENU_GO) return 1;
        }
        if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) { SDL_Delay(50); continue; }
        lobby_step();
        if (lobby_starts()) return 1;
        menu_draw(*w, *h, 0), draw_plain();
        if (!shown()) return -1;
    }
}
static int by_size(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

/* for a picture without a window: the frames that would have been there before it */
static int g_lead = 24;                                  /* so many */
static void before(draw_view *v, float yaw, float pitch, int sky)
{
    draw_count c;
    if (!(v->look & (LOOK_STEADY | LOOK_BLUR))) return;
    g_rest = 1, view_from(v, yaw, pitch), show_car(&g_pose[1]), show_effects(v, 1), draw_frame(v, sky, &c), draw_picture(NULL);
}
int main(int argc, char **argv)
{
    int photo_ = 0; float lens_[3] = {0};                /* --photo: how wide, its zoom (tangent), the distance or 0 = the car */
    int plate_id = 0; const char *plate_text = NULL;     /* --plate */
    int tune_ = 0; setup tuned_ = {{0}};                 /* --tune */
    int cup_ = 0, cup_grid = 0, cup_go = 0;              /* --cup */
    float moment_ = -1, pilot_part = 0, walk_far = 0; int walk = 0; const char *lan_way = NULL; int lan_players = 2 /* a test: the host starts when so many are there */; int way_ = 0, movers = 1 /* 0: a test without them */; static wr2_scenery s; static wr2_grass grass; char why[300] = "", title[400]; const char *scen = "Italien", *shot = NULL; const char *leaf = NULL /* a page of pages.h */, *picks = NULL /* for tests: rows of it, one after the other; "3+" and "3-" turn, "b" = back */, *wav = NULL, *filmed = NULL /* this replay */, *again = NULL /* a test: the drive is written there and reckoned again */; float film_at = -1; float alarm = 0, blind_steer = 0, blind = 0, blind_shove = 0, soil = 0, sick = 0, ram = 0; int blind_hand = 0, blind_boost = 0, blind_still = 0, blind_brake = 0, blind_up = 0, tunes = 0, orbit = 0, quiet = SDL_getenv("OPENWR2CE_QUIET") != NULL, i, mission = 0, nth = 1, rivals = 0, w = 1600, h = 900, bench = 0, weather = 1, sky = 1, track = 1, node = 0, placed = 0, missing, next = -1, paint = 0, fresh = 0 /* look at the car that comes, do not stay */, look = 0, quit = 0, page = MENU_CLOSED, plain = 1 /* started without saying what to load */, leave = 0, picture = 0, frames = 0, driving = 0, there = 0, pilot = 0, watch = -1;
    float back[6], yaw = 0, pitch = 0, speed = 300, seconds = 0, told = 0; double gpu = 0; char code[32] = "", kept_[700]; draw_view v = {0}; draw_count c; SDL_Window *win = NULL; Uint64 t0; static menu_choice m;
    v.passed = 1.f / DRIVE_RATE, v.tan_y = .52f, v.reach = 14000, remember(0), v.look = g_last.modern ? LOOK_MODERN : LOOK_ORIGINAL;
    for (i = 1; i < argc; i++) quiet |= !strcmp(argv[i], "--shot");
    for (i = 1; i < argc; i++) if (!strcmp(argv[i], "--help")) return printf("openwr2ce [folder of World Racing 2] [options]: see docs/controls.md\n"), 0;
    if (!quiet) log_open(beside("openwr2ce.log"), 1); else if (SDL_getenv("OPENWR2CE_LOG")) log_open(SDL_getenv("OPENWR2CE_LOG"), 0);      /* the second for tests */
    if (!quiet) log_settings(beside("openwr2ce.ini")); else if (SDL_getenv("OPENWR2CE_LOG_INI")) log_settings(SDL_getenv("OPENWR2CE_LOG_INI"));
    if (quiet && SDL_getenv("OPENWR2CE_CRASH")) *(volatile int *)NULL = 0;      /* a test of the log */
    for (i = 1; i < argc; i++) {
        const char *a = argv[i]; int left = argc - 1 - i;
        plain &= a[0] != '-' || !strcmp(a, "--career") || !strcmp(a, "--size") || !strcmp(a, "--look") || !strcmp(a, "--nice2") || !strcmp(a, "--menu");
        if (a[0] != '-') snprintf(g_folder, sizeof g_folder, "%s", a);
        else if (!strcmp(a, "--lan") && left) lan_way = argv[++i], page = MENU_SHEET;
        else if (!strcmp(a, "--lan-players") && left) lan_players = atoi(argv[++i]);
        else if (!strcmp(a, "--scenery") && left) scen = argv[++i];
        else if (!strcmp(a, "--weather") && left) weather = atoi(argv[++i]);
        else if (!strcmp(a, "--sky") && left) sky = atoi(argv[++i]);
        else if (!strcmp(a, "--track") && left) track = atoi(argv[++i]);
        else if (!strcmp(a, "--node") && left) node = atoi(argv[++i]);
        else if (!strcmp(a, "--reach") && left) v.reach = (float)atof(argv[++i]) * 10, v.reach = SDL_max(v.reach, 10);
        else if (!strcmp(a, "--nice1") && left) snprintf(g_nice1, sizeof g_nice1, "%s", argv[++i]);
        else if (!strcmp(a, "--nice2") && left) snprintf(g_nice2, sizeof g_nice2, "%s", argv[++i]);
        else if (!strcmp(a, "--car") && left) snprintf(code, sizeof code, "%s", argv[++i]);
        else if (!strcmp(a, "--paint") && left) paint = atoi(argv[++i]);
        else if (!strcmp(a, "--pipes")) g_pipes = orbit = 1;
        else if (!strcmp(a, "--orbit") && left >= 3) { int k; for (orbit = 1, k = 0; k < 3; k++) g_orbit[k] = (float)atof(argv[++i]); }
        else if (!strcmp(a, "--place") && left >= 4) { int k; float f; for (k = 0; k < 3; k++) g_at[k] = (float)atof(argv[++i]); f = (float)atof(argv[++i]), g_ahead[0] = sinf(f), g_ahead[2] = cosf(f), there = 1; }
        else if (!strcmp(a, "--ease") && left) g_ease = atoi(argv[++i]), g_ease = SDL_clamp(g_ease, 0, 100);
        else if (!strcmp(a, "--rivals") && left) rivals = atoi(argv[++i]), rivals = SDL_clamp(rivals, 0, RIVALS);
        else if (!strcmp(a, "--laps") && left) g_laps = atoi(argv[++i]), g_laps = SDL_clamp(g_laps, 0, 99);
        else if (!strcmp(a, "--way") && left) way_ = atoi(argv[++i]);
        else if (!strcmp(a, "--cup") && left) { if (sscanf(argv[++i], "%d:%d:%d", &cup_, &cup_grid, &cup_go) < 1 || cup_ < 1 || cup_grid < 0 || cup_grid >= GRIDS) return stop(quiet, "--cup n, n:start or n:start:1 (drive it)"); }
        else if (!strcmp(a, "--career") && left) { if (sscanf(argv[++i], "%d:%d", &mission, &nth) < 1) return stop(quiet, "--career n or n:k"); }
        else if (!strcmp(a, "--strength") && left) g_strength = fair(atoi(argv[++i]));
        else if (!strcmp(a, "--moment") && left) moment_ = (float)atof(argv[++i]);     /* the first great moment, so many s after its replay began */
        else if (!strcmp(a, "--ram") && left) ram = (float)atof(argv[++i]);
        else if (!strcmp(a, "--soil") && left) soil = (float)atof(argv[++i]);
        else if (!strcmp(a, "--engine") && left) sick = (float)atof(argv[++i]);
        else if (!strcmp(a, "--nitro") && left) g_last.nitro = atoi(argv[++i]), g_last.nitro = SDL_clamp(g_last.nitro, 0, 100);
        else if (!strcmp(a, "--flames") && left) g_last.flames = atoi(argv[++i]), g_last.flames = SDL_clamp(g_last.flames, 0, 3);
        else if (!strcmp(a, "--street") && left) watch = atoi(argv[++i]);
        else if (!strcmp(a, "--siren") && left) alarm = (float)atof(argv[++i]);
        else if (!strcmp(a, "--traffic") && left) g_last.traffic = atoi(argv[++i]), g_last.traffic = SDL_clamp(g_last.traffic, 0, 100);
        else if (!strcmp(a, "--arrows") && left) g_last.arrows = atoi(argv[++i]), g_last.arrows = SDL_clamp(g_last.arrows, 0, 2);
        else if (!strcmp(a, "--map") && left) g_last.map = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--ideal") && left) g_last.ideal = atoi(argv[++i]), g_last.ideal = SDL_clamp(g_last.ideal, 0, 3);
        else if (!strcmp(a, "--music") && left) g_last.music = tunes = atoi(argv[++i]), g_last.music = SDL_clamp(g_last.music, 0, 100);
        else if (!strcmp(a, "--tunes") && left) g_last.tunes = atoi(argv[++i]) & MUSIC_ALL;
        else if (!strcmp(a, "--rain") && left) g_last.rain = atoi(argv[++i]), g_last.rain = SDL_clamp(g_last.rain, 0, WEATHER_RAINS - 1);
        else if (!strcmp(a, "--blur") && left) g_last.blur = atoi(argv[++i]), g_last.blur = SDL_clamp(g_last.blur, 0, 2);
        else if (!strcmp(a, "--rays") && left) g_last.rays = atoi(argv[++i]), g_last.rays = SDL_clamp(g_last.rays, 0, 2);
        else if (!strcmp(a, "--inner") && left) g_last.inner = atoi(argv[++i]), g_last.inner = SDL_clamp(g_last.inner, 40, 100);
        else if (!strcmp(a, "--off") && left) g_last.off = atoi(argv[++i]) & LOOK_MODERN;
        else if (!strcmp(a, "--glass") && left) g_last.glass = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--damage") && left) g_last.damage = atoi(argv[++i]), g_last.damage = SDL_clamp(g_last.damage, 0, 2);
        else if (!strcmp(a, "--view") && left) g_last.view = atoi(argv[++i]), g_behind = g_last.view >= 10, g_last.view = SDL_clamp(g_last.view % 10, 0, VIEW_COUNT - 1);
        else if (!strcmp(a, "--gears") && left) g_last.gears = atoi(argv[++i]), g_last.gears = SDL_clamp(g_last.gears, 0, 2);
        else if (!strcmp(a, "--self") && left) g_self = (float)atof(argv[++i]);
        else if (!strcmp(a, "--movers") && left) movers = atoi(argv[++i]);
        else if (!strcmp(a, "--mirror") && left) g_last.mirror = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--tricks") && left) g_last.tricks = atoi(argv[++i]), g_last.tricks = SDL_clamp(g_last.tricks, 0, 2);
        else if (!strcmp(a, "--who") && left) snprintf(g_who_at, sizeof g_who_at, "%s", argv[++i]);
        else if (!strcmp(a, "--plate") && left > 1) plate_id = atoi(argv[++i]), plate_text = argv[++i];
        else if (!strcmp(a, "--rims") && left) g_rims_ = argv[++i];
        else if (!strcmp(a, "--vinyl") && left) g_vinyl_ = argv[++i];
        else if (!strcmp(a, "--aids") && left) { const int x = atoi(argv[++i]); g_last.aid = SDL_clamp(x % 10, 0, 2), g_last.loose = x / 10 % 10 != 0, g_last.plus = x / 100 % 10 != 0; }
        else if (!strcmp(a, "--signals") && left) g_signals = atoi(argv[++i]);
        else if (!strcmp(a, "--others") && left) g_last.others = atoi(argv[++i]), g_last.others = SDL_clamp(g_last.others, 0, 2);
        else if (!strcmp(a, "--names") && left) g_last.names = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--engines") && left) g_last.engines = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--class") && left) g_last.alike = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--wet") && left) g_last.slick = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--tune") && left) { int k[SETS] = {0}, n; for (n = 0, a = argv[++i]; n < SETS && a; n++) k[n] = atoi(a), a = strchr(a, ':'), a = a ? a + 1 : NULL; for (tune_ = 1, n = 0; n < SETS; n++) tuned_.at[n] = (signed char)(n == SET_TYRES ? SDL_clamp(k[n], 0, TYRES - 1) : SDL_clamp(k[n], -SET_MOST, SET_MOST)); }
        else if (!strcmp(a, "--lot") && left) sscanf(argv[++i], "%d:%f", &g_sky_seed, &g_sky_from);
        else if (!strcmp(a, "--arms") && left) g_last.arms = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--arm") && left) g_last.arms = 1, g_first_arm = atoi(argv[++i]);
        else if (!strcmp(a, "--fire") && left) g_fires = atoi(argv[++i]);
        else if (!strcmp(a, "--knock") && left) g_last.knock = atoi(argv[++i]), g_last.knock = SDL_clamp(g_last.knock, 0, RACE_KINDS - 1);
        else if (!strcmp(a, "--things") && left) g_last.things = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--retro") && left) g_last.retro = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--frail") && left) g_last.frail = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--gap") && left) g_last.delta = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--dials") && left) g_last.dials = atoi(argv[++i]), g_last.dials = SDL_clamp(g_last.dials, 0, 2);
        else if (!strcmp(a, "--miles") && left) g_last.miles = atoi(argv[++i]) != 0;
        else if (!strcmp(a, "--ghosts") && left) snprintf(g_ghosts, sizeof g_ghosts, "%s", argv[++i]);
        else if (!strcmp(a, "--replay") && left) filmed = argv[++i];
        else if (!strcmp(a, "--again") && left) again = argv[++i];
        else if (!strcmp(a, "--film") && left) film_at = (float)atof(argv[++i]);
        else if (!strcmp(a, "--photo") && left > 2) photo_ = 1, lens_[0] = (float)atof(argv[++i]), lens_[1] = (float)atof(argv[++i]), lens_[2] = (float)atof(argv[++i]);
        else if (!strcmp(a, "--lead") && left) g_lead = atoi(argv[++i]);
        else if (!strcmp(a, "--drive")) driving = 1;
        else if (!strcmp(a, "--menu") && left) { if ((page = menu_named(argv[++i])) < 0) leaf = argv[i], page = MENU_SHEET; }
        else if (!strcmp(a, "--extra") && left > 1) { const int k = atoi(argv[++i]); g_last.extra[SDL_clamp(k, 0, EXTRAS - 1)] = atoi(argv[++i]); }
        else if (!strcmp(a, "--picks") && left) picks = argv[++i];
        else if (!strcmp(a, "--loads")) g_loads.test = 1;      /* for tests: the picture while loading is drawn without a window, too */
        else if (!strcmp(a, "--wav") && left) wav = argv[++i];
        else if (!strcmp(a, "--blind") && left >= 2) blind = (float)atof(argv[++i]), blind = SDL_clamp(blind, 0, 600), blind_steer = (float)atof(argv[++i]), blind_shove = strchr(argv[i], 's') ? (float)atof(strchr(argv[i], 's') + 1) : 0, blind_hand = strchr(argv[i], 'h') != NULL, blind_up = strchr(argv[i], 'u') != NULL, blind_boost = strchr(argv[i], 'n') != NULL, blind_brake = strchr(argv[i], 'b') ? 1 : strchr(argv[i], 'r') ? 600 : 0, blind_still = strchr(argv[i], 'z') != NULL, driving = 1;
        else if (!strcmp(a, "--pilot") && left) pilot_part = (float)atof(argv[++i]), pilot_part = SDL_clamp(pilot_part, 0, 3600), pilot = (int)ceilf(pilot_part), driving = 1;
        else if (!strcmp(a, "--shot") && left) shot = argv[++i];
        else if (!strcmp(a, "--look") && left) a = argv[++i], v.look = !strcmp(a, "original") ? LOOK_ORIGINAL : !strcmp(a, "modern") ? LOOK_MODERN : atoi(a) & LOOK_MODERN;
        else if (!strcmp(a, "--walk") && left >= 2) walk = atoi(argv[++i]), walk = SDL_clamp(walk, 0, 999), walk_far = (float)atof(argv[++i]);
        else if (!strcmp(a, "--bench") && left) bench = atoi(argv[++i]), bench = SDL_clamp(bench, 0, 10000);
        else if (!strcmp(a, "--size") && left) { if (sscanf(argv[++i], "%dx%d", &w, &h) != 2 || w < 16 || h < 16 || w > 8192 || h > 8192) return stop(quiet, "--size WxH"); }
        else if (!strcmp(a, "--at") && left >= 5) { int k; for (k = 0; k < 3; k++) v.eye[k] = (float)atof(argv[++i]); yaw = (float)atof(argv[++i]), pitch = (float)atof(argv[++i]), placed = 1; }
        else { snprintf(why, sizeof why, "unknown: %s", a); return stop(quiet, why); }
    }
    v.look = lesser(v.look);
    if (!quiet) snprintf(g_ghosts, sizeof g_ghosts, "%s", beside("ghosts"));
    if (g_ghosts[0]) SDL_CreateDirectory(g_ghosts);
    if (!g_films[0]) snprintf(g_films, sizeof g_films, "%s", beside("replays"));
    if (quiet && !shot) return stop(1, "quiet: --shot is missing");
    if (!quiet) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_HAPTIC)) return stop(1, SDL_GetError());
        if (!(win = SDL_CreateWindow("openWR2CE", w, h, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (g_last.full ? SDL_WINDOW_FULLSCREEN : 0) /* from the start: else its empty frame is seen first */ | SDL_WINDOW_HIDDEN))) return stop(0, SDL_GetError());
        g_unseen = win;
        SDL_SetWindowMinimumSize(win, 640, 480), SDL_SetWindowAspectRatio(win, 1.25f, 0);      /* narrower, the menu would lose its sides */
        g_small[0] = w, g_small[1] = h;
    }
    if (!wr2_is_game(g_folder)) { if (quiet && !SDL_getenv("OPENWR2CE_FIND")) return stop(1, "folder of World Racing 2 not found"); if (!look_for(0) && (quiet || !ask(NULL, 0))) return stop(1, "folder of World Racing 2 not found"); if (!quiet) remember(1); }
    if ((!quiet || SDL_getenv("OPENWR2CE_FIND")) && !SDL_getenv("OPENWR2CE_LOOKED")) {       /* once, not again for each race; the second for tests */
        int new_ = 0; char was[300];
        SDL_setenv_unsafe("OPENWR2CE_LOOKED", "1", 1), memcpy(was, g_nice2, sizeof was);
        if (!nice2_is_game(g_nice2)) { if (look_for(2)) new_ = 1; else memcpy(g_nice2, was, sizeof was); }
        nice1_use(g_nice1, g_nice2), memcpy(was, g_nice1, sizeof was);
        if (!nice1_is_game(nice1_folder())) { if (look_for(1)) new_ = 1; else memcpy(g_nice1, was, sizeof was); }
        if (new_ && !quiet) remember(1);
    }
    if (!draw_init(win, w, h, why, sizeof why)) return stop(quiet, why);
    if (!quiet || SDL_getenv("OPENWR2CE_LOG")) printf("%s, %dx%d, ray tracing %s; %s track %d, car %s, opponents %d\n", draw_card(), w, h, draw_can_trace() ? "yes" : "no", page >= 0 || plain ? "menu, last" : scen, page >= 0 || plain ? g_last.track : track, page >= 0 || plain ? g_last.car : code[0] ? code : "-", rivals);
    if (!quiet && page < 0 && code[0]) SDL_HideCursor();              /* it loads a drive: arrow() */
    if (plain && !quiet && page < 0 && !mission) page = MENU_MAIN;
    if (!quiet && !g_who_at[0]) snprintf(g_who_at, sizeof g_who_at, "%s", beside("openwr2ce-player.txt"));
    who_file(0);
    if (plate_id) g_who.plate = SDL_clamp(plate_id, 1, 12), profile_set_name(&g_who, NULL, plate_text);
    if (plain) scen = g_last.scenery, track = g_last.track, weather = g_last.weather, rivals = g_last.rivals, paint = g_last.paint, snprintf(code, sizeof code, "%s", !strcmp(g_last.car, "-") ? "" : g_last.car);
    memcpy(m.extra, g_last.extra, sizeof m.extra), snprintf(m.scenery, sizeof m.scenery, "%s", scen), snprintf(m.car, sizeof m.car, "%s", code), m.paint = paint, m.track = track, m.weather = weather, m.rivals = rivals, m.ease = g_ease, m.strength = g_strength, g_adapt.shown = &m.strength, m.modern = v.look != LOOK_ORIGINAL, m.sound = g_last.sound, m.laps = plain ? g_last.laps : g_laps, m.dials = g_last.dials, m.nitro = g_last.nitro, m.damage = g_last.damage, m.traffic = g_last.traffic, m.arrows = g_last.arrows, m.map = g_last.map, m.ideal = g_last.ideal, m.music = g_last.music, m.tunes = g_last.tunes, m.rain = g_last.rain, m.glass = g_last.glass, m.view = g_last.view, m.gears = g_last.gears, m.ghost = g_last.ghost, m.mirror = g_last.mirror, m.miles = g_last.miles, m.retro = g_last.retro, m.delta = g_last.delta, m.frail = g_last.frail, m.arms = g_last.arms, m.slick = g_last.slick, m.alike = g_last.alike, m.engines = g_last.engines, m.flames = g_last.flames, m.tricks = g_last.tricks, m.things = g_last.things, m.aid = g_last.aid, m.loose = g_last.loose, m.plus = g_last.plus, m.knock = g_last.knock, m.others = g_last.others, m.full = g_last.full, m.blur = g_last.blur, m.inner = g_last.inner, m.off = g_last.off, m.rays = draw_can_trace() ? g_last.rays : -1;
    if (!quiet || wav) sound_open(g_folder, !quiet), sound_volume(quiet ? 100 : m.sound);
    nice1_use(g_nice1, g_nice2), guests_use(g_folder), music_find(g_folder, g_nice2), pieces(0), media_keep(pieces_kept), music_choose(g_last.tunes), music_volume(quiet ? tunes : g_last.music);      /* a test has music only if it asks for it */
    if (way_) m.way = m.track = way_;
    film_list(&m), record_list(&m), m.career = &g_career, m.who = &g_who, m.names = g_last.names, g_keep = !quiet && !mission, book_file(0), m.book = &g_book;
    if (tune_) setup_keep(&g_book, code, &tuned_);
    if ((page >= 0 || mission) && !menu_load(g_folder, g_nice2, &m)) { fprintf(stderr, "no menu: FrontEnd/WR2.ds or its letters are missing or damaged\n"); if (quiet) return 1; page = MENU_CLOSED, mission = 0; }
    if (m.career && (page >= 0 || mission)) career_file(0), menu_career();
    if (page >= 0) series_file(0), m.cup = &g_series, campaign_open(g_nice2, beside, g_keep), media_open(g_folder, g_nice2, g_nice1), lobby_pages();
    if (page >= 0 || mission) menu_wears();
    if (lan_way && !lobby_again(lan_way)) { if (quiet) return stop(1, "--lan host:0 or an address"); if (!pages_named("lan")) page = MENU_MAIN; }
    if (page == MENU_SHEET && leaf && !campaign_show(leaf) && !pages_named(leaf)) return stop(quiet, "--menu main, track, car, race, options, career, mission, nice, nice2, arcade, nice1, media, pause, result or verdict");
    if (page >= 0 && cup_) {                             /* for tests: a season by lot, the races before were driven by lot too */
        int p[SERIES_CARS], k;
        SDL_srand(cup_), g_series.grid = cup_grid, g_series.rivals = SDL_max(rivals, 1), snprintf(g_series.car, sizeof g_series.car, "%s", code[0] ? code : "@zonda"), menu_season(&g_series, 5), series_begin(&g_series, cup_);
        for (i = 1; i < cup_; i++) { series_grid(&g_series, g_series.rivals + 1, p), series_settle(&g_series, p, g_series.rivals + 1); for (k = 1; k < g_series.cars; k++) snprintf(g_series.car_[k].name, sizeof g_series.car_[k].name, "Driver %d", k); }
        menu_open(page), m.changed = 0;
        if (cup_go) { for (i = 0; i < 4; i++) g_alone[i] = *g_cups[i]; }
    }
    if (mission) {                                       /* for tests: the races before it were won */
        const wr2_front *f = menu_front(); career_drive d; career_verdict q; int k;
        if (mission < 1 || mission >= f->nmissions || !f->mission[mission].races) return stop(quiet, "no such mission");
        for (g_career.mission[mission].open = 1, career_begin(&g_career, f, mission), i = 1; i < nth && career_next(&g_career, f, &g_task); i++) {
            for (memset(&d, 0, sizeof d), d.cars = g_task.r.cars, k = 0; k < d.cars; k++) d.place[k] = k + 1, d.time_at[k + 1] = k ? 90.f + k : 1;
            d.time = d.best = 1, d.after = 99, d.fast = 99, d.average = 999, d.drifts = 99999, career_settle(&g_career, f, &g_task, 60, &d, &q);
        }
        if (!g_career.now) return stop(quiet, "no such race in this mission");
        menu_career();
    }
    if ((page >= 0 && page < MENU_PAUSE) || mission) {
        const int show = page >= 0 && page < MENU_PAUSE;
        menu_open(show ? page : MENU_MISSION);
        if (show && !quiet) {                            /* films: the first of all, and the one for who has won everything */
            char film[600]; const int first = plain && m.extra[EXTRA_INTRO] && (m.extra[EXTRA_INTRO] == 2 || !m.extra[EXTRA_SHOWN]), crown = more_champion();
            if (crown ? more_film(REST_FILM_CHAMPION, film, sizeof film) : first && more_film(REST_FILM_INTRO, film, sizeof film)) if (media_play(film, NULL)) menu_leads(page), menu_open(MENU_SHEET);
            if (crown || first) m.extra[EXTRA_SHOWN] |= first, memcpy(g_last.extra, m.extra, sizeof g_last.extra), remember(1);
        }
        for (; picks && *picks; picks += strcspn(picks, ","), picks += *picks == ',') {
            const int row = atoi(picks); const char sign = picks[strspn(picks, "0123456789")];
            menu_draw(w, h, 0);
            if (*picks == 't' && shot) { menu_loads(scen, atoi(picks + 1)), menu_loading(w, h, more_tip(), .6f), draw_plain(); return draw_picture(shot) ? 0 : 1; }      /* the picture while loading */
            if (*picks == 'a') cup_go = more_attract(); else if (*picks == 'b') pages_back(); else if (menu_pick(row, sign == '+' ? 1 : sign == '-' ? -1 : 0) == MENU_GO) cup_go = 1;
        }
        if (lan_way && shot && pilot) { const Uint64 from = SDL_GetTicks(); while (!lobby_test(lan_players)) { if (SDL_GetTicks() - from > 60000 || lan_phase() == LAN_OFF) return stop(1, "no race in the LAN"); SDL_Delay(10); } cup_go = 1; }
        else if (lan_way && shot) for (i = 0; i < 300; i++) lobby_step(), SDL_Delay(10);
        if (show && shot && !cup_go) { menu_draw(w, h, 0), draw_plain(); return draw_picture(shot) ? 0 : stop(1, "picture not written"); }
        if (show && !cup_go && (i = choose(win, &w, &h, &m)) <= 0) return i ? stop(0, "the graphics card is lost") : 0;
        if (m.lan) { static char place_[32]; const lan_rules *q = lan_race(); snprintf(place_, sizeof place_, "%s", q->scenery), scen = place_, paint = m.paint, track = q->track, weather = q->weather, rivals = 0, g_laps = q->laps, snprintf(code, sizeof code, "%s", m.car), v.look = look_of(m.modern), node = 0, driving = 1, menu_open(MENU_CLOSED); }
        else scen = m.scenery, paint = m.paint, track = m.track, weather = m.weather, rivals = m.rivals, g_laps = m.laps, snprintf(code, sizeof code, "%s", m.car), v.look = look_of(m.modern), node = 0, driving = 1, menu_open(MENU_CLOSED);
        if (m.attract) g_attract = 1, g_self = .9f;
        if (m.lan) {
            if (lan_hosts()) snprintf(g_last.scenery, sizeof g_last.scenery, "%s", scen), g_last.track = track, g_last.weather = weather, g_last.laps = g_laps, g_last.rivals = m.rivals, g_last.others = m.others;
            snprintf(g_last.car, sizeof g_last.car, "%s", code), g_last.paint = paint; if (!quiet) remember(1);
            lan_rules_take(&m);
        } else if (m.watch) snprintf(kept_, sizeof kept_, "%s/%s.replay", g_films, m.film[m.watch - 1]), filmed = kept_;
        else if (m.camp && campaign_now()) camp_take(campaign_now());
        else if (m.in_cup) {
            for (i = 0; i < 4; i++) g_alone[i] = *g_cups[i];
            g_cup = 1, g_last.knock = 0, g_last.others = m.others, g_last.alike = m.alike, g_last.rain = m.rain;
        } else if (m.task) { g_on = career_next(&g_career, menu_front(), &g_task); if (g_on && !g_last.extra[EXTRA_CAREER_SKY]) g_alone[3] = g_last.rain, g_last.rain = m.rain = WEATHER_DRY, g_dry = 1; }
        else if (m.way) alone(m.way), rivals = 0, g_laps = 1, snprintf(g_last.car, sizeof g_last.car, "%s", code), g_last.paint = paint, remember(1);
        else if (m.trial) g_trial = 1, snprintf(g_last.car, sizeof g_last.car, "%s", code), g_last.paint = paint, remember(1), who_file(1) /* it was paid */;
        else snprintf(g_last.scenery, sizeof g_last.scenery, "%s", scen), snprintf(g_last.car, sizeof g_last.car, "%s", code), g_last.track = track, g_last.weather = weather, g_last.rivals = rivals, g_last.paint = paint, g_last.laps = g_laps, g_last.traffic = m.traffic, g_last.knock = m.knock, g_last.others = m.others, remember(1);
    }
    if (way_ && menu_load(g_folder, g_nice2, &m)) {      /* for tests: with --scenery */
        const wr2_front *f = menu_front();
        for (i = 0; i < f->ntracks && !(f->track[i].way && f->track[i].number == way_ && !SDL_strcasecmp(front_scenery[f->track[i].scenery], scen)); i++) ;
        if (i == f->ntracks) return stop(quiet, "no such way of gates");
        track = way_, rivals = 0, g_laps = 1, alone(f->track[i].way);
    }
    if (filmed) {                                        /* it says what is loaded */
        const film_start *f = film_from();
        if (!film_load(filmed, why, sizeof why)) return stop(quiet, why);
        if (f->on == 3) camp_take(film_race());
        g_film.file = 1, scen = f->scenery, snprintf(code, sizeof code, "%s", f->car), paint = f->paint, track = f->track, weather = f->weather & 15, g_last.rain = (f->weather >> 4 & 7) | (f->weather >> 24 & 1) << 3 ? ((f->weather >> 4 & 7) | (f->weather >> 24 & 1) << 3) - 1 : g_last.rain, g_laps = f->laps, rivals = f->rivals, g_last.knock = f->knock & 7, g_last.others = f->things >> 1 & 3, g_last.arms = f->things >> 4 & 1, g_last.alike = f->things >> 5 & 1, g_last.nitro = f->nitro, g_last.traffic = f->traffic, g_last.damage = f->damage, g_ease = f->ease, g_strength = f->strength, g_on = g_free = f->on == 1 || f->on == 2, memset(&g_task, 0, sizeof g_task), g_task.r = f->race, g_task.soft = f->on == 2, driving = there = 1, node = 0;
        memcpy(g_at, f->at, 12), memcpy(g_ahead, f->ahead, 12);
    }
    if ((!quiet || g_loads.test) && menu_load(g_folder, g_nice2, &m)) {
        menu_wears(), g_loads.on = 1, g_loads.tip = more_tip(), menu_loads(scen, m.extra[EXTRA_TOLD]);
        if (unseen(&w, &h)) menu_loading(w, h, g_loads.tip, 0), draw_plain(), draw_picture(NULL), appears(&w, &h);
        g_loads.w = w, g_loads.h = h, draw_told(loads), loads(0);
    }
    appears(&w, &h);
    loads_stage(.2f);
    g_looks = v.look, sky_begin(240), sky_now((v.look & LOOK_RAIN) != 0, 0), drive_ease(g_ease / 100.f), t0 = SDL_GetTicksNS();
    g_night = weather == 4, weather = g_night ? 2 : weather;          /* the game has no night: its day, without the sun */
    if (!world_load(g_folder, g_nice2, scen, weather, track, &s, why, sizeof why)) return stop(quiet, why);
    night_by_day = g_night || s.game != 2 ? 0 : night_nice1(&s) ? 1 : 2, v.day = DAY_ALL & ~g_last.extra[EXTRA_NO_DAY], v.filter = (g_last.extra[EXTRA_FILTER] + 1) % 3, v.scenic = !g_last.extra[EXTRA_NO_SCENIC];
    if (night_by_day && !night_load(&s, weather, &g_fixed)) return stop(quiet, "out of memory");
    if (g_night) { night_heaven sky_; if (!night_load(&s, weather, &g_fixed)) return stop(quiet, "out of memory"); night_sky(23, 42, .5f, &sky_), memcpy(v.stars, sky_.stars, sizeof v.stars), v.night = 1, v.heaven = g_last.extra[EXTRA_GREY]; }
    drive_nice2_breaks(g_frail = g_film.file ? film_from()->things >> 3 & 1 : g_last.frail);
    g_things = g_film.file ? film_from()->things & 1 : g_last.things && code[0] && g_laps && !(g_on && g_task.r.open);         /* they block roads: not while just driving about */
    if (!s.game) movers_add(&s, weather, g_things ? track : 0, movers);
    noise_engines(g_last.engines), noise_around(100 - g_last.extra[EXTRA_QUIET]);
    if (!quiet || wav) noise_ready(g_folder, &s), noise_track(g_nice2, s.game == 2 ? s.name + (SDL_strncasecmp(s.name, "n2_", 3) ? 0 : 3) : NULL, track);
    if (!s.game) wr2_load_grass(&s, weather, 4, &grass), wr2_load_shade(&s, weather, &g_shade), g_nosun = weather == 3;
    else { int nodes = 0; wr2_node *way = world_track(&s, weather, track, &nodes); if (n2grass_make(&s, way, way ? nodes : 0, &grass) && quiet) printf("grass: %d tufts\n", grass.n); free(way); }
    while (code[0] && !load_car(code, paint, why, sizeof why)) { if (quiet) return stop(1, why); fprintf(stderr, "%s\n", why), next_car(code, sizeof code, code[0] == '@'), paint = 0; }
    camera_car(&g_car), g_paint = paint;
    lamps_make(&g_lamps[0], g_car.spot, code[0] ? g_car.nspots : 0);
    if (code[0] && code[0] != '@' && g_frail) dents_split(&g_car, 2.5f);        /* few corners: nothing would bend */
    if (code[0] && !take_car(&g_car, g_model)) return stop(quiet, "the car does not fit into the graphics card");
    loads_stage(rivals || g_lan.on ? .6f : .25f);
    if (g_lan.on && !lan_line_up(code, win)) { if (quiet) return stop(1, "the others are not here"); g_rivals = 0, g_lan.alone = 1, memset(g_places, 0, sizeof g_places); }
    if (rivals && code[0]) g_npeople = wr2_load_drivers(g_folder, g_people, (int)SDL_arraysize(g_people)), g_people_from = g_cup ? 0 : track * 3;
    if (rivals && code[0]) g_rivals = g_camp.of ? camp_rivals() : g_on ? (g_alike = 0, career_rivals()) : (g_alike = g_last.alike, g_rough = rough(scen, track, &m), find_rivals(code, rivals, g_last.others));
    if (rivals && code[0] && !g_rivals && !g_on) { static const char lone[] = "No opponents: their cars could not be read from the folder Autos of World Racing 2."; fprintf(stderr, "%s\n", lone); if (!quiet) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "openWR2CE", lone, win); }
    if (g_camp.of) ; else if (g_film.file) places_from(film_from()->things); else if (g_cup && g_rivals) series_grid(&g_series, g_rivals + 1, g_places);
    if (code[0]) take_arms(s.name);
    if (code[0] && !s.game) take_traffic(s.name, g_on ? g_task.r.traffic : g_last.knock == RACE_RUSH && armed() ? SDL_max(g_last.traffic, 70) : g_last.traffic);
    if (g_on && (g_task.r.open || g_task.r.mode >= 4)) gate_models();
    if (code[0]) sign_models(), post_model();
    effect_pictures(), coats(&s, weather), loads_stage(.97f);
    if (!draw_scenery(g_folder, &s, &grass, &missing)) return stop(quiet, "the scenery does not fit into the graphics card");
    free(grass.tuft), free(grass.cell), loads_stage(1);
    if (!s.nskies) return stop(quiet, "the scenery has no sky");
    sky = SDL_clamp(sky, 1, s.nskies) - 1;
    g_sandy = old_track(s.name) && (strstr(s.name, "Egypt") || strstr(s.name, "Cactus"));
    if (g_loads.test) printf("loading: %d pictures, longest pause %d ms\n", g_loads.times, (int)g_loads.longest);
    printf("%s V%d: %d triangles, %d objects, %d files missing, loaded in %.0f ms on %s\n", s.name, weather, s.npolys, s.nobjs, missing, (SDL_GetTicksNS() - t0) / 1e6, draw_card());
    memcpy(back, g_at, 12), memcpy(back + 3, g_ahead, 12);
    for (i = 0; i < 32 && !(code[0] ? park(&s, weather, track, node, placed ? NULL : &v, &yaw, &pitch) : placed || stand(&s, weather, track, node, &v, &yaw, &pitch)); i++) track = track % 32 + 1;
    if (there) { memcpy(g_at, back, 12), memcpy(g_ahead, back + 3, 12); if (code[0] && !driving && sit(&s, code, weather, track, why, sizeof why)) show_car(&g_pose[1]); }
    if (driving && !code[0]) driving = 0;
    if (driving && !there && !g_ahead[0] && !g_ahead[2]) driving = 0;    /* no track to stand on */
    if (driving && !sit(&s, code, weather, track, why, sizeof why)) { if (quiet) return stop(1, why); fprintf(stderr, "%s\n", why), driving = 0; }
    if (g_lan.on) lan_poll(), lan_loaded();
    if (filmed && (!driving || !film_play(why, sizeof why))) return stop(quiet, why[0] ? why : "the replay cannot be played");
    if (filmed && shot) { t0 = SDL_GetTicksNS(), film_to(film_at >= 0 ? (int)(film_at * DRIVE_RATE) : film_length()), printf("replay: %d of %d steps in %.0f ms, %s\n", g_film.at, film_length(), (SDL_GetTicksNS() - t0) / 1e6, g_film.broken ? "NOT as recorded" : "as recorded"), film_look(-1, &v, &yaw, &pitch), placed = 1; }
    if (driving && shot && soil > 0) for (i = 0; i <= g_rivals; i++) effects_soil(i, soil * .01f);
    if (driving && shot && sick > 0) drive_who(0), drive_hurt(sick);
    if (driving && (pilot || blind) && shot) {
        int n, k; wr2_node *way = g_on && g_task.r.open ? gates_line(g_gate, g_ngates, &n) : world_track(&s, weather, track, &n); drive_pilot d; drive_input in = {0}; if (way && !(g_on && g_task.r.open)) drive_line(way, n);
        if (!way) return stop(quiet, "no such track");
        for (drive_pilot_start(&d, way, n, &g_pose[1]), k = 0; k < pilot_part * DRIVE_RATE && !(moment_ >= 0 && g_again.due); k++) lan_until(k), (g_self > 0 ? (void)0 : drive_pilot_think(&d, &g_pose[1], &in)), live(&in), chase(&g_pose[1], 1.f / DRIVE_RATE, &v, &yaw, &pitch), air(1.f / DRIVE_RATE, &v, (float)w / h, 1), v.time += 1.f / DRIVE_RATE, tape(wav, &v, yaw, pitch), k > pilot * DRIVE_RATE - 1 - g_lead && k < pilot * DRIVE_RATE - 1 && !blind ? before(&v, yaw, pitch, sky) : (void)0;
        if (ram > 0) for (i = 0; i < g_street; i++) {       /* 15 m before a car of the traffic, towards it */
            const drive_pose *p = &g_street_pose[i][1]; traffic_state q; float at[3], to[3], push_[3];
            if (traffic_check(i, &q), !q.there || p->axis[1][1] < .9f) continue;
            for (k = 0; k < 3; k++) at[k] = p->pos[k] + p->axis[2][k] * 150 + p->axis[0][k] * 4 + (k == 1), to[k] = -p->axis[2][k], push_[k] = to[k] * ram;
            drive_who(0), drive_place(at, to), drive_shove(push_), printf("rams traffic %d: %s\n", i, g_kind[g_kind_of[i]].code); break;
        }
        if (blind_shove) { float a[3]; for (k = 0; k < 3; k++) a[k] = g_pose[1].axis[2][k] * blind_shove; drive_who(0), drive_shove(a); }
        for (in.steer = blind_steer, k = 0; k < blind * DRIVE_RATE && !(moment_ >= 0 && g_again.due); k++) in.pedal = blind_still ? 0.f : k >= (blind - blind_brake) * DRIVE_RATE ? -1.f : 1.f, in.handbrake = blind_hand && k < DRIVE_RATE / 2, in.nitro = blind_boost && k > 2 * DRIVE_RATE, in.by_hand = g_last.gears, in.shift = blind_up && k % (3 * DRIVE_RATE) == 0 ? k ? 1 : 0 : 0, live(&in), chase(&g_pose[1], 1.f / DRIVE_RATE, &v, &yaw, &pitch), air(1.f / DRIVE_RATE, &v, (float)w / h, 1), v.time += 1.f / DRIVE_RATE, tape(wav, &v, yaw, pitch), k > blind * DRIVE_RATE - 1 - g_lead && k < blind * DRIVE_RATE - 1 ? before(&v, yaw, pitch, sky) : (void)0;
        if (moment_ >= 0 && g_again.due && again_begin()) for (film_look(-1, &v, &yaw, &pitch), k = 0; k < moment_ * DRIVE_RATE; k++) g_again.at++, again_show(), g_rest = 1, film_look(1.f / DRIVE_RATE, &v, &yaw, &pitch);
        if (blind && g_pipes) {                          /* close behind the car's end, or beside it when its pipes are further in front */
            const drive_pose *p = &g_pose[1]; const car_mesh *m = &g_car.mesh[0]; float back = 0, wide = 5, to[3], from[3], fore = -1e9f; int n = 0;
            for (i = 0; i < m->nverts; i++) back = SDL_min(back, m->vert[i].pos[2]), wide = SDL_max(wide, m->vert[i].pos[0]);
            for (i = 0; i < g_car.nspots; i++) if (g_car.spot[i].kind == 1) n++, fore = SDL_max(fore, g_car.spot[i].at[2]), printf("pipe %.1f %.1f %.1f of end %.1f\n", g_car.spot[i].at[0], g_car.spot[i].at[1], g_car.spot[i].at[2], back);
            printf("pipes %d\n", n), k = n && fore > back + 8, to[0] = 0, to[1] = 5, to[2] = k ? (fore + back) / 2 : back, from[0] = k ? wide * 3.4f + 12 : wide * 1.5f, from[1] = 11, from[2] = back - wide * (k ? 2.2f : 3.6f) - 6;
            for (k = 0; k < 3; k++) v.eye[k] = p->pos[k] + p->axis[0][k] * from[0] + p->axis[1][k] * from[1] + p->axis[2][k] * from[2];
            { float o[3]; for (k = 0; k < 3; k++) o[k] = p->pos[k] + p->axis[1][k] * to[1] + p->axis[2][k] * to[2] - v.eye[k]; yaw = atan2f(o[0], o[2]), pitch = atan2f(o[1], hypotf(o[0], o[2])); }
            { folders l = wr2_codes(); printf("codes"); for (i = 0; i < l.n; i++) printf(" %s", l.name[i]); SDL_free(l.name); for (i = 0, n = guests(g_nice2); i < n; i++) printf(" %s", guest(i)); printf("\n"); }
        } else if (blind && orbit) { const drive_pose *p = &g_pose[1]; const float q = g_orbit[0] / 57.29578f; float o[3]; for (k = 0; k < 3; k++) v.eye[k] = p->pos[k] + (p->axis[2][k] * cosf(q) + p->axis[0][k] * sinf(q)) * g_orbit[1] + (k == 1) * g_orbit[2], o[k] = p->pos[k] + (k == 1) * 6 - v.eye[k]; yaw = atan2f(o[0], o[2]), pitch = atan2f(o[1], hypotf(o[0], o[2])); }
        { const wr2_damage *q = drive_damage(0); if (q && q->on) printf("damage %.0f %%: engine %.0f gearbox %.0f springs %.0f body %.0f brakes %.0f tyre %.0f, blows %d%s\n", q->total, q->motor, q->gearbox, q->springs, q->body, q->brakes, q->worst_tyre, q->blows, q->dead ? ", wreck" : ""); for (k = 0; q && k < g_car.njoints; k++) if (g_flaps[0].f[k].hurt > 0) printf("part %d: %.2f %s, turned %.2f %.2f %.2f\n", k, g_flaps[0].f[k].hurt, g_flaps[0].f[k].state < 0 ? "gone" : g_flaps[0].f[k].state ? "swings" : "shut", g_flaps[0].f[k].turn[0], g_flaps[0].f[k].turn[1], g_flaps[0].f[k].turn[2]); for (k = q ? SDL_max(0, q->blows - WR2_BLOWS) : 0; q && k < q->blows; k++) { const wr2_blow *b = &q->blow[k % WR2_BLOWS]; printf("blow %.0f at %.1f %.1f %.1f, to %.2f %.2f %.2f\n", b->hard, b->at[0], b->at[1] + q->high, b->at[2], b->dir[0], b->dir[1], b->dir[2]); } for (n = 0, k = 0; k < g_dents[0].nglass; k++) n += g_dents[0].broken >> k & 1; printf("windows: %d of %d broken\n", n, g_dents[0].nglass); }
        if (again) {
            const int n_ = film_length();
            film_save(again), t0 = SDL_GetTicksNS();
            if (!film_play(why, sizeof why)) return stop(quiet, why);
            film_to(film_at >= 0 ? (int)(film_at * DRIVE_RATE) : n_), printf("again: %d of %d steps in %.0f ms, %s\n", g_film.at, n_, (SDL_GetTicksNS() - t0) / 1e6, g_film.broken ? "NOT as recorded" : "as recorded");
            if (film_at >= 0) film_look(-1, &v, &yaw, &pitch); else g_film.on = 0;
        }
        { static const char *const on[TYRES] = {"", ", road tyres", ", rain tyres", ", snow tyres"}; float o[WEATHER_PARTS]; weather_at(&g_sky, sky_clock(), o), printf("weather: kind %d, falls %.2f, wet %.2f, cloud %.2f, snow %.2f, %s%s\n", g_sky.kind, o[0], o[1], o[2], o[3], g_slick ? "slippery" : "as dry", on[drive_tyres(0)]); }
        tape(NULL, NULL, 0, 0), free(way), printf("driven %d s: at %.0f %.0f %.0f, %.0f km/h, gear %d, put back %d times\n", pilot, g_pose[1].pos[0], g_pose[1].pos[1], g_pose[1].pos[2], g_pose[1].speed * 3.6f, g_pose[1].gear, g_pose[1].resets - 1); { drive_spot at_; printf("way, m:"); for (i = 0; i <= g_rivals; i++) if (drive_where(i, &at_)) printf(" %.0f", at_.laps * at_.lap + at_.along); printf("\n"); } if (g_camp.of && g_camp.once) { printf("nitro left, %%:"); for (i = 0; i < g_race.cars; i++) printf(" %.0f of %d", 100 * (i ? g_poses[i - 1][1].nitro : g_pose[1].nitro), (int)g_camp.car[i].tank); printf("\n"); }
        if (g_third.done) printf("third %d: %.2f s, %+.2f s against the best lap%s\n", g_third.done, g_third.time, g_third.behind, g_third.rated ? "" : " (there is none)");
        if (g_who_at[0] && !g_attract && g_race.on && settled()) drove(code, s.name, track);
        if (g_on) printf("career: %s, gate %d of %d, clock %.1f, %.0f m, %d times fast, %d drifts %d points, over %d\n", s.name, g_race.at, g_ngates, g_race.left, g_did.way, g_did.fast, g_drift.count, g_drift.total, settled());
    }
    if (driving) { g_rest = 1; if (g_loose) loose_show(g_loose, 1); if (g_fell) fell_show(g_fell, 1); movers_show(1); show_car(&g_pose[1]); if (!placed) { if (!pilot && !blind) chase(&g_pose[1], -1, &v, &yaw, &pitch); } }
    if (shot && watch >= 0 && watch < g_street) {
        const drive_pose *p = &g_street_pose[watch][1]; traffic_state q; float o[3]; int k;
        for (k = 0; k < 3; k++) v.eye[k] = p->pos[k] + p->axis[2][k] * (watch & 1 ? -65 : 65) + p->axis[0][k] * 45 + (k == 1) * 28, o[k] = p->pos[k] + (k == 1) * 7 - v.eye[k];
        yaw = atan2f(o[0], o[2]), pitch = atan2f(o[1], hypotf(o[0], o[2])), traffic_check(watch, &q), printf("traffic %d: at %.0f %.0f %.0f, up %.2f, damage %.0f %% in %d blows; %s, %.0f m away, %.0f km/h%s\n", watch, p->pos[0], p->pos[1], p->pos[2], p->axis[1][1], traffic_damage(watch)->total, traffic_damage(watch)->blows, g_kind[g_kind_of[watch]].code, q.far / 10, q.speed * 3.6f, q.there ? "" : ", not there");
        { const wr2_damage *h = traffic_damage(watch); const dents *d = &g_street_dents[watch]; float far_ = 0; for (k = 0; k < SDL_min(h->blows, WR2_BLOWS); k++) printf("  blow %.0f at %.1f %.1f %.1f, to %.2f %.2f %.2f\n", h->blow[k].hard, h->blow[k].at[0], h->blow[k].at[1] + h->high, h->blow[k].at[2], h->blow[k].dir[0], h->blow[k].dir[1], h->blow[k].dir[2]); for (k = 0; k < d->n; k++) far_ = SDL_max(far_, fabsf(d->now[k].pos[2] - d->was[k].pos[2])); printf("  dents up to %.1f dm in %d corners\n", far_, d->n); }
    }
    if (shot) {
        view_from(&v, yaw, pitch);
        if (!pilot && !blind && v.look != LOOK_ORIGINAL) { for (i = 0; i < 8 * DRIVE_RATE; i++) air(1.f / DRIVE_RATE, &v, (float)w / h, driving); v.time += 8; }
        if (alarm) for (i = 0; i < g_street; i++) g_street_siren[i] = alarm, g_street_signs[i] = 3;
        if (driving || v.night > 0 || night_by_day) show_effects(&v, driving);
        if (photo_ && driving) { photo_open(&v, yaw, pitch), g_photo.wide = lens_[0], g_photo.focus = lens_[2]; if (lens_[1] > 0) g_photo.tan_y = lens_[1]; show_car(&g_pose[1]), show_effects(&v, 1), photo_view(&v, &v); }
        if (v.look & LOOK_STEADY && ((!pilot && !blind) || orbit || photo_ || watch >= 0)) for (i = 0; i < (photo_ ? 64 : 24); i++) { if (photo_ && driving) show_effects(&v, 1); draw_frame(&v, sky, &c), draw_picture(NULL); }      /* nothing moves, but the frames add up */
        if (bench) {
            double *ms = calloc(bench + 2, sizeof *ms); int n = 0;
            for (i = 0; ms && i < bench + 2; i++) { view_from(&v, yaw + (i & 1) * .015f, pitch), draw_frame(&v, sky, &c);          /* it swings, or nothing would be drawn out */ if (c.gpu_ms > 0) ms[n++] = c.gpu_ms; if (!draw_picture(NULL)) return stop(1, "the graphics card is lost"); }
            if (n) qsort(ms, n, sizeof *ms, by_size), printf("graphics card: median %.2f ms, slowest 5 %% from %.2f ms, %d frames of %dx%d\n", ms[n / 2], ms[n * 95 / 100], n, w, h);
            free(ms), view_from(&v, yaw, pitch);
        }
        for (i = -16; walk && i < walk; i++) {           /* what flickers shows in pictures that follow each other */
            char t[700]; int k; const float f[3] = {sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)};
            for (k = 0; k < 3; k++) v.eye[k] += f[k] * walk_far;
            v.passed = 1.f / 60, v.time += v.passed, view_from(&v, yaw, pitch), draw_frame(&v, sky, &c), snprintf(t, sizeof t, "%s.%03d", shot, i);
            if (!draw_picture(i < 0 ? NULL : t)) return stop(1, "picture not written");
        }
        { menu_show q; if (g_photo.on) photo_show(&q, v.focus); else if (g_film.on) film_show(&q); else if (g_again.on) again_said(&q); else if (driving) fill(&q, 1);
        if (driving && g_race.on && !g_photo.on) { static char t[600]; int n = 0; for (i = 0; i < q.nlines; i++) n += snprintf(t + n, sizeof t - n, "%d. %.40s %.2f best %.2f\n", i + 1, q.line[i].name, q.line[i].time, q.line[i].best); printf("race: %.2f s, count %d, lap %d, place %d\n%s", g_race.time, q.count, q.lap, q.place, t); { drive_spot w; for (i = 0; i <= g_rivals; i++) if (drive_where(i, &w)) printf("%s%.0f m, %.0f %%", i ? "; " : "way of the cars: ", w.laps * w.lap + w.along, w.strength * 100); printf("\n"); } }
        if (g_camp.of && leaf && settled()) camp_ends(), camp_result(), campaign_show(campaign_page(g_camp.of)), menu_open(MENU_SHEET), menu_draw(w, h, 1);
        else if (page >= MENU_PAUSE) { menu_result(&q); if (page == MENU_VERDICT && g_on) settle(); else menu_open(page); menu_draw(w, h, 1); } else if (driving && (g_race.on || blind || pilot || g_film.on || g_photo.on) && menu_load(g_folder, g_nice2, &m)) menu_drive(w, h, &q); }
        if (driving && !g_film.on && !g_photo.on && !g_again.on && page < 0) look_back(&v, w, h);
        draw_frame(&v, sky, &c), printf("at %.0f %.0f %.0f %.3f %.3f: %d triangles, %d objects, %d calls\n", v.eye[0], v.eye[1], v.eye[2], yaw, pitch, c.triangles, c.objects, c.calls);
        if (!draw_picture(shot)) return stop(1, "picture not written");
        if (v.look & LOOK_EYES) { float q[2]; draw_eyes(q), printf("eyes: brightness %.2f, picture x %.2f\n", q[0], q[1]); }
        return 0;
    }
    menu_load(g_folder, g_nice2, &m);
    t0 = SDL_GetTicksNS();
    while (!quit) {
        SDL_Event e; float dt, go, sharp = 0; static draw_view free_; draw_view *seen = &v; int k, wheel = 0, rest = 0, shoot = 0, photo_ends = 0, film_ends = 0, was_open = menu_page() >= 0; const bool *key; Uint64 t1; char gear[12], mode[40];
        if (g_attract && g_race.on && settled()) next = 9, leave = 1;
        while (SDL_PollEvent(&e)) {
            points(&e);
            if (g_attract && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN)) { next = 9, leave = 1; continue; }
            if (hands(&e)) continue;
            if (menu_page() >= 0) controls_as_key(&e);
            if (screen_key(win, &e)) { m.full = g_last.full; continue; }
            if (menu_page() >= 0 && e.type != SDL_EVENT_QUIT && e.type != SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                was_open = 1;
                k = menu_event(&e);
                if (g_lan.on && (k == MENU_AGAIN || k == MENU_PHOTO || k == MENU_WATCH || k == MENU_KEEP)) continue;
                switch (k) {
                case MENU_ON: menu_open(MENU_CLOSED); break;
                case MENU_CHANGED: settings(win, &m), v.day = DAY_ALL & ~g_last.extra[EXTRA_NO_DAY], v.filter = (g_last.extra[EXTRA_FILTER] + 1) % 3, v.scenic = !g_last.extra[EXTRA_NO_SCENIC], drive_ease(g_ease / 100.f), harder(m.strength), v.look = look_of(m.modern), told = 0; if (g_last.damage != m.damage) { g_last.damage = m.damage, remember(1); if (driving) mend(1); } break;
                case MENU_RETIRE: next = 9, leave = 1; break;
                case MENU_PHOTO: if (driving) menu_open(MENU_CLOSED), photo_open(&v, yaw, pitch); break;
                case MENU_WATCH: menu_loads(NULL, 0), menu_loading(w, h, 0, 0), draw_plain(), shown(); if (film_play(why, sizeof why)) film_look(-1, &v, &yaw, &pitch), menu_open(MENU_CLOSED); else fprintf(stderr, "%s\n", why); t0 = SDL_GetTicksNS(); break;
                case MENU_KEEP: if ((m.kept = g_kept = film_keep())) film_list(&m); break;
                case MENU_SETTLE: if (g_lan.on) next = 9, leave = 1; else if (g_camp.of) camp_result(), next = 9, leave = 1; else if (g_cup) series_result(), next = 9, leave = 1; else settle(); break;
                case MENU_AGAIN:
                    if (code[0] && park(&s, weather, track, node = 0, &v, &yaw, &pitch)) { there = 0, tidy(&s); if ((driving = sit(&s, code, weather, track, why, sizeof why))) chase(&g_pose[1], -1, &v, &yaw, &pitch); }
                    menu_open(MENU_CLOSED);
                }
                continue;
            }
            if (g_again.on && ((e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN)) { g_again.at = moment_kept(); continue; }
            if (g_photo.on) {
                if (e.type == SDL_EVENT_MOUSE_MOTION) { if (look) photo_turn(e.motion.xrel * .0025f, e.motion.yrel * .0025f); continue; }
                k = photo_event(&e);
                if (k == PHOTO_TAKE) shoot = 1; else if (k == PHOTO_END) photo_ends = 1;
                if (k) continue;
            } else if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F8 && !e.key.repeat && driving && !g_lan.on) { photo_open(&v, yaw, pitch); continue; }
            if (g_film.on && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)) {
                const int r = film_key(&e);
                if (r == 2) film_ends = 1; else if (r) film_look(-1, &v, &yaw, &pitch), t0 = SDL_GetTicksNS();
                if (r || e.type != SDL_EVENT_KEY_DOWN || (e.key.key != SDLK_G && e.key.key != SDLK_P && e.key.key != SDLK_H && e.key.key != SDLK_N && e.key.key != SDLK_B)) continue;
            }
            switch (e.type) {
        case SDL_EVENT_QUIT: quit = 1; break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: if (e.window.data1 > 0) w = e.window.data1, h = e.window.data2, draw_resize(w, h); break;
        case SDL_EVENT_MOUSE_WHEEL: wheel += e.wheel.y > 0 ? 1 : e.wheel.y < 0 ? -1 : 0; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: look = 1, SDL_SetWindowRelativeMouseMode(win, true); break;
        case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_WINDOW_FOCUS_LOST: if (look) look = 0, g_turned[0] = g_turned[1] = 0, SDL_SetWindowRelativeMouseMode(win, false); break;
        case SDL_EVENT_MOUSE_MOTION: if (look) { if (driving) g_turned[0] += e.motion.xrel * .004f, g_turned[1] = SDL_clamp(g_turned[1] + e.motion.yrel * .004f, -.1f, 1.3f); else yaw += e.motion.xrel * .0025f, pitch = SDL_clamp(pitch - e.motion.yrel * .0025f, -1.55f, 1.55f); } break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat || (driving && e.key.key != SDLK_ESCAPE && controls_used(&e)) || (g_lan.on && (e.key.key == SDLK_M || e.key.key == SDLK_N)) || ((g_on || g_cup || g_camp.of || g_lan.on) && e.key.key != SDLK_ESCAPE && e.key.key != SDLK_H && e.key.key != SDLK_G && e.key.key != SDLK_P && e.key.key != SDLK_M && e.key.key != SDLK_N && e.key.key != SDLK_B)) break;        /* the career says what is driven */
            if (e.key.key == SDLK_ESCAPE) {
                rest = 1;
            }
            else if (e.key.scancode >= SDL_SCANCODE_1 && e.key.scancode <= SDL_SCANCODE_6) next = e.key.scancode - SDL_SCANCODE_1;
            else if (e.key.key == SDLK_V) weather = g_night ? 1 : weather + 1, g_night = weather == 4, next = 9;
            else if (e.key.key == SDLK_H) sky = (sky + 1) % s.nskies;
            else if (e.key.key == SDLK_G) v.look = look_of(!v.look), g_last.modern = v.look != LOOK_ORIGINAL, remember(1);
            else if (e.key.key == SDLK_N) g_last.rain = (g_last.rain + 1) % WEATHER_RAINS, remember(1);
            else if (e.key.key == SDLK_B) g_last.glass = !g_last.glass, remember(1);
            else if (e.key.key == SDLK_P) picture = 1;
            else if (e.key.key == SDLK_M && code[0] == '@') g_ease = g_ease < 25 ? 50 : g_ease < 75 ? 100 : 0, drive_ease(g_ease / 100.f), remember(1), told = 0;
            else if (e.key.key == SDLK_O && code[0]) rivals = rivals < 3 ? 3 : rivals < 7 ? 7 : 0, driving = 1, next = 9;
            else if (e.key.key == SDLK_K && g_rivals) harder(!g_strength ? 60 : g_strength < 80 ? 80 : g_strength < 100 ? 100 : 0), remember(1), told = 0;
            else if ((e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) && code[0]) {
                if (driving) driving = 0, memcpy(g_at, g_pose[1].pos, 12), memcpy(g_ahead, g_pose[1].axis[2], 12), there = 1, show_car(&g_pose[1]);
                else if (g_ahead[0] || g_ahead[2]) { if ((driving = sit(&s, code, weather, track, why, sizeof why))) chase(&g_pose[1], -1, &v, &yaw, &pitch); else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "openWR2CE", why, win); }
            }
            else if (e.key.key == SDLK_T && !s.game) for (i = 0; i < 32; i++) { track = track % 32 + 1; node = 0; if (code[0] ? park(&s, weather, track, 0, &v, &yaw, &pitch) : stand(&s, weather, track, 0, &v, &yaw, &pitch)) { there = 0; if (driving && !(driving = sit(&s, code, weather, track, why, sizeof why))) fprintf(stderr, "%s\n", why); if (driving) chase(&g_pose[1], -1, &v, &yaw, &pitch); break; } }
            else if (e.key.key == SDLK_C || e.key.key == SDLK_X || (e.key.key == SDLK_L && code[0]) || e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) {
                int own = e.key.key == SDLK_X || (code[0] == '@' && e.key.key == SDLK_L);
                if (!own && !nice2_is_game(g_nice2) && !(ask(win, 2) && (remember(1), 1))) break;
                if (e.key.key == SDLK_L) paint = (paint + 1) % SDL_max(g_car.npaints, 1); else { fresh = !code[0], paint = 0, next_car(code, sizeof code, own); }
                if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) driving = 1;       /* no car yet: fetch one and sit in it */
                next = 9;
            }
            break;
            }
        }
        controls_poll(SDL_GetKeyboardState(NULL), driving ? g_pose[1].pace : 0, menu_page() >= 0 ? 0 : SDL_min((SDL_GetTicksNS() - t0) / 1e9f, .1f));
        if (film_ends) { if (g_film.file) next = 9, leave = 1; else film_over(), film_look(-1, &v, &yaw, &pitch), chase(&g_pose[1], -1, &v, &yaw, &pitch), t0 = SDL_GetTicksNS(), rest = !(g_race.on && settled()); }
        if (photo_ends) g_photo.on = 0, draw_inner(g_last.inner / 100.f), look = 0, SDL_SetWindowRelativeMouseMode(win, false), rest = !g_film.on;
        if (was_open || menu_page() >= 0 || g_film.on || g_photo.on || g_again.on) controls_forget(); else if (controls_hit(DO_PAUSE)) rest = 1;
        if (rest && menu_page() < 0) { if (pause_(&m, &v)) look = 0, SDL_SetWindowRelativeMouseMode(win, false); else quit = 1; }
        arrow(menu_page() >= 0 ? g_points : !(driving || g_film.on || g_photo.on || g_again.on));
        if (next == 9 && g_free) leave = 1;
        if (next >= 0) {                                 /* another scenery: the program starts anew */
            char at[5][32], pl[4][32], size[32], wt[8], lk[8], tr[12], nd[12], pt[12], rv[12], lp[12], tf[12]; const char *cmd[72]; float f[5]; int n = 0;
            cmd[n++] = beside(PROGRAM);
            snprintf(size, sizeof size, "%dx%d", g_last.full ? g_small[0] : w, g_last.full ? g_small[1] : h), snprintf(wt, sizeof wt, "%d", next == 9 ? g_night ? 4 : weather : 1), snprintf(lk, sizeof lk, "%d", v.look);
            cmd[n++] = g_folder, cmd[n++] = "--size", cmd[n++] = size, cmd[n++] = "--look", cmd[n++] = lk;
            if (g_lan.on) { static char way[96]; lan_way_back(way, sizeof way), lan_leave(1), cmd[n++] = "--lan", cmd[n++] = way; goto start; }
            if (g_attract || g_film.file) { cmd[n++] = "--menu", cmd[n++] = "main"; goto start; }
            if (g_trial) { cmd[n++] = "--menu", cmd[n++] = "car"; goto start; }
            if (g_cup) { cmd[n++] = "--menu", cmd[n++] = "table"; goto start; }
            if (g_camp.of) { cmd[n++] = "--menu", cmd[n++] = campaign_page(g_camp.of); goto start; }
            if (g_on && !g_free) { cmd[n++] = "--menu", cmd[n++] = g_career.now ? "mission" : "career"; goto start; }
            cmd[n++] = "--scenery", cmd[n++] = next == 9 ? s.name : g_names[next], cmd[n++] = "--weather", cmd[n++] = wt;
            memcpy(f, v.eye, 12), f[3] = yaw, f[4] = pitch;
            if (code[0]) snprintf(pt, sizeof pt, "%d", paint), cmd[n++] = "--car", cmd[n++] = code, cmd[n++] = "--paint", cmd[n++] = pt;
            if (next == 9) snprintf(tr, sizeof tr, "%d", track), snprintf(nd, sizeof nd, "%d", node), cmd[n++] = "--track", cmd[n++] = tr, cmd[n++] = "--node", cmd[n++] = nd;
            if (next == 9 && !fresh && !driving && !leave) for (cmd[n++] = "--at", k = 0; k < 5; k++) snprintf(at[k], sizeof at[k], "%.4f", f[k]), cmd[n++] = at[k];
            if (next == 9 && code[0] && (driving || there) && !fresh && !leave) {
                float q[4]; memcpy(q, driving ? g_pose[1].pos : g_at, 12), q[3] = driving ? atan2f(g_pose[1].axis[2][0], g_pose[1].axis[2][2]) : atan2f(g_ahead[0], g_ahead[2]);
                for (cmd[n++] = "--place", k = 0; k < 4; k++) snprintf(pl[k], sizeof pl[k], "%.4f", q[k]), cmd[n++] = pl[k];
            }
            if (rivals && next == 9) snprintf(rv, sizeof rv, "%d", rivals), cmd[n++] = "--rivals", cmd[n++] = rv;
            if (g_laps && next == 9) snprintf(lp, sizeof lp, "%d", g_laps), cmd[n++] = "--laps", cmd[n++] = lp;
            if (next == 9) snprintf(tf, sizeof tf, "%d", g_last.traffic), cmd[n++] = "--traffic", cmd[n++] = tf, cmd[n++] = "--arrows", cmd[n++] = g_last.arrows == 2 ? "2" : g_last.arrows ? "1" : "0", cmd[n++] = "--map", cmd[n++] = g_last.map ? "1" : "0", cmd[n++] = "--ideal", cmd[n++] = (const char *[]){"0", "1", "2", "3"}[SDL_clamp(g_last.ideal, 0, 3)];
            if (leave) cmd[n++] = "--menu", cmd[n++] = "main"; else if (driving) cmd[n++] = "--drive";
start:      cmd[n] = NULL; const int next_ = next; next = -1;
            i = menu_load(g_folder, g_nice2, &m);
            if (i) { int to_menu = 0; for (k = 0; k < n; k++) to_menu |= !strcmp(cmd[k], "--menu") || !strcmp(cmd[k], "--lan"); menu_wears(), menu_loads(to_menu ? NULL : next_ == 9 ? s.name : g_names[next_], g_last.extra[EXTRA_TOLD]); }
            stays(cmd, w, h, i), quit = 1;
        }
        t1 = SDL_GetTicksNS(), dt = (t1 - t0) / 1e9f, dt = SDL_min(dt, .1f), t0 = t1;
        v.passed = dt;
        if (g_photo.on) {
            float go_[3], turn_[2]; const bool *q = SDL_GetKeyboardState(NULL); const int fast = q[SDL_SCANCODE_LSHIFT] || q[SDL_SCANCODE_RSHIFT];
            controls_walk(go_), go_[0] += q[SDL_SCANCODE_W] - q[SDL_SCANCODE_S], go_[1] += q[SDL_SCANCODE_D] - q[SDL_SCANCODE_A], go_[2] += q[SDL_SCANCODE_E] - q[SDL_SCANCODE_Q], controls_look(&turn_[0], &turn_[1]), g_saying -= dt;
            photo_turn(turn_[0] * dt * 1.6f, turn_[1] * dt * 1.2f), photo_move(go_, fast, dt, g_ground);
        }
        if ((menu_page() >= 0 && !g_lan.on) || g_photo.on) dt = 0;      /* all stands still, but for the others in the LAN */
        if (g_film.on) g_film.shown -= dt, dt *= g_film.speed;
        v.time += dt;
        if (wheel) speed *= powf(1.25f, (float)wheel), speed = SDL_clamp(speed, 10, 20000);
        if (g_photo.on) {
            drive_pose p; drive_between(&g_pose[0], &g_pose[1], g_rest, &p), show_car(&p), sharp = photo_view(&v, &free_), seen = &free_;
        } else if (g_film.on && menu_page() < 0) {
            float look_[2]; drive_pose p;
            for (g_rest += dt * DRIVE_RATE; g_rest >= 1; g_rest--) if (!film_step_on()) { if (g_film.file) g_film.speed = 0; else film_over(), rest = 2; g_rest = 1; break; }
            controls_look(&look_[0], &look_[1]), g_aside[0] += (look_[0] * 2.4f - g_aside[0]) * .15f, g_aside[1] += (look_[1] * (look_[1] > 0 ? .9f : .1f) - g_aside[1]) * .15f;
            drive_between(&g_pose[0], &g_pose[1], g_rest, &p), show_car(&p); if (g_loose) loose_show(g_loose, g_rest); if (g_fell) fell_show(g_fell, g_rest); movers_show(g_rest);
            film_look(dt, &v, &yaw, &pitch);
        } else if (g_again.on && menu_page() < 0) {
            drive_pose p;
            for (g_rest += dt * DRIVE_RATE; g_rest >= 1; g_rest--) g_again.at++, again_show();
            if (g_again.at >= moment_kept()) again_ends(), chase(&g_pose[1], -1, &v, &yaw, &pitch), show_car(&g_pose[1]);
            else drive_between(&g_pose[0], &g_pose[1], g_rest, &p), show_car(&p), film_look(dt, &v, &yaw, &pitch);
        } else if (driving && dt > 0) {
            static drive_input in; drive_pose p; float look_[2]; const float soft = 1 - expf(-dt * 10);
            const int due = g_lan.on ? lan_due(&g_rest) : -1;
            driver(&in);
            if (g_lan.on && menu_page() >= 0) memset(&in, 0, sizeof in), in.by_hand = g_last.gears, in.handbrake = g_race.car[0].there;     /* nobody at the wheel */
            if (due >= 0) for (k = 0; k < due; k++) live(&in), feel_step(&g_pose[1]), in.shift = in.reset = in.arm = 0;
            else for (g_rest += dt * DRIVE_RATE; g_rest >= 1; g_rest--) live(&in), feel_step(&g_pose[1]), in.shift = in.reset = in.arm = 0;
            controls_look(&look_[0], &look_[1]), g_aside[0] += (look_[0] * 2.4f - g_aside[0]) * soft, g_aside[1] += (look_[1] * (look_[1] > 0 ? .9f : .1f) - g_aside[1]) * soft, g_behind = controls_value(DO_BEHIND) > .5f;
            if (controls_hit(DO_VIEW)) { do g_last.view = (g_last.view + 1) % VIEW_COUNT; while (!camera_can(g_last.view)); remember(1); }
            drive_between(&g_pose[0], &g_pose[1], g_rest, &p), show_car(&p); if (g_loose) loose_show(g_loose, g_rest); if (g_fell) fell_show(g_fell, g_rest); movers_show(g_rest);
            if (g_again.due && !(g_race.on && settled())) { if (again_begin()) film_look(-1, &v, &yaw, &pitch); continue; }
            if (p.resets != g_seen) g_seen = p.resets, chase(&p, -1, &v, &yaw, &pitch); else chase(&p, dt, &v, &yaw, &pitch);
        }
        if (driving && dt > 0 && !g_film.on && !g_again.on) feel_hands(dt); else controls_rest();
        if (!driving) v.tan_y = .52f;
        view_from(&v, yaw, pitch), key = SDL_GetKeyboardState(NULL), go = driving ? 0 : speed * dt * (key[SDL_SCANCODE_LSHIFT] || key[SDL_SCANCODE_RSHIFT] ? 5 : 1);
        for (k = 0; k < 3; k++) v.eye[k] += go * ((key[SDL_SCANCODE_W] - key[SDL_SCANCODE_S]) * v.fwd[k] + (key[SDL_SCANCODE_D] - key[SDL_SCANCODE_A]) * v.right[k] + (k == 1) * (key[SDL_SCANCODE_E] - key[SDL_SCANCODE_Q]));
        if (!driving && g_adapt.next) adapted();
        air(dt, &v, (float)w / h, driving);
        if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) { SDL_Delay(50); continue; }
        sound_hold((menu_page() >= 0 && !g_lan.on) || g_photo.on || g_again.on || (g_film.on && g_film.speed == 0)), noise_follow(dt, driving ? g_rivals + 1 : 0, v.eye, v.right);
        if (driving) hear_race(dt);
        if (rest == 2 && !(g_race.on && settled())) pause_(&m, &v);
        if (g_lan.on && g_race.on && settled() && (g_lan.shown ? menu_page() == MENU_RESULT : menu_page() < 0)) {       /* the race goes on behind it for the others */
            menu_show q; if (!g_lan.shown) drove(code, s.name, track);
            fill(&q, 1), m.films = 0, menu_result(&q); if (!g_lan.shown) g_lan.shown = 1, menu_open(MENU_RESULT);
        }
        if (!g_lan.on && g_race.on && !g_attract && !g_film.on && !g_photo.on && settled() && menu_page() < 0 && menu_load(g_folder, g_nice2, &m)) { menu_show q; menu_wears(), drove(code, s.name, track); if (g_adapt.next) remember(1); if (g_camp.of) camp_ends(); fill(&q, 1), g_race.on = 0, m.films = film_length() > 0 && film_whole(), m.kept = g_kept, menu_result(&q), menu_open(MENU_RESULT); }
        if (menu_page() >= 0) menu_draw(w, h, 1); else if (g_photo.on) { menu_show q; if (!shoot && !g_photo.bare) photo_show(&q, sharp), menu_drive(w, h, &q); } else if (driving) { menu_show q; if (g_film.on) film_show(&q); else if (g_again.on) again_said(&q); else fill(&q, 0); menu_drive(w, h, &q); }
        if (driving || v.night > 0 || night_by_day) show_effects(seen, driving); else { static const int none[EFFECT_KINDS + 1]; draw_effects(NULL, none, g_fxpic), draw_lamps(NULL, 0, NULL, 0); }
        if (driving && menu_page() < 0 && !g_photo.on && !g_again.on) look_back(&v, w, h); else draw_mirror(NULL, 0, 0);
        draw_frame(seen, sky, &c), frames++, seconds += dt, gpu = c.gpu_ms;
        if (picture || shoot) picture = 0, keep_picture();
        else if (!shown()) return stop(0, "the graphics card is lost");
        if (seconds - told > (driving ? .2f : .5f)) {
            char race[80] = "", hard[24] = "as in the original"; int lap = 0; const int place = driving ? place_of(&lap) : 0;
            if (g_strength) snprintf(hard, sizeof hard, "%d %%", g_strength);
            if (place) snprintf(race, sizeof race, "place %d of %d, lap %d - opponents %s (K) - ", place, g_rivals + 1, lap, hard);
            if (driving) snprintf(gear, sizeof gear, "%d", g_pose[1].gear), snprintf(mode, sizeof mode, code[0] == '@' ? "%s (M) - " : "", g_ease < 25 ? "simulation" : g_ease < 75 ? "middle" : "arcade"), snprintf(title, sizeof title, "%s - %.0f km/h, gear %s - %s%s%s V%d - %.0f fps, card %.1f ms - arrows or WASD, Space handbrake, R back on the road, mouse button look, Enter get out, T track, C car, X WR2 car, O opponents, L paint, 1-6 scenery, V weather, H sky, G graphics, P picture",
                                  g_car.title, fabsf(g_pose[1].speed) * 3.6f, g_pose[1].gear < 0 ? "R" : gear, race, mode, s.name, weather, frames / (seconds - told), gpu);
            else snprintf(title, sizeof title, "openWR2CE - %s - %s V%d, sky %d - %.0f fps, card %.1f ms, %d objects - Enter drive, WASD QE fly, mouse button look, wheel speed (%.0f m/s), Shift fast, 1-6 scenery, V weather, H sky, G graphics, T track, C car, X WR2 car, O opponents, L paint, P picture",
                          g_car.title[0] ? g_car.title : "no car", s.name, weather, sky + 1, frames / (seconds - told), gpu, c.objects, speed / 10);
            SDL_SetWindowTitle(win, title), told = seconds, frames = 0;
        }
    }
    lan_leave(0), music_close();
    return 0;
}
