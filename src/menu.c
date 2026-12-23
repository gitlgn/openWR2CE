/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see menu.h. Places, sizes and colours are those of the original's script (docs/formats.md, "The menu"): a sheet of 848 x 480,
 * as high as the window and in its middle. Words come from the game by their number; the few of our own are in English. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "menu.h"
#include "nice2.h"
#include "sound.h"
#include "wr2car.h"
#include "wr2front.h"

enum { ROWS = 11, QUADS = 6000 };
typedef struct { char code[32], group[32], title[64]; int own /* its place in g_front.car, -1 = N.I.C.E. 2 */; } entry;
static wr2_front g_front; static menu_choice *g_c; static char g_game[300];
static entry *g_car; static int g_ncars;
static int g_page = MENU_CLOSED, g_from /* where the options lead back to */, g_row[MENU_RESULT + 1]; static menu_show g_end;
static struct { char path[48]; int number; } g_pic[200]; static int g_npics;
static int g_font, g_wide[256];
static draw_quad g_q[QUADS]; static int g_nq; static float g_scale, g_left; static int g_w, g_h;
static struct { float x, y, w, h; int act; } g_spot[40]; static int g_nspots;                /* where the mouse finds something */
enum { R_PAINT, R_RIVALS, R_STRENGTH, R_LAPS, R_LIGHT, R_GO, RACE_ROWS };
enum { A_UP = 1, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_PAINT, A_ROW = 100 };
static float g_mouse[2]; static int g_stick;
static char g_nice[300], g_shown[32]; static int g_shown_paint = -1, g_paints, g_there /* a car stands on the stage */; static Uint64 g_since /* the choice last changed */, g_turning;

/* ---- pictures and letters */
static int picture(const char *path)                     /* below FrontEnd/Daten; 0 = not there */
{
    char full[420]; int i; wr2_picture p;
    if (!path[0]) return 0;
    for (i = 0; i < g_npics; i++) if (!strcmp(g_pic[i].path, path)) return g_pic[i].number;
    if (g_npics == (int)SDL_arraysize(g_pic)) return 0;
    const int dial = !strncmp(path, "tacho", 5);
    snprintf(g_pic[g_npics].path, sizeof g_pic->path, "%s", path), snprintf(full, sizeof full, dial ? "%s/stdstuff/tachos/%s.ptx" : "%s/FrontEnd/Daten/%s", g_game, path), i = 0;
    if (dial ? wr2_load_picture(full, &p) : wr2_load_tga(full, &p)) i = draw_menu_picture(&p), wr2_free_picture(&p); else fprintf(stderr, "%s is missing or damaged\n", full);
    return g_pic[g_npics++].number = i;
}
static int letters(void)                                 /* 224 of 32 x 28, one below the other, from the space on; how wide each is shows in the picture */
{
    char full[420]; wr2_picture p; int i, x, y, k;
    snprintf(full, sizeof full, "%s/FrontEnd/Daten/Fonts/Font28.tga", g_game);
    if (!wr2_load_tga(full, &p)) return 0;
    if (p.w == 32 && p.h == 224 * 28) {
        for (i = 0; i < 224; i++) { for (k = 0, y = 0; y < 28; y++) for (x = k; x < 32; x++) if (p.data[0][((i * 28 + y) * 32 + x) * 4 + 3]) k = x + 1; g_wide[i + 32] = k ? k + 1 : 8; }
        for (i = 1; i < p.levels; i++) free(p.data[i]);
        p.levels = 1, g_font = draw_menu_picture(&p);    /* smaller sizes would mix neighbours */
    }
    wr2_free_picture(&p);
    return g_font;
}
static void quad(int number, float x, float y, float w, float h, float u0, float v0, float u1, float v1, const float *top, const float *bottom)
{
    draw_quad *q = &g_q[g_nq];
    if (g_nq == QUADS) return;
    q->x0 = g_left + x * g_scale, q->y0 = y * g_scale, q->x1 = q->x0 + w * g_scale, q->y1 = q->y0 + h * g_scale, q->u0 = u0, q->v0 = v0, q->u1 = u1, q->v1 = v1, q->picture = number, q->turn = 0;
    memcpy(q->top, top, 16), memcpy(q->bottom, bottom, 16), g_nq++;
}
static void box(float x, float y, float w, float h, float r, float g, float b, float a) { const float c[4] = {r / 255, g / 255, b / 255, a / 255}; quad(0, x, y, w, h, 0, 0, 1, 1, c, c); }
static void image(const char *path, float x, float y, float w, float h, float r, float g, float b, float a) { const float c[4] = {r / 255, g / 255, b / 255, a / 255}; const int n = picture(path); if (n) quad(n, x, y, w, h, 0, 0, 1, 1, c, c); }
static void cover(const char *path)                      /* 16:9 over the whole window, cut where it does not fit */
{
    const float c[4] = {1, 1, 1, 1}, wide = g_w / g_scale, k = SDL_max(1, wide / 848), u = wide / (848 * k); const int n = picture(path);
    if (n) quad(n, -g_left / g_scale, 0, wide, 480, .5f - u / 2, .5f - .5f / k, .5f + u / 2, .5f + .5f / k, c, c);
}
static void sheet(const char *path, float solid)         /* where the script has it; what a wide window shows beside it is its mirror image */
{
    const float c[4] = {1, 1, 1, solid}, side = SDL_min(g_left / g_scale, 848); const int n = picture(path);
    if (!n) return;
    quad(n, 0, 0, 848, 480, 0, 0, 1, 1, c, c);
    if (side > 0) quad(n, -side, 0, side, 480, side / 848, 0, 0, 1, c, c), quad(n, 848, 0, side, 480, 1, 0, 1 - side / 848, 1, c, c);
}
static int letter(const char **s)                        /* UTF-8 to the letter's place, which is Windows' own order; the reader keeps 128 .. 159 as they are */
{
    const unsigned char *p = (const unsigned char *)*s; int c = *p++;
    if (c >= 0xc0 && c < 0xe0 && (*p & 0xc0) == 0x80) c = (c & 31) << 6 | (*p++ & 63);
    *s = (const char *)p;
    return c < 32 || c > 255 ? ' ' : c;
}
static float width(const char *s) { float w = 0; while (*s) w += g_wide[letter(&s)]; return w; }
enum { LEFT, MIDDLE, RIGHT };
/* colours as in the script: 128 = white. A text that is too long gets narrower */
static void text2(const char *s, float x, float y, float w, float h, int side, float size, const float *top, const float *bottom)
{
    float all = width(s), k = size * (all * size > w ? w / (all * size) : 1), at = side == LEFT ? x : side == MIDDLE ? x + (w - all * k) / 2 : x + w - all * k, high = 28 * size; const char *p; int pass; float place;
    const float dark[4] = {0, 0, 0, top[3] * 160 / 255};
    y += (h - high) / 2;
    for (pass = 0; pass < 2; pass++) for (p = s, place = at; *p;) {
        const int c = letter(&p); const float v = (c - 32) / 224.f, in = .5f / (224 * 28);
        if (c > 32) quad(g_font, place + (pass ? 0 : 2 * size), y + (pass ? 0 : 3 * size), (g_wide[c] - 1) * k, high, 0, v + in, (g_wide[c] - 1) / 32.f, v + 1 / 224.f - in, pass ? top : dark, pass ? bottom : dark);
        place += g_wide[c] * k;
    }
}
static void text(const char *s, float x, float y, float w, float h, int side, float size, float grey) { const float c[4] = {grey / 128, grey / 128, grey / 128, 1}; text2(s, x, y, w, h, side, size, c, c); }
static void spot(float x, float y, float w, float h, int act) { if (g_nspots < (int)SDL_arraysize(g_spot)) g_spot[g_nspots].x = x, g_spot[g_nspots].y = y, g_spot[g_nspots].w = w, g_spot[g_nspots].h = h, g_spot[g_nspots++].act = act; }
#define T(n) g_front.text[n]

/* ---- what there is to choose */
static int same_group(int car, int other) { return !strcmp(g_car[car].group, g_car[other].group); }
static int by_title(const void *a, const void *b) { return SDL_strcasecmp(((const entry *)a)->title, ((const entry *)b)->title); }
static void cars(const char *nice2)
{
    int i, n = 0, own = g_front.ncars; char dir[340], **l = NULL;
    if (nice2[0] && nice2_is_game(nice2)) snprintf(dir, sizeof dir, "%s/Autos", nice2), l = SDL_GlobDirectory(dir, NULL, 0, &n);
    if (!l) n = 0;
    if (!(g_car = calloc((size_t)own + n + 1, sizeof *g_car))) { SDL_free(l); return; }
    for (i = 0; i < own; i++) { entry *e = &g_car[g_ncars++]; const front_car *c = &g_front.car[i]; e->own = i, snprintf(e->code, sizeof e->code, "@%.30s", c->code), snprintf(e->group, sizeof e->group, "%s", c->maker), snprintf(e->title, sizeof e->title, "%s", c->title); }
    for (i = 0; i < n; i++) if (strlen(l[i]) < sizeof g_car->code && !strpbrk(l[i], "/\\.")) {
        entry *e = &g_car[g_ncars];
        if (nice2_name(nice2, l[i], e->title, sizeof e->title)) { e->own = -1, snprintf(e->code, sizeof e->code, "%s", l[i]), snprintf(e->group, sizeof e->group, "N.I.C.E. 2"); if (!e->title[0]) snprintf(e->title, sizeof e->title, "%s", l[i]); g_ncars++; }
    }
    if (g_ncars > own) qsort(g_car + own, g_ncars - own, sizeof *g_car, by_title);
    SDL_free(l);
}
static int car_now(void) { int i; for (i = 0; i < g_ncars; i++) if (!SDL_strcasecmp(g_car[i].code, g_c->car)) return i; return 0; }
static int scenery_now(void) { int i; for (i = 1; i < 7; i++) if (!SDL_strcasecmp(front_scenery[i], g_c->scenery)) return i; return 1; }
static int track_now(void)
{
    int i, s = scenery_now(), first = -1;
    for (i = 0; i < g_front.ntracks; i++) if (g_front.track[i].scenery == s) { if (first < 0) first = i; if (g_front.track[i].number == g_c->track) return i; }
    return SDL_max(first, 0);
}
static void set_track(int i) { snprintf(g_c->scenery, sizeof g_c->scenery, "%s", front_scenery[g_front.track[i].scenery]), g_c->track = g_front.track[i].number; }
static void set_car(int i) { if (i < g_ncars && SDL_strcasecmp(g_c->car, g_car[i].code)) g_c->paint = 0, g_paints = 0; if (i < g_ncars) snprintf(g_c->car, sizeof g_c->car, "%s", g_car[i].code); }
static const char *scenery_name(int s) { static const int id[7] = {0, 256, 257, 258, 259, 260, 261}; return T(id[s]); }

int menu_load(const char *game, const char *nice2, menu_choice *c)
{
    if (g_c) return 1;
    snprintf(g_game, sizeof g_game, "%s", game);
    if (!wr2_load_front(game, &g_front) || !letters()) return 0;
    snprintf(g_nice, sizeof g_nice, "%s", nice2), g_c = c, cars(nice2), set_track(track_now()), set_car(car_now());
    return 1;
}
int menu_named(const char *name) { static const char *const n[] = {"main", "track", "car", "race", "options", "pause", "result"}; int i; for (i = 0; i < 7; i++) if (!strcmp(name, n[i])) return i; return -1; }
int menu_page(void) { return g_page; }
void menu_open(int page) { g_page = page; if (page == MENU_PAUSE || page == MENU_RESULT) g_row[page] = 0; else if (page == MENU_RACE) g_row[page] = R_GO; }

/* the car chosen, turning on its own. It is read from its files, so not while the player still runs through the list */
static void stage(float x, float y, float w, float h)
{
    static const float c[4] = {1, 1, 1, 1}; const Uint64 now = SDL_GetTicks();
    if (g_c->car[0] && (SDL_strcasecmp(g_shown, g_c->car) || g_shown_paint != g_c->paint)) {
        static car it; char why[300]; const int first = g_shown_paint < 0;
        if (!first && now - g_since < 150 && SDL_strcasecmp(g_shown, g_c->car)) return;
        memset(&it, 0, sizeof it), snprintf(g_shown, sizeof g_shown, "%s", g_c->car), g_shown_paint = g_c->paint, g_there = 0;
        if (g_c->car[0] == '@' ? wr2_load_car(g_game, g_c->car + 1, g_c->paint, &it, why, sizeof why) : nice2_load_car(g_nice, g_c->car, g_c->paint, &it, why, sizeof why)) g_paints = SDL_max(it.npaints, 1), g_there = draw_stage(&it);
        else fprintf(stderr, "%s\n", why), g_paints = 1;
        car_free(&it);
        if (first) g_turning = SDL_GetTicks();
    }
    if (!g_there) return;
    draw_stage_from(fmodf(215 + (SDL_GetTicks() - g_turning) * .02f, 360), 9);
    quad(DRAW_STAGE, x, y, w, h, 0, 0, 1, 1, c, c), spot(x, y, w, h, A_PAINT);
}
static void paint(int by) { if (g_paints > 0) g_c->paint = (g_c->paint % g_paints + by + g_paints) % g_paints; }

/* ---- pages */
enum { O_EASE, O_STRENGTH, O_LOOK, O_SOUND, O_DIALS, OPTION_ROWS };
static const int g_main[] = {57 /* single race */, 128 /* joyride */, 5 /* options */, 845 /* exit */}, g_pause[] = {28 /* continue */, 20 /* restart */, 5, 21 /* retire */};
static const float g_main_y[] = {108, 144, 216, 288};
static int rows(void) { return g_page == MENU_MAIN || g_page == MENU_PAUSE ? 4 : g_page == MENU_RACE ? RACE_ROWS : g_page == MENU_OPTIONS ? OPTION_ROWS : g_page == MENU_RESULT ? 2 : 0; }

/* the frame of all pages but the first look: circle, headline, what the two buttons do */
static void frame(const char *head, const char *icon, const char *ok, int scene, const char *behind)
{
    const float wide = g_w / g_scale, blue[4] = {0, 1, 2, 1}, grey[4] = {1.5f, 1.5f, 1.5f, 1};
    box(-g_left / g_scale, 0, wide, 480, 0, 0, 0, scene ? 128.f : 255.f);
    sheet("BGround/BG.tga", scene ? .7f : 1);
    if (behind) sheet(behind, 1);                        /* see-through */
    if (icon[0]) image(icon, 168, 50, 140, 140, 255, 255, 255, 255);
    text2(head, 440, 48, 250, 36, MIDDLE, 1.4f, grey, blue);
    image("PCSystem/Backspace.tga", 156, 422, 20, 20, 255, 255, 255, 255), text(T(3), 180, 422, 150, 20, LEFT, .8f, 128), spot(150, 416, 130, 32, A_BACK);
    text(ok, 484, 422, 150, 20, RIGHT, .8f, 128), image("PCSystem/Return.tga", 644, 422, 20, 20, 255, 255, 255, 255), spot(540, 416, 130, 32, A_OK);
}
static void bar(float x, float y, float w) { image("BGround/Bar.tga", x, y, w, 24, 128, 0, 0, 255); }
static void choice(const char *s, float y, int row)      /* a line of the right column */
{
    const int now = g_row[g_page] == row;
    if (now) bar(470, y, 190);
    text(s, 480, y, 170, 24, MIDDLE, 1, now ? 255.f : 128.f), spot(470, y, 190, 24, A_ROW + row);
}
static void value(const char *label, const char *s, float y, int row)                         /* ... and what it stands at, on the left */
{
    const int now = g_row[g_page] == row;
    if (now) bar(186, y, 250), image("Navigation/ALeft1.tga", 324, y + 4, 16, 16, 255, 255, 255, 255), image("Navigation/ARight1.tga", 420, y + 4, 16, 16, 255, 255, 255, 255), spot(318, y, 24, 24, A_LEFT), spot(414, y, 26, 24, A_RIGHT);
    text(label, 192, y + 1, 130, 24, LEFT, .8f, now ? 255.f : 128.f), text(s, 340, y, 78, 24, MIDDLE, .9f, now ? 255.f : 128.f);
}
static void fact(const char *label, const char *s, float y) { text(label, 190, y, 130, 24, LEFT, .8f, 128), text(s, 300, y, 136, 24, RIGHT, .8f, 192); }
/* the long list on the right: first and count of its group, the one chosen */
static int window(int count, int now) { int top = now - ROWS / 2; top = SDL_min(top, count - ROWS); return SDL_max(top, 0); }
static void head_of_list(const char *s, int count)
{
    char n[16];
    snprintf(n, sizeof n, "%d", count), text(s, 500, 94, 130, 24, MIDDLE, 1, 255), text(n, 654, 97, 22, 20, LEFT, .7f, 128);
    image("Navigation/ALeft1.tga", 478, 98, 16, 16, 255, 255, 255, 255), image("Navigation/ARight1.tga", 636, 98, 16, 16, 255, 255, 255, 255), spot(470, 90, 40, 30, A_LEFT), spot(620, 90, 40, 30, A_RIGHT);
    box(490, 120, 160, 1.5f, 168, 130, 0, 255);
}
static void strength(char *t, int size) { if (g_c->strength) snprintf(t, size, "%d %%", g_c->strength); else snprintf(t, size, "%s", "Original"); }
static const char *light(void) { static const char *const n[] = {"Morning", "Day", "Evening"}; return n[SDL_clamp(g_c->weather, 1, 3) - 1]; }

static void page_track(int scene)
{
    static const char *const behind[] = {"", "Italy", "Egypt", "Hawaii", "Miami", "Testcenter", "HHeimRing"}, *const flag[] = {"", "FlagItaly", "FlagEgypt", "FlagHawaii", "flagusa", "flaggermany", "flaggermany"};
    char a[64], b[64], t[64]; const int now = track_now(), s = scenery_now(); int i, first = now, n, top;
    snprintf(a, sizeof a, "sceneries/BG_%s.tga", behind[s]), snprintf(b, sizeof b, "sceneries/%s.tga", flag[s]);
    frame(T(12), b, T(2), scene, a);
    while (first > 0 && g_front.track[first - 1].scenery == s) first--;
    for (n = 0; first + n < g_front.ntracks && g_front.track[first + n].scenery == s;) n++;
    head_of_list(scenery_name(s), n), top = window(n, now - first);
    for (i = 0; i < ROWS && top + i < n; i++) {
        const int k = first + top + i; const float y = 130 + 24.f * i;
        if (k == now) bar(470, y, 190);
        snprintf(t, sizeof t, "%s %d", scenery_name(s), g_front.track[k].number), text(t, 480, y, 170, 24, MIDDLE, 1, k == now ? 255.f : 128.f), spot(470, y, 190, 24, A_ROW + k);
    }
    image(g_front.track[now].map, 196, 170, 232, 232, 255, 255, 255, 255);
    if (g_front.track[now].direction == 1 || g_front.track[now].direction == 2) image(g_front.track[now].direction == 1 ? "TrackMaps/Direction1.tga" : "TrackMaps/Direction2.tga", 372, 136, 64, 64, 255, 255, 255, 255);
    snprintf(t, sizeof t, "%d m", g_front.track[now].metres), text(t, 316, 110, 120, 24, RIGHT, 1, 192);
    snprintf(t, sizeof t, "%s %d", scenery_name(s), g_front.track[now].number), text(t, 316, 84, 120, 24, RIGHT, 1, 255);
}
static void page_car(int scene)
{
    const int now = car_now(); int i, first = now, n, top; char t[64]; const char *kmh = T(203); float y = 266;
    frame(T(13), "Logos/Rims.tga", T(2), scene, NULL);
    if (!g_ncars) return;
    while (first > 0 && same_group(first - 1, now)) first--;
    for (n = 0; first + n < g_ncars && same_group(first + n, now);) n++;
    head_of_list(g_car[now].group, n), top = window(n, now - first);
    for (i = 0; i < ROWS && top + i < n; i++) {
        const int k = first + top + i; const float line = 130 + 24.f * i;
        if (k == now) bar(470, line, 190);
        text(g_car[k].title, 480, line, 170, 24, MIDDLE, 1, k == now ? 255.f : 128.f), spot(470, line, 190, 24, A_ROW + k);
    }
    text(g_car[now].group, 316, 84, 120, 24, RIGHT, 1, 192), text(g_car[now].title, 316, 110, 120, 24, RIGHT, 1, 255);
    stage(170, 134, 280, 132);
    if (g_car[now].own >= 0) {
        const front_car *c = &g_front.car[g_car[now].own];
#define FACT(label, ...) snprintf(t, sizeof t, __VA_ARGS__), fact(label, t, y), y += 24
        FACT(T(252), "%d/%d / %d", c->kw, c->hp, c->power_at);
        FACT(T(250), "%d %s", c->ccm, T(251));
        FACT(T(248), "%d Nm / %d", c->torque, c->torque_at);
        FACT(T(166), "%d kg", c->kg);
        FACT(T(200), "%.1f s", c->to_100);
        FACT(T(170), "%d %s", c->top, kmh);
    }
}
static void page_race(int scene)
{
    char t[64]; const int k = track_now();
    frame(T(g_c->laps ? 57 : 128), "Logos/Drive.tga", T(2), scene, NULL);
    snprintf(t, sizeof t, "%s %d", scenery_name(scenery_now()), g_front.track[k].number), text(t, 316, 84, 120, 24, RIGHT, 1, 192), text(g_ncars ? g_car[car_now()].title : "", 316, 110, 120, 24, RIGHT, 1, 192);
    snprintf(t, sizeof t, "%d", g_c->car[0] == '@' ? g_c->rivals : 0), stage(170, 134, 280, 132), value(T(26), t, 294, R_RIVALS), strength(t, sizeof t), value(T(214), t, 318, R_STRENGTH), value("Light", light(), 366, R_LIGHT);
    if (g_c->laps) snprintf(t, sizeof t, "%d", g_c->laps); else snprintf(t, sizeof t, "-");
    value(T(81), t, 342, R_LAPS);
    snprintf(t, sizeof t, "%d/%d", g_c->paint + 1, SDL_max(g_paints, 1)), value("Colour", t, 270, R_PAINT);
    choice("Colour", 108, R_PAINT), choice(T(26), 140, R_RIVALS), choice(T(214), 172, R_STRENGTH), choice(T(81), 204, R_LAPS), choice("Light", 236, R_LIGHT), choice(T(14), 300, R_GO);
}
static void page_options(int scene)
{
    char t[64];
    frame(T(5), "Logos/GameControl.tga", T(2), scene, NULL);
    value("Driving", g_c->ease < 25 ? T(217) : g_c->ease < 75 ? "50 %" : T(218), 202, O_EASE), strength(t, sizeof t), value(T(214), t, 238, O_STRENGTH), value("Graphics", g_c->modern ? "Modern" : "Original", 274, O_LOOK);
    snprintf(t, sizeof t, "%d %%", g_c->sound), value(T(372), t, 310, O_SOUND), choice(T(372), 216, O_SOUND), value("Dials", g_c->dials ? "On" : "Off", 346, O_DIALS), choice("Dials", 252, O_DIALS);
    choice("Driving", 108, O_EASE), choice(T(214), 144, O_STRENGTH), choice("Graphics", 180, O_LOOK);
}
static const char *clock_of(float s, char *t, int size) { if (s > 0) snprintf(t, size, "%d:%05.2f", (int)(s / 60), fmodf(floorf(s * 100) / 100, 60)); else snprintf(t, size, "-:--.--"); return t; }
static void page_result(int scene)
{
    char t[64]; int i;
    frame(T(7), "Logos/Drive.tga", T(2), scene, NULL);
    text(T(103), 520, 92, 72, 22, RIGHT, .7f, 128), text(T(176), 600, 92, 72, 22, RIGHT, .7f, 128), box(330, 114, 342, 1.5f, 168, 130, 0, 255);
    for (i = 0; i < g_end.nlines; i++) {
        const float y = 120 + 24.f * i, grey = i == g_end.mine ? 255.f : 160.f; const menu_line *l = &g_end.line[i];
        if (i == g_end.mine) bar(322, y, 356);
        snprintf(t, sizeof t, "%d.", i + 1), text(t, 326, y, 26, 24, RIGHT, .9f, grey), text(l->name, 360, y, 156, 24, LEFT, .9f, grey), text(clock_of(l->time, t, sizeof t), 520, y, 72, 24, RIGHT, .9f, grey), text(clock_of(l->best, t, sizeof t), 600, y, 72, 24, RIGHT, .9f, grey);
    }
    choice(T(20), 336, 0), choice(T(4), 368, 1);
}
void menu_result(const menu_show *s) { g_end = *s; }
static void view(int w, int h) { g_w = w, g_h = h, g_scale = h / 480.f, g_left = (w - 848 * g_scale) / 2, g_nq = g_nspots = 0; }

/* ---- while driving. Dial: 256 x 128, on the left the needle, on the right the dial with a small box for the gear and a wide one */
static void dial(const menu_show *s, float x, float y, float k)
{
    static const int upto[7] = {6, 7, 8, 10, 12, 13, 9}; static const float c[4] = {1, 1, 1, 1}; char p[64], t[24]; int i, best = -1, n; const float need = SDL_max(s->max_revs, s->revs) / 1000;
    for (i = 0; i < 7; i++) if (upto[i] >= need - .05f && (best < 0 || upto[i] < upto[best])) best = i;
    if (best < 0) best = 5;
    snprintf(p, sizeof p, "tachorpm%d", best + 1);
    if (!(n = picture(p))) return;
    quad(n, x, y, 156 * k, 128 * k, 100 / 256.f, 0, 1, 1, c, c);
    snprintf(t, sizeof t, "%.0f", fabsf(s->kmh)), text(t, x + 50 * k, y + 106 * k, 42 * k, 21 * k, MIDDLE, .72f * k, 128);
    if (s->gear > 0) snprintf(t, sizeof t, "%d", s->gear); else snprintf(t, sizeof t, "%s", s->gear < 0 ? "R" : "N");
    text(t, x + 14 * k, y + 108 * k, 11 * k, 17 * k, MIDDLE, .55f * k, 128);
    i = g_nq, quad(n, x + (71.5f - 6.5f) * k, y + (72.5f - 58.5f) * k, 13 * k, 79 * k, 22 / 256.f, 49 / 128.f, 35 / 256.f, 1, c, c);
    if (g_nq > i) g_q[i].turn = (SDL_clamp(s->revs / 1000 / upto[best], 0, 1) * 2 - 1) * 2.541f, g_q[i].about[0] = g_left + (x + 71.5f * k) * g_scale, g_q[i].about[1] = (y + 72.5f * k) * g_scale;
}
void menu_drive(int w, int h, const menu_show *s)
{
    char t[64]; float edge; const float white[4] = {1, 1, 1, 1}, gold[4] = {1, .8f, .25f, 1};
    if (!g_c) { draw_over(g_q, g_nq = 0); return; }
    view(w, h), edge = -g_left / g_scale;
    if (s->dials) dial(s, 848 - edge - 156 * 1.15f - 12, 480 - 128 * 1.15f - 10, 1.15f);
    if (s->cars) {
        const float r = 848 - edge - 16, l = edge + 16;
        snprintf(t, sizeof t, "%d/%d", s->place, s->cars), text2(t, l, 10, 120, 44, LEFT, 1.7f, white, white);
        snprintf(t, sizeof t, "%s %d/%d", T(81), SDL_min(s->lap, s->laps), s->laps), text(t, l, 52, 160, 22, LEFT, .8f, 128);
        text(clock_of(s->time, t, sizeof t), r - 160, 10, 160, 32, RIGHT, 1.2f, 128);
        text(T(176), r - 190, 42, 100, 22, RIGHT, .7f, 100), text(clock_of(s->best, t, sizeof t), r - 80, 42, 80, 22, RIGHT, .8f, 128);
        if (s->last > 0) text(T(103), r - 190, 62, 100, 22, RIGHT, .7f, 100), text(clock_of(s->last, t, sizeof t), r - 80, 62, 80, 22, RIGHT, .8f, 128);
        if (s->count > 0) snprintf(t, sizeof t, "%d", s->count), text2(t, 324, 120, 200, 110, MIDDLE, 3.6f, white, gold);
        if (s->there) text2(T(535), 224, 110, 400, 60, MIDDLE, 2, white, gold), snprintf(t, sizeof t, "%d.", s->place), text2(t, 324, 170, 200, 80, MIDDLE, 2.6f, white, gold);
    }
    draw_over(g_q, g_nq);
}
int menu_draw(int w, int h, int scene)
{
    int i;
    view(w, h);
    switch (g_page) {
    case MENU_MAIN: case MENU_PAUSE:
        frame(T(g_page == MENU_MAIN ? 4 : 22), g_page == MENU_MAIN ? "Logos/FreeRide.tga" : "Logos/Drive.tga", T(2), scene, NULL);
        if (g_page == MENU_MAIN) image("BGround/TitleLogo.tga", 190, 230, 250, 49, 255, 255, 255, 255);
        for (i = 0; i < 4; i++) choice(T((g_page == MENU_MAIN ? g_main : g_pause)[i]), g_main_y[i], i);
        break;
    case MENU_TRACK: page_track(scene); break;
    case MENU_CAR: page_car(scene); break;
    case MENU_RACE: page_race(scene); break;
    case MENU_OPTIONS: page_options(scene); break;
    case MENU_RESULT: page_result(scene); break;
    }
    draw_over(g_q, g_nq);
    return g_nq;
}
void menu_loading(int w, int h) { menu_draw(w, h, 0), g_nq = 0, cover("BGround/TitleCover.tga"), text(T(60), 324, 420, 200, 30, MIDDLE, 1, 192), draw_over(g_q, g_nq); }

/* ---- what the player does */
static int step(int v, const int *list, int n, int by) { int i = 0, k; for (k = 0; k < n; k++) if (list[k] == v) i = k; return list[(i + by + n) % n]; }
static int turn(int by)                                  /* left, right */
{
    static const int rivals[] = {0, 3, 7}, hard[] = {60, 80, 100, 0}, ease[] = {0, 50, 100}, lights[] = {1, 2, 3}, loud[] = {0, 25, 50, 75, 100}, laps[] = {0, 1, 2, 3, 5, 10};
    const int row = g_row[g_page];
    if (g_page == MENU_TRACK) { int i, s = scenery_now(); s = (s - 1 + by + 6) % 6 + 1; for (i = 0; i < g_front.ntracks; i++) if (g_front.track[i].scenery == s) { set_track(i); break; } }
    else if (g_page == MENU_CAR && g_ncars) { int i = car_now(), k = i; do i = (i + by + g_ncars) % g_ncars; while (i != k && same_group(i, k)); while (i > 0 && same_group(i - 1, i)) i--; set_car(i); }
    else if (g_page == MENU_RACE && row == R_PAINT) paint(by);
    else if (g_page == MENU_RACE && row == R_RIVALS) g_c->rivals = step(g_c->rivals, rivals, 3, by);
    else if (g_page == MENU_RACE && row == R_LAPS) g_c->laps = step(g_c->laps, laps, 6, by);
    else if (g_page == MENU_RACE && row == R_LIGHT) g_c->weather = step(g_c->weather, lights, 3, by);
    else if ((g_page == MENU_RACE && row == R_STRENGTH) || (g_page == MENU_OPTIONS && row == O_STRENGTH)) { g_c->strength = step(g_c->strength, hard, 4, by); return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_EASE) { g_c->ease = step(g_c->ease, ease, 3, by); return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_LOOK) { g_c->modern = !g_c->modern; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_DIALS) { g_c->dials = !g_c->dials; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_SOUND) { g_c->sound = step(g_c->sound, loud, 5, by), sound_volume(g_c->sound); return MENU_CHANGED; }
    return MENU_STAY;
}
static void move(int by)
{
    if (g_page == MENU_TRACK) { int i = track_now(), k = i + by; if (k >= 0 && k < g_front.ntracks && g_front.track[k].scenery == g_front.track[i].scenery) set_track(k); }
    else if (g_page == MENU_CAR) { int i = car_now(), k = i + by; if (k >= 0 && k < g_ncars && same_group(i, k)) set_car(k); }
    else { const int n = rows(); if (n) g_row[g_page] = (g_row[g_page] + by + n) % n; }
}
static int ok(void)
{
    const int row = g_row[g_page];
    switch (g_page) {
    case MENU_MAIN:
        if (row == 3) return MENU_QUIT;
        if (row == 2) g_from = MENU_MAIN, menu_open(MENU_OPTIONS); else g_c->rivals = row ? 0 : g_c->rivals ? g_c->rivals : 3, g_c->laps = row ? 0 : g_c->laps ? g_c->laps : 3, menu_open(MENU_TRACK);
        break;
    case MENU_TRACK: menu_open(MENU_CAR); break;
    case MENU_CAR: if (g_ncars) menu_open(MENU_RACE); break;
    case MENU_RACE: if (row == R_GO) return MENU_GO; return turn(1);
    case MENU_OPTIONS: return turn(1);
    case MENU_PAUSE:
        if (row == 2) { g_from = MENU_PAUSE, menu_open(MENU_OPTIONS); break; }
        return row == 0 ? MENU_ON : row == 1 ? MENU_AGAIN : MENU_RETIRE;
    case MENU_RESULT: return row ? MENU_RETIRE : MENU_AGAIN;
    }
    return MENU_STAY;
}
static int back(void)
{
    switch (g_page) {
    case MENU_PAUSE: return MENU_ON;
    case MENU_RESULT: return MENU_RETIRE;
    case MENU_OPTIONS: g_page = g_from; break;           /* the pause keeps its line */
    case MENU_TRACK: menu_open(MENU_MAIN); break;
    case MENU_CAR: menu_open(MENU_TRACK); break;
    case MENU_RACE: menu_open(MENU_CAR); break;
    default: g_row[MENU_MAIN] = 3;                       /* the first page: go to the way out, do not leave at once */
    }
    return MENU_STAY;
}
static int act(int a)
{
    switch (a) {
    case A_UP: move(-1); break;
    case A_DOWN: move(1); break;
    case A_LEFT: return turn(-1);
    case A_RIGHT: return turn(1);
    case A_OK: return ok();
    case A_BACK: return back();
    case A_PAINT: if (g_page == MENU_CAR || g_page == MENU_RACE) paint(1); break;
    default: if (a >= A_ROW) { a -= A_ROW; if (g_page == MENU_TRACK) set_track(a); else if (g_page == MENU_CAR) set_car(a); else g_row[g_page] = a; }
    }
    return MENU_STAY;
}
static int under(const SDL_Event *e, float x, float y)   /* what lies under the mouse; the last drawn first */
{
    SDL_Window *win = SDL_GetWindowFromEvent(e); int w = 0, h = 0, i;
    if (!win || !SDL_GetWindowSize(win, &w, &h) || w < 1 || h < 1 || !(g_scale > 0)) return 0;
    x = (x * g_w / w - g_left) / g_scale, y = y * g_h / h / g_scale;
    for (i = g_nspots - 1; i >= 0; i--) if (x >= g_spot[i].x && x < g_spot[i].x + g_spot[i].w && y >= g_spot[i].y && y < g_spot[i].y + g_spot[i].h) return g_spot[i].act;
    return 0;
}
int menu_event(const SDL_Event *e)
{
    int a = 0;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        switch (e->key.key) {
        case SDLK_UP: a = A_UP; break;
        case SDLK_DOWN: a = A_DOWN; break;
        case SDLK_LEFT: a = A_LEFT; break;
        case SDLK_RIGHT: a = A_RIGHT; break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: a = e->key.repeat ? 0 : A_OK; break;
        case SDLK_L: a = e->key.repeat ? 0 : A_PAINT; break;                /* as while driving */
        case SDLK_BACKSPACE: case SDLK_ESCAPE: a = e->key.repeat ? 0 : A_BACK; break;
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: a = A_UP; break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: a = A_DOWN; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: a = A_LEFT; break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: a = A_RIGHT; break;
        case SDL_GAMEPAD_BUTTON_SOUTH: a = A_OK; break;
        case SDL_GAMEPAD_BUTTON_EAST: a = A_BACK; break;
        case SDL_GAMEPAD_BUTTON_NORTH: a = A_PAINT; break;
        case SDL_GAMEPAD_BUTTON_START: a = g_page == MENU_PAUSE ? A_BACK : A_OK; break;
        }
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:                  /* once for each time the stick is pushed */
        if (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) {
            const int k = e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY, v = e->gaxis.value, bit = 1 << k;
            if (abs(v) < 12000) g_stick &= ~bit; else if (abs(v) > 20000 && !(g_stick & bit)) g_stick |= bit, a = k ? (v < 0 ? A_UP : A_DOWN) : v < 0 ? A_LEFT : A_RIGHT;
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL: a = e->wheel.y > 0 ? A_UP : e->wheel.y < 0 ? A_DOWN : 0; break;
    case SDL_EVENT_MOUSE_MOTION:                         /* pointing at a line of a short page chooses it */
        if (rows() && (fabsf(e->motion.x - g_mouse[0]) + fabsf(e->motion.y - g_mouse[1]) > 0) && (a = under(e, e->motion.x, e->motion.y)) < A_ROW) a = 0;
        g_mouse[0] = e->motion.x, g_mouse[1] = e->motion.y;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_RIGHT) a = A_BACK;
        else if ((a = under(e, e->button.x, e->button.y)) >= A_ROW) {
            const int before = g_page == MENU_TRACK ? track_now() : g_page == MENU_CAR ? car_now() : -1;
            act(a), a = before < 0 || before == a - A_ROW ? A_OK : 0;                         /* a long list: the first click chooses, the second goes on */
        }
        break;
    }
    if (a) g_since = SDL_GetTicks();
    if (!a) return MENU_STAY;
    {   /* a new page or another value is heard, going through a list is not */
        const int page = g_page, r = act(a);
        if (r == MENU_GO) sound_play(SOUND_START); else if (r == MENU_ON || r == MENU_AGAIN || r == MENU_RETIRE) sound_play(SOUND_SELECT); else if (g_page != page || (a >= A_LEFT && a < A_ROW && a != A_BACK)) sound_play(SOUND_CLICK);
        return r;
    }
}
