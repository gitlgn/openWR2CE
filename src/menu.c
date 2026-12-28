/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see menu.h. Places, sizes and colours are those of the original's script (docs/formats.md, "The menu"): a sheet of 848 x 480,
 * as high as the window and in its middle. Words come from the game by their number; the few of our own are in English. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "folders.h"
#include "gates.h"
#include "camera.h"
#include "controls.h"
#include "world.h"
#include "n2track.h"
#include "nice1/nice1.h"
#include "guests.h"
#include "bigfont.h"
#include "menu.h"
#include "version.h"
#include "art.h"
#include "plate.h"
#include "tricks.h"
#include "nice2.h"
#include "sound.h"
#include "music.h"
#include "nice1/nice1.h"
#include "skin.h"
#include "flags.h"
#include "wr2car.h"
#include "wr2front.h"
#include "wr2rest.h"

enum { ROWS = 11, QUADS = 6000 };
typedef struct { char code[32], group[32], title[64]; int own /* its place in g_front.car, -1 = N.I.C.E. 2 */; } entry;
static wr2_front g_front; static menu_choice *g_c; static char g_game[300];
static entry *g_car; static int g_ncars;
static int g_page = MENU_CLOSED, g_from /* where the options lead back to */, g_row[MENU_VERDICT + 1]; static menu_show g_end;
static menu_sheet g_sheet; static career_verdict g_said; static career_task g_task /* the race under way in the career */; static int g_told /* the mission the verdict is about */, g_mission /* chosen in the list */, g_list[FRONT_MISSIONS], g_nlist; static menu_choice g_own /* what was chosen before the career took the page */;
static struct { char path[48]; int number; } g_pic[240]; static int g_npics;
static int g_font, g_wide[256]; static int g_pick /* the track and car pages choose for the championship: 1 the car, 2 + a race of it, 0 = not */;
static draw_quad g_q[QUADS]; static int g_nq; static float g_scale, g_left; static int g_w, g_h;
static struct { float x, y, w, h; int act; } g_spot[60]; static int g_nspots;                /* where the mouse finds something */
enum { R_PAINT, R_RIMS, R_VINYL, R_SETUP, R_KIND, R_RIVALS, R_STRENGTH, R_LAPS, R_LIGHT, R_RAIN, R_TRAFFIC, R_GO, RACE_ROWS };
enum { A_UP = 1, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_PAINT, A_FILTER, A_SHOW /* and the two after it */, A_ROW = 100 };
static float g_mouse[2]; static int g_stick;
static char g_nice[300], g_shown[32]; static int g_shown_paint = -1, g_paints, g_there /* a car stands on the stage */; static Uint64 g_since /* the choice last changed */, g_turning;

/* ---- pictures and letters */
static void small_letters(const wr2_picture *p);
static void whiten(wr2_picture *p) { int l, i; for (l = 0; p->kind == 4 && l < p->levels; l++) for (i = 0; i + 3 < p->size[l]; i += 4) memset(p->data[l] + i, 255, 3); }
static int picture(const char *path)                     /* below FrontEnd/Daten; 0 = not there */
{
    char full[420]; int i; wr2_picture p;
    if (!path[0]) return 0;
    for (i = 0; i < g_npics; i++) if (!strcmp(g_pic[i].path, path)) return g_pic[i].number;
    if (g_npics == (int)SDL_arraysize(g_pic)) return 0;
    const int dial = !strncmp(path, "tacho", 5), sign_ = !strcmp(path, "d_symbol") || !strcmp(path, "Pfeile") || !strcmp(path, "Font1_big") || !strcmp(path, "filmstreifen") || !strcmp(path, "InstRepLogo");
    const int shape = !strcmp(path, "white letters"), sign = shape || sign_;       /* those of Font1_big, only their shape */
    if (!strncmp(path, "flag:", 5)) {                    /* ours */
        static uint8_t cloth[FLAG_SIZE * FLAG_SIZE * 4]; memset(&p, 0, sizeof p), p.w = p.h = FLAG_SIZE, p.levels = 1, p.kind = 4, p.data[0] = cloth, p.size[0] = sizeof cloth;
        snprintf(g_pic[g_npics].path, sizeof g_pic->path, "%s", path); return g_pic[g_npics++].number = flag_draw(path + 5, cloth) ? draw_menu_picture(&p) : 0;
    }
    snprintf(g_pic[g_npics].path, sizeof g_pic->path, "%s", path), snprintf(full, sizeof full, dial ? "%s/stdstuff/tachos/%s.ptx" : sign ? "%s/stdstuff/%s.ptx" : "%s/FrontEnd/Daten/%s", g_game, shape ? "Font1_big" : path), i = 0;
    if (dial || sign ? wr2_load_picture(full, &p) : wr2_load_tga(full, &p)) !strcmp(path, "Font1_big") ? small_letters(&p) : shape ? whiten(&p) : (void)0, i = draw_menu_picture(&p), wr2_free_picture(&p); else fprintf(stderr, "%s is missing or damaged\n", full);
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
/* ---- the looks of another menu (skin.h): its letters, colours, bars and a picture behind every page. The driving displays stay as they are */
static int g_skin, g_skinned /* this page wears it */, g_font2, g_wide2[256], g_back[SKIN_PAGES], g_piece[SKIN_PIECES]; static float g_tint[SKIN_COLOURS][4];
int menu_style(int which)
{
    char full[420]; wr2_picture p, f; unsigned char has[256], c[3]; int i, k, n, rate; const float *d; static const int sound[2][2] = {{SOUND_CLICK, SKIN_SND_PAGE}, {SOUND_SELECT, SKIN_SND_OK}};
    if (which == g_skin) return 1;
    if (which && !skin_load(which, g_nice, nice1_folder())) { if (g_skin) skin_load(g_skin, g_nice, nice1_folder()); return 0; }
    g_skin = which, memset(g_back, 0, sizeof g_back), memset(g_piece, 0, sizeof g_piece);
    for (i = 0; i < 2; i++) d = which ? skin_sound(sound[i][1], &n, &rate) : NULL, sound_instead(sound[i][0], d, d ? n : 0, d ? rate : 0);
    if (!which) return 1;
    snprintf(full, sizeof full, "%s/FrontEnd/Daten/Fonts/Font28.tga", g_game), k = wr2_load_tga(full, &f);
    if (skin_font(&p, g_wide2, has, 2, k ? &f : NULL)) { for (i = 1; i < p.levels; i++) free(p.data[i]); p.levels = 1, g_font2 = draw_menu_picture(&p), wr2_free_picture(&p); } else g_font2 = 0;
    if (k) wr2_free_picture(&f);
    for (i = 0; i < SKIN_COLOURS; i++) for (skin_colour(i, c), g_tint[i][3] = 1, k = 0; k < 3; k++) g_tint[i][k] = c[k] / 255.f;
    return 1;
}
static int piece(int what)
{
    wr2_picture p;
    if (!g_skinned) return 0;
    if (!g_piece[what]) g_piece[what] = skin_piece(what, &p) ? draw_menu_picture(&p) : -1, g_piece[what] > 0 ? wr2_free_picture(&p) : (void)0;
    return SDL_max(g_piece[what], 0);
}
static void behind_all(float solid)                      /* the skin's picture for this page over the whole window */
{
    static const unsigned char of[] = {[MENU_MAIN] = SKIN_MAIN, [MENU_TRACK] = SKIN_TRACK, [MENU_CAR] = SKIN_CAR, [MENU_RACE] = SKIN_RACE, [MENU_OPTIONS] = SKIN_OPTIONS, [MENU_CAREER] = SKIN_CAREER, [MENU_MISSION] = SKIN_CAREER, [MENU_GRAPHICS] = SKIN_OPTIONS, [MENU_DISPLAY] = SKIN_OPTIONS, [MENU_CONTROLS] = SKIN_OPTIONS, [MENU_STEERING] = SKIN_OPTIONS, [MENU_FILMS] = SKIN_FILMS, [MENU_RECORDS] = SKIN_STANDINGS, [MENU_SETUP] = SKIN_TUNING, [MENU_SERIES] = SKIN_CAREER, [MENU_TABLE] = SKIN_STANDINGS, [MENU_PAUSE] = SKIN_PAUSE, [MENU_RESULT] = SKIN_RESULT, [MENU_VERDICT] = SKIN_RESULT};
    static const struct { const char *name; int page; } leaf[] = {{"nice", SKIN_MAIN}, {"nice2garage", SKIN_GARAGE}, {"nice2car", SKIN_TUNING}, {"nice2dealer", SKIN_DEALER}, {"nice2deal", SKIN_DEALER}, {"nice2used", SKIN_DEALER}, {"nice2arms", SKIN_GARAGE}, {"nice2sponsors", SKIN_SPONSOR}, {"nice2table", SKIN_STANDINGS}, {"nice2news", SKIN_RESULT}, {"nice2race", SKIN_RACE}, {"nice2settings", SKIN_OPTIONS}, {"arcade", SKIN_RACE}, {"arcadetable", SKIN_STANDINGS}, {"arcadefame", SKIN_STANDINGS}, {"arcadenews", SKIN_RESULT}, {"nice1shop", SKIN_DEALER}, {"nice1repair", SKIN_REPAIR}, {"nice1race", SKIN_RACE}, {"nice1table", SKIN_STANDINGS}, {"nice1news", SKIN_RESULT}, {"nice1test", SKIN_TRACK}, {"nice1duel", SKIN_RACE}, {"media", SKIN_FILMS}, {"films", SKIN_FILMS}, {"filmgroup", SKIN_FILMS}, {"music", SKIN_FILMS}, {"credits", SKIN_FILMS}, {"extras", SKIN_OPTIONS}, {"ranking", SKIN_STANDINGS}};
    int page = g_page >= 0 && g_page < (int)SDL_arraysize(of) ? of[g_page] : SKIN_MAIN, i; wr2_picture p; const float c[4] = {1, 1, 1, solid}, wide = g_w / g_scale, k = SDL_max(1, wide * 9 / (480 * 16.f)), u = wide * 9 / (480 * 16.f * k);
    if (g_page == MENU_SHEET && pages_top()) for (page = SKIN_CAREER, i = 0; i < (int)SDL_arraysize(leaf); i++) if (!strcmp(leaf[i].name, pages_top()->name)) page = leaf[i].page;
    for (i = 0; i < page && !g_back[page]; i++) if (g_back[i] > 0 && !strcmp(skin_source(i), skin_source(page))) g_back[page] = g_back[i];
    if (!g_back[page]) { if (skin_background(page, &p)) g_back[page] = draw_menu_picture(&p), wr2_free_picture(&p); if (!g_back[page]) g_back[page] = -1; }
    if (g_back[page] > 0) quad(g_back[page], -g_left / g_scale, 0, wide, 480, .5f - u / 2, .5f - .5f / k, .5f + u / 2, .5f + .5f / k, c, c);
    box(-g_left / g_scale, 0, wide, 480, 0, 0, 0, 255 * skin_veil(page) * solid);
    if (g_skin == SKIN_NICE1 && (g_page == MENU_CAR || g_page == MENU_RACE || page == SKIN_DEALER)) box(-g_left / g_scale, 0, wide, 480, 0, 0, 0, 140);     /* cars of its own would stand behind the chosen one */
}
static int wide_of(int c) { return g_skinned && g_font2 ? g_wide2[c] : g_wide[c]; }
static float width(const char *s) { float w = 0; while (*s) w += wide_of(letter(&s)); return w; }
enum { LEFT, MIDDLE, RIGHT };
/* colours as in the script: 128 = white. A text that is too long gets narrower */
static void text2(const char *s, float x, float y, float w, float h, int side, float size, const float *top, const float *bottom)
{
    if (g_skinned && g_skin == SKIN_NICE2) size *= .82f;     /* its letters are broad */
    float all = width(s), k = size * (all * size > w ? w / (all * size) : 1), at = side == LEFT ? x : side == MIDDLE ? x + (w - all * k) / 2 : x + w - all * k, high = 28 * size; const char *p; int pass; float place;
    const float dark[4] = {0, 0, 0, top[3] * 160 / 255};
    y += (h - high) / 2;
    for (pass = 0; pass < 2; pass++) for (p = s, place = at; *p;) {
        const int c = letter(&p); const float v = (c - 32) / 224.f, in = .5f / (224 * 28); const int n = wide_of(c);
        if (c > 32) quad(g_skinned && g_font2 ? g_font2 : g_font, place + (pass ? 0 : 2 * size), y + (pass ? 0 : 3 * size), (n - 1) * k, high, 0, v + in, (n - 1) / 32.f, v + 1 / 224.f - in, pass ? top : dark, pass ? bottom : dark);
        place += n * k;
    }
}
static void text(const char *s, float x, float y, float w, float h, int side, float size, float grey)
{
    if (g_skinned) { const float *k = g_tint[grey >= 230 ? SKIN_CHOSEN : grey <= 100 ? SKIN_DIM : SKIN_TEXT]; text2(s, x, y, w, h, side, size, k, k); return; }
    { const float c[4] = {grey / 128, grey / 128, grey / 128, 1}; text2(s, x, y, w, h, side, size, c, c); }
}
static void spot(float x, float y, float w, float h, int act) { if (g_nspots < (int)SDL_arraysize(g_spot)) g_spot[g_nspots].x = x, g_spot[g_nspots].y = y, g_spot[g_nspots].w = w, g_spot[g_nspots].h = h, g_spot[g_nspots++].act = act; }
#define T(n) g_front.text[n]

/* ---- what there is to choose */
static int same_group(int car, int other) { return !strcmp(g_car[car].group, g_car[other].group); }
/* the groups one after the other: N.I.C.E. 2, 1, lost cars, those of the street */
static int rank(const entry *e) { return e->code[0] == '~' ? guest_lost(e->code) ? 2 : 3 : !strcmp(e->group, "N.I.C.E. 1"); }
static int by_title(const void *a, const void *b) { return rank(a) != rank(b) ? rank(a) - rank(b) : SDL_strcasecmp(((const entry *)a)->title, ((const entry *)b)->title); }
static void cars(const char *nice2)
{
    int i, n = 0, own = g_front.ncars, lent; char dir[340] = ""; folders l = {0};
    if (nice2[0] && nice2_is_game(nice2)) snprintf(dir, sizeof dir, "%s/Autos", nice2), l = folders_in(dir);
    for (i = 0; i < nice1_cars(); i++) folders_one(&l, dir, nice1_car(i));
    lent = g_c && g_c->extra[EXTRA_NO_GUESTS] ? 0 : guests(nice2[0] && nice2_is_game(nice2) ? nice2 : NULL);
    for (i = 0; i < lent; i++) folders_one(&l, "", guest(i));
    n = l.n;
    if (!(g_car = calloc((size_t)own + n + 1, sizeof *g_car))) { SDL_free(l.name); return; }
    for (i = 0; i < own; i++) { entry *e = &g_car[g_ncars++]; const front_car *c = &g_front.car[i]; e->own = i, snprintf(e->code, sizeof e->code, "@%.30s", c->code), snprintf(e->group, sizeof e->group, "%s", c->maker), snprintf(e->title, sizeof e->title, "%s", c->title); }
    for (i = 0; i < n; i++) if (strlen(l.name[i]) < sizeof g_car->code) {
        entry *e = &g_car[g_ncars];
        if (nice2_name(nice2, l.name[i], e->title, sizeof e->title)) { e->own = -1, snprintf(e->code, sizeof e->code, "%s", l.name[i]), snprintf(e->group, sizeof e->group, "%s", l.name[i][0] == '~' ? guest_lost(l.name[i]) ? "Lost cars" : "Street vehicles" : i < n - lent - nice1_cars() ? "N.I.C.E. 2" : "N.I.C.E. 1"); if (!e->title[0]) snprintf(e->title, sizeof e->title, "%s", l.name[i]); g_ncars++; }
    }
    if (g_ncars > own) qsort(g_car + own, g_ncars - own, sizeof *g_car, by_title);
    SDL_free(l.name);
}
void menu_cars_again(void) { free(g_car), g_car = NULL, g_ncars = 0, cars(g_nice); }
static int car_now(void) { int i; for (i = 0; i < g_ncars; i++) if (!SDL_strcasecmp(g_car[i].code, g_c->car)) return i; return 0; }
/* the tracks of N.I.C.E. 2 behind the others: one group for each of its countries, from 7 on; every track also the other way round and as in a mirror */
static char g_level[64][24]; static struct { char title[48], folder[24]; } g_land[32]; static int g_nlands;
static void lands(const char *nice2)
{
    static n2track_entry e[64]; const int n = nice2[0] || nice1_folder()[0] ? n2track_list(nice2, e, 64) : 0; int i, k, j;
    for (i = 0; i < g_front.ntracks; i++) g_front.track[i].place = front_scenery[g_front.track[i].scenery];
    for (g_nlands = i = 0; i < n; i++) {
        if (!g_nlands || strcmp(g_land[g_nlands - 1].folder, e[i].folder)) {
            char *t;
            if (g_nlands == 32) break;
            snprintf(g_land[g_nlands].folder, sizeof g_land->folder, "%s", e[i].folder), t = g_land[g_nlands++].title, snprintf(t, sizeof g_land->title, "%s", e[i].title);
            k = (int)strlen(t); while (k > 1 && t[k - 1] == 'I') k--;           /* without its number */
            if (t[k] && t[k - 1] == ' ') t[k - 1] = 0;
        }
        for (j = 1; j <= WORLD_WAYS && g_front.ntracks < FRONT_TRACKS; j++) {
            front_track *r = &g_front.track[g_front.ntracks++];
            memset(r, 0, sizeof *r), snprintf(g_level[i], sizeof g_level[i], "n2_%.20s", e[i].level), r->scenery = 6 + g_nlands, r->number = j, r->place = g_level[i], r->direction = 3;
        }
    }
}
static int scenery_now(void) { int i; for (i = 0; i < g_front.ntracks; i++) if (!SDL_strcasecmp(g_front.track[i].place, g_c->scenery)) return g_front.track[i].scenery; return 1; }
/* rush hour needs a street traffic: there is none on the tracks of N.I.C.E., and on the two race circuits only with the switch for it */
static int rush_here(void) { const int s = scenery_now(); return s < 5 || (s < 7 && g_c->extra[EXTRA_RINGS]); }
static int track_now(void)
{
    int i, s = scenery_now(), first = -1;
    for (i = 0; i < g_front.ntracks; i++) if (g_front.track[i].scenery == s) { if (first < 0) first = i; if (g_front.track[i].number == g_c->track && !SDL_strcasecmp(g_front.track[i].place, g_c->scenery) && !g_front.track[i].way == !g_c->way) return i; }
    return SDL_max(first, 0);
}
static void set_track(int i) { snprintf(g_c->scenery, sizeof g_c->scenery, "%s", g_front.track[i].place), g_c->track = g_front.track[i].number, g_c->way = g_front.track[i].way; }

static void set_car(int i) { if (i < g_ncars && SDL_strcasecmp(g_c->car, g_car[i].code)) g_c->paint = 0, g_paints = 0; if (i < g_ncars) snprintf(g_c->car, sizeof g_c->car, "%s", g_car[i].code); }
static const char *scenery_name(int s) { static const int id[7] = {0, 256, 257, 258, 259, 260, 261}; return s > 6 ? g_land[s - 7].title : T(id[s]); }
static const char *track_name(int i, char *t, int size) 
{
    const front_track *r = &g_front.track[i]; int k = i, of = 1;
    if (r->scenery > 6) {
        static const char *const how[] = {"", ", reversed", ", mirrored", ", mirr. + rev."};
        for (; k >= WORLD_WAYS && g_front.track[k - WORLD_WAYS].scenery == r->scenery; k -= WORLD_WAYS) of++;
        snprintf(t, size, "Track %d%s", of, how[(r->number - 1) & 3]);
        return t;
    }
    snprintf(t, size, r->way ? "%s G%d" : "%s %d", scenery_name(r->scenery), r->number);
    return t;
}

/* the career's missions, by the points they ask for */
static int by_points(const void *a, const void *b) { const int x = *(const int *)a, y = *(const int *)b, k = g_front.mission[x].points - g_front.mission[y].points; return k ? k : x - y; }
static void missions(void)
{
    int i;
    for (g_nlist = 0, i = 1; i < g_front.nmissions; i++) if (g_front.mission[i].races) g_list[g_nlist++] = i;
    qsort(g_list, g_nlist, sizeof *g_list, by_points);
    if (g_c->career && !g_mission) { for (g_mission = g_c->career->now, i = 0; i < g_nlist && !g_mission; i++) if (g_c->career->mission[g_list[i]].open && !g_c->career->mission[g_list[i]].medal) g_mission = g_list[i]; if (!g_mission && g_nlist) g_mission = g_list[0]; }
}
static int place_in_list(int mission) { int i; for (i = 0; i < g_nlist; i++) if (g_list[i] == mission) return i; return 0; }
/* the mission's next race becomes what is chosen; what was before comes back with it */
static void take_task(int on)
{
    if (on && g_c->career && career_next(g_c->career, &g_front, &g_task)) {
        const front_race *r = &g_task.r; const int again = g_c->task && !SDL_strcasecmp(g_c->car + 1, r->car);
        if (!g_c->task) g_own = *g_c;
        snprintf(g_c->scenery, sizeof g_c->scenery, "%s", front_scenery[r->scenery]), g_c->track = r->number, g_c->laps = r->laps, g_c->rivals = r->open ? 0 : r->cars - 1, g_c->task = 1;
        if (!again) snprintf(g_c->car, sizeof g_c->car, "@%.30s", r->car), g_c->paint = 0, g_paints = 0;
    } else if (g_c->task) { const int changed = g_c->changed; *g_c = g_own, g_c->task = 0, g_c->changed = changed; }
}
/* the same for a championship of one's own: its car and next race */
static void take_cup(int on)
{
    if (on && g_c->cup) {
        const series *q = g_c->cup; const int k = q->state == SERIES_RUNS ? q->at : 0;
        if (!g_c->in_cup) g_own = *g_c;
        g_c->in_cup = 1, g_c->way = 0, g_c->knock = 0, g_c->paint = q->paint, g_c->rivals = q->rivals, g_c->others = q->others, g_c->alike = q->alike;
        if (q->car[0]) snprintf(g_c->car, sizeof g_c->car, "%s", q->car);
        if (q->n) snprintf(g_c->scenery, sizeof g_c->scenery, "%s", q->race[k].scenery), g_c->track = q->race[k].track, g_c->laps = SDL_max(q->race[k].laps, 1), g_c->weather = series_light(q, k), g_c->rain = series_rain(q, k);
    } else if (g_c->in_cup) { const int changed = g_c->changed; *g_c = g_own, g_c->in_cup = 0, g_c->changed = changed; }
}
void menu_take(int on)
{
    if (on) { if (!g_c->camp) g_own = *g_c; g_c->camp = 1, g_c->way = 0; }
    else if (g_c->camp) { const int changed = g_c->changed; *g_c = g_own, g_c->camp = 0, g_c->changed = changed; }
}
menu_choice *menu_now(void) { return g_c; }
const char *menu_car_title(const char *code) { int i; for (i = 0; i < g_ncars; i++) if (!SDL_strcasecmp(g_car[i].code, code)) return g_car[i].title; return code; }
const char *menu_track_title(const char *scenery, int track, char *t, int size)
{
    int i; char s[48];
    for (i = 0; i < g_front.ntracks; i++) if (!g_front.track[i].way && g_front.track[i].number == track && !SDL_strcasecmp(g_front.track[i].place, scenery)) {
        if (g_front.track[i].scenery > 6) snprintf(t, size, "%s, %s", scenery_name(g_front.track[i].scenery), track_name(i, s, sizeof s)); else track_name(i, t, size);
        return t;
    }
    snprintf(t, size, "%s %d", scenery, track);
    return t;
}
void menu_career(void) { g_mission = 0, missions(); }
const wr2_front *menu_front(void) { return &g_front; }

static rest_game g_rest; static const menu_leaf g_offer;
int menu_load(const char *game, const char *nice2, menu_choice *c)
{
    if (g_c) return 1;
    snprintf(g_game, sizeof g_game, "%s", game);
    if (!wr2_load_front(game, &g_front) || !letters()) return 0;
    snprintf(g_nice, sizeof g_nice, "%s", nice2), g_c = c, cars(nice2), lands(nice2);
    if (!c->task) set_track(track_now()), set_car(car_now());
    missions(), rest_load(game, &g_rest), pages_add(&g_offer);
    return 1;
}
int menu_named(const char *name) { static const char *const n[] = {"main", "track", "car", "race", "options", "career", "mission", "graphics", "display", "controls", "steering", "player", "statistics", "replays", "records", "setup", "championship", "table", "sheet", "pause", "result", "verdict"}; int i; for (i = 0; i < (int)SDL_arraysize(n); i++) if (!strcmp(name, n[i])) return i; return -1; }
int menu_page(void) { return g_page; }
static void plan_ready(void);
static int g_under = MENU_MAIN, g_visit /* a page of pages.h waits below this one */;
void menu_visit(int page) { g_visit = page, g_pick = 0, g_from = MENU_SHEET; if (page == MENU_RACE) g_row[page] = R_GO; g_page = page; }
static int visited(void) { if (!g_visit) return 0; g_visit = 0, g_page = MENU_SHEET; return 1; }
const char *menu_text(int n) { return g_front.text[n]; }
int menu_has_track(const char *scenery, int track) { int i; for (i = 0; i < g_front.ntracks; i++) if (!g_front.track[i].way && g_front.track[i].number == track && !SDL_strcasecmp(g_front.track[i].place, scenery)) return 1; return 0; }
void menu_leads(int page) { g_under = page; }
void menu_open(int page)
{
    if (g_visit && page > MENU_MAIN && page < MENU_SHEET) { g_page = page; return; }
    g_visit = 0;
    if (page != MENU_SHEET) g_under = MENU_MAIN;
    if ((page == MENU_SERIES || page == MENU_TABLE) && g_c && g_c->cup) page = g_c->cup->state == SERIES_PLAN ? MENU_SERIES : MENU_TABLE, g_pick = 0; else if (page != MENU_TRACK && page != MENU_CAR) g_pick = 0;
    if (page == MENU_MISSION && !(g_c && g_c->career && g_c->career->now)) page = MENU_CAREER;
    if (page == MENU_MISSION) g_mission = g_c->career->now, take_task(1); else if (page == MENU_SERIES || page == MENU_TABLE) take_task(0), plan_ready(), take_cup(1); else if (g_pick) ; else if (page >= 0 && page < MENU_PAUSE && page != MENU_OPTIONS && !(page >= MENU_GRAPHICS && page <= MENU_SETUP) && g_c) take_task(0), take_cup(0);
    if (page == MENU_SHEET && !pages_top()) page = MENU_MAIN;
    if (page < MENU_PAUSE && page != MENU_SHEET && page >= 0 && g_c) menu_take(0), pages_clear();
    g_page = page;
    if (page == MENU_PAUSE || page == MENU_RESULT || page == MENU_TABLE) g_row[page] = 0; else if (page == MENU_RACE) g_row[page] = R_GO;
}

/* ---- the shop, for who wants to earn the cars and tracks: the switch is on the player's page */
static int g_sure, g_poor;                               /* asked once already; the money does not do */
static int points(void) { return g_c->career ? career_points(g_c->career) : 0; }
static int price(int kind, int i) { return kind == PROFILE_CAR ? g_car[i].own < 0 ? -1 : profile_price(kind, g_front.car[g_car[i].own].score) : g_front.track[i].way || g_front.track[i].scenery > 6 ? -1 : profile_price(kind, g_front.track[i].metres); }
static const char *thing(int kind, int i) { static char t[48]; if (kind == PROFILE_CAR) return g_car[i].code + (g_car[i].code[0] == '@'); snprintf(t, sizeof t, "%s-%d", g_front.track[i].place, g_front.track[i].number); return t; }
static char g_rented[32];                                /* this car, for one race */
static int may(int kind, int i) { return !g_c->who || (kind == PROFILE_CAR && i >= 0 && g_rented[0] && !strcmp(g_rented, g_car[i].code)) || i < 0 || price(kind, i) <= 0 || profile_may(g_c->who, kind, thing(kind, i), NULL); }
static const char *offer(int kind, int i)                /* what the button says */
{
    static char t[64];
    if (may(kind, i)) return T(2);
    snprintf(t, sizeof t, g_poor ? "Costs %d, you have %d" : g_sure ? "Sure? %d of %d" : "Buy for %d (%d)", price(kind, i), profile_money(g_c->who, points()));
    return t;
}
static int buy(int kind, int i)
{
    if (!g_sure) { g_poor = profile_money(g_c->who, points()) < price(kind, i), g_sure = !g_poor; return MENU_STAY; }
    g_sure = 0, g_poor = profile_buy(g_c->who, kind, thing(kind, i), NULL, kind == PROFILE_CAR ? g_front.car[g_car[i].own].score : g_front.track[i].metres, points()) != PROFILE_OK;
    return g_poor ? MENU_STAY : MENU_CHANGED;
}

/* The original's filter of the two long lists: all, bought, or what the money does for. One that would show nothing is passed over */
enum { SHOW_ALL, SHOW_BOUGHT, SHOW_OPEN, SHOWS };
#define LISTED 10                                        /* lines of these two lists: the filter's signs stand above them */
static int items(int kind) { return kind == PROFILE_CAR ? g_ncars : g_front.ntracks; }
static int chosen(int kind) { return kind == PROFILE_CAR ? car_now() : track_now(); }
static void take(int kind, int i) { if (kind == PROFILE_CAR) set_car(i); else set_track(i); }
static int kin(int kind, int i, int k) { return kind == PROFILE_CAR ? same_group(i, k) : g_front.track[i].scenery == g_front.track[k].scenery; }
static int passes(int kind, int i, int how) { return how == SHOW_ALL || (how == SHOW_BOUGHT ? may(kind, i) : !may(kind, i) && price(kind, i) <= profile_money(g_c->who, points())); }
static int any(int kind, int how) { int i; for (i = 0; i < items(kind); i++) if (passes(kind, i, how)) return 1; return 0; }
static int *wanted(int kind) { return &g_c->extra[kind == PROFILE_CAR ? EXTRA_CARS : EXTRA_TRACKS]; }
static int shown_how(int kind) { const int how = *wanted(kind); return how > SHOW_ALL && how < SHOWS && any(kind, how) ? how : SHOW_ALL; }
static void show_only(int kind, int how)                 /* what is chosen stays if it may, else the first of its group or of all */
{
    int i, now, to = -1;
    if (!any(kind, how)) return;
    *wanted(kind) = how, now = chosen(kind);
    if (passes(kind, now, how)) return;
    for (i = 0; i < items(kind); i++) if (passes(kind, i, how)) { if (kin(kind, i, now)) { to = i; break; } if (to < 0) to = i; }
    take(kind, to);
}

/* rims and vinyls: what there is for this car, and what is being looked at */
static struct { char car[32], now[2][FOLDER_NAME]; folders all[2]; } g_dress; static const int g_part[2] = {PROFILE_RIM, PROFILE_VINYL};
static SDL_EnumerationResult SDLCALL a_vinyl(void *into, const char *dir, const char *name)
{
    char s[64]; const char *dot = strrchr(name, '.');
    if (!dot || SDL_strcasecmp(dot, ".ptx") || dot - name >= FOLDER_NAME) return SDL_ENUM_CONTINUE;
    snprintf(s, sizeof s, "%.*s", (int)(dot - name), name);
    return folders_one(into, dir, s);
}
static void dress(void)                                  /* after another car */
{
    char dir[420], folder[32]; const profile_car *p; const int own = g_c->car[0] == '@';
    if (!g_c->who || !strcmp(g_dress.car, g_c->car)) return;
    snprintf(g_dress.car, sizeof g_dress.car, "%s", g_c->car), SDL_free(g_dress.all[1].name), memset(&g_dress.all[1], 0, sizeof g_dress.all[1]), g_dress.now[0][0] = g_dress.now[1][0] = 0;
    if (!own) return;
    if (!g_dress.all[0].name) g_dress.all[0] = folders_of(g_game, "3DFelgen");
    snprintf(dir, sizeof dir, "%s/Autos/%s/textures_PC/Vinyls", g_game, wr2_car_folder(g_c->car + 1, folder));
    if (!SDL_GetPathInfo(dir, NULL)) snprintf(dir, sizeof dir, "%s/DLC1/Autos/%s/textures_PC/Vinyls", g_game, folder);
    if (SDL_GetPathInfo(dir, NULL)) { SDL_EnumerateDirectory(dir, a_vinyl, &g_dress.all[1]); if (g_dress.all[1].n) SDL_qsort(g_dress.all[1].name, (size_t)g_dress.all[1].n, FOLDER_NAME, folders_by_name); }
    if ((p = profile_car_of(g_c->who, g_c->car + 1))) snprintf(g_dress.now[0], FOLDER_NAME, "%.31s", p->rim), snprintf(g_dress.now[1], FOLDER_NAME, "%.31s", p->vinyl);
}
static int fits(int i) { return !g_dress.now[i][0] || profile_may(g_c->who, g_part[i], g_c->car + 1, g_dress.now[i]); }
static void change(int i, int by)                        /* the next one is put on; for good if it is theirs */
{
    int k; const folders *f = &g_dress.all[i];
    dress();
    if (!g_c->who || g_c->car[0] != '@' || !f->n) return;
    for (k = f->n - 1; k >= 0 && SDL_strcasecmp(f->name[k], g_dress.now[i]); k--) ;
    k = (k + 1 + by + f->n + 1) % (f->n + 1) - 1, snprintf(g_dress.now[i], FOLDER_NAME, "%s", k < 0 ? "" : f->name[k]);
    if (fits(i)) profile_choose(g_c->who, g_part[i], g_c->car + 1, g_dress.now[i]);
}
static const char *dressed(int i)
{
    static char t[2][64]; char *a; const int n = g_dress.all[i].n;
    if (!g_c->who || g_c->car[0] != '@' || !n) return "-";
    snprintf(t[i], sizeof t[i], "%s%s", !g_dress.now[i][0] ? "Own" : g_dress.now[i], fits(i) ? "" : " (100)");
    for (a = t[i]; *a; a++) if (*a == '_') *a = ' ';
    return t[i];
}

/* the sign of who made the rim or the vinyl that is looked at, from the folder Logos beside FrontEnd: a rim's by its name, a vinyl's as
 * VinylsLogoList.txt ("vinyl,maker") says, else the game's picture for an unknown one. With nothing put on: the sign of rims or vinyls */
static const char *logo_of(int i)
{
    static char was[2][FOLDER_NAME], path[2][48]; char who[FOLDER_NAME], full[420], *list, *a; const char *name = g_dress.now[i]; const size_t n = strlen(name);
    if (!n) return i ? "Logos/Vinyls.tga" : "Logos/Rims.tga";
    if (!strcmp(was[i], name)) return path[i];
    snprintf(was[i], sizeof was[i], "%s", name), snprintf(who, sizeof who, "%s", i ? "" : name);
    if (i) {
        snprintf(full, sizeof full, "%s/Logos/VinylsLogoList.txt", g_game);
        for (list = SDL_LoadFile(full, NULL), a = list; a && *a; a += strcspn(a, "\n"), a += *a == '\n')
            if (!SDL_strncasecmp(a, name, n) && a[n] == ',') { snprintf(who, sizeof who, "%.*s", (int)strcspn(a + n + 1, "\r\n"), a + n + 1); break; }
        SDL_free(list);
    }
    snprintf(path[i], sizeof path[i], "../../Logos/%.30s.tga", who), snprintf(full, sizeof full, "%s/FrontEnd/Daten/%s", g_game, path[i]);
    if (!who[0] || strlen(who) > 30 || strpbrk(who, "/\\.") || !SDL_GetPathInfo(full, NULL)) snprintf(path[i], sizeof path[i], "../../Logos/%s.tga", i ? "DefVinyl" : "DefRim");
    return path[i];
}

/* the car chosen, turning on its own. It is read from its files, so not while the player still runs through the list */
static void stage(float x, float y, float w, float h)
{
    static const float c[4] = {1, 1, 1, 1}; const Uint64 now = SDL_GetTicks(); static char worn[96]; char wears[96] = "";
    if (g_c->who) dress(), snprintf(wears, sizeof wears, "%d %s/%s/%s", g_c->who->plate, g_c->who->plate_text, g_dress.now[0], g_dress.now[1]), wr2_dress(g_dress.now[0], g_dress.now[1], 0), wr2_plate(g_c->who->plate, g_c->who->plate_text);
    if (g_c->car[0] && (SDL_strcasecmp(g_shown, g_c->car) || g_shown_paint != g_c->paint || strcmp(worn, wears))) {
        static car it; char why[300]; const int first = g_shown_paint < 0;
        if (!first && now - g_since < 150 && (SDL_strcasecmp(g_shown, g_c->car) || strcmp(worn, wears))) goto turn;
        memset(&it, 0, sizeof it), snprintf(worn, sizeof worn, "%s", wears), snprintf(g_shown, sizeof g_shown, "%s", g_c->car), g_shown_paint = g_c->paint, g_there = 0;
        if (g_c->car[0] == '@' ? wr2_load_car(g_game, g_c->car + 1, g_c->paint, &it, why, sizeof why) : nice2_load_car(g_nice, g_c->car, g_c->paint, &it, why, sizeof why)) g_paints = SDL_max(it.npaints, 1), g_there = draw_stage(&it);
        else fprintf(stderr, "%s\n", why), g_paints = 1;
        car_free(&it);
        if (first) g_turning = SDL_GetTicks();
    }
turn:
    if (!g_there || SDL_strcasecmp(g_shown, g_c->car)) return;
    if (g_page == MENU_PLAYER) draw_stage_from(360 + 25 * sinf((SDL_GetTicks() - g_turning) * .0006f), 4);       /* its plate shall be seen */
    else draw_stage_from(fmodf(215 + (SDL_GetTicks() - g_turning) * .02f, 360), 9);
    quad(DRAW_STAGE, x, y, w, h, 0, 0, 1, 1, c, c), spot(x, y, w, h, A_PAINT);
}
void menu_paint(int by) { if (g_paints > 0) g_c->paint = (g_c->paint % g_paints + by + g_paints) % g_paints; }
static void paint(int by) { if (g_paints > 0) g_c->paint = (g_c->paint % g_paints + by + g_paints) % g_paints; }

/* ---- pages */
enum { G_FULL, G_LOOK, G_INNER, G_RAYS, G_LAMPS, G_GRASS, G_FINE, G_EFFECTS, G_EYES, G_SURF, G_TREES, G_CITY, G_ALIVE, G_TUNNELS, G_ROCK, G_LAND, G_FILTER, G_SCENIC, G_BLUR, G_GLASS, G_FLAMES, GRAPHICS_ROWS };
static const char *const g_day[3] = {"Tunnel lights", "Light on dark rock", "Far horizon, mood"};      /* as DAY_... of draw.h; N.I.C.E. 1 */
static const struct { const char *name; int row, bits; } g_switch[] = {{"Car lamps", G_LAMPS, LOOK_LAMPS}, {"Grass", G_GRASS, LOOK_GRASS}, {"Fine textures", G_FINE, LOOK_FINE | LOOK_RELIEF}, {"Smoke and fire", G_EFFECTS, LOOK_CRASH}, {"Eyes adapt", G_EYES, LOOK_EYES}, {"Surf on beaches", G_SURF, LOOK_SURF}, {"Full trees", G_TREES, LOOK_TREES}, {"City lights", G_CITY, LOOK_CITY}, {"Sand and boats", G_ALIVE, LOOK_ALIVE}};
enum { O_EASE, O_GEARS, O_STRENGTH, O_DAMAGE, O_FRAIL, O_ARMS, O_ALIKE, O_NITRO, O_THINGS, O_SLICK, O_PLAYER, O_CONTROLS, O_STEERING, O_DISPLAY, O_GRAPHICS, O_SOUND, O_AROUND, O_ENGINES, O_MUSIC, O_TUNES, O_MENU, OPTION_ROWS };
enum { D_VIEW, D_CAMERA, D_DIALS, D_ARROWS, D_MAP, D_IDEAL, D_GHOST, D_GAP, D_MIRROR, D_MILES, D_TRICKS, D_LIGHT, D_OFF, DISPLAY_ROWS };
enum { S_AID, S_TRACTION, S_PLUS, S_RUMBLE, S_FORCE, S_TURN, S_HELPED, S_STICK, S_KEYS, S_STANDARD, STEERING_ROWS };
enum { Y_NAME, Y_TEXT, Y_PLATE, Y_BODY /* one of the menu's drivers */, Y_NAMES, Y_LOCK, Y_STATS, PLAYER_ROWS };
#define BODIES 10
#define CONTROL_ROWS (DO_COUNT + 1)                      /* the device, then what it does */
static int g_device; static const char *const g_devices[BY_COUNT] = {"Keyboard", "Keyboard 2", "Gamepad", "Wheel"}, *const g_does[DO_COUNT] = {"Left", "Right", "Accelerate", "Brake", "Handbrake", "Nitro", "Gear up", "Gear down", "Next view", "Look back", "Back on road", "Pause", "Horn", "Flash lights", "Indicate left", "Indicate right", "Warning lights", "Fire", "Next weapon", "Weapon before"};
static const int g_main[] = {-1, -2, 9 /* career */, 8 /* championship */, 57 /* single race */, 128 /* joyride */, 466 /* multiplayer */, -3, 803 /* replay */, 0 /* records: ours */, -4, 5 /* options */, 845 /* exit */}, g_pause[] = {28 /* continue */, 803, 20 /* restart */, 0 /* photo mode: ours */, 5, -1 /* set-up: ours */, 21 /* retire */};
enum { P_ON, P_WATCH, P_AGAIN, P_PHOTO, P_OPTIONS, P_SETUP, P_RETIRE, PAUSE_ROWS };
enum { M_AGAIN /* ours: straight onto the road */, M_ANY, M_CAREER, M_SERIES, M_RACE, M_JOYRIDE, M_LAN, M_NICE /* ours: the careers of the two older games */, M_FILMS, M_RECORDS, M_MEDIA /* ours: films and music */, M_OPTIONS, M_EXIT, MAIN_ROWS };
static const float g_main_y[] = {88, 112, 142, 166, 190, 214, 238, 262, 292, 316, 340, 370, 394}, g_pause_y[] = {108, 144, 180, 216, 252, 288, 332};
/* the plan of a championship: what holds for all of it, its races, then what to do */
enum { C_CAR, C_PAINT, C_SETUP, C_RIVALS, C_LIGHT, C_RAIN, C_LAPS, C_POINTS, C_GRID, C_RACES };
enum { E_PLAIN = SETS, E_AGAIN, SETUP_ROWS };           /* the set-up: its parts, as built, in the pause straight onto the road again */
static int g_setup_from;
enum { W_ON, W_END, TABLE_ROWS };
static int plan_rows(void) { return C_RACES + g_c->cup->n + 3 /* another race, all by lot, go */; }
static int pauses(int i) { return !g_c->lan || i == P_ON || i == P_OPTIONS || i == P_RETIRE; }          /* a race between computers has no start to go back to */
static int rows(void) { return g_page == MENU_MAIN ? MAIN_ROWS : g_page == MENU_PAUSE ? PAUSE_ROWS : g_page == MENU_FILMS ? g_c->nfilms : g_page == MENU_RECORDS ? g_c->nrecords : g_page == MENU_RACE ? RACE_ROWS : g_page == MENU_OPTIONS ? OPTION_ROWS : g_page == MENU_GRAPHICS ? GRAPHICS_ROWS : g_page == MENU_DISPLAY ? DISPLAY_ROWS : g_page == MENU_CONTROLS ? CONTROL_ROWS : g_page == MENU_STEERING ? STEERING_ROWS : g_page == MENU_PLAYER ? PLAYER_ROWS : g_page == MENU_RESULT ? 4 : g_page == MENU_SETUP ? SETUP_ROWS - (g_setup_from != MENU_PAUSE || g_c->task) : g_page == MENU_SERIES ? plan_rows() : g_page == MENU_TABLE ? TABLE_ROWS : 0; }

/* the frame of all pages but the first look: circle, headline, what the two buttons do */
static void frame(const char *head, const char *icon, const char *ok, int scene, const char *behind)
{
    const float wide = g_w / g_scale, blue[4] = {0, 1, 2, 1}, grey[4] = {1.5f, 1.5f, 1.5f, 1};
    box(-g_left / g_scale, 0, wide, 480, 0, 0, 0, scene ? 128.f : 255.f);
    if (g_skinned) behind_all(scene ? .7f : 1); else sheet("BGround/BG.tga", scene ? .7f : 1);
    if (behind) sheet(behind, g_skinned ? .5f : 1);      /* see-through */
    if (g_skinned) { const float c[4] = {1, 1, 1, 1}; const int n = piece(SKIN_TITLEBAR); if (n) quad(n, 440, 44, 250, 42, 0, 0, 1, 1, c, c); }
    if (icon[0] && !g_skinned) image(icon, 168, 50, 140, 140, 255, 255, 255, 255);
    text2(head, 440, 48, 250, 36, MIDDLE, 1.4f, g_skinned ? g_tint[SKIN_HEAD] : grey, g_skinned ? g_tint[SKIN_HEAD] : blue);
    image("PCSystem/Backspace.tga", 156, 422, 20, 20, 255, 255, 255, 255), text(T(3), 180, 422, 150, 20, LEFT, .8f, 128), spot(150, 416, 130, 32, A_BACK);
    text(ok, 484, 422, 150, 20, RIGHT, .8f, 128), image("PCSystem/Return.tga", 644, 422, 20, 20, 255, 255, 255, 255), spot(540, 416, 130, 32, A_OK);
}
static void bar_of(float x, float y, float w, float h)
{
    const float c[4] = {1, 1, 1, 1}; const int n = piece(SKIN_BAR);
    if (n) quad(n, x - 4, y - 1, w + 12, h + 2, 0, 0, 1, 1, c, c); else image("BGround/Bar.tga", x, y, w, h, 128, 0, 0, 255);
}
static void bar(float x, float y, float w) { bar_of(x, y, w, 24); }
static float g_big = 1;                                  /* smaller where the lines of the right column stand close */
static void choice(const char *s, float y, int row)      /* a line of the right column */
{
    const int now = g_row[g_page] == row;
    if (now) bar(470, y, 190);
    text(s, 480, y, 170, 24, MIDDLE, g_big, now ? 255.f : 128.f), spot(470, y, 190, 24, A_ROW + row);
}
static float g_letters = 1, g_high = 24;                 /* a page with many lines makes them smaller, and the bar no higher than a line */
static void value(const char *label, const char *s, float y, int row)                         /* ... and what it stands at, on the left: always room between the two */
{
    const int now = g_row[g_page] == row; const float top = y + 12 - g_high / 2, mark = SDL_min(16, g_high - 2);
    if (now) bar_of(154, top, 290, g_high), image("Navigation/ALeft1.tga", 306, y + 12 - mark / 2, mark, mark, 255, 255, 255, 255), image("Navigation/ARight1.tga", 440 - mark, y + 12 - mark / 2, mark, mark, 255, 255, 255, 255), spot(300, top, 26, g_high, A_LEFT), spot(420, top, 26, g_high, A_RIGHT);
    text(label, 160, y, 134, 24, LEFT, .8f * g_letters, now ? 255.f : 104.f), text(s, 328, y, 90, 24, MIDDLE, .82f * g_letters, now ? 255.f : 128.f);
}
static int plan_laps(void) { const series *q = g_c->cup; int i, l = 0; for (i = 0; i < q->n; i++) if (q->race[i].laps) { if (l && l != q->race[i].laps) return 0; l = q->race[i].laps; } return l; }      /* of all races, 0 = not the same */
static const char *const g_medals[] = {"Buttons/MarkGold.tga", "Buttons/MarkSilver.tga", "Buttons/MarkBronze.tga"};
static void fact(const char *label, const char *s, float y) { text(label, 190, y, 126, 24, LEFT, .8f, 128), text(s, 320, y, 116, 24, RIGHT, .8f, 192); }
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
static const char *rain(void) { static const char *const n[] = {"Dry", "Light", "Heavy", "Changing", "Coming", "Clearing", "Snow", "Fog"}; return n[SDL_clamp(g_c->rain, 0, WEATHER_RAINS - 1)]; }
static const char *light(void) { static const char *const n[] = {"Morning", "Day", "Evening", "Night"}; return n[SDL_clamp(g_c->weather, 1, 4) - 1]; }

static void way_map(int i, float x, float y, float size)  /* the gates from above, joined; north is up as on the game's own maps */
{
    static race_gate g[GATES]; static int of = -1, n; float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}, k, at[2], to[2], gold; int j, m, s;
    if (of != i) of = i, n = gates_way(g_game, front_scenery[g_front.track[i].scenery], g_front.track[i].number, g, &gold);
    for (j = 0; j < n; j++) for (m = 0; m < 2; m++) lo[m] = SDL_min(lo[m], g[j].pos[2 * m]), hi[m] = SDL_max(hi[m], g[j].pos[2 * m]);
    if (n < 2) return;
    k = (size - 24) / SDL_max(SDL_max(hi[0] - lo[0], hi[1] - lo[1]), 1);
#define ON_MAP(q, o) (o[0] = x + size / 2 + (q[0] - (lo[0] + hi[0]) / 2) * k, o[1] = y + size / 2 - (q[2] - (lo[1] + hi[1]) / 2) * k)
    box(x, y, size, size, 0, 0, 0, 90);
    for (j = 0; j + 1 < n; j++) for (ON_MAP(g[j].pos, at), ON_MAP(g[j + 1].pos, to), s = (int)(hypotf(to[0] - at[0], to[1] - at[1]) / 3) + 1, m = 0; m < s; m++) box(at[0] + (to[0] - at[0]) * m / s - .75f, at[1] + (to[1] - at[1]) * m / s - .75f, 1.5f, 1.5f, 200, 200, 200, 170);
    for (j = n - 1; j >= 0; j--) ON_MAP(g[j].pos, at), box(at[0] - 3, at[1] - 3, 6, 6, j ? 255.f : 60.f, j == n - 1 ? 60.f : j ? 190.f : 220.f, 60, 255);
}
static void line_map(int i, float x, float y, float size)
{
    static float p[700][2]; static int of = -1, n; float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}, k; int j, m, q, s;
    if (of != i) of = i, n = world_line(g_nice, g_front.track[i].place, g_front.track[i].number, p, 700, &g_front.track[i].metres);
    if (n < 2) return;
    for (j = 0; j < n; j++) for (m = 0; m < 2; m++) lo[m] = SDL_min(lo[m], p[j][m]), hi[m] = SDL_max(hi[m], p[j][m]);
    k = (size - 28) / SDL_max(SDL_max(hi[0] - lo[0], hi[1] - lo[1]), 1);
#define AT(j, m) (m ? y + size / 2 - (p[(j) % n][1] - (lo[1] + hi[1]) / 2) * k : x + size / 2 + (p[(j) % n][0] - (lo[0] + hi[0]) / 2) * k)
    box(x, y, size, size, 0, 0, 0, 90);
    for (q = 0; q < 2; q++) for (j = 0; j < n; j++) {    /* dark below, light above */
        const float a = AT(j, 0), b = AT(j, 1), c = AT(j + 1, 0) - a, d = AT(j + 1, 1) - b, w = q ? 2.4f : 4.4f;
        for (s = (int)(hypotf(c, d) / 1.5f) + 1, m = 0; m < s; m++) box(a + c * m / s - w / 2, b + d * m / s - w / 2, w, w, q ? 235.f : 20.f, q ? 235.f : 20.f, q ? 235.f : 20.f, 255);
    }
    for (j = 0; j < SDL_min(n, 1 + n / 24); j++) box(AT(j, 0) - 1.6f, AT(j, 1) - 1.6f, 3.2f, 3.2f, 90, 225, 90, 255);         /* the way it goes */
    box(AT(0, 0) - 3.5f, AT(0, 1) - 3.5f, 7, 7, 60, 220, 60, 255);
#undef AT
}
static void small_map(const series_race *r, float x, float y, float size)
{
    int k;
    for (k = 0; k < g_front.ntracks; k++) if (!g_front.track[k].way && g_front.track[k].number == r->track && !SDL_strcasecmp(g_front.track[k].place, r->scenery)) { if (g_front.track[k].scenery > 6) line_map(k, x, y, size); else image(g_front.track[k].map, x, y, size, size, 255, 255, 255, 255); return; }
}
static const char *flag_of(const char *folder)
{
    static const char *const f[][2] = {{"Arizona", "flagusa"}, {"Germany", "flaggermany"}, {"Deutschl", "flaggermany"}, {"Hawaii", "FlagHawaii"}, {"Italien", "FlagItaly"}, {"Egypt", "FlagEgypt"}, {"N1Egypt", "FlagEgypt"}}; int i;
    for (i = 0; i < (int)SDL_arraysize(f); i++) if (!SDL_strcasecmp(f[i][0], folder)) return f[i][1];
    return NULL;
}
/* the three signs of the filter where the original has them, and its word for the one in force beside the key of it */
static void filter_signs(int kind, int how)
{
    static const char *const sign[SHOWS] = {"Navigation/Filter1.tga", "Navigation/Filter2.tga", "Navigation/Filter3.tga"}; static const int word[SHOWS] = {29, 31, 30}; int i; char t[64];
    for (i = 0; i < SHOWS; i++) {
        const float x = 574 + 24.f * i;
        if (i == how) box(x - 2, 126, 20, 20, 255, 255, 255, 90);
        image(sign[i], x, 128, 16, 16, 255, 255, 255, 255), spot(x - 4, 124, 24, 24, A_SHOW + i);
        if (!any(kind, i)) image("Navigation/NoFilter.tga", x - 2, 126, 20, 20, 255, 255, 255, 255);
    }
    snprintf(t, sizeof t, "F: %s", T(word[how])), text(t, 320, 422, 150, 20, MIDDLE, .8f, 128), spot(320, 416, 150, 32, A_FILTER);
}
/* the right column of the two pages: what the filter lets through of this group, and what is chosen in any case */
static void long_list(int kind, const char *group)
{
    const int how = shown_how(kind), now = chosen(kind); int i, first = now, end, n = 0, at = 0, top, line = 0; char t[64];
    while (first > 0 && kin(kind, first - 1, now)) first--;
    for (end = first; end < items(kind) && kin(kind, end, now); end++) if (end == now || passes(kind, end, how)) { if (end == now) at = n; n++; }
    head_of_list(group, n), filter_signs(kind, how);
    top = SDL_min(at - LISTED / 2, n - LISTED), top = SDL_max(top, 0);
    for (i = first, n = 0; i < end && line < LISTED; i++) {
        if ((i != now && !passes(kind, i, how)) || n++ < top) continue;
        const float y = 148 + 24.f * line++;
        if (i == now) bar(470, y, 190);
        text(kind == PROFILE_CAR ? g_car[i].title : track_name(i, t, sizeof t), 480, y, 170, 24, MIDDLE, 1, i == now ? 255.f : may(kind, i) ? 128.f : 64.f), spot(470, y, 190, 24, A_ROW + i);
    }
}
static void page_track(int scene)
{
    static const char *const behind[] = {"", "Italy", "Egypt", "Hawaii", "Miami", "Testcenter", "HHeimRing"}, *const flag[] = {"", "FlagItaly", "FlagEgypt", "FlagHawaii", "flagusa", "flaggermany", "flaggermany"};
    char a[64], b[64], t[64]; const int now = track_now(), s = scenery_now();
    if (s < 7) snprintf(a, sizeof a, "sceneries/BG_%s.tga", behind[s]), snprintf(b, sizeof b, "sceneries/%s.tga", flag[s]);
    else { const char *f = flag_of(g_land[s - 7].folder); if (f) snprintf(b, sizeof b, "sceneries/%s.tga", f); else if (flag_draw(g_land[s - 7].folder, NULL)) snprintf(b, sizeof b, "flag:%s", g_land[s - 7].folder); else snprintf(b, sizeof b, "Logos/Drive.tga"); }
    frame(T(12), b, offer(PROFILE_TRACK, now), scene, s < 7 ? a : NULL);
    long_list(PROFILE_TRACK, scenery_name(s));
    if (g_front.track[now].way) way_map(now, 196, 170, 232); else if (s > 6) line_map(now, 196, 170, 232); else image(g_front.track[now].map, 196, 170, 232, 232, 255, 255, 255, 255);
    if (g_front.track[now].direction == 1 || g_front.track[now].direction == 2) image(g_front.track[now].direction == 1 ? "TrackMaps/Direction1.tga" : "TrackMaps/Direction2.tga", 372, 136, 64, 64, 255, 255, 255, 255);
    snprintf(t, sizeof t, "%d m", g_front.track[now].metres), text(t, 316, 110, 120, 24, RIGHT, 1, 192);
    text(track_name(now, t, sizeof t), 316, 84, 120, 24, RIGHT, 1, 255);
}
static void page_car(int scene)
{
    const int now = car_now(); char t[64]; const char *kmh = T(203); float y = 266;
    frame(T(13), "Logos/Car.tga", g_ncars ? offer(PROFILE_CAR, now) : T(2), scene, NULL);
    if (!g_ncars) return;
    long_list(PROFILE_CAR, g_car[now].group);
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
        FACT(T(170), "%d %s", g_c->miles ? (int)(c->top * .621371f + .5f) : c->top, g_c->miles ? "mph" : kmh);
    }
}
static const char *set_up_as(void) { setup s; if (!g_c->book) return "-"; s = setup_of(g_c->book, g_c->car); return setup_plain(&s) ? "As built" : "Own"; }
/* the picture of a kind of race, numbered as the rows of the original's RaceModeDB */
static const char *race_icon(int mode)
{
    static const char *const icon[13] = {NULL, "RaceModes/SingleRace.tga", "RaceModes/Training.tga", "RaceModes/Waypoint.tga", "RaceModes/Waypoint.tga", "RaceModes/Waypoint.tga", NULL, "RaceModes/MissionRace.tga", NULL, "RaceModes/Waypoint.tga", NULL, "RaceModes/MissionTime.tga", "RaceModes/MissionMetre.tga"};
    return mode >= 0 && mode < 13 && icon[mode] ? icon[mode] : "Logos/Drive.tga";
}
static void page_race(int scene)
{
    char t[64]; const int k = track_now();
    if (g_c->knock == RACE_RUSH && !rush_here() && !g_visit) g_c->knock = RACE_LAPS;
    const int part = g_row[MENU_RACE] == R_RIMS ? 0 : g_row[MENU_RACE] == R_VINYL ? 1 : -1;          /* on these two lines the head shows the maker's sign */
    frame(T(g_c->way ? 544 : g_c->laps ? 57 : 128), part >= 0 && g_c->who && g_c->car[0] == '@' ? (dress(), logo_of(part)) : race_icon(g_c->way ? 3 : !g_c->laps ? 0 : !g_c->rivals ? 2 : g_c->knock == RACE_KNOCK ? 7 : 1), T(2), scene, NULL);
    text(track_name(k, t, sizeof t), 316, 84, 120, 24, RIGHT, 1, 192), text(g_ncars ? g_car[car_now()].title : "", 316, 110, 120, 24, RIGHT, 1, 192);
    {
        const int race = g_c->laps && !g_c->way, others = !g_c->way ? g_c->rivals : 0, knock = race && g_c->knock == RACE_KNOCK && others, free_ = race && others && g_c->knock >= RACE_DEATH; static const char *const kinds[RACE_KINDS] = {"Laps", "Knock-out", "Fox: escape", "Fox: hunt", "Death match", "Rush hour"}; int r = 0; char how[32];
        stage(170, 122, 280, 104), g_letters = .8f, g_high = 17.6f, g_big = .92f, snprintf(t, sizeof t, "%d/%d", g_c->paint + 1, SDL_max(g_paints, 1));
#define SET(label, now, row) (value(label, now, 220 + 17.6f * r, row), choice(label, 96 + 24.6f * r, row), r++)
        SET("Colour", t, R_PAINT), SET("Rims", dressed(0), R_RIMS), SET("Vinyl", dressed(1), R_VINYL), SET("Set-up", set_up_as(), R_SETUP), SET("Race type", !race || g_visit ? "-" : kinds[race && others ? g_c->knock : 0], R_KIND), snprintf(t, sizeof t, others && g_nice[0] && g_c->others ? "%d %s" : "%d", others, g_c->others == 1 ? "N.I.C.E. 2" : "Mixed"), SET(T(26), t, R_RIVALS), strength(how, sizeof how), SET(T(214), how, R_STRENGTH);
        snprintf(t, sizeof t, race && !free_ ? "%d" : "-", knock ? others : g_c->laps), SET(T(81), t, R_LAPS), SET("Light", light(), R_LIGHT), SET("Weather", rain(), R_RAIN), SET(T(1057), T(g_c->traffic <= 0 || g_visit ? 134 : g_c->traffic <= 40 ? 1058 : g_c->traffic <= 70 ? 362 : 1059), R_TRAFFIC), choice(g_visit ? "OK" : T(14), 96 + 24.6f * r + 6, R_GO), g_letters = g_big = 1, g_high = 24;
#undef SET
    }
}
#define SHOWN 12                                         /* a longer page rolls */
static void option(const char *label, const char *now, int row_)
{
    const int n = SDL_min(rows(), SHOWN), from = SDL_clamp(g_row[g_page] - SHOWN / 2, 0, rows() - n), row = row_ - from;
    if (row < 0 || row >= n) return;
    g_letters = n > 9 ? .9f : 1, g_high = n > 9 ? 19.4f : 22, value(label, now, 183 + g_high * row, row_), g_letters = 1, g_high = 24, choice(label, 98 + 26.f * row, row_);
    if (!row && from) text("...", 480, 78, 170, 20, MIDDLE, .8f, 144);
    if (row == n - 1 && row_ < rows() - 1) text("...", 480, 98 + 26.f * n - 8, 170, 20, MIDDLE, .8f, 144);
}
static const char *tunes(void)
{
    const int w = g_c->tunes & music_found();
    return !music_found() ? "-" : w == music_found() && (w & (w - 1)) ? "All" : w == MUSIC_NICE2 ? "N.I.C.E. 2" : w == MUSIC_NICE1 ? "N.I.C.E. 1" : w == MUSIC_OWN ? "MyMusic" : "WR 2";
}
static void turn_tunes(int by)                           /* only what is there */
{
    int can[5], n = 0, i, now = 0; const int there = music_found();
    for (i = 1; i < MUSIC_ALL; i <<= 1) if (there & i) can[n++] = i;
    if (n > 1) can[n++] = MUSIC_ALL;
    for (i = 0; i < n; i++) if ((can[i] & there) == (g_c->tunes & there)) now = i;
    if (n) g_c->tunes = can[(now + by + n) % n], music_choose(g_c->tunes);
}
static void page_options(int scene)
{
    char t[64];
    frame(T(5), "Logos/GameControl.tga", T(2), scene, NULL);
    option("Driving", g_c->ease < 25 ? T(217) : g_c->ease < 75 ? "50 %" : T(218), O_EASE), option("Gearbox", g_c->gears == 2 ? "Manual + reverse" : g_c->gears ? "Manual" : "Automatic", O_GEARS), strength(t, sizeof t), option(T(214), t, O_STRENGTH);
    option(T(784), g_c->damage == 2 ? "Strong" : g_c->damage ? "Original" : "Off", O_DAMAGE), option("N.I.C.E. damage", g_c->frail ? "On" : "Off", O_FRAIL), option("Weapons", g_c->arms ? "On" : "Off", O_ARMS), option("Opponents' cars", g_c->alike ? "Same class" : "As fast", O_ALIKE), snprintf(t, sizeof t, "%d %%", g_c->nitro), option(T(1060), g_c->nitro ? t : "Off", O_NITRO);
    option("Track objects", g_c->things ? "On" : "Off", O_THINGS), option("Wet, icy road", g_c->slick ? "Slippery" : "As dry", O_SLICK);
    option("Player", "...", O_PLAYER), option("Controls", "...", O_CONTROLS), option("Aids, steering", "...", O_STEERING), option("Display", "...", O_DISPLAY), option("Graphics", "...", O_GRAPHICS);
    snprintf(t, sizeof t, "%d %%", g_c->sound), option(T(372), t, O_SOUND), snprintf(t, sizeof t, "%d %%", 100 - SDL_clamp(g_c->extra[EXTRA_QUIET], 0, 100)), option("Surroundings", t, O_AROUND), option("N.I.C.E. engines", g_c->engines ? "Own" : "World Racing 2", O_ENGINES), snprintf(t, sizeof t, "%d %%", g_c->music), option(T(373), g_c->music ? t : "Off", O_MUSIC), option(T(779), tunes(), O_TUNES), option("Extras", "...", O_MENU);
}
static void plate_of(const profile *p, float x, float y)   /* the number plate as a picture, with its text */
{
    static const float black[4] = {0, 0, 0, 1}; char t[32]; const int n = SDL_clamp(p->plate, 1, 12);
    snprintf(t, sizeof t, n < 6 ? "Plates/Plate%02d.tga" : "Plates/plate%02d.tga", n);
    if (!picture(t)) return;
    image(t, x, y, 150, 38, 255, 255, 255, 255), text2(p->plate_text, x + (n == 1 ? 36 : 27), y + 7, n == 1 ? 88.f : 97.f, 24, MIDDLE, .9f, black, black);       /* beside the blue strip */
}
/* who drives: name and plate are typed, the car beside them wears it at once */
static void page_player(int scene)
{
    static const char *const land[13] = {"", "Germany", "New York", "California", "Florida", "Yellow", "Blue", "Mexico", "White", "Green", "Plain", "Utah", "Lighthouse"};
    char t[48]; const profile *p = g_c->who; const int blink = SDL_GetTicks() / 400 & 1, row = g_row[g_page], body = p ? SDL_clamp(p->body, 1, BODIES) : 1;
    frame("Player", "Logos/Profile.tga", T(2), scene, NULL);
    if (!p) return;
    snprintf(t, sizeof t, "%s%s", p->name, row == Y_NAME && blink ? "_" : ""), option("Name", t, Y_NAME), snprintf(t, sizeof t, "%s%s", p->plate_text, row == Y_TEXT && blink ? "_" : ""), option("Plate text", t, Y_TEXT);
    option("Plate", land[SDL_clamp(p->plate, 0, 12)], Y_PLATE), option("Driver", T(body & 1 ? 381 : 382), Y_BODY), option("Opponents by", g_c->names ? "Name" : "Car", Y_NAMES), option("Cars, tracks", p->unlocked ? "All free" : "To be bought", Y_LOCK), option("Statistics", "...", Y_STATS);
    if (row == Y_NAME || row == Y_TEXT) text("Type it with the keys", 316, 96, 140, 20, MIDDLE, .75f, 128);
    plate_of(p, 310, 132);
    /* the original's portraits: they are not in the order of their numbers */
    snprintf(t, sizeof t, body < 3 ? "drivers/Driver%02d.tga" : "drivers/driver%02d.tga", body == 4 ? 5 : body == 5 ? 4 : body), image(t, 506, 284, 117, 130, 255, 255, 255, 255);
    stage(170, 326, 280, 92);
}
static void page_stats(int scene)
{
    char t[64]; const profile *p = g_c->who; const double *n; float y = 178; int i, k; const float mile = g_c->miles ? .621371f : 1;
    frame("Statistics", "Logos/Drive.tga", "Ranking", scene, NULL);
    if (!p) return;
    n = p->stat, text(p->name[0] ? p->name : "Player", 316, 110, 120, 24, RIGHT, 1, 255);
#define SAY(label, ...) snprintf(t, sizeof t, __VA_ARGS__), fact(label, t, y), y += 22
    SAY("Money", "%d", profile_money(p, points()));
    SAY("Races", "%.0f", n[STAT_RACES]); SAY("Finished", "%.0f", n[STAT_FINISHED]);
    SAY("1st / 2nd / 3rd", "%.0f / %.0f / %.0f", n[STAT_WINS], n[STAT_SECOND], n[STAT_THIRD]);
    SAY("Distance", "%.1f %s", n[STAT_KM] * mile, g_c->miles ? "miles" : "km"); SAY("Time", "%d:%02d h", (int)(n[STAT_SECONDS] / 3600), (int)(n[STAT_SECONDS] / 60) % 60);
    SAY("Top speed", "%.0f %s", n[STAT_TOP_SPEED] * mile, g_c->miles ? "mph" : "km/h"); SAY("Damage, average", "%.0f %%", n[STAT_RACES] > 0 ? n[STAT_DAMAGE] / n[STAT_RACES] : 0);
    SAY("Drifts", "%.0f / %.0f", n[STAT_DRIFTS], n[STAT_DRIFT_POINTS]); SAY("Jumps", "%.0f / %.0f m", n[STAT_JUMP_COUNT], n[STAT_JUMP_METRES]);
#undef SAY
    text("Most driven", 500, 94, 130, 24, MIDDLE, 1, 255), box(490, 120, 160, 1.5f, 168, 130, 0, 255);
    for (k = 0, y = 130; k < 9; k++, y += 24) {           /* the cars by their way: few enough to look through them each time */
        static int used[PROFILE_CARS]; int best = -1, j; const char *name;
        if (!k) memset(used, 0, sizeof used);
        for (i = 0; i < p->ncars; i++) if (!used[i] && p->car[i].drives && (best < 0 || p->car[i].km > p->car[best].km)) best = i;
        if (best < 0) break;
        for (used[best] = 1, name = p->car[best].name, j = 0; j < g_ncars; j++) if (!SDL_strcasecmp(thing(PROFILE_CAR, j), name)) name = g_car[j].title;
        snprintf(t, sizeof t, "%.0f", p->car[best].km * mile), text(name, 474, y, 140, 22, LEFT, .8f, 176), text(t, 616, y, 44, 22, RIGHT, .8f, 208);
    }
}
static void page_display(int scene)
{
    static const char *const view[VIEW_COUNT] = {"Far", "Near", "Driver", "Bonnet", "Bumper"};
    frame("Display", "Logos/HUD.tga", T(2), scene, NULL);
    option("View", view[SDL_clamp(g_c->view, 0, VIEW_COUNT - 1)], D_VIEW), option("Camera", g_c->extra[EXTRA_CAMERA] ? "Calm" : "Original", D_CAMERA), option("Dials", g_c->dials > 1 ? "Large" : g_c->dials ? "Original" : "Off", D_DIALS), option(T(226), T(g_c->arrows == GUIDE_ARCADE ? 767 : g_c->arrows ? 766 : 134), D_ARROWS);
    option(T(379), g_c->map ? "On" : "Off", D_MAP), option(T(469), g_c->ideal == 1 ? "Original" : g_c->ideal == 2 ? "Where to brake" : g_c->ideal ? "Full, coloured" : "Off", D_IDEAL), option("Ghost car", g_c->ghost > 1 ? "Always" : g_c->ghost ? "When alone" : "Off", D_GHOST), option("Gap to best lap", g_c->delta ? "On" : "Off", D_GAP), option("Driving mirror", g_c->mirror ? "On" : "Off", D_MIRROR), option("Speed in", g_c->miles ? "mph" : "km/h", D_MILES), option("Tricks", g_c->tricks > 1 ? "Original" : g_c->tricks ? "Forgiving" : "Off", D_TRICKS), option("Start", g_c->retro ? "Lights" : "Numbers", D_LIGHT), option("Way back to the track", g_c->extra[EXTRA_NO_OFF] ? "Off" : "On", D_OFF);
}
static void page_films(int scene)
{
    int i;
    frame(T(803), "Logos/Drive.tga", T(2), scene, NULL);
    if (!g_c->nfilms) text("None saved yet", 326, 120, 340, 24, RIGHT, .9f, 144);
    for (i = 0; i < g_c->nfilms; i++) { const float y = 98 + 26.f * i; if (g_row[g_page] == i) bar(322, y, 356); text(g_c->film[i], 326, y, 340, 24, RIGHT, .85f, g_row[g_page] == i ? 255.f : 144.f), spot(322, y, 356, 24, A_ROW + i); }
}
static void page_controls(int scene)
{
    char t[48]; int i;
    frame("Controls", "Logos/GameControl.tga", controls_listening() ? "Press it" : T(2), scene, NULL);
    snprintf(t, sizeof t, "%s%s", g_devices[g_device], controls_has(g_device) ? "" : " (none)"), option("Device", t, 0);
    for (i = 0; i < DO_COUNT; i++) option(g_does[i], controls_listening() == i + 1 ? "..." : controls_name(i, g_device), i + 1);
}
static void page_setup(int scene)
{
    static const struct { const char *name, *less, *more; } part[SETS] = {{"Gears", "Short: pulls harder", "Long: faster on the straight"}, {"Springs", "Soft: sits lower, leans more", "Hard: sits higher, leans less"}, {"Dampers", "Soft: swings, lifts off over bumps", "Hard: holds the road, but shakes"},
        {"Roll bars", "Soft: leans in bends", "Hard: stays level in bends"}, {"Differential", "Open: the inner wheel may spin", "Locked: the loaded wheel pushes"}, {"Brakes", "Rear: the rear wheels lock first", "Front: the front wheels lock first"}, {"Tyres", "By weather: chosen at the start and in the pits", "Rain tyres hold less on a dry road"}};
    static const char *const tyre[TYRES] = {"By weather", "Road", "Rain", "Snow"}; const int row = g_row[g_page], wr2 = g_c->car[0] == '@'; int i, k; char t[16]; setup s = {{0}};
    if (g_c->book && !g_c->task) s = setup_of(g_c->book, g_c->car);
    frame("Set-up", "Logos/GameControl.tga", T(2), scene, NULL);
    text(g_ncars ? g_car[car_now()].title : "", 316, 110, 120, 24, RIGHT, 1, 192);
    for (i = 0; i < SETS; i++) {
        const float y = 150 + 23.f * i;
        if (i == SET_TYRES) snprintf(t, sizeof t, "%s", tyre[SDL_clamp(s.at[i], 0, TYRES - 1)]); else if (!setup_has(i, wr2)) strcpy(t, "-"); else snprintf(t, sizeof t, s.at[i] ? "%+d" : "0", s.at[i]);
        g_high = 22, value(part[i].name, t, y, i), g_high = 24, choice(part[i].name, 98 + 26.f * i, i);
        if (i != SET_TYRES && setup_has(i, wr2)) for (k = -SET_MOST; k <= SET_MOST; k++) { const int on = k == s.at[i], lit = k && (k > 0 ? k <= s.at[i] : k >= s.at[i]); box(341 + 6.4f * (k + SET_MOST), y + 21, 4.6f, on ? 3.4f : 2, on || lit ? 230.f : 110, on || lit ? 180.f : 110, on || lit ? 40.f : 110, on || lit || !k ? 255.f : 150.f); }
    }
    choice("As built", 98 + 26.f * E_PLAIN + 8, E_PLAIN);
    if (rows() > E_AGAIN) choice("Drive again with it", 98 + 26.f * E_AGAIN + 8, E_AGAIN);
    if (g_c->task) text("The career drives its cars as built", 160, 330, 276, 22, LEFT, .8f, 192);
    else if (row < SETS && !setup_has(row, wr2)) text("Only cars of World Racing 2 have this", 160, 330, 276, 22, LEFT, .8f, 160);
    else if (row < SETS) {
        const int turns = row != SET_TYRES;
        snprintf(t, sizeof t, "%s", turns ? "-" : ""), text(t, 160, 324, 12, 22, LEFT, .8f, 160), text(part[row].less, turns ? 174.f : 160.f, 324, 262, 22, LEFT, .8f, s.at[row] < 0 ? 240.f : 160.f);
        snprintf(t, sizeof t, "%s", turns ? "+" : ""), text(t, 160, 344, 12, 22, LEFT, .8f, 160), text(part[row].more, turns ? 174.f : 160.f, 344, 262, 22, LEFT, .8f, s.at[row] > 0 ? 240.f : 160.f);
        if (!turns && !(g_c->slick && g_c->modern)) text("Of no matter while \"Wet, icy road\" is \"As dry\"", 160, 364, 276, 22, LEFT, .8f, 160);
    }
    if (g_setup_from == MENU_PAUSE && !g_c->task) text("Counts from the next start on", 160, 386, 276, 22, LEFT, .8f, 144);
}
static float lines(const char *s, float x, float y, float w, float size, float grey, float until);
static int g_measure; /* lines(): only how high it would be */
/* a page of pages.h: its list on the right, or over all of it; on the left a car or a track, facts, a few words */
#define SHEET_SHOWN 14
static int sheet_does(int by);
static struct { sheet_pic of; int number, w, h; float scale; } g_art[SHEET_PICS];
/* The pictures of the older games on a page (pages.h: sheet_pic), each in its own place of draw_menu_film: read when the page asks for another one.
 * -> its number for quads, 0 = none (then the page is as without it) */
static int sheet_art(int slot, const sheet_pic *p)
{
    sheet_pic key = *p;
    if (!p->game) return 0;
    key.x = key.y = key.below = 0, key.instead = 0;
    if (memcmp(&key, &g_art[slot].of, sizeof key) || g_art[slot].scale != g_scale) {
        const int wm = SDL_clamp((int)(p->w * g_scale + .5f), 1, 1024), hm = SDL_clamp((int)(p->h * g_scale + .5f), 1, 1024);
        unsigned char *b = art_picture(p, wm, hm, &g_art[slot].w, &g_art[slot].h);
        g_art[slot].of = key, g_art[slot].scale = g_scale, g_art[slot].number = b ? draw_menu_film(slot + 1, b, g_art[slot].w, g_art[slot].h) : 0, free(b);
    }
    return g_art[slot].number;
}
static void art_quad(int slot, const sheet_pic *p, int number)   /* in the middle of its box, its shape kept */
{
    const float c[4] = {1, 1, 1, 1}; int w, h; float k;
    w = g_art[slot].w, h = g_art[slot].h, k = SDL_min(p->w / w, p->h / h);
    quad(number, p->x + (p->w - w * k) / 2, p->y + (p->h - h * k) / 2, w * k, h * k, 0, 0, 1, 1, c, c);
}
static void page_sheet(int scene)
{
    menu_sheet *s = &g_sheet; const menu_leaf *p = pages_top(); int i, *row = pages_row(), from; float y = 200, x, w, size = .8f; const float gap = 20; int art[SHEET_PICS], instead = 0;
    memset(s, 0, sizeof *s);
    if (!p) return;
    p->fill(s, *row), s->n = SDL_clamp(s->n, 0, SHEET_ROWS), *row = SDL_clamp(*row, 0, SDL_max(s->n - 1, 0));
    if (s->n && !s->film && !s->r[*row].can) for (i = 0; i < s->n; i++) if (s->r[(*row + i) % s->n].can) { *row = (*row + i) % s->n; break; }
    if (s->film) {
        const float c[4] = {1, 1, 1, 1}, wide = g_w / g_scale, a = s->shape > .1f ? s->shape : 4 / 3.f, k = SDL_min(wide, 480 * a);
        box(-g_left / g_scale, 0, wide, 480, 0, 0, 0, 255), spot(-g_left / g_scale, 0, wide, 480, A_OK);
        if (s->film > 0) quad(s->film, 424 - k / 2, 240 - k / a / 2, k, k / a, 0, 0, 1, 1, c, c);
        if (s->note[0]) text(s->note, 124, 446, 600, 24, MIDDLE, .8f, 192);
        if (s->over) sheet_does(0);
        return;
    }
    for (i = 0; i < SHEET_PICS; i++) art[i] = sheet_art(i, &s->pic[i]), instead |= art[i] && s->pic[i].instead;
    frame(s->head, s->wide || s->car[0] || s->scenery[0] || instead ? "" : "Logos/Drive.tga", s->ok[0] ? s->ok : T(2), scene, NULL);
    x = s->wide ? 184.f : 450.f, w = s->wide ? 490.f : 240.f;
    if (s->wide && art[0]) x = s->pic[0].x + s->pic[0].w + 8, w = 674 - x;      /* the list makes room */
    from = SDL_clamp(*row - SHEET_SHOWN / 2, 0, SDL_max(s->n - SHEET_SHOWN, 0));
    for (i = 0; i < s->n; i++) if (s->r[i].right[0]) size = SDL_min(size, SDL_max((w - 12 - gap) / (width(s->r[i].left) + width(s->r[i].right)), .68f));      /* all of a page the same */
    for (i = from; i < s->n && i < from + SHEET_SHOWN; i++) {
        const float in = s->pic[SHEET_PICS - 1].how == PIC_COLUMN && art[SHEET_PICS - 1] && i >= s->pic[SHEET_PICS - 1].rows && i < s->pic[SHEET_PICS - 1].rows + SHEET_FILES ? 24.f : 0;      /* a picture beside it */
        const sheet_row *r = &s->r[i]; const int now = i == *row && r->can; const float at = 96 + 22.4f * (i - from), grey = now ? 255.f : r->mark ? 230.f : !r->can ? 150.f : r->dim ? 80.f : 144.f; const float a = width(r->left) * size, b = r->right[0] ? width(r->right) * size : 0, room = w - 12 - in - (b ? gap : 0), k = a + b > room ? room / (a + b) : 1;
        if (now) bar(x, at, w);
        text(r->left, x + 6 + in, at, b ? a * k + .1f : room, 22, LEFT, size, now || !b || r->mark || r->dim || !r->can ? grey : 104);
        if (b) text(r->right, x + w - 6 - b * k - .1f, at, b * k + .1f, 22, RIGHT, size, grey);
        if (r->can) spot(x, at, w, 22, A_ROW + i);
    }
    if (from) text("...", x + w + 2, 96, 20, 18, LEFT, .8f, 144);
    if (from + SHEET_SHOWN < s->n) text("...", x + w + 2, 96 + 22.4f * (SHEET_SHOWN - 1), 20, 18, LEFT, .8f, 144);
    for (i = 0; i < SHEET_PICS; i++) if (art[i]) {
        if (s->pic[i].how == PIC_COLUMN) s->pic[i].x = x + 4, s->pic[i].y = 96 + 22.4f * (s->pic[i].rows - from);
        art_quad(i, &s->pic[i], art[i]);
    }
    if (s->wide) return;
    if (art[0] && s->side[0]) lines(s->side, s->side_at[0], s->side_at[1], s->side_at[2], .66f, 176, 408);
    if (s->car[0] && !instead) {                                     /* the stage knows only the car that is chosen */
        char was[32]; const int paint_ = g_c->paint; memcpy(was, g_c->car, sizeof was), snprintf(g_c->car, sizeof g_c->car, "%s", s->car), g_c->paint = s->paint, stage(170, 116, 276, 130), memcpy(g_c->car, was, sizeof was), g_c->paint = paint_, y = 250;
    } else if (s->scenery[0] && !instead) { const series_race r = {.track = s->track}; series_race q = r; snprintf(q.scenery, sizeof q.scenery, "%s", s->scenery), small_map(&q, 250, 88, 176), y = 268; }
    for (i = 0; i < SHEET_PICS; i++) if (art[i] && s->pic[i].below > y) y = s->pic[i].below;
    for (i = 0; i < SDL_min(s->nfacts, SHEET_FACTS); i++, y += 19) { const float part = SDL_clamp(width(s->fact[i][1]) * .75f + 8, 40, 170); text(s->fact[i][0], 190, y, 246 - part, 20, LEFT, .75f, 128), text(s->fact[i][1], 436 - part, y, part, 20, RIGHT, .75f, 208); }
    if (s->note[0]) {                                    /* smaller letters, if it would not fit */
        float k = .72f;
        for (g_measure = 1; k > .52f && lines(s->note, 190, y + 4, 246, k, 0, 2000) > 408 - y; k -= .02f) ;
        g_measure = 0, lines(s->note, 190, y + 4, 246, k, 176, 408);
    }
}
static void page_steering(int scene)
{
    static const char *const stick[3] = {"Original", "Medium", "Fine"}, *const keys[KEYS_KINDS] = {"Original", "Medium", "Gentle"}; char t[32];
    frame("Aids, steering", "Logos/GameControl.tga", T(2), scene, NULL);
    option("Brake assist", !g_c->aid ? "Off" : g_c->aid == 1 ? "Eases the gas" : "Brakes", S_AID), option("Traction control", g_c->loose ? "Off" : "On", S_TRACTION), option("All wheels driven", g_c->plus ? "From 2nd gear" : "As the car", S_PLUS);
    snprintf(t, sizeof t, "%d %%", g_controls.rumble), option("Pad rumble", g_controls.rumble ? t : "Off", S_RUMBLE), snprintf(t, sizeof t, "%d %%", g_controls.force), option("Wheel force", g_controls.force ? t : "Off", S_FORCE);
    snprintf(t, sizeof t, "%d", g_controls.turn * 2), option("Wheel degrees", t, S_TURN), option("Wheel steering", g_controls.helped ? "Helped" : "Original", S_HELPED), option("Pad stick", stick[g_controls.stick], S_STICK), option("Keys", keys[SDL_clamp(g_controls.keys, 0, KEYS_KINDS - 1)], S_KEYS), option("Standard", "All controls", S_STANDARD);
}
static void page_graphics(int scene)
{
    frame("Graphics", "Logos/GameControl.tga", T(2), scene, NULL);
    int i; char t[32];
    if (g_c->inner < 100) snprintf(t, sizeof t, "%s %d %%", g_c->inner > 70 ? "Fine" : g_c->inner > 55 ? "Fast" : "Fastest", g_c->inner); else snprintf(t, sizeof t, "Full");
    option("Resolution", t, G_INNER);
    for (i = 0; i < (int)SDL_arraysize(g_switch); i++) option(g_switch[i].name, g_c->off & g_switch[i].bits ? "Off" : "On", g_switch[i].row);
    for (i = 0; i < 3; i++) option(g_day[i], g_c->extra[EXTRA_NO_DAY] >> i & 1 ? "Off" : "On", G_TUNNELS + i);
    option("Cinema colours", g_c->extra[EXTRA_FILTER] == 2 ? "Off" : g_c->extra[EXTRA_FILTER] ? "Strong" : "Subtle", G_FILTER);
    option("Water, cows and crowds", g_c->extra[EXTRA_NO_SCENIC] ? "Original" : "New", G_SCENIC);
    option("Full screen", g_c->full ? "On" : "Off", G_FULL), option("Picture", g_c->modern ? "Modern" : "Original", G_LOOK), option("Ray tracing", g_c->rays < 0 ? "Not on this card" : g_c->rays ? g_c->rays > 1 ? "Full" : "Light, shadows" : "Off", G_RAYS), option("Motion blur", g_c->blur ? g_c->blur > 1 ? "Strong" : "Light" : "Off", G_BLUR), option("Lens drops", g_c->glass ? "On" : "Off", G_GLASS);
    { static const char *const how[4] = {"Original", "N.I.C.E. 1 jet", "Real car", "Arcade blue"}; option("Exhaust flames", how[g_c->flames & 3], G_FLAMES); }
}
static const char *clock_of(float s, char *t, int size) { if (s > 0) snprintf(t, size, "%d:%05.2f", (int)(s / 60), fmodf(floorf(s * 100) / 100, 60)); else snprintf(t, size, "-:--.--"); return t; }
static int car_of(int i)                                 /* likewise */
{
    int k;
    for (k = 0; k < g_ncars; k++) if (!SDL_strcasecmp(g_car[k].code + (g_car[k].code[0] == '@'), g_c->record[i].car)) return k;
    return -1;
}
static int track_of(int i)                               /* of a record; -1 = there is no such track */
{
    int k;
    for (k = 0; k < g_front.ntracks; k++) if (!g_front.track[k].way && g_front.track[k].number == g_c->record[i].track && !SDL_strcasecmp(g_front.track[k].place, g_c->record[i].scenery)) return k;
    return -1;
}
static void page_records(int scene)
{
    int i, k, top; char t[64]; const int now = g_row[g_page], n = g_c->nrecords;
    frame("Records", "Logos/Drive.tga", T(57), scene, NULL);
    if (!n) text("No lap driven yet", 326, 120, 340, 24, RIGHT, .9f, 144);
    top = SDL_clamp(now - 5, 0, SDL_max(n - 12, 0));
    for (i = top; i < n && i < top + 12; i++) {
        const float y = 98 + 26.f * (i - top), l = now == i ? 255.f : 144.f; const char *title = g_c->record[i].car;
        if (now == i) bar(322, y, 356);
        if ((k = car_of(i)) >= 0) title = g_car[k].title;
        k = track_of(i);
        if (k < 0) snprintf(t, sizeof t, "%s %d", g_c->record[i].scenery, g_c->record[i].track); else track_name(k, t, sizeof t);
        text(t, 328, y, 90, 24, LEFT, .85f, l), text(title, 424, y, 166, 24, LEFT, .85f, l), text(clock_of(g_c->record[i].time, t, sizeof t), 594, y, 78, 24, RIGHT, .9f, l), spot(322, y, 356, 24, A_ROW + i);
    }
}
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
    if (g_c->lan) { choice(T(1033), 326, 0); if (g_end.said) text(g_end.said, 326, 354, 350, 20, LEFT, .8f, 160); return; }
    if (g_end.gold > 0) text(T(34), 520, 262, 72, 24, RIGHT, .9f, 160), text(clock_of(g_end.gold, t, sizeof t), 600, 262, 72, 24, RIGHT, .9f, 160);
    choice(T(g_c->task || g_c->in_cup || g_c->camp ? 1033 : 20), 326, 0), choice(T(g_c->task || g_c->in_cup || g_c->camp ? 20 : 4), 350, 1), choice(T(803), 380, 2), choice(g_c->kept ? "Replay saved" : "Save replay", 404, 3);
}
void menu_result(const menu_show *s) { g_end = *s; }

/* ---- a championship of one's own */
int menu_season(series *s, int races)                    /* out of the games its opponents come from; first the scenery, else those with many tracks would come all the time */
{
    const int laps = s->n && plan_laps() ? plan_laps() : 3; int i, k, got = 0, before = 0;
    for (s->n = 0, i = 0; i < 4000 && got < races && got < SERIES_RACES; i++) {
        const int nice = g_nlands && (s->others == 1 || (s->others == 2 && SDL_rand(2))), land = nice ? 7 + SDL_rand(g_nlands) : 1 + SDL_rand(6); int j, n = 0, at = -1;
        if (land == before && i < 1000) continue;        /* not the same one twice running */
        for (k = 0; k < g_front.ntracks; k++) {
            const front_track *t = &g_front.track[k];
            if (t->scenery != land || t->way || (land > 6 && t->number > 1) || !may(PROFILE_TRACK, k)) continue;       /* turned and mirrored ones only by choice */
            for (j = 0; j < got && (SDL_strcasecmp(s->race[j].scenery, t->place) || s->race[j].track != t->number); j++) ;
            if (j == got && !SDL_rand(++n)) at = k;
        }
        if (at >= 0) before = land, got += series_add(s, g_front.track[at].place, g_front.track[at].number, laps);
    }
    return got;
}
static const char *cup_track(const series_race *r, char *t, int size)
{
    int k;
    for (k = 0; k < g_front.ntracks; k++) if (!g_front.track[k].way && g_front.track[k].number == r->track && !SDL_strcasecmp(g_front.track[k].place, r->scenery)) {
        char n[64];
        if (g_front.track[k].scenery > 6) snprintf(t, size, "%s %s", scenery_name(g_front.track[k].scenery), track_name(k, n, sizeof n) + 6); else track_name(k, t, size);        /* without "Track " */
        return t;
    }
    snprintf(t, size, "%s %d", r->scenery, r->track);
    return t;
}
static void plan_ready(void)                             /* something to start with */
{
    series *q = g_c ? g_c->cup : NULL; int i;
    if (!q || q->state != SERIES_PLAN) return;
    if (!q->n) menu_season(q, 5);
    for (i = 0; i < g_ncars && SDL_strcasecmp(g_car[i].code, q->car); i++) ;
    if (i == g_ncars) snprintf(q->car, sizeof q->car, "%s", g_c->car), q->paint = g_c->paint;
    if (!g_nice[0]) q->others = 0;
    if (g_row[MENU_SERIES] >= plan_rows() || !g_row[MENU_SERIES]) g_row[MENU_SERIES] = plan_rows() - 1;
}
static const char *const g_grid_name[GRIDS] = {"Last result", "Leader last", "By lot"}, *const g_table_name[SERIES_TABLES] = {"30 24 18 ..", "10 6 4 .."};
static void small(const char *s, float y, int row, int side) { const float g = g_row[g_page] == row ? 255.f : 144.f; if (side == LEFT && g > 200) bar(470, y - 1, 190); text(s, side == LEFT ? 476.f : 610.f, y, side == LEFT ? 136.f : 46.f, 21, side, .78f, g); if (side == LEFT) spot(470, y, 190, 21, A_ROW + row); }
static void page_series(int scene)
{
    static const char *const lights[] = {"By turns", "Morning", "Day", "Evening", "Night"}, *const rains[] = {"Dry", "Light", "Heavy", "By lot", "Changing", "Coming", "Clearing", "Snow", "Fog"};
    const series *q = g_c->cup; char t[96], n[64]; int i, r = 0; float y = 92; const int row = g_row[g_page];
    frame(T(8), "Logos/Drive.tga", T(2), scene, NULL);
    text(g_ncars ? g_car[car_now()].title : "", 316, 84, 120, 24, RIGHT, 1, 192), snprintf(t, sizeof t, "%s: %d", T(56), q->n), text(t, 316, 108, 120, 22, RIGHT, .8f, 144);
    if (row >= C_RACES && row < C_RACES + q->n) small_map(&q->race[row - C_RACES], 236, 132, 124); else stage(170, 130, 280, 118);
    g_letters = .82f, g_high = 17.6f;
#define SET(label, now, w) (value(label, now, 248 + 17.6f * r, w), spot(154, 251 + 17.6f * r, 140, 17, A_ROW + w), r++)
    snprintf(t, sizeof t, "%d/%d", g_c->paint + 1, SDL_max(g_paints, 1)), SET(T(13), "Change", C_CAR), SET("Colour", t, C_PAINT), SET("Set-up", set_up_as(), C_SETUP);
    snprintf(t, sizeof t, g_nice[0] && q->others ? "%d %s" : "%d", q->rivals, q->others == 1 ? "N.I.C.E. 2" : "Mixed"), SET(T(26), t, C_RIVALS), SET("Light", lights[q->light], C_LIGHT), SET("Weather", rains[q->rain], C_RAIN);
    snprintf(t, sizeof t, "%d", plan_laps()), SET(T(81), plan_laps() ? t : "Mixed", C_LAPS), SET(T(75), g_table_name[q->table], C_POINTS), SET("Starting order", g_grid_name[q->grid], C_GRID), g_letters = 1, g_high = 24;
#undef SET
    for (i = 0; i < q->n; i++, y += 21) {
        const int now = row == C_RACES + i;
        snprintf(t, sizeof t, "%d. %s", i + 1, cup_track(&q->race[i], n, sizeof n)), small(t, y, C_RACES + i, LEFT);
        if (now) image("Navigation/ALeft1.tga", 612, y + 3, 14, 14, 255, 255, 255, 255), image("Navigation/ARight1.tga", 645, y + 3, 14, 14, 255, 255, 255, 255), spot(606, y, 26, 21, A_LEFT), spot(632, y, 28, 21, A_RIGHT);
        if (q->race[i].laps) snprintf(t, sizeof t, "%d x", q->race[i].laps); else snprintf(t, sizeof t, "out");
        text(t, 624, y, 22, 21, MIDDLE, .75f, now ? 255.f : 144.f);
    }
    if (q->n < SERIES_RACES) small("+ Add a race", y, C_RACES + q->n, LEFT); else small("-", y, C_RACES + q->n, LEFT);
    y += 21, small("All by lot", y, C_RACES + q->n + 1, LEFT), y += 23, choice(T(14), y, C_RACES + q->n + 2);
}
static void page_table(int scene)
{
    const series *q = g_c->cup; int who[SERIES_CARS] = {0}, i, me = 0; char t[96], n[64]; const float gold[4] = {1, .8f, .25f, 1}, plain[4] = {1, 1, 1, 1}; const int over = q->state == SERIES_OVER; const series_race *r = &q->race[SDL_clamp(over ? q->n - 1 : q->at, 0, SDL_max(q->n - 1, 0))];
    frame(T(8), "Logos/Drive.tga", T(2), scene, NULL);
    for (series_order(q, who), i = 0; i < q->cars; i++) if (!who[i]) me = i;
    if (over) {
        snprintf(t, sizeof t, "%d.", me + 1), text2(t, 200, 206, 230, 90, MIDDLE, 3, me ? plain : gold, me ? plain : gold);
        if (me < 3) image(g_medals[me], 288, 300, 54, 54, 255, 255, 255, 255);
        snprintf(t, sizeof t, "Winner: %s", q->car_[who[0]].name), text(q->cars && who[0] ? t : "", 200, 362, 230, 26, MIDDLE, 1, 192);
        snprintf(t, sizeof t, "%s %d", T(56), q->n), text(t, 316, 84, 120, 24, RIGHT, 1, 192);
    } else {
        static const char *const lights[] = {"", "Morning", "Day", "Evening", "Night"}, *const rains[] = {"Dry", "Light rain", "Heavy rain", "Changing", "Rain to come", "Clearing up", "Snow", "Fog"};
        snprintf(t, sizeof t, "%s %d/%d", T(55), q->at + 1, q->n), text(t, 316, 84, 120, 24, RIGHT, 1, 192), text(cup_track(r, n, sizeof n), 316, 108, 120, 24, RIGHT, 1, 255);
        small_map(r, 206, 196, 176);
        snprintf(t, sizeof t, "%d %s   %s   %s", r->laps, T(81), lights[series_light(q, q->at)], rains[series_rain(q, q->at)]), text(t, 190, 380, 246, 24, MIDDLE, .85f, 208);
    }
    if (!q->cars) for (i = 0; i < q->n; i++) snprintf(t, sizeof t, "%d. %s", i + 1, cup_track(&q->race[i], n, sizeof n)), text(t, 474, 96 + 20.f * i, 184, 20, LEFT, .8f, i ? 144.f : 255.f);
    else {
        text(T(75), 606, 90, 50, 20, RIGHT, .7f, 128), box(474, 110, 184, 1.5f, 168, 130, 0, 255);
        for (i = 0; i < q->cars; i++) {
            const float y = 114 + 25.f * i, g = who[i] ? 160.f : 255.f;
            if (!who[i]) bar(470, y, 190);
            snprintf(t, sizeof t, "%d.", i + 1), text(t, 472, y, 22, 24, RIGHT, .85f, g), text(who[i] ? q->car_[who[i]].name : g_c->who && g_c->who->name[0] ? g_c->who->name : T(25), 498, y, 92, 24, LEFT, .85f, g);
            if (q->car_[who[i]].got) snprintf(t, sizeof t, "+%d", q->car_[who[i]].got), text(t, 592, y, 28, 24, RIGHT, .65f, 120);
            snprintf(t, sizeof t, "%d", q->car_[who[i]].points), text(t, 622, y, 34, 24, RIGHT, .9f, g);
        }
    }
    choice(over ? "Once more" : T(14), 352, W_ON), choice(over ? T(4) : g_sure ? "Sure?" : "Give up", 378, W_END);
}

/* ---- the career */
static const char *const g_medal[] = {"", "Buttons/MarkGold.tga", "Buttons/MarkSilver.tga", "Buttons/MarkBronze.tga"}; static const int g_medal_text[] = {130, 34, 35, 36};
static int special(int m) { const int e = g_front.mission[m].event; return e == 8 || e >= 10; }          /* paid by the number, without medals */
/* broken into lines between words; the height it took */
static float lines(const char *s, float x, float y, float w, float size, float grey, float until)
{
    char line[160], all[2000]; int n = 0, cut = 0, k; const char *p = all; const float from = y;
    while (*s && n < (int)sizeof all - 1) {              /* "[609]" stands for the text of that number */
        if (*s == '[' && sscanf(s, "[%d]%n", &k, &cut) == 1 && cut && k > 0 && k < FRONT_TEXTS) n += snprintf(all + n, sizeof all - n, "%s", T(k)), n = SDL_min(n, (int)sizeof all - 1), s += cut, cut = 0;
        else all[n++] = *s++;
    }
    all[n] = 0;
    while (*p && y < until) {
        for (n = 0, cut = 0; p[n] && p[n] != '\n' && p[n] != '\r' && n < (int)sizeof line - 1; n++) {
            memcpy(line, p, n + 1), line[n + 1] = 0;
            if (width(line) * size > w) break;
            if (p[n] == ' ') cut = n;
        }
        if (p[n] && p[n] != '\n' && p[n] != '\r' && cut) n = cut;
        while (n && ((unsigned char)p[n] & 0xc0) == 0x80) n--;       /* not within a letter */
        if (!n && p[0] != '\n' && p[0] != '\r' && p[0]) n = 1;
        memcpy(line, p, n), line[n] = 0, g_measure ? (void)0 : text(line, x, y, w + 4, 28 * size, LEFT, size, grey), y += 28 * size * .86f, p += n;
        if (*p == '\r') p++;
        if (*p == '\n' || *p == ' ') p++;
    }
    return y - from;
}
static void goal(int i, int v, char *t, int size)        /* as it is said */
{
    switch (i) {
    case GOAL_PLACE: snprintf(t, size, "%d.", v); break;
    case GOAL_AHEAD: case GOAL_TIME: case GOAL_LAP: case GOAL_SILVER: case GOAL_GOLD: if (v >= 600) snprintf(t, size, "%d:%04.1f", v / 600, v % 600 / 10.f); else snprintf(t, size, "%.1f %s", v / 10.f, T(1074)); break;
    case GOAL_AVERAGE: snprintf(t, size, "%d %s", v, T(203)); break;
    case GOAL_FAST: snprintf(t, size, "%d x %d", v, g_task.r.fast); break;
    case GOAL_DAMAGE: snprintf(t, size, "%d %%", v); break;
    default: snprintf(t, size, "%d", v);
    }
}
static const int g_goal_text[GOALS] = {178, 1084, 184, 181, 182, 183, 180, 35, 34, 126};
static float gold_of(void) { race_gate g[GATES]; float s = 0; const front_race *r = &g_task.r; if (r->open) gates_way(g_game, front_scenery[r->scenery], r->number, g, &s); return s; }
static void page_career(int scene)
{
    char t[96]; const int now = place_in_list(g_mission), top = window(g_nlist, now), points = career_points(g_c->career); int i, done = 0; const front_mission *m = &g_front.mission[g_mission]; const career_mission *q = &g_c->career->mission[g_mission]; float y = 206;
    static const char *const pays[] = {"Logos/Drive.tga", "Logos/M_GSB.tga", "Logos/M_STest.tga", "Logos/M_SBucks.tga"};
    frame(T(9), pays[m->result >= 0 && m->result < 4 ? m->result : 0], T(2), scene, NULL);
    if (!g_nlist) return;
    for (i = 0; i < g_nlist; i++) done += g_c->career->mission[g_list[i]].medal > 0;
    snprintf(t, sizeof t, "%s %d/%d", T(74), done, g_nlist), text(t, 480, 94, 170, 24, MIDDLE, 1, 255), box(490, 120, 160, 1.5f, 168, 130, 0, 255);
    for (i = 0; i < ROWS && top + i < g_nlist; i++) {
        const int k = g_list[top + i]; const career_mission *c = &g_c->career->mission[k]; const float line = 130 + 24.f * i, grey = top + i == now ? 255.f : c->open ? 144.f : 80.f;
        if (top + i == now) bar(470, line, 190);
        image(!c->open ? "Buttons/Lock.tga" : c->medal ? special(k) ? "Buttons/MarkOK.tga" : g_medal[c->medal] : "Buttons/CheckMark.tga", 474, line + 3, 18, 18, 255, 255, 255, c->open && !c->medal ? 70.f : 255.f);
        text(T(g_front.mission[k].name), 498, line, 158, 24, LEFT, .9f, grey), spot(470, line, 190, 24, A_ROW + top + i);
    }
    text(T(75), 190, 150, 100, 24, LEFT, .8f, 128), snprintf(t, sizeof t, "%d", points), text(t, 300, 146, 136, 30, RIGHT, 1.2f, 255), box(190, 178, 246, 1.5f, 168, 130, 0, 255);
    text(T(m->name), 190, y - 22, 246, 28, LEFT, 1, 255), y += 14;
    snprintf(t, sizeof t, "%d", m->races), fact(T(56), t, y), y += 24;
    snprintf(t, sizeof t, m->event == 8 || m->event >= 10 ? "%d x" : "%d", m->cash), fact(T(207), t, y), y += 24;
    if (q->medal) { text(special(g_mission) ? T(129) : T(g_medal_text[q->medal]), 190, y, 130, 24, LEFT, .8f, 128), snprintf(t, sizeof t, "%d", q->cash), text(t, 300, y, 136, 24, RIGHT, .8f, 192), y += 24; }
    if (q->bonus) snprintf(t, sizeof t, "%d", q->bonus), fact("Bonus", t, y), y += 24;
    if (!q->open) { y += 8, image("Buttons/Lock.tga", 190, y + 2, 20, 20, 255, 255, 255, 255), text(T(1072), 216, y, 110, 24, LEFT, .8f, 160); if (m->after) lines(T(g_front.mission[m->after].name), 216, y + 22, 220, .8f, 220, 400); else snprintf(t, sizeof t, "%d / %d", points, m->points), text(t, 316, y, 120, 24, RIGHT, .9f, 255); }
    else if (g_c->career->now == g_mission && g_c->career->order) snprintf(t, sizeof t, "%d", g_c->career->order + 1), fact(T(14), t, y);
}
static void page_mission(int scene)
{
    char t[96], own[32]; const front_race *r = &g_task.r; int i, want[GOALS]; float y = 262, h; const char *name = r->car;
    const int event = g_front.mission[g_mission].event;          /* 11, 12: a lead in seconds or metres has its own pictures */
    frame(T(g_front.mission[g_mission].name), race_icon(event == 11 || event == 12 ? event : r->mode), T(14), scene, NULL);
    for (i = 0; i < g_front.ncars; i++) if (!SDL_strcasecmp(g_front.car[i].code, r->car)) name = g_front.car[i].title;
    text(name, 316, 84, 120, 24, RIGHT, 1, 255);
    if (g_task.of != 1) { if (g_task.of) snprintf(t, sizeof t, "%s %d/%d", T(56), g_task.order + 1, g_task.of); else snprintf(t, sizeof t, "%d", g_task.order + 1); text(t, 316, 108, 120, 22, RIGHT, .8f, 160); }
    stage(170, 128, 280, 132);
#define ROW(label, ...) snprintf(t, sizeof t, __VA_ARGS__), text(label, 190, y, 130, 20, LEFT, .72f, 128), text(t, 300, y, 136, 20, RIGHT, .72f, 208), y += 18
    snprintf(own, sizeof own, "%.31s", scenery_name(r->scenery));
    ROW(own, "%d m", r->metres);
    if (!r->open) { ROW(T(81), "%d", r->laps); }
    if (r->cars > 1 && !r->open) { ROW(T(1063), "%d", r->cars); }
    if (r->lead) { ROW(T(1068), "%.1f %s", r->lead / 10.f, T(1074)); }
    if (r->lead_metres) { ROW(T(1068), "%d m", r->lead_metres); }
    box(190, y + 1, 246, 1, 168, 130, 0, 200), y += 4;
    for (career_limits(&g_task, gold_of(), want), i = 0; i < GOALS; i++) if (want[i] >= 0 && y < 402) { char v[40]; goal(i, want[i], v, sizeof v); ROW(T(g_goal_text[i]), "%s", v); }
    h = lines(T(r->headline), 474, 92, 184, .95f, 255, 150), lines(T(r->text), 474, 100 + h, 184, .72f, 176, 404);
}
void menu_verdict(const career_verdict *v, const career_task *t, int mission) { g_said = *v, g_task = *t, g_told = g_mission = mission; }
static void page_verdict(int scene)
{
    char t[64]; int i; float y = 128; const float gold[4] = {1, .8f, .25f, 1}, red[4] = {.9f, .25f, .2f, 1}, *c = g_said.passed || g_said.medal ? gold : red; const int m = g_told;
    const int cup = g_said.over && !special(m) && g_said.medal >= 1 && g_said.medal <= 3 ? g_said.medal : 0;
    frame(T(g_front.mission[m].name), cup ? "" : "Logos/Drive.tga", T(2), scene, NULL);
    if (cup) {                                           /* gold, silver, bronze, as large as on the original's page of the career */
        static const char *const which[4] = {"", "Logos/Cup_Gold.tga", "Logos/Cup_Silver.tga", "Logos/Cup_Bronze.tga"}; static const float size[4] = {0, 140, 130, 120};
        image(which[cup], 238 - size[cup] / 2, 120 - size[cup] / 2, size[cup], size[cup], 255, 255, 255, 255);
    }
    text2(T(g_said.over ? g_said.medal ? special(m) ? 129 : g_medal_text[g_said.medal] : 130 : g_said.passed ? 129 : 130), 300, 88, 140, 32, RIGHT, 1.1f, c, c);
    for (i = 0; i < GOALS; i++) if (g_said.goal[i].set) {
        const float grey = g_said.goal[i].met ? 208.f : 128.f;
        image(g_said.goal[i].met ? "Buttons/MarkOK.tga" : "Buttons/MarkFailed.tga", 188, y + 60, 16, 16, 255, 255, 255, 255);
        text(T(g_goal_text[i]), 208, y + 57, 92, 22, LEFT, .7f, grey), goal(i, g_said.goal[i].want, t, sizeof t), text(t, 296, y + 57, 56, 22, RIGHT, .7f, grey);
        goal(i, g_said.goal[i].got, t, sizeof t);
        text(t, 354, y + 57, 56, 22, RIGHT, .7f, 255); if (g_said.goal[i].bonus) snprintf(t, sizeof t, "+%d", g_said.goal[i].bonus), text(t, 410, y + 57, 32, 22, RIGHT, .7f, 200);
        y += 20;
    }
    y = SDL_max(y + 66, 270), box(190, y, 250, 1.5f, 168, 130, 0, 255), y += 6;
    snprintf(t, sizeof t, "+%d", g_said.bonus), fact("Bonus", t, y), y += 22;
    if (g_said.over) snprintf(t, sizeof t, "%d", g_said.cash), fact(T(207), t, y), y += 22;
    snprintf(t, sizeof t, "%d", career_points(g_c->career)), fact(T(75), t, y), y += 22;
    if (g_said.opened) snprintf(t, sizeof t, "%d", g_said.opened), fact(T(32), t, y);
    lines(T(g_said.text), 474, 96, 184, .8f, 208, 400);
}
static void view(int w, int h) { g_w = w, g_h = h, g_scale = h / 480.f, g_left = (w - 848 * g_scale) / 2, g_nq = g_nspots = 0; }

/* a piece of a ring out of a picture, for what fills up: angles from the left, clockwise, low = how far below it starts. Drawn in rows, as it is cut off where it ends */
static void bow(int n, float tall, float x, float y, float k, float u, float v, float in, float out, float low, float sweep, const float *c)
{
    const float from = -low, end = sweep - low, step = .5f; float up;
    if (sweep <= 0) return;
    for (up = -out; up < out; up += step) {
        const float h = up + step / 2, wide = sqrtf(SDL_max(out * out - h * h, 0)), hole = fabsf(h) < in ? sqrtf(in * in - h * h) : 0; float a = -wide, b = wide; int side;
        if (h > 0) { if (end <= 0) break; b = SDL_min(b, -h / tanf(end)); if (from > 0) a = SDL_max(a, -h / tanf(from)); }
        else { if (from >= 0) continue; b = SDL_min(b, h / tanf(low)); if (end < 0) a = SDL_max(a, h / tanf(-end)); }
        for (side = 0; side < 2; side++) {
            const float l = side ? SDL_max(a, hole) : a, r = side ? b : SDL_min(b, -hole);
            if (r > l) quad(n, x + l * k, y - (up + step) * k, (r - l) * k, step * k, (u + l) / 256, (v - up - step) / tall, (u + r) / 256, (v - up) / tall, c, c);
        }
    }
}
/* one sign of what is broken: grey = not felt yet, then yellow to red, blinking from 90 % on, black = gone; 6 = the engine's heat, 7 = traction control */
static void sign(const menu_show *s, int i, float x, float y, float size)
{
    static const int cell[8] = {6, 7, 1, 2, 0, 4, 3, 5}; const int n = picture("d_symbol"), on = fmodf(s->clock, .5f) < .25f;
    const int cold = i == 7 ? !s->held : i == 6 ? s->heat < .2f : !s->hurts || s->felt[i] <= 0, dead = i < 6 && s->hurts && s->part[i] >= 100, off = cold || (!dead && !on && (i == 7 ? 0 : i < 6 ? s->part[i] > 90 : s->heat > .5f)), black = dead || (i == 7 && !cold && !on);
    const float c[4] = {off && !black ? 48 / 255.f : black ? 0 : 1, off && !black ? 48 / 255.f : black || i == 6 ? 0 : i == 7 ? 1 : 1 - s->felt[i], off && !black ? 48 / 255.f : 0, off && !black ? 192 / 255.f : 1};
    if (n) quad(n, x, y, size, size, cell[i] * 24 / 256.f, 0, (cell[i] + 1) * 24 / 256.f, .75f, c, c);
}
static const int g_upto[7] = {6, 7, 8, 10, 12, 13, 9};  /* thousands of revs each picture goes to */
static int dial_of(const menu_show *s)                   /* never by the revs of the moment: one car, one dial */
{
    int i, best = s->dial - 1; const float need = s->max_revs / 1000;
    if (best < 0 || best > 6) for (best = -1, i = 0; i < 7; i++) if (g_upto[i] >= need - .05f && (best < 0 || g_upto[i] < g_upto[best])) best = i;
    return best < 0 ? 5 : best;
}
static void dial(const menu_show *s, float x, float y, float k);
/* ---- the display as in the original: plates with small letters and figures, all cut from Font1_big. P = how big one of its pixels is here */
#define P .9f
static const float g_white[4] = {1, 1, 1, 1}, g_blue[4] = {117 / 255.f, 185 / 255.f, 247 / 255.f, 1}, g_met[4] = {34 / 255.f, 176 / 255.f, 34 / 255.f, 1}, g_missed[4] = {176 / 255.f, 34 / 255.f, 34 / 255.f, 1};
static unsigned char g_small[62][3];                     /* '!' to '^': row, from, how wide; found in the picture */
static void small_letters(const wr2_picture *p)          /* three rows of 14 from line 91 on, a gap between any two letters */
{
    static const int from[4] = {0, 29, 54, 62}; int r, x, y, n, was;
    memset(g_small, 0, sizeof g_small);
    if (p->kind != 4 || p->w != 256 || p->h != 256) return;
    for (r = 0; r < 3; r++) for (n = from[r], was = 0, x = 0; x < 256 && n < from[r + 1]; x++) {
        int full = 0;
        for (y = 91 + 14 * r; y < 105 + 14 * r; y++) full |= p->data[0][(y * 256 + x) * 4 + 3] > 40;
        if (full && !was) g_small[n][0] = (unsigned char)r, g_small[n][1] = (unsigned char)x, g_small[n][2] = 1; else if (full) g_small[n][2]++; else if (was) n++;
        was = full;
    }
}
/* it has capitals only and none of the foreign ones: those come apart */
static const char *plain(const char *s, char *t, int size)
{
    int n = 0;
    while (*s && n < size - 2) {
        const int c = letter(&s); static const char *const apart[] = {"\xc4\xe4" "AE", "\xd6\xf6" "OE", "\xdc\xfc" "UE", "\xc0\xc1\xc2\xe0\xe1\xe2" "A", "\xc8\xc9\xca\xe8\xe9\xea" "E", "\xcc\xcd\xce\xec\xed\xee" "I", "\xd2\xd3\xd4\xf2\xf3\xf4" "O", "\xd9\xda\xdb\xf9\xfa\xfb" "U", "\xc7\xe7" "C", "\xd1\xf1" "N"}; int i;
        if (c < 128) { t[n++] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c); continue; }
        if (c == 0xdf) { t[n++] = 'S', t[n++] = 'S'; continue; }
        for (i = 0; i < (int)SDL_arraysize(apart); i++) if (strchr(apart[i], c)) { const char *a = apart[i]; while ((unsigned char)*a >= 128) a++; while (*a && n < size - 1) t[n++] = *a++; break; }
    }
    return t[n] = 0, t;
}
const char *menu_small(const char *text) { static char t[160]; return plain(text, t, sizeof t); }
float menu_letter(char c) { return c >= '!' && c <= '^' ? g_small[c - '!'][2] + 2.f : 6; }
static float small_wide(const char *s) { char t[100]; float w = 0; for (plain(s, t, sizeof t), s = t; *s; s++) w += *s >= '!' && *s <= '^' ? g_small[*s - '!'][2] + 2.f : 6; return w; }
static void tiny(const char *s, float x, float y, float k, const float *colour)          /* with a black shadow */
{
    const int n = picture("Font1_big"); const float dark[4] = {0, 0, 0, colour[3]}; char t[100]; int pass; float at; const char *p;
    if (!n) return;
    for (plain(s, t, sizeof t), pass = 0; pass < 2; pass++) for (at = x + (pass ? 0 : 2 * k), p = t; *p; p++) {
        if (*p < '!' || *p > '^') { at += 6 * k; continue; }
        { const unsigned char *g = g_small[*p - '!']; const float *c = pass ? colour : dark, v = 91.f + 14 * g[0]; quad(n, at, y + (pass ? 0 : k), g[2] * k, 14 * k, g[1] / 256.f, v / 256, (g[1] + g[2]) / 256.f, (v + 14) / 256, c, c), at += (g[2] + 2) * k; }
    }
}
/* the bigger figures: 0 to 9 and : / N R . , 13 to the next one, 7 after a dot or colon */
static float figure_wide(const char *s) { float w = 0; for (; *s; s++) w += *s == ':' || *s == '.' ? 7.f : 13; return w; }
static void figures(const char *s, float x, float y, float k, const float *colour, int shadow)
{
    static const char all[] = "0123456789:/NR."; const int n = picture("Font1_big"); const float dark[4] = {0, 0, 0, colour[3]}; int pass; float at; const char *p;
    for (pass = !shadow; n && pass < 2; pass++) for (at = x + (pass ? 0 : 2 * k), p = s; *p; p++) {
        const char *is = strchr(all, *p); const float *c = pass ? colour : dark, u = is ? 13.f * (float)(is - all) + .5f : 0;
        if (is) quad(n, at, y + (pass ? 0 : k), 13 * k, 16 * k, u / 256, 70.5f / 256, (u + 13) / 256, 86.5f / 256, c, c);
        at += (*p == ':' || *p == '.' ? 7 : 13) * k;
    }
}
static void plate(float x, float y, float w, float h, const float *c, int turned_)       /* it fades away to the right, turned round to the left */
{
    const int n = picture("Font1_big"); const float a = 2.5f / 256, b = 142.5f / 256;
    if (n) quad(n, x, y, w, h, turned_ ? b : a, 138.5f / 256, turned_ ? a : b, 149.5f / 256, c, c);
}
static const float g_named[4] = {52 / 255.f, 101 / 255.f, 129 / 255.f, 1}, g_valued[4] = {2 / 255.f, 38 / 255.f, 65 / 255.f, 1};
/* a name with its value under it; on the left x is the edge, on the right likewise. Returns where the next one goes */
static float fact_plate(int right, float x, float y, const char *name, const char *value, const float *named, const float *valued, float solid)
{
    const float a[4] = {g_named[0], g_named[1], g_named[2], solid}, b[4] = {g_valued[0], g_valued[1], g_valued[2], solid}, c[4] = {named[0], named[1], named[2], named[3] * solid}, d[4] = {valued[0], valued[1], valued[2], valued[3] * solid};
    plate(right ? x - 160 * P : x, y, 160 * P, 14 * P, a, right), tiny(name, right ? x - (small_wide(name) + 6) * P : x + 6 * P, y, P, c), y += 15 * P;
    plate(right ? x - 77 * P : x + 7 * P, y, 70 * P, 22 * P, b, right), figures(value, right ? x - (figure_wide(value) + 12) * P : x + 10 * P, y + 3 * P, P, d, 1);
    return y + 24 * P;
}
/* messages that run through a bar at the foot, on the left */
static void message_line(const menu_show *s, float x, float y)
{
    const float c[4] = {g_valued[0], g_valued[1], g_valued[2], s->ticker_solid}, white[4] = {1, 1, 1, s->ticker_solid}; float at = s->ticker_x; const char *p;
    for (plate(x, y, 320 * P, 18 * P, c, 0), p = s->ticker; *p && at < MENU_LINE; p++) { const char one[2] = {*p, 0}; const float w = menu_letter(*p); if (at >= 0 && at + w <= MENU_LINE) tiny(one, x + (9 + at) * P, y + 2 * P, P, white); at += w; }
}
static const char *speed_said(const menu_show *s, float kmh, char *t, int size) { snprintf(t, size, "%.0f", kmh * (s->miles ? .621371f : 1)); return t; }
/* ---- two dials for the views without a car in the picture, a small bow for the one from its seat */
static void needle(float x, float y, float k, float turn)
{
    const int n = picture("tachorpm1"), i = g_nq;
    if (n) quad(n, x - 8 * k, y - 58 * k, 16 * k, 77 * k, 20 / 256.f, 50 / 128.f, 36 / 256.f, 127 / 128.f, g_white, g_white);
    if (g_nq > i) g_q[i].turn = turn, g_q[i].about[0] = g_left + x * g_scale, g_q[i].about[1] = y * g_scale;
}
static float quiver(float to) { return SDL_min(to, 2.55f); }
static void signs(const menu_show *s, float x, float y, float k)                /* round the middle of a dial: heat and traction control inside, the parts on its right */
{
    static const float at[8][2] = {{126, 89}, {115, 103}, {133, 54}, {120, 20}, {128, 36}, {131, 73}, {81, 66}, {40, 67}}; int i;
    for (i = 0; i < 8; i++) sign(s, i, x + (at[i][0] - 71.5f) * k, y + (at[i][1] - 72.5f) * k, 24 * k);
}
static void broken(const menu_show *s, float x, float y, float k)               /* how much altogether, x = its middle; green or red where a race asks for a limit */
{
    char t[16]; const float *c = s->most < 0 ? g_blue : s->damage <= s->most ? g_met : g_missed;
    if (s->hurts) snprintf(t, sizeof t, "%d%%", s->damage), tiny(t, x - small_wide(t) / 2 * k, y, k, c);
}
static const char *gear_said(const menu_show *s, char *t, int size) { if (s->gear > 0) snprintf(t, size, "%d", SDL_min(s->gear, 9)); else snprintf(t, size, "%s", s->gear < 0 ? "R" : "N"); return t; }
static void two_dials(const menu_show *s, float x, float y, float k)            /* x = the middle between them */
{
    static const int kmh_to[9] = {140, 160, 180, 220, 240, 280, 320, 360, 440}, mph_to[7] = {140, 160, 180, 220, 240, 280, 100}; char p[64], t[16]; int n, m; const float left = x - 128 * k;
    const int *to = s->miles ? mph_to : kmh_to, all = s->miles ? 7 : 9; int is = SDL_clamp(s->miles ? s->mph_dial : s->kmh_dial, 1, all); const int revs = dial_of(s);
    snprintf(p, sizeof p, s->miles ? "tachomph%02d" : "tachokmh%02d", is), n = picture(p), snprintf(p, sizeof p, "tachol%d", revs + 1), m = picture(p);
    if (!n || !m) { dial(s, x - 78 * k, y, k); return; }
    quad(n, x, y, 145 * k, 128 * k, 111 / 256.f, 0, 1, 1, g_white, g_white), quad(m, left, y, 128 * k, 128 * k, 0, 0, 1, 1, g_white, g_white);
    figures(gear_said(s, t, sizeof t), left + 61 * k, y + 109 * k, k, g_blue, 0), snprintf(t, sizeof t, "%03.0f", fabsf(s->kmh) * (s->miles ? .621371f : 1)), figures(t, x + 40 * k, y + 109 * k, k, g_blue, 0);
    if (s->nitro > 0) { static const float hot[4] = {1, .25f, .2f, 1}; bow(n, 128, left + 67 * k, y + 71 * k, k, 69.5f, 63.5f, 55, 70, .8814f, 2.0822f * s->nitro, s->hot ? hot : g_white); }
    if (s->up) quad(n, left + 104 * k, y + 17 * k, 12 * k, 12 * k, 5 / 256.f, 5 / 128.f, 17 / 256.f, 17 / 128.f, g_white, g_white);
    signs(s, x + 60 * k, y + 71 * k, k), broken(s, x + 106 * k, y + 12 * k, k);
    needle(left + 67 * k, y + 71 * k, k, quiver(s->revs / 1000 / g_upto[revs] * 5.1711f - 2.6f)), needle(x + 60 * k, y + 71 * k, k, quiver(fabsf(s->kmh) / 3.6f * (s->miles ? .621371f : 1) * 18.55f / to[is - 1] - 2.55f));
}
static void seat_dial(const menu_show *s, float x, float y, float k)            /* 128 x 64: a bow that fills with the revs, gear and speed under it */
{
    const int n = picture(s->miles ? "tachomph0" : "tachokmh0"), f = picture("white letters") /* the original takes only the shape and paints it white */; char t[16];
    if (!n) { dial(s, x, y - 64 * k, k); return; }
    quad(n, x, y, 128 * k, 64 * k, 0, 0, 1, 1, g_white, g_white);
    if (f) bow(f, 256, x + 71 * k, y + 76 * k, k, 56.5f, 234.5f, 36, 60, -.29496f, 2.0612f * SDL_clamp(s->revs / SDL_max(s->max_revs, 1), 0, 1), g_white);
    snprintf(t, sizeof t, "%03.0f", fabsf(s->kmh) * (s->miles ? .621371f : 1)), figures(t, x + 48 * k, y + 47 * k, k, g_white, 0), figures(gear_said(s, t, sizeof t), x + 109 * k, y + 42 * k, k, g_white, 0);
}
/* the list of the drivers slides in for ten seconds; the player and who is beside them stay */
static void drivers(const menu_show *s, float right, float y)
{
    static const float yours[4] = {1, 1, .55f, 168 / 255.f}, theirs[4] = {1, 1, 1, 168 / 255.f}; const float wide = small_wide("6. WWW.-0:00:00"), name = small_wide("WWW.-0:00:00"); int i;
    for (i = 0; i < s->nrows; i++, y += 15 * P) {
        const int near = abs(i - s->own) <= 1; const float in = near ? 1 : SDL_clamp(SDL_min(10 - s->list, s->list), 0, 1), words = near ? 1 : SDL_clamp(SDL_min(10 - s->list, s->list) - .5f, 0, 1), *c = i == s->own ? yours : theirs; char t[32];
        const float back[4] = {g_named[0], g_named[1], g_named[2], 168 / 255.f * in}, ink[4] = {c[0], c[1], c[2], c[3] * words}; float a;
        if (in <= 0) continue;
        plate(right - wide * P, y, wide * P, 14 * P, back, 1);
        if (words <= 0) continue;
        snprintf(t, sizeof t, "%d.", i + 1), tiny(t, right - (wide + 2) * P, y, P, ink), tiny(s->row[i].name, right - (name + 2) * P, y, P, ink), t[0] = 0, a = fabsf(s->row[i].gap);
        if (s->row[i].there) snprintf(t, sizeof t, "%.20s", T(s->row[i].there > 1 ? 534 : 535)); else if (i == s->own) ; else if (s->row[i].laps) snprintf(t, sizeof t, "%+d %s", s->row[i].laps, T(81));
        else if (s->row[i].timed && a < 600) snprintf(t, sizeof t, "%c%d:%05.2f", s->row[i].gap < 0 ? '-' : '+', (int)a / 60, fmodf(a, 60)); else snprintf(t, sizeof t, "-:--.--");
        tiny(t, right - (small_wide(t) + 2) * P, y, P, ink);
    }
}
/* ---- while driving. Dial: 256 x 128, on the left the needle, on the right the dial with a small box for the gear and a wide one */
static void dial(const menu_show *s, float x, float y, float k)
{
    static const float c[4] = {1, 1, 1, 1}; char p[64], t[24]; int i, n; const int best = dial_of(s);
    snprintf(p, sizeof p, "tachorpm%d", best + 1);
    if (!(n = picture(p))) return;
    quad(n, x, y, 156 * k, 128 * k, 100 / 256.f, 0, 1, 1, c, c);
    snprintf(t, sizeof t, "%.0f", fabsf(s->kmh) * (s->miles ? .621371f : 1)), text(t, x + 50 * k, y + 106 * k, 42 * k, 21 * k, MIDDLE, .72f * k, 128);
    if (s->gear > 0) snprintf(t, sizeof t, "%d", s->gear); else snprintf(t, sizeof t, "%s", s->gear < 0 ? "R" : "N");
    text(t, x + 14 * k, y + 108 * k, 11 * k, 17 * k, MIDDLE, .55f * k, 128);
    { const float hot[4] = {1, .25f, .2f, 1}; if (s->nitro > 0) bow(n, 128, x + 73 * k, y + 72 * k, k, 67.5f, 68.5f, 53, 72, .459f, 2.39f * SDL_min(s->nitro, 1), s->hot ? hot : c); }
    if (s->dials != 2) broken(s, x + 113 * k, y + 10 * k, k);
    if (s->up) quad(n, x + 4 * k, y + 105 * k, 12 * k, 12 * k, 5 / 256.f, 5 / 128.f, 17 / 256.f, 17 / 128.f, c, c);
    for (i = 0; i < 8; i++) { static const float at[8][2] = {{126, 89}, {115, 103}, {133, 54}, {120, 20}, {128, 36}, {131, 73}, {81, 66}, {40, 67}}; sign(s, i, x + at[i][0] * k, y + at[i][1] * k, 24 * k); }        /* as in the original: on the right of the dial, heat and traction control inside it */
    i = g_nq, quad(n, x + (71.5f - 6.5f) * k, y + (72.5f - 58.5f) * k, 13 * k, 79 * k, 22 / 256.f, 49 / 128.f, 35 / 256.f, 1, c, c);
    if (g_nq > i) g_q[i].turn = (SDL_clamp(s->revs / 1000 / g_upto[best], 0, 1) * 2 - 1) * 2.541f, g_q[i].about[0] = g_left + (x + 71.5f * k) * g_scale, g_q[i].about[1] = (y + 72.5f * k) * g_scale;
}
/* without the dial the signs stand down the left side; there is also how much a race of the career allows */
static void hurts(const menu_show *s, float x, float y)
{
    int i; char t[32];
    if (!s->dials) for (i = 0; i < 7; i++, y += 35) sign(s, i, x, y, 24);
    if (s->most < 0 || s->dials == 1) return;
    { const float good[4] = {.4f, 1, .4f, 1}, bad[4] = {1, .3f, .2f, 1}, *c = s->damage <= s->most ? good : bad; snprintf(t, sizeof t, "%d %%", s->damage), text2(t, x, y, 60, 22, LEFT, .8f, c, c), snprintf(t, sizeof t, "/ %d %%", s->most), text(t, x + 50, y, 60, 22, LEFT, .8f, 100); }
}
/* the countdown as the original shows it (0x4e8884): white, black behind it, over the middle; within a second it shrinks from 262 to 37 lines of 600 and fades */
static void countdown(int n, float left)                  /* left 0 = only made ready */
{
    static bigfont f; static int tried, picture_; char t[12]; int pass, i; float size = (3 * left + .5f) * 75 * .8f, wide = 0, x; bigfont_cut q; const float off = SDL_max(1, floorf(size * .1f / .8f)) * .8f, solid = left * 192 / 255;
    if (!tried) {
        char full[420]; wr2_picture p;
        tried = 1, snprintf(full, sizeof full, "%s/stdstuff/BigFont.vef", g_game);
        if (bigfont_load(full, &f, &p)) picture_ = draw_menu_picture(&p), wr2_free_picture(&p); else fprintf(stderr, "%s is missing or damaged\n", full);
    }
    if (left <= 0) return;
    if (n > 0) snprintf(t, sizeof t, "%d", n); else snprintf(t, sizeof t, "GO!");
    if (!picture_) { const float c[4] = {1, 1, 1, 1}; text2(t, 324, 120, 200, 110, MIDDLE, 3.6f, c, c); return; }
    for (i = 0; t[i]; i++) if (bigfont_sign(&f, t[i], &q)) wide += q.step * size;
    for (pass = 0; pass < 2; pass++) for (x = 424 - wide / 2 + (pass ? 0 : off), i = 0; t[i]; i++) if (bigfont_sign(&f, t[i], &q)) {
        const float c[4] = {(float)pass, (float)pass, (float)pass, solid}, line = 240 - 80 + size / 2 + (pass ? 0 : off);
        quad(picture_, x + q.x * size, line + q.y * size, q.w * size, q.h * size, q.u0, q.v0, q.u1, q.v1, c, c), x += q.step * size;
    }
}
static void turned(int number, float x, float y, float w, float h, float turn, float u0, float v0, float u1, float v1, const uint8_t *colour)        /* around its middle */
{
    const float c[4] = {colour[0] / 255.f, colour[1] / 255.f, colour[2] / 255.f, colour[3] / 255.f}; const int at = g_nq;
    quad(number, x - w / 2, y - h / 2, w, h, u0, v0, u1, v1, c, c);
    if (g_nq > at) g_q[at].turn = turn, g_q[at].about[0] = g_left + x * g_scale, g_q[at].about[1] = y * g_scale;
}
static void map(const guide_map *m, float x, float y)    /* x, y: its middle */
{
    static const float cut[][4] = {[GUIDE_DOT] = {127, 159, 136, 168}, [GUIDE_CROSS] = {151, 159, 161, 169}, [GUIDE_POINTER] = {169, 159, 176, 169}, [GUIDE_START] = {179, 163, 191, 169}}; int i; const int font = picture("Font1_big");
    for (i = 0; i < m->nstrokes; i++) { const guide_stroke *s = &m->stroke[i]; const float dx = s->b[0] - s->a[0], dy = s->b[1] - s->a[1]; turned(0, x + (s->a[0] + s->b[0]) / 2, y + (s->a[1] + s->b[1]) / 2, hypotf(dx, dy), s->wide, atan2f(dy, dx), 0, 0, 1, 1, s->colour); }
    for (i = 0; font && i < m->nmarks; i++) { const guide_mark *k = &m->mark[i]; const float *c = cut[k->what]; const float wide = k->what == GUIDE_POINTER ? k->size * 5 / 9 : k->size, high = k->what == GUIDE_START ? k->size / 2 : k->size; turned(font, x + k->at[0], y + k->at[1], wide, high, k->turn, c[0] / 256, c[1] / 256, c[2] / 256, c[3] / 256, k->colour); }
}
/* off the track: how far, where it is, and whether the place still counts. Ours */
static void astray(const menu_show *s)
{
    char t[96]; const float y = 176, c = cosf(s->back), q = sinf(s->back); static const uint8_t dark[4] = {0, 0, 0, 170}, bright[4] = {255, 196, 64, 255}; static const float plain[4] = {1, 1, 1, 1}, warns[4] = {1, .45f, .35f, 1}; int i, k; const int pad = controls_has(BY_PAD) && g_controls.bind[BY_PAD][DO_RESET];
    for (k = 0; k < 2; k++) for (i = -1; i < 2; i++) {           /* an arrow of three strokes */
        const float x0 = i * 6.2f, y0 = i ? -8.f : 2, x = c * x0 - q * y0, z = q * x0 + c * y0;
        turned(0, 424 + x + (k ? 0 : 1), y - 22 + z + (k ? 0 : 1), k ? 5.5f : 8.f, (i ? 19.f : 27.f) + (k ? 0 : 2.5f), s->back - i * .785f, 0, 0, 1, 1, k ? bright : dark);
    }
    if (s->elsewhere) snprintf(t, sizeof t, "Another part of the track: your place does not count here"); else snprintf(t, sizeof t, s->miles ? "Off the track: %.0f ft" : "Off the track: %.0f m", s->miles ? s->beyond * 3.28084f : s->beyond);
    text2(t, 124, y, 600, 26, MIDDLE, 1, s->elsewhere ? warns : plain, s->elsewhere ? warns : plain);
    if (s->elsewhere || s->beyond > 40) snprintf(t, sizeof t, "%s: back to where you left it", controls_name(DO_RESET, pad ? BY_PAD : BY_KEY)), text(t, 224, y + 24, 400, 20, MIDDLE, .8f, 160);
}
/* the start light, drawn by us: as coarse as pictures were in 1997, two hooded lamps in a dark box */
enum { LAMP = 24 };
static int start_lamp(int green, int on)
{
    static int made[4] = {-1, -1, -1, -1}; static uint8_t dot[LAMP * LAMP * 4]; int x, y, k, *n = &made[green * 2 + on]; wr2_picture p = {0};
    if (*n >= 0) return *n;
    for (y = 0; y < LAMP; y++) for (x = 0; x < LAMP; x++) {
        const float a = (x + .5f) / LAMP * 2 - 1, b = (y + .5f) / LAMP * 2 - 1, r = sqrtf(a * a + b * b), shine = SDL_max(0, 1 - hypotf(a + .3f, b + .35f) * 2.2f), body = on ? 1.1f - .45f * r : .30f - .14f * r; float c[3];
        c[2] = green ? .15f : 1, c[1] = green ? 1 : .10f, c[0] = green ? .20f : .06f;
        for (k = 0; k < 3; k++) { float v = r < .82f ? c[k] * body + shine * (on ? .7f : .25f) : b < 0 ? .10f : .16f; v = SDL_clamp(v, 0, 1), dot[(y * LAMP + x) * 4 + k] = (uint8_t)((int)(v * 15 + .5f) * 17); }
        dot[(y * LAMP + x) * 4 + 3] = r < 1 ? 255 : 0;
    }
    p.w = p.h = LAMP, p.levels = 1, p.kind = 4, p.data[0] = dot, p.size[0] = sizeof dot;
    return *n = draw_menu_picture(&p);
}
static void start_light(int go)
{
    static const float white[4] = {1, 1, 1, 1}; int i; const float x = 344, y = 96;
    box(x - 3, y - 3, 166, 86, 10, 10, 10, 255), box(x, y, 160, 80, 58, 56, 50, 255), box(x, y, 160, 3, 96, 93, 84, 255), box(x, y + 77, 160, 3, 30, 29, 26, 255);
    for (i = 0; i < 2; i++) { box(x + 7 + 76 * i, y + 5, 70, 70, 26, 25, 23, 255); quad(start_lamp(i, i == go), x + 10 + 76 * i, y + 8, 64, 64, 0, 0, 1, 1, white, white); }
}
static void arrow(const guide_arrow *a, float y)         /* a row of the picture for each kind */
{
    const int e = abs(a->kind) - 1, n = picture("Pfeile"); const float c[4] = {a->colour[0], a->colour[1], a->colour[2], a->shown}, u = (float)(e >> 2) / 2, v = (e & 3) * 60 / 256.f;
    if (n) quad(n, 360, y, 128, 60, a->kind < 0 ? u + .5f : u, v, a->kind < 0 ? u : u + .5f, v + 60 / 256.f, c, c);
}
#define MIRROR_W 250.f
#define MIRROR_H 58.f
int menu_mirror(int w, int h, int *mw, int *mh) { view(w, h), *mw = (int)(MIRROR_W * g_scale), *mh = (int)(MIRROR_H * g_scale); return *mw >= 8 && *mh >= 8; }
/* the plates: the lap at the top right, all others down the left side */
static float plates(const menu_show *s, float l, float r)
{
    char t[64]; float y = 10; int i;
#define FACT_PLATE(name, colour) y = fact_plate(0, l, y, name, t, g_white, colour, 1)
    if (s->gates) snprintf(t, sizeof t, "%d/%d", s->gate, s->gates), fact_plate(1, r, 10, T(544), t, g_white, g_white, 1); else if (s->kind < RACE_DEATH) snprintf(t, sizeof t, "%d/%d", SDL_min(s->lap, s->laps), s->laps), fact_plate(1, r, 10, T(542), t, g_white, g_white, 1);
    if (s->cars > 1) snprintf(t, sizeof t, "%d/%d", s->place, s->still ? s->still : s->cars), FACT_PLATE(T(545), g_white);
    if (s->left > 0) snprintf(t, sizeof t, "%.1f", s->left), FACT_PLATE(T(124), s->left < 5 ? g_missed : g_white);
    clock_of(s->gates ? s->time : s->lap_time, t, sizeof t); if (s->time > 0) FACT_PLATE(T(s->gates ? 549 : 546), g_white);
    if (s->best > 0 && !s->gates) clock_of(s->best, t, sizeof t), FACT_PLATE(T(547), g_white);
    if (s->last > 0 && !s->gates) clock_of(s->last, t, sizeof t), FACT_PLATE(T(548), g_white);
    if (s->gold > 0) clock_of(s->gold, t, sizeof t), FACT_PLATE(T(34), s->time > s->gold ? g_missed : g_white);
    if (s->limit > 0) clock_of(s->limit, t, sizeof t), FACT_PLATE(T(181), s->time > s->limit ? g_missed : g_white);
    if (s->target > 0) clock_of(s->target, t, sizeof t), FACT_PLATE("To beat", s->best > 0 && s->best <= s->target ? g_met : g_white);
    if (s->average_asked > 0) { char v[16], w[8]; speed_said(s, s->average, t, sizeof t), snprintf(v, sizeof v, "/%s", speed_said(s, (float)s->average_asked, w, sizeof w)), SDL_strlcat(t, v, sizeof t), FACT_PLATE(T(528), s->average >= s->average_asked ? g_met : g_white); }
    if (s->fast_asked > 0) snprintf(t, sizeof t, "%d/%d", s->fast_done, s->fast_asked), FACT_PLATE(T(527), s->fast_done >= s->fast_asked ? g_met : g_white);
    if (s->drifts_asked > 0) snprintf(t, sizeof t, "%d/%d", s->drifts, s->drifts_asked), FACT_PLATE(T(126), s->drifts >= s->drifts_asked ? g_met : g_white);
    if (s->drift > 4 || s->drifted > 0) { const int n = s->drift > 4 ? s->drift : s->drifted; snprintf(t, sizeof t, "%d", n), FACT_PLATE(T(127), n >= 10 ? g_met : g_white); }
    if (s->combo) snprintf(t, sizeof t, "%d", abs(s->combo)), FACT_PLATE(T(TRICK_TEXT_COMBO), s->combo < 0 ? g_missed : g_met);
    for (i = 0; i < s->ntricks && !(s->count > 0 || s->there); i++) {
        const float v = fabsf(s->trick[i].value), *c = s->trick[i].value < 0 ? g_missed : g_met; const int k = s->trick[i].kind;
        snprintf(t, sizeof t, k == TRICK_TWO ? "%.1f" : "%.0f", k != TRICK_OVERTAKE && k != TRICK_TWO && s->miles ? v * 3.28084f : v), y = fact_plate(0, l, y, T(k == TRICK_OVERTAKE ? TRICK_TEXT_OVERTAKE : k == TRICK_TWO ? TRICK_TEXT_TWO : TRICK_TEXT_JUMP), t, g_white, c, s->trick[i].solid);
    }
    return y;
}
/* a replay looks like a film: a strip runs along the top and the bottom, a camera at the top right */
static void strips(const menu_show *s, float edge)
{
    const int film = picture("filmstreifen"), sign_ = picture("InstRepLogo"); const float wide = 848 - 2 * edge, run = s->clock * 10 - floorf(s->clock * 10), each = wide / 10; int i;
    if (film) for (i = 0; i < 11; i++) { const float a = i ? (float)i - run : 0, b = SDL_min((float)i + 1 - run, 10); if (b > a) quad(film, edge + a * each, 0, (b - a) * each, 60, a - i + run, 0, b - i + run, 1, g_white, g_white), quad(film, edge + a * each, 420, (b - a) * each, 60, a - i + run, 0, b - i + run, 1, g_white, g_white); }
    if (sign_) quad(sign_, 848 - edge - 88, 66, 72, 72, 0, 0, 1, 1, g_white, g_white);
}
void menu_drive(int w, int h, const menu_show *s)
{
    char t[64]; float edge, column = 110; const int original = s->dials != 2; const float white[4] = {1, 1, 1, 1}, gold[4] = {1, .8f, .25f, 1}, low[4] = {1, .3f, .2f, 1};
    if (!g_c) { draw_over(g_q, g_nq = 0); return; }
    view(w, h), edge = -g_left / g_scale;
    if (s->film) {
        if (original) strips(s, edge);
        if (s->done >= 0) box(edge + 60, original ? 412.f : 462.f, 728 - 2 * edge, 3, 0, 0, 0, 150), box(edge + 60, original ? 412.f : 462.f, (728 - 2 * edge) * SDL_clamp(s->done, 0, 1), 3, 200, 40, 30, 230);
        text(s->film, 24, original ? 386.f : 436.f, 800, 22, MIDDLE, .85f, 192);
        if (s->help) text(s->help, 24, original ? 364.f : 414.f, 800, 22, MIDDLE, .75f, 144);
        draw_over(g_q, g_nq);
        return;
    }
    if (s->dials && original && (s->view == VIEW_BONNET || s->view == VIEW_BUMPER)) two_dials(s, 424, 480 - 128 * 1.15f - 4, 1.15f);
    else if (s->dials && original && s->view == VIEW_INSIDE) seat_dial(s, 848 - edge - 154 * 1.15f, 480 - 64 * 1.15f - 4, 1.15f);
    else if (s->dials) dial(s, 848 - edge - 156 * 1.15f - 12, 480 - 128 * 1.15f - 10, 1.15f);
    if (s->ticker && s->ticker_solid > 0) message_line(s, original ? edge + 1 : edge + 9, 446);
    if (original) { if (s->cars) column = plates(s, edge + 8, 848 - edge - 8) + 6; if (s->nrows && !s->there) drivers(s, 848 - edge - 8, 184); }
    if (s->deflector) snprintf(t, sizeof t, "Deflector  %d", s->deflector), text2(t, 324, s->dials == 1 && (s->view == VIEW_BONNET || s->view == VIEW_BUMPER) ? 256.f : s->arm ? 396.f : 420.f, 200, 20, MIDDLE, .75f, gold, gold);
    if (s->arm) {                                        /* the weapon in hand, how much is left of it, and the sight */
        const float x = 330, y = s->dials == 1 && (s->view == VIEW_BONNET || s->view == VIEW_BUMPER) ? 300.f : 440.f, part = s->arm_full > 0 ? (float)s->arm_count / s->arm_full : 0; const float *k = s->arm_busy ? gold : s->arm_count ? white : low;
        if (s->arm_wait) snprintf(t, sizeof t, "Weapons in %d s", s->arm_wait); else snprintf(t, sizeof t, "%s  %d", s->arm_name, s->arm_count);
        text2(t, x - 60, y - 24, 308, 24, MIDDLE, .95f, k, k), box(x - 2, y + 2, 192, 8, 0, 0, 0, 130), box(x, y + 4, 188 * part, 4, 230, 200, 90, 230);
        if (s->chased && fmodf(s->clock, .4f) < .25f) text2("Missile behind you", 224, 392, 400, 24, MIDDLE, 1, low, low);
        if (s->aim) {
            const float cx = 424 + 240 * s->aim_at[0], cy = 240 - 240 * s->aim_at[1], r = s->aim == 2 ? 9.f : 6.f; const float c[3] = {s->aim == 2 ? 255.f : 235.f, s->aim == 2 ? 60.f : 235.f, s->aim == 2 ? 40.f : 235.f}, a = s->aim == 2 ? 235.f : 120.f;
            box(cx - r - 7, cy - .7f, 8, 1.4f, c[0], c[1], c[2], a), box(cx + r - 1, cy - .7f, 8, 1.4f, c[0], c[1], c[2], a), box(cx - .7f, cy - r - 7, 1.4f, 8, c[0], c[1], c[2], a), box(cx - .7f, cy + r - 1, 1.4f, 8, c[0], c[1], c[2], a);
        }
    }
    if (s->nitro >= 0 && !s->dials) { const float x = 848 - edge - 156, y = 452; box(x - 2, y - 2, 144, 12, 0, 0, 0, 130), box(x, y, 140 * SDL_min(s->nitro, 1), 8, s->hot ? 230.f : s->boost ? 255.f : 60.f, s->hot ? 40.f : s->boost ? 170.f : 140.f, s->boost || s->hot ? 40.f : 255.f, 230); }
    if (s->mirror > 0) { const float x = 424 - MIRROR_W / 2, c[4] = {s->mirror, s->mirror, s->mirror, 1}; box(x - 3, 5, MIRROR_W + 6, MIRROR_H + 6, 12, 12, 13, 235), quad(DRAW_MIRROR, x, 8, MIRROR_W, MIRROR_H, 1, 0, 0, 1, c, c); }
    if (s->turn.kind) arrow(&s->turn, (s->left > 0 && !original ? 66.f : 15.f) + (s->mirror > 0 ? MIRROR_H + 4 : 0));
    if (s->map) map(s->map, 848 - edge - 16 - GUIDE_MAP, (!s->cars ? 14.f : original ? 50.f : 108.f) + GUIDE_MAP);
    if (s->hurts) hurts(s, edge + 16, column);
    if (s->beyond > 0) astray(s);
    if (s->wreck && !s->cars) text2(T(537), 224, 110, 400, 50, MIDDLE, 1.6f, white, gold);
    if (!original || !s->cars) {                         /* overtaking, two wheels, jumps; drifts have their own place above */
        const float good[4] = {.4f, 1, .4f, 1}; float y = 138 + (s->mirror > 0 ? MIRROR_H + 4 : 0); int i;
        if (s->combo) { const float *c = s->combo < 0 ? low : good; snprintf(t, sizeof t, "%dx %s", abs(s->combo), T(TRICK_TEXT_COMBO)), text2(t, 224, y, 400, 28, MIDDLE, 1.1f, c, c), y += 28; }
        for (i = 0; i < s->ntricks && !(s->cars && (s->count > 0 || s->there)); i++) {
            const float v = fabsf(s->trick[i].value), *k = s->trick[i].value < 0 ? low : good, c[4] = {k[0], k[1], k[2], s->trick[i].solid};
            if (s->trick[i].kind == TRICK_OVERTAKE) snprintf(t, sizeof t, "%s +%.0f", T(TRICK_TEXT_OVERTAKE), v);
            else if (s->trick[i].kind == TRICK_TWO) snprintf(t, sizeof t, "%s %.1f %s", T(TRICK_TEXT_TWO), v, T(TRICK_TEXT_SECONDS));
            else snprintf(t, sizeof t, "%s %.0f %s", T(TRICK_TEXT_JUMP), s->miles ? v * 3.28084f : v, s->miles ? "ft" : T(TRICK_TEXT_METRES));
            text2(t, 224, y, 400, 24, MIDDLE, .95f, c, c), y += 24;
        }
    }
    if ((!original || !s->cars) && (s->drift > 4 || s->drifted > 0)) {                /* points of the one under way, for a moment those of the one done */
        const int over = s->drift <= 4, n = over ? s->drifted : s->drift; const float good[4] = {.4f, 1, .4f, 1}, poor[4] = {1, .8f, .25f, 1}, *c = n >= 10 ? good : poor;
        snprintf(t, sizeof t, over ? "+%d" : "%d", n), text(T(127), 324, 80 + (s->mirror > 0 ? MIRROR_H + 4 : 0), 200, 22, MIDDLE, .8f, 128), text2(t, 324, 96 + (s->mirror > 0 ? MIRROR_H + 4 : 0), 200, 40, MIDDLE, 1.4f, c, c);
    }
    if (s->drifts_asked > 0 && !original) { const float *c = s->drifts >= s->drifts_asked ? gold : white; const float x = edge + 16; snprintf(t, sizeof t, "%d / %d", s->drifts, s->drifts_asked), text(T(126), x, 382, 160, 22, LEFT, .7f, 128), text2(t, x, 400, 160, 30, LEFT, 1, c, c); }
    if (s->cars) {
        const float r = 848 - edge - 16, l = edge + 16;
        if (s->gap) { const float good[4] = {.4f, 1, .4f, 1}, *k = s->behind > 0 ? low : good; snprintf(t, sizeof t, "%+.2f", s->behind), text2(t, r - 310, 10, 110, 32, RIGHT, 1.1f, k, k); }
        if (s->third) {                                 /* a third of the lap */
            const float good[4] = {.4f, 1, .4f, 1}, *k = s->part_behind > 0 ? low : good;
            snprintf(t, sizeof t, "%d/3", s->third), text(t, r - 310, 42, 40, 22, RIGHT, .7f, 100), text(clock_of(s->part_time, t, sizeof t), r - 270, 42, 70, 22, RIGHT, .8f, 128);
            if (s->rated) snprintf(t, sizeof t, "%+.2f", s->part_behind), text2(t, r - 310, 60, 110, 24, RIGHT, .8f, k, k);
        }
        if (s->kind == RACE_RUSH) {
            snprintf(t, sizeof t, "Stopped: %d", s->score), text2(t, 224, 40, 400, 30, MIDDLE, 1.2f, gold, gold);
            if (!s->there) { const float *k = s->limit_left < 10 ? low : white; snprintf(t, sizeof t, "%d:%02d", (int)ceilf(fmaxf(0, s->limit_left)) / 60, (int)ceilf(fmaxf(0, s->limit_left)) % 60), text2(t, 324, 4, 200, 36, MIDDLE, 1.4f, k, k); }
        }
        if (!original) {
        if (s->cars > 1) snprintf(t, sizeof t, "%d/%d", s->place, s->still ? s->still : s->cars), text2(t, l, 10, 120, 44, LEFT, 1.7f, white, white);
        if (s->gates) snprintf(t, sizeof t, "%s %d/%d", T(544), s->gate, s->gates), text(t, l, s->cars > 1 ? 74.f : 14.f, 200, 22, LEFT, .8f, 128);
        if ((!s->gates || s->cars > 1) && s->kind < RACE_DEATH) snprintf(t, sizeof t, "%s %d/%d", T(81), SDL_min(s->lap, s->laps), s->laps), text(t, l, 52, 160, 22, LEFT, .8f, 128);
        if (s->left > 0) { const float *k = s->left < 5 ? low : white; snprintf(t, sizeof t, "%.1f", s->left), text2(t, 324, 14, 200, 50, MIDDLE, 1.8f, k, k); }
        if (s->limit > 0 && !s->there) text(T(181), r - 190, 82, 100, 22, RIGHT, .7f, 100), text(clock_of(s->limit, t, sizeof t), r - 80, 82, 80, 22, RIGHT, .8f, s->time > s->limit ? 80.f : 128.f);
        if (s->target > 0) text("To beat", r - 190, 82, 100, 22, RIGHT, .7f, 100), text(clock_of(s->target, t, sizeof t), r - 80, 82, 80, 22, RIGHT, .8f, s->best > 0 && s->best <= s->target ? 255.f : 128.f);
        text(clock_of(s->time, t, sizeof t), r - 160, 10, 160, 32, RIGHT, 1.2f, 128);
        if (s->gates && s->cars == 1) { if (s->gold > 0) text(T(34), r - 190, 42, 100, 22, RIGHT, .7f, 100), text(clock_of(s->gold, t, sizeof t), r - 80, 42, 80, 22, RIGHT, .8f, s->time > s->gold ? 80.f : 128.f); }
        else text(T(176), r - 190, 42, 100, 22, RIGHT, .7f, 100), text(clock_of(s->best, t, sizeof t), r - 80, 42, 80, 22, RIGHT, .8f, 128);
        if (s->last > 0) text(T(103), r - 190, 62, 100, 22, RIGHT, .7f, 100), text(clock_of(s->last, t, sizeof t), r - 80, 62, 80, 22, RIGHT, .8f, 128);
        }
        if (s->burst) text2(T(536), 174, 344, 500, 26, MIDDLE, 1, gold, gold);
        if (s->said) text2(s->said, 174, 370, 500, 26, MIDDLE, 1, gold, gold);
        if (s->news && !s->there) snprintf(t, sizeof t, "%.40s %s", s->news, T(540)), text2(t, 174, 396, 500, 26, MIDDLE, 1, gold, gold);
        if (s->light) start_light(s->light == 2);
        else if (s->cars) countdown(s->count, s->count >= 0 ? s->count_left : 0);
        if (s->kind == RACE_FLEE || s->kind == RACE_CHASE) {
            const int fox = s->kind == RACE_FLEE; const float *c = fox == (s->fled > 0) ? low : white;
            if (s->hunters > 0) snprintf(t, sizeof t, fox ? "The hunters start in %.0f s" : "The fox is off: %.0f s", ceilf(s->hunters)); else if (s->fled > 0) snprintf(t, sizeof t, fox ? "Get ahead: %.0f s" : "Hold the fox: %.0f s", ceilf(s->fled)); else snprintf(t, sizeof t, fox ? "Stay ahead" : "Overtake the fox");
            if (!s->there && s->count < 0) text2(t, 224, 96, 400, 26, MIDDLE, 1, c, c);
        }
        if (s->there && s->won) text2(s->wreck ? T(537) : s->kind == RACE_FLEE ? s->won > 0 ? "Escaped" : "Caught" : s->kind == RACE_CHASE ? s->won > 0 ? "Fox caught" : "The fox escaped" : s->won > 0 ? "Winner" : s->kind == RACE_RUSH ? "Time is up" : T(539), 124, 110, 600, 60, MIDDLE, 2, white, gold);
        if (s->there && s->won && s->kind >= RACE_DEATH) snprintf(t, sizeof t, "%d.", s->place), text2(t, 324, 170, 200, 80, MIDDLE, 2.6f, white, gold);
        if (s->there && s->won) ;
        else if (s->there) text2(T(s->wreck ? 537 : s->there == 3 ? 539 : s->there == 2 ? 534 : 535), 224, 110, 400, 60, MIDDLE, 2, white, gold), snprintf(t, sizeof t, "%d.", s->place), text2(t, 324, 170, 200, 80, MIDDLE, 2.6f, white, gold);
    }
    draw_over(g_q, g_nq);
}
int menu_draw(int w, int h, int scene)
{
    int i;
    view(w, h), g_skinned = g_skin != 0;
    switch (g_page) {
    case MENU_MAIN: case MENU_PAUSE:
        frame(T(g_page == MENU_MAIN ? 4 : 22), g_page == MENU_MAIN ? "Logos/FreeRide.tga" : "Logos/Drive.tga", T(2), scene, NULL);
        if (g_page == MENU_MAIN && !g_skinned) image("BGround/TitleLogo.tga", 190, 230, 250, 49, 255, 255, 255, 255);
        if (g_page == MENU_MAIN) text("openWR2CE " VERSION, 190, 282, 250, 18, MIDDLE, .7f, 128);
        g_big = g_page == MENU_MAIN ? .9f : 1;
        if (g_page == MENU_MAIN) for (i = 0; i < MAIN_ROWS; i++) choice(g_main[i] > 0 ? T(g_main[i]) : g_main[i] == -1 ? "Drive now" : g_main[i] == -2 ? "Surprise me" : g_main[i] == -3 ? "N.I.C.E. games" : g_main[i] == -4 ? "Films, music" : "Records", g_main_y[i], i); else for (i = 0; i < PAUSE_ROWS; i++) if (pauses(i)) choice(g_pause[i] > 0 ? T(g_pause[i]) : g_pause[i] ? "Set-up" : "Photo mode", g_pause_y[i], i);
        g_big = 1;
        break;
    case MENU_TRACK: page_track(scene); break;
    case MENU_CAR: page_car(scene); break;
    case MENU_RACE: page_race(scene); break;
    case MENU_OPTIONS: page_options(scene); break;
    case MENU_GRAPHICS: page_graphics(scene); break;
    case MENU_DISPLAY: page_display(scene); break;
    case MENU_FILMS: page_films(scene); break;
    case MENU_RECORDS: page_records(scene); break;
    case MENU_CONTROLS: page_controls(scene); break;
    case MENU_STEERING: page_steering(scene); break;
    case MENU_SETUP: page_setup(scene); break;
    case MENU_PLAYER: page_player(scene); break;
    case MENU_STATS: page_stats(scene); break;
    case MENU_RESULT: page_result(scene); break;
    case MENU_CAREER: page_career(scene); break;
    case MENU_MISSION: page_mission(scene); break;
    case MENU_VERDICT: page_verdict(scene); break;
    case MENU_SERIES: page_series(scene); break;
    case MENU_TABLE: page_table(scene); break;
    case MENU_SHEET: page_sheet(scene); break;
    }
    draw_over(g_q, g_nq), g_skinned = 0;
    return g_nq;
}
static int g_load_pic, g_load_tall;
void menu_loads(const char *scenery, int lot)
{
    wr2_picture p; const int which = !scenery || SDL_strncasecmp(scenery, "n2_", 3) ? 0 : SDL_strncasecmp(scenery + 3, "N1", 2) ? SKIN_NICE2 : SKIN_NICE1;
    g_load_pic = 0, g_load_tall = which == SKIN_NICE1;
    if (which && skin_loading(which, which == SKIN_NICE1 ? nice1_folder() : g_nice, lot, &p)) g_load_pic = draw_menu_picture(&p), wr2_free_picture(&p);
}
void menu_loading(int w, int h, int tip, float part)
{
    view(w, h), g_skinned = g_skin != 0;
    if (g_load_pic) {                                    /* over the whole window; N.I.C.E. 1's only as high as it is, for its slogan stands at the top */
        const float c[4] = {1, 1, 1, 1}, wide = g_w / g_scale, high = wide * 9 / 16, all = 480 * 16 / 9.f;
        box(-g_left / g_scale, 0, wide, 480, 0, 0, 0, 255);
        if (wide <= all) quad(g_load_pic, -g_left / g_scale, 0, wide, 480, .5f - wide / all / 2, 0, .5f + wide / all / 2, 1, c, c);
        else if (g_load_tall) quad(g_load_pic, 424 - all / 2, 0, all, 480, 0, 0, 1, 1, c, c);
        else quad(g_load_pic, -g_left / g_scale, 0, wide, 480, 0, .5f - 240 / high, 1, .5f + 240 / high, c, c);
    } else if (g_skinned) { const int page = g_page; g_page = MENU_MAIN, behind_all(1), g_page = page; } else cover("BGround/TitleCover.tga");
    if (part < 0) { draw_over(g_q, g_nq), g_skinned = 0; return; }
    if (g_load_pic) box(314, 416, 220, 44, 0, 0, 0, 140);
    text(T(60), 324, 420, 200, 30, MIDDLE, 1, 192);
    part = SDL_min(part, 1), box(324, 452, 200, 3, 0, 0, 0, 160);
    if (g_skinned) box(324, 452, 200 * part, 3, 255 * g_tint[SKIN_CHOSEN][0], 255 * g_tint[SKIN_CHOSEN][1], 255 * g_tint[SKIN_CHOSEN][2], 255); else box(324, 452, 200 * part, 3, 220, 220, 220, 255);
    if (tip > 0 && tip < FRONT_TEXTS && T(tip)[0]) box(448, 98, 234, 190, 0, 0, 0, 150), lines(T(tip), 460, 110, 210, .8f, 208, 408);
    draw_over(g_q, g_nq), g_skinned = 0;
}

/* ---- what the player does */
static int step(int v, const int *list, int n, int by) { int i = 0, k; for (k = 0; k < n; k++) if (list[k] == v) i = k; return list[(i + by + n) % n]; }
static void to_plan(void) { series *q = g_c->cup; snprintf(q->car, sizeof q->car, "%s", g_c->car), q->paint = g_c->paint, g_c->changed = 1; }
static int turn_plan(int row, int by)
{
    static const int laps[] = {1, 2, 3, 5, 10}; series *q = g_c->cup; int i, at;
    const int r = row - C_RACES;
    g_c->changed = 1;
    switch (row) {
    case C_CAR: if (by > 0) g_pick = 1, menu_open(MENU_CAR); break;
    case C_PAINT: paint(by), to_plan(); break;
    case C_SETUP: if (by > 0) g_setup_from = MENU_SERIES, g_row[MENU_SETUP] = 0, g_page = MENU_SETUP; break;
    case C_RIVALS: at = (q->rivals > 3) + 2 * (g_nice[0] ? q->others : 0), i = g_nice[0] ? 6 : 2, at = (at + by + i) % i, q->rivals = at & 1 ? 7 : 3, q->others = at / 2; break;
    case C_LIGHT: q->light = (q->light + by + 5) % 5; break;
    case C_RAIN: q->rain = (q->rain + by + 9) % 9; break;
    case C_LAPS: at = plan_laps(), at = step(at ? at : 3, laps, 5, at ? by : 0); for (i = 0; i < q->n; i++) if (q->race[i].laps) q->race[i].laps = at; break;
    case C_POINTS: q->table = (q->table + by + SERIES_TABLES) % SERIES_TABLES; break;
    case C_GRID: q->grid = (q->grid + by + GRIDS) % GRIDS; break;
    default: if (r >= 0 && r < q->n) { static const int own[] = {0, 1, 2, 3, 4, 5, 10, 15, 20}; q->race[r].laps = step(q->race[r].laps, own, 9, by); }
    }
    return MENU_STAY;
}
static int ok_plan(int row)
{
    series *q = g_c->cup; const int r = row - C_RACES; int i;
    if (r < 0) return turn_plan(row, 1);
    if (r < q->n || (r == q->n && q->n < SERIES_RACES)) { g_pick = 2 + r; if (r < q->n) snprintf(g_c->scenery, sizeof g_c->scenery, "%s", q->race[r].scenery), g_c->track = q->race[r].track; menu_open(MENU_TRACK); }
    else if (r == q->n + 1) { i = q->n ? q->n : 5, menu_season(q, i), g_row[MENU_SERIES] = C_RACES + q->n + 1, g_c->changed = 1; }
    else if (r == q->n + 2) {
        if (!may(PROFILE_CAR, car_now())) { g_pick = 1, menu_open(MENU_CAR); return MENU_STAY; }
        to_plan(), q->alike = g_own.alike;
        if (!series_begin(q, SDL_rand(1 << 24))) { plan_ready(); return MENU_STAY; }
        take_cup(1);
        return MENU_GO;
    }
    return MENU_STAY;
}
static int picked(void)                                  /* on the track or car page, for the championship */
{
    series *q = g_c->cup; const int r = g_pick - 2;
    if (r < 0) to_plan(), g_row[MENU_SERIES] = C_CAR;
    else {
        const front_track *t = &g_front.track[track_now()];
        if (t->way) return MENU_STAY;                    /* gates have no opponents */
        if (r >= q->n) series_add(q, t->place, t->number, plan_laps() ? plan_laps() : 3); else snprintf(q->race[r].scenery, sizeof q->race[r].scenery, "%.31s", t->place), q->race[r].track = t->number;
        g_row[MENU_SERIES] = C_RACES + (r >= SERIES_RACES - 1 ? r : r + 1), g_c->changed = 1;
    }
    menu_open(MENU_SERIES);
    return MENU_STAY;
}
static int sheet_does(int by)
{
    const menu_leaf *p = pages_top(); const int row = *pages_row(); int r;
    if (!p) return MENU_STAY;
    memset(&g_sheet, 0, sizeof g_sheet), p->fill(&g_sheet, row);                              /* it may have moved on since it was drawn */
    if (!g_sheet.film && (row < 0 || row >= g_sheet.n || g_sheet.r[row].can < (by ? ROW_TURN : ROW_OK))) return MENU_STAY;
    r = p->act(row, by);
    if (g_page == MENU_SHEET && !pages_top()) menu_open(g_under);
    return r;
}
int menu_pick(int row, int by) { *pages_row() = row; return g_page == MENU_SHEET ? sheet_does(by) : MENU_STAY; }
/* a car that is not the player's: bought, hired for one race, or tried alone on one of the original's three tracks */
static int g_asked, g_too_much;
static int cost_of(int row) { return row ? profile_price(PROFILE_RENT, g_front.car[g_car[car_now()].own].score) : price(PROFILE_CAR, car_now()); }
static void offer_fill(menu_sheet *s, int at)
{
    const int now = car_now(), money = profile_money(g_c->who, points()); int i; const front_car *c = g_car[now].own >= 0 ? &g_front.car[g_car[now].own] : NULL;
    snprintf(s->head, sizeof s->head, "%s", g_car[now].title), snprintf(s->car, sizeof s->car, "%s", g_c->car), s->paint = g_c->paint;
    if (!c) return;
    for (i = 0; i < 5; i++) {
        sheet_row *r = &s->r[s->n++]; const int p = cost_of(i);
        snprintf(r->left, sizeof r->left, "%s", i == 0 ? "Buy it" : i == 1 ? T(64) : T(g_rest.test_name[i - 2])), snprintf(r->right, sizeof r->right, g_asked == i + 1 ? "Sure? %d" : "%d", p), r->can = ROW_OK, r->dim = p > money;
        if (i > 1 && !g_rest.test_name[i - 2]) s->n--;
    }
    snprintf(s->fact[0][0], 48, "Money"), snprintf(s->fact[0][1], 48, "%d", money), snprintf(s->fact[1][0], 48, "Power"), snprintf(s->fact[1][1], 48, "%d hp", c->hp), snprintf(s->fact[2][0], 48, "Top speed"), snprintf(s->fact[2][1], 48, g_c->miles ? "%.0f mph" : "%.0f km/h", c->top * (g_c->miles ? .621371f : 1)), s->nfacts = 3;
    snprintf(s->note, sizeof s->note, "%s", g_too_much ? T(71) : at == 1 ? "For the next race only." : at > 1 ? T(173) : "");
}
static int offer_act(int row, int by)
{
    int i; const int now = car_now(), p = g_car[now].own >= 0 ? cost_of(row) : -1;
    if (by || p < 0) return MENU_STAY;
    g_too_much = p > profile_money(g_c->who, points());
    if (g_too_much || g_asked != row + 1) { g_asked = g_too_much ? 0 : row + 1; return MENU_STAY; }
    g_asked = 0;
    if (!row) { if (profile_buy(g_c->who, PROFILE_CAR, thing(PROFILE_CAR, now), NULL, g_front.car[g_car[now].own].score, points()) == PROFILE_OK) pages_back(); return MENU_CHANGED; }
    if (profile_buy(g_c->who, PROFILE_RENT, thing(PROFILE_CAR, now), NULL, g_front.car[g_car[now].own].score, points()) != PROFILE_OK) return MENU_STAY;
    snprintf(g_rented, sizeof g_rented, "%s", g_c->car);
    if (row == 1) { menu_open(MENU_RACE); return MENU_CHANGED; }
    for (i = 0; i < g_front.ntracks; i++) if (g_front.track[i].scenery == g_rest.test[row - 2].scenery && g_front.track[i].number == g_rest.test[row - 2].number && !g_front.track[i].way) { set_track(i), g_c->rivals = 0, g_c->laps = 0, g_c->knock = 0, g_c->trial = g_c->changed = 1; return MENU_GO; }
    return MENU_CHANGED;
}
static void offer_close(void) { g_asked = g_too_much = 0; }
static const menu_leaf g_offer = {"offer", offer_fill, offer_act, offer_close};
static int turn(int by)                                  /* left, right */
{
    static const int busy[] = {0, 40, 70, 100}, tank[] = {0, 50, 100}, hard[] = {60, 80, 100, 0}, ease[] = {0, 50, 100}, lights[] = {1, 2, 3, 4 /* night */}, loud[] = {0, 25, 50, 75, 100}, laps[] = {0, 1, 2, 3, 5, 10};
    const int row = g_row[g_page];
    if (g_page == MENU_SHEET) return sheet_does(by);
    if (g_page == MENU_TRACK) {                          /* the next scenery that has something to show */
        const int how = shown_how(PROFILE_TRACK), all = 6 + g_nlands; int i, k, s = scenery_now();
        for (k = 0; k < all; k++) {
            s = (s - 1 + by + all) % all + 1;
            for (i = 0; i < g_front.ntracks && (g_front.track[i].scenery != s || !passes(PROFILE_TRACK, i, how)); i++) ;
            if (i < g_front.ntracks) { set_track(i); break; }
        }
    }
    else if (g_page == MENU_CAR && g_ncars) {            /* the next maker likewise */
        const int how = shown_how(PROFILE_CAR), was = car_now(); int i = was, j, k;
        for (k = 0; k < g_ncars; k++) {
            i = (i + by + g_ncars) % g_ncars;
            if (same_group(i, was) || !passes(PROFILE_CAR, i, how)) continue;
            for (j = i; j > 0 && same_group(j - 1, i); ) j--;
            while (!passes(PROFILE_CAR, j, how)) j++;
            set_car(j);
            break;
        }
    }
    else if (g_page == MENU_CAREER && g_nlist) { int k = place_in_list(g_mission) + by * (ROWS - 1); g_mission = g_list[SDL_clamp(k, 0, g_nlist - 1)]; }
    else if (g_visit && g_page == MENU_RACE && (row == R_KIND || row == R_TRAFFIC)) return MENU_STAY;       /* neither is there between computers */
    else if (g_page == MENU_MISSION) paint(by);
    else if (g_page == MENU_RACE && row == R_PAINT) paint(by);
    else if (g_page == MENU_RACE && (row == R_RIMS || row == R_VINYL)) { change(row - R_RIMS, by); return MENU_CHANGED; }
    else if (g_page == MENU_RACE && row == R_KIND) { if (g_c->laps && !g_c->way) { g_c->knock = ((g_c->rivals ? g_c->knock : 0) + by + RACE_KINDS) % RACE_KINDS; if (g_c->knock == RACE_RUSH && !rush_here()) g_c->knock = by < 0 ? RACE_DEATH : RACE_LAPS; if (g_c->knock && !g_c->rivals) g_c->rivals = 3; } }
    else if (g_page == MENU_RACE && row == R_RIVALS) {             /* 0, 3 and 7 of each game, then of both */
        int at = g_c->rivals ? 1 + (g_c->rivals > 3) + 2 * (g_nice[0] ? g_c->others : 0) : 0; const int n = g_nice[0] ? 7 : 3;
        at = (at + by + n) % n, g_c->rivals = !at ? 0 : at & 1 ? 3 : 7;
        if (at) g_c->others = (at - 1) / 2;
    }
    else if (g_page == MENU_SERIES) return turn_plan(row, by);
    else if (g_page == MENU_RACE && row == R_LAPS) g_c->laps = step(g_c->laps, laps, 6, by);
    else if (g_page == MENU_RACE && row == R_TRAFFIC) g_c->traffic = step(g_c->traffic, busy, 4, by);
    else if (g_page == MENU_RACE && row == R_RAIN) { g_c->rain = (g_c->rain + by + WEATHER_RAINS) % WEATHER_RAINS; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_INNER) { static const int inner[] = {50, 67, 77, 100}; g_c->inner = step(g_c->inner, inner, 4, by); return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row >= G_LAMPS && row <= G_ALIVE) { const int b = g_switch[row - G_LAMPS].bits; g_c->off = g_c->off & b ? g_c->off & ~b : g_c->off | b; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row >= G_TUNNELS && row <= G_LAND) { g_c->extra[EXTRA_NO_DAY] ^= 1 << (row - G_TUNNELS); return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_FILTER) { g_c->extra[EXTRA_FILTER] = ((g_c->extra[EXTRA_FILTER] + 1) % 3 + by + 3) % 3, g_c->extra[EXTRA_FILTER] = (g_c->extra[EXTRA_FILTER] + 2) % 3; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_SCENIC) { g_c->extra[EXTRA_NO_SCENIC] = !g_c->extra[EXTRA_NO_SCENIC]; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_FULL) { g_c->full = !g_c->full; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_RAYS) { if (g_c->rays < 0) return 0; g_c->rays = (g_c->rays + by + 3) % 3; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_BLUR) { g_c->blur = (g_c->blur + by + 3) % 3; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_FLAMES) { g_c->flames = (g_c->flames + by + 4) & 3; return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_GLASS) { g_c->glass = !g_c->glass; return MENU_CHANGED; }
    else if (g_page == MENU_RACE && row == R_LIGHT) g_c->weather = step(g_c->weather, lights, 4, by);
    else if ((g_page == MENU_RACE && row == R_STRENGTH) || (g_page == MENU_OPTIONS && row == O_STRENGTH)) { g_c->strength = step(g_c->strength, hard, 4, by); return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_EASE) { g_c->ease = step(g_c->ease, ease, 3, by); return MENU_CHANGED; }
    else if (g_page == MENU_GRAPHICS && row == G_LOOK) { g_c->modern = !g_c->modern; return MENU_CHANGED; }
    else if (g_page == MENU_DISPLAY) {
        static const int how[] = {GUIDE_OFF, GUIDE_ARCADE, GUIDE_CLASSIC};
        if (row == D_VIEW) g_c->view = (g_c->view + by + VIEW_COUNT) % VIEW_COUNT; else if (row == D_CAMERA) g_c->extra[EXTRA_CAMERA] = !g_c->extra[EXTRA_CAMERA]; else if (row == D_DIALS) g_c->dials = (g_c->dials + by + 3) % 3; else if (row == D_ARROWS) g_c->arrows = step(g_c->arrows, how, 3, by); else if (row == D_MAP) g_c->map = !g_c->map; else if (row == D_GHOST) g_c->ghost = (g_c->ghost + by + 3) % 3; else if (row == D_GAP) g_c->delta = !g_c->delta; else if (row == D_LIGHT) g_c->retro = !g_c->retro; else if (row == D_MIRROR) g_c->mirror = !g_c->mirror; else if (row == D_MILES) g_c->miles = !g_c->miles; else if (row == D_TRICKS) g_c->tricks = (g_c->tricks + by + 3) % 3; else if (row == D_OFF) g_c->extra[EXTRA_NO_OFF] = !g_c->extra[EXTRA_NO_OFF]; else { static const int line[] = {0, 2, 3, 1}; g_c->ideal = step(g_c->ideal, line, 4, by); }
        return MENU_CHANGED;
    }
    else if (g_page == MENU_PLAYER) {
        profile *p = g_c->who;
        if (!p || row < Y_PLATE || row == Y_STATS) return MENU_STAY;
        if (row == Y_PLATE) p->plate = (p->plate - 1 + by + PLATES) % PLATES + 1; else if (row == Y_BODY) p->body = (SDL_clamp(p->body, 1, BODIES) - 1 + by + BODIES) % BODIES + 1; else if (row == Y_NAMES) g_c->names = !g_c->names; else p->unlocked = !p->unlocked;
        return MENU_CHANGED;
    }
    else if (g_page == MENU_SETUP) {
        setup s;
        if (!g_c->book || g_c->task || row > E_PLAIN || (row < SETS && !setup_has(row, g_c->car[0] == '@'))) return MENU_STAY;
        s = setup_of(g_c->book, g_c->car);
        if (row == E_PLAIN) memset(&s, 0, sizeof s); else setup_turn(&s, row, by);
        setup_keep(g_c->book, g_c->car, &s);
        return MENU_CHANGED;
    }
    else if (g_page == MENU_CONTROLS) g_device = (g_device + by + BY_COUNT) % BY_COUNT;
    else if (g_page == MENU_STEERING) {
        static const int much[] = {0, 25, 50, 75, 100}, pull[] = {-100, -60, -30, 0, 30, 60, 100}, turn_[] = {90, 135, 180, 270, 360, 450};
        if (row == S_AID) { g_c->aid = (g_c->aid + by + 3) % 3; return MENU_CHANGED; }
        if (row == S_TRACTION) { g_c->loose = !g_c->loose; return MENU_CHANGED; }
        if (row == S_PLUS) { g_c->plus = !g_c->plus; return MENU_CHANGED; }
        if (row == S_RUMBLE) g_controls.rumble = step(g_controls.rumble, much, 5, by); else if (row == S_FORCE) g_controls.force = step(g_controls.force, pull, 7, by); else if (row == S_TURN) g_controls.turn = step(g_controls.turn, turn_, 6, by); else if (row == S_HELPED) g_controls.helped = !g_controls.helped; else if (row == S_STICK) g_controls.stick = (g_controls.stick + by + 3) % 3; else if (row == S_KEYS) g_controls.keys = (g_controls.keys + by + KEYS_KINDS) % KEYS_KINDS; else return MENU_STAY;
        return MENU_CHANGED;
    }
    else if (g_page == MENU_OPTIONS && row == O_GEARS) { g_c->gears = (g_c->gears + by + 3) % 3; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_NITRO) { g_c->nitro = step(g_c->nitro, tank, 3, by); return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_ALIKE) { g_c->alike = !g_c->alike; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_SLICK) { g_c->slick = !g_c->slick; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_ARMS) { g_c->arms = !g_c->arms; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_ENGINES) { g_c->engines = !g_c->engines; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_FRAIL) { g_c->frail = !g_c->frail; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_THINGS) { g_c->things = !g_c->things; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_DAMAGE) { g_c->damage = (g_c->damage + by + 3) % 3; return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_MUSIC) { g_c->music = step(g_c->music, loud, 5, by), music_volume(g_c->music); return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_TUNES) { turn_tunes(by > 0 ? 1 : -1); return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_AROUND) { g_c->extra[EXTRA_QUIET] = 100 - step(100 - g_c->extra[EXTRA_QUIET], loud, 5, by); return MENU_CHANGED; }
    else if (g_page == MENU_OPTIONS && row == O_SOUND) { g_c->sound = step(g_c->sound, loud, 5, by), sound_volume(g_c->sound); return MENU_CHANGED; }
    return MENU_STAY;
}
static void move(int by)
{
    if (g_page == MENU_TRACK || g_page == MENU_CAR) {
        const int kind = g_page == MENU_CAR ? PROFILE_CAR : PROFILE_TRACK; int i, k, how;
        if (!items(kind)) return;
        for (how = shown_how(kind), i = chosen(kind), k = i + by; k >= 0 && k < items(kind) && kin(kind, i, k); k += by) if (passes(kind, k, how)) { take(kind, k); break; }
    }
    else if (g_page == MENU_CAREER) { const int k = place_in_list(g_mission) + by; if (k >= 0 && k < g_nlist) g_mission = g_list[k]; }
    else if (g_page == MENU_SHEET) { const int n = g_sheet.n; int i, k = *pages_row(); for (i = 0; i < n; i++) if (k = (k + by + n) % n, g_sheet.r[k].can) { *pages_row() = k; break; } }
    else if (g_page == MENU_PAUSE) do g_row[g_page] = (g_row[g_page] + by + PAUSE_ROWS) % PAUSE_ROWS; while (!pauses(g_row[g_page]));
    else if (g_page == MENU_RESULT && g_c->lan) ;
    else { const int n = rows(); if (n) g_row[g_page] = (g_row[g_page] + by + n) % n; }
}
static int ok(void)
{
    const int row = g_row[g_page];
    switch (g_page) {
    case MENU_MAIN:
        if (row == M_EXIT) return MENU_QUIT;
        if (row == M_AGAIN || row == M_ANY) {            /* what was chosen last, or any track and any car that one may take */
            int i, k;
            if (!g_ncars || !g_front.ntracks) break;
            if (row == M_ANY) {
                for (i = 0; i < 500 && !may(PROFILE_TRACK, k = SDL_rand(g_front.ntracks)); i++) ;
                if (i < 500) set_track(k);
                for (i = 0; i < 500 && !may(PROFILE_CAR, k = SDL_rand(g_ncars)); i++) ;
                if (i < 500) set_car(k);
                if (!g_c->laps) g_c->laps = 3; if (!g_c->rivals) g_c->rivals = 3;
            }
            if (!may(PROFILE_TRACK, track_now())) menu_open(MENU_TRACK); else if (!may(PROFILE_CAR, car_now())) menu_open(MENU_CAR); else return MENU_GO;
            break;
        }
        if (row == M_CAREER) { if (g_c->career && g_nlist) menu_open(MENU_CAREER); break; }
        if (row == M_SERIES) { if (g_c->cup && g_ncars && g_front.ntracks) menu_open(MENU_SERIES); break; }
        if (row == M_FILMS) { g_row[MENU_FILMS] = 0, menu_open(MENU_FILMS); break; }
        if (row == M_NICE || row == M_MEDIA) { pages_clear(); if (pages_named(row == M_NICE ? "nice" : "media")) menu_open(MENU_SHEET); break; }
        if (row == M_LAN) { pages_clear(); if (g_ncars && g_front.ntracks && pages_named("lan")) menu_open(MENU_SHEET); break; }
        if (row == M_RECORDS) { g_row[MENU_RECORDS] = 0, menu_open(MENU_RECORDS); break; }
        if (row == M_OPTIONS) g_from = MENU_MAIN, menu_open(MENU_OPTIONS); else g_c->rivals = row == M_JOYRIDE ? 0 : g_c->rivals ? g_c->rivals : 3, g_c->laps = row == M_JOYRIDE ? 0 : g_c->laps ? g_c->laps : 3, menu_open(MENU_TRACK);
        break;
    case MENU_CAREER:                                    /* one under way goes on where it was */
        if (!g_c->career->mission[g_mission].open) break;
        if (g_c->career->now != g_mission) career_begin(g_c->career, &g_front, g_mission), g_c->changed = 1;
        menu_open(MENU_MISSION);
        break;
    case MENU_MISSION: return MENU_GO;
    case MENU_SHEET: return sheet_does(0);
    case MENU_SERIES: return ok_plan(row);
    case MENU_TABLE:
        if (row == W_ON && g_c->cup->state == SERIES_RUNS) { take_cup(1); return MENU_GO; }
        if (row == W_END && g_c->cup->state == SERIES_RUNS && !g_sure) { g_sure = 1; break; }
        g_sure = 0, g_c->cup->state = SERIES_PLAN, g_c->changed = 1, menu_open(row == W_ON || g_c->cup->at < g_c->cup->n ? MENU_SERIES : MENU_MAIN);
        break;
    case MENU_TRACK: if (!may(PROFILE_TRACK, track_now())) return buy(PROFILE_TRACK, track_now()); if (g_visit) { if (!g_front.track[track_now()].way) visited(); break; } if (g_pick) return picked(); menu_open(MENU_CAR); break;
    case MENU_CAR: if (g_ncars && !may(PROFILE_CAR, car_now())) { if (g_pick || g_visit) return buy(PROFILE_CAR, car_now()); pages_clear(), g_sure = g_poor = 0; if (pages_open(&g_offer)) menu_leads(MENU_CAR), g_page = MENU_SHEET; break; } if (visited()) break; if (g_pick) return picked(); if (g_ncars) menu_open(MENU_RACE); break;
    case MENU_RACE:
        if ((row == R_RIMS || row == R_VINYL) && g_c->car[0] == '@' && !fits(row - R_RIMS)) {      /* bought at once: it is worn already to be looked at */
            char *const w = g_dress.now[row - R_RIMS];
            if (profile_buy(g_c->who, g_part[row - R_RIMS], g_c->car + 1, w, 0, points()) == PROFILE_OK) { profile_choose(g_c->who, g_part[row - R_RIMS], g_c->car + 1, w); return MENU_CHANGED; }
            return MENU_STAY;
        }
        if (row == R_SETUP) { g_setup_from = MENU_RACE, g_row[MENU_SETUP] = 0, g_page = MENU_SETUP; break; }
        if (row != R_GO) return turn(1);
        if (visited()) break;
        if (!may(PROFILE_TRACK, track_now())) menu_open(MENU_TRACK); else if (!may(PROFILE_CAR, car_now())) menu_open(MENU_CAR); else return MENU_GO;      /* from the records one gets here past both */
        break;
    case MENU_OPTIONS:
        if (row == O_MENU) { if (g_from == MENU_MAIN) { pages_clear(); if (pages_named("extras")) menu_leads(MENU_OPTIONS), g_page = MENU_SHEET; } break; }
        if (row < O_PLAYER || row > O_GRAPHICS) return turn(1); menu_open(row == O_PLAYER ? MENU_PLAYER : row == O_CONTROLS ? MENU_CONTROLS : row == O_STEERING ? MENU_STEERING : row == O_DISPLAY ? MENU_DISPLAY : MENU_GRAPHICS); break;
    case MENU_SETUP: return row == E_AGAIN ? MENU_AGAIN : turn(1);
    case MENU_CONTROLS: if (row) controls_listen(row - 1, g_device); else return turn(1); break;
    case MENU_STEERING: if (row == S_STANDARD) { controls_standard(); return MENU_CHANGED; } return turn(1);
    case MENU_STATS: if (g_visit) break; pages_clear(); if (pages_named("ranking")) menu_leads(MENU_STATS), g_page = MENU_SHEET; break;
    case MENU_PLAYER: if (row == Y_STATS) { menu_open(MENU_STATS); break; } if (row <= Y_TEXT) { move(1); break; } return turn(1);
    case MENU_DISPLAY:
    case MENU_GRAPHICS: return turn(1);
    case MENU_PAUSE:
        if (row == P_SETUP) { g_setup_from = MENU_PAUSE, g_row[MENU_SETUP] = 0, g_page = MENU_SETUP; break; }
        if (row == P_OPTIONS) { g_from = MENU_PAUSE, menu_open(MENU_OPTIONS); break; }
        return row == P_ON ? MENU_ON : row == P_WATCH ? g_c->films ? MENU_WATCH : MENU_STAY : row == P_AGAIN ? MENU_AGAIN : row == P_PHOTO ? MENU_PHOTO : MENU_RETIRE;
    case MENU_RECORDS: {                                 /* drive there again, with that car if it is still there */
        const int k = g_c->nrecords ? track_of(row) : -1;
        if (k < 0) break;
        set_track(k), g_c->laps = g_c->laps ? g_c->laps : 3;
        if (car_of(row) >= 0) set_car(car_of(row));
        menu_open(MENU_RACE);
        break;
    }
    case MENU_FILMS: if (!g_c->nfilms) break; g_c->watch = row + 1; return MENU_GO;
    case MENU_RESULT: if (g_c->lan) return MENU_SETTLE; if (row > 1) return !g_c->films || (row == 3 && g_c->kept) ? MENU_STAY : row == 2 ? MENU_WATCH : MENU_KEEP; return g_c->task || g_c->in_cup || g_c->camp ? row ? MENU_AGAIN : MENU_SETTLE : row ? MENU_RETIRE : MENU_AGAIN;
    case MENU_VERDICT: return MENU_RETIRE;
    }
    return MENU_STAY;
}
static int back(void)
{
    if (g_page == g_visit && visited()) return MENU_STAY;
    switch (g_page) {
    case MENU_PAUSE: return MENU_ON;
    case MENU_RESULT: return g_c->task || g_c->in_cup || g_c->camp || g_c->lan ? MENU_SETTLE : MENU_RETIRE;
    case MENU_VERDICT: return MENU_RETIRE;
    case MENU_CAREER: case MENU_FILMS: case MENU_RECORDS: menu_open(MENU_MAIN); break;
    case MENU_MISSION: menu_open(MENU_CAREER); break;
    case MENU_SHEET: if (!pages_back()) menu_open(g_under); break;
    case MENU_SERIES: case MENU_TABLE: menu_open(MENU_MAIN); break;
    case MENU_GRAPHICS: case MENU_DISPLAY: case MENU_CONTROLS: case MENU_STEERING: case MENU_PLAYER: g_page = MENU_OPTIONS; break;
    case MENU_STATS: g_page = MENU_PLAYER; break;
    case MENU_SETUP: g_page = g_setup_from; break;
    case MENU_OPTIONS: g_page = g_from; break;           /* the pause keeps its line */
    case MENU_TRACK: menu_open(g_pick ? MENU_SERIES : MENU_MAIN); break;
    case MENU_CAR: menu_open(g_pick ? MENU_SERIES : MENU_TRACK); break;
    case MENU_RACE: menu_open(MENU_CAR); break;
    default: g_row[MENU_MAIN] = M_EXIT;                      /* the first page: go to the way out, do not leave at once */
    }
    return MENU_STAY;
}
static int act(int a)
{
    if (a != A_OK) g_sure = g_poor = 0;
    switch (a) {
    case A_UP: move(-1); break;
    case A_DOWN: move(1); break;
    case A_LEFT: return turn(-1);
    case A_RIGHT: return turn(1);
    case A_OK: return ok();
    case A_BACK: return back();
    case A_FILTER: case A_SHOW + SHOW_ALL: case A_SHOW + SHOW_BOUGHT: case A_SHOW + SHOW_OPEN:
        if (g_page == MENU_TRACK || g_page == MENU_CAR) {
            const int kind = g_page == MENU_CAR ? PROFILE_CAR : PROFILE_TRACK; int how = a == A_FILTER ? shown_how(kind) : a - A_SHOW;
            if (!items(kind)) break;
            if (a == A_FILTER) do how = (how + 1) % SHOWS; while (!any(kind, how));
            else if (!any(kind, how)) break;
            show_only(kind, how);
            return MENU_CHANGED;
        }
        break;
    case A_PAINT: if (g_page == MENU_CAR || g_page == MENU_RACE || g_page == MENU_MISSION) paint(1); else if (g_page == MENU_SERIES) paint(1), to_plan(); break;
    default: if (a >= A_ROW) { a -= A_ROW; if (g_page == MENU_TRACK) set_track(a); else if (g_page == MENU_CAR) set_car(a); else if (g_page == MENU_CAREER) g_mission = g_list[SDL_clamp(a, 0, g_nlist - 1)]; else if (g_page == MENU_SHEET) { if (a < g_sheet.n && g_sheet.r[a].can) *pages_row() = a; } else g_row[g_page] = a; }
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
/* a letter for the player's name or plate; 1 = it was one */
static int typed(const SDL_KeyboardEvent *k)
{
    char *t, one[4] = ""; unsigned c = k->key; int n, size;
    if (g_page != MENU_PLAYER || !g_c->who || g_row[g_page] > Y_TEXT) return 0;
    t = g_row[g_page] == Y_NAME ? g_c->who->name : g_c->who->plate_text, size = g_row[g_page] == Y_NAME ? (int)sizeof g_c->who->name : (int)sizeof g_c->who->plate_text, n = (int)strlen(t);
    if (c == SDLK_BACKSPACE) { if (!n) return 0; while (n > 0 && (t[--n] & 0xc0) == 0x80) ; t[n] = 0; return 1; }
    if (c < 32 || c == 127 || c > 255 || (k->mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT))) return 0;
    c = SDL_GetKeyFromScancode(k->scancode, k->mod, false);
    if (c < 32 || c == 127 || c > 255) c = k->key;
    if (c < 128) one[0] = (char)c; else one[0] = (char)(0xc0 | c >> 6), one[1] = (char)(0x80 | (c & 63));
    if (n + (int)strlen(one) >= size) return 1;
    strcat(t, one);
    if (g_row[g_page] == Y_TEXT) plate_clean(t, size);
    return 1;
}
int menu_event(const SDL_Event *e)
{
    int a = 0;
    if (g_page == MENU_SHEET && e->type == SDL_EVENT_KEY_DOWN && pages_top() && pages_top()->key && pages_top()->key((int)e->key.key)) return MENU_STAY;
    if (e->type == SDL_EVENT_KEY_DOWN && typed(&e->key)) { g_since = SDL_GetTicks(); return MENU_CHANGED; }
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        switch (e->key.key) {
        case SDLK_UP: a = A_UP; break;
        case SDLK_DOWN: a = A_DOWN; break;
        case SDLK_LEFT: a = A_LEFT; break;
        case SDLK_RIGHT: a = A_RIGHT; break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: a = e->key.repeat ? 0 : A_OK; break;
        case SDLK_L: a = e->key.repeat ? 0 : A_PAINT; break;                /* as while driving */
        case SDLK_F: a = e->key.repeat ? 0 : A_FILTER; break;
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
        case SDL_GAMEPAD_BUTTON_WEST: a = A_FILTER; break;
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
        if ((rows() || g_page == MENU_SHEET) && (fabsf(e->motion.x - g_mouse[0]) + fabsf(e->motion.y - g_mouse[1]) > 0) && (a = under(e, e->motion.x, e->motion.y)) < A_ROW) a = 0;
        g_mouse[0] = e->motion.x, g_mouse[1] = e->motion.y;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_RIGHT) a = A_BACK;
        else if ((a = under(e, e->button.x, e->button.y)) >= A_ROW) {
            const int before = g_page == MENU_TRACK ? track_now() : g_page == MENU_CAR ? car_now() : g_page == MENU_CAREER ? place_in_list(g_mission) : -1;
            act(a), a = before < 0 || before == a - A_ROW ? A_OK : 0;                         /* a long list: the first click chooses, the second goes on */
        }
        break;
    }
    if (a) g_since = SDL_GetTicks();
    if (!a) return MENU_STAY;
    {   /* a new page or another value is heard, going through a list is not */
        const int page = g_page, r = act(a);
        if (r == MENU_GO) sound_play(SOUND_START); else if (r == MENU_ON || r == MENU_AGAIN || r == MENU_RETIRE || r == MENU_SETTLE) sound_play(SOUND_SELECT); else if (g_page != page || (a >= A_LEFT && a < A_ROW && a != A_BACK)) sound_play(SOUND_CLICK);
        return r;
    }
}
