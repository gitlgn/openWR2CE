/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see more.h. What the original has and how it reckons: wr2rest.c */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "more.h"
#include "race.h"
#include "wr2rest.h"

static char g_game[300]; static rest_game g; static int g_there; static rest_language g_lang[REST_LANGUAGES]; static int g_nlang, g_first /* the language installed */; static front_driver g_who[64]; static int g_nwho;
#define S(to, ...) pages_say(to, sizeof to, __VA_ARGS__)
static sheet_row *row(menu_sheet *s, int can, const char *left)
{
    static sheet_row none; sheet_row *r = s->n < SHEET_ROWS ? &s->r[s->n++] : &none;
    memset(r, 0, sizeof *r), r->can = can, S(r->left, "%s", left);
    return r;
}
static int nothing(int r, int by) { (void)r; if (!by) pages_back(); return MENU_STAY; }

static void ranking_fill(menu_sheet *s, int at)
{
    const menu_choice *m = menu_now(); const wr2_front *f = menu_front(); int i, next = 0, place; const int own = m->who && m->career ? profile_total_score(m->who, career_points(m->career), f->nmissions) : 0;
    (void)at, S(s->head, "Ranking"), s->wide = 1;
    if (!g_there) { row(s, ROW_TEXT, "-"); return; }
    for (place = rest_rank(&g, own, &next), i = 1; i <= REST_DRIVERS + 1; i++) {
        const int k = i < place ? i - 1 : i - 2; sheet_row *r = row(s, ROW_TEXT, "");
        r->mark = i == place, S(r->left, "%d.   %s", i, i == place ? m->who && m->who->name[0] ? m->who->name : "Player" : k < g_nwho ? g_who[k].name : "-"), S(r->right, "%d", i == place ? own : g.score[k]);
    }
    row(s, ROW_TEXT, "");
    if (place > 1) S(row(s, ROW_TEXT, "To the next place")->right, "%d", next - own); else row(s, ROW_TEXT, f->text[REST_TEXT_NO1])->mark = 1;
}
static const menu_leaf g_ranking = {"ranking", ranking_fill, nothing};

static int track_of(const rest_place *p)
{
    const wr2_front *f = menu_front(); int i;
    for (i = 0; i < f->ntracks; i++) if (f->track[i].scenery == p->scenery && f->track[i].number == p->number && !f->track[i].way) return i;
    return -1;
}
static void demo_fill(menu_sheet *s, int at)
{
    const int t = g_there ? track_of(&g.demo) : -1, n = menu_now()->rivals ? menu_now()->rivals : 3;
    (void)at, S(s->head, "%s", menu_front()->text[REST_TEXT_DEMO]);
    if (t < 0 || !g.demo_car[0]) { row(s, ROW_TEXT, "Not found"); return; }
    row(s, ROW_OK, "Start"), S(s->ok, "Start"), S(row(s, ROW_TEXT, "Opponents")->right, "%d", n), S(row(s, ROW_TEXT, "Laps")->right, "%d", n), S(s->scenery, "%s", menu_front()->track[t].place), s->track = g.demo.number;
    S(s->note, "A knock-out race at once: after every lap the last one is out.");
}
static int demo_act(int r, int by)
{
    menu_choice *m = menu_now(); const int t = g_there ? track_of(&g.demo) : -1;
    if (r || by || t < 0 || !g.demo_car[0]) return MENU_STAY;
    if (!m->rivals) m->rivals = 3;
    snprintf(m->scenery, sizeof m->scenery, "%s", menu_front()->track[t].place), m->track = g.demo.number, m->way = 0, m->laps = m->rivals, m->knock = RACE_KNOCK, snprintf(m->car, sizeof m->car, "%s%s", g.demo_car[0] == '@' ? "" : "@", g.demo_car), m->paint = 0;
    return MENU_GO;
}
static const menu_leaf g_demo = {"demo", demo_fill, demo_act};

/* ---- the menu itself */
enum { M_STYLE, M_LANG, M_INTRO, M_WATCH, M_TIPS, M_GUESTS, M_RINGS, M_GREY, M_LINE, M_MOMENT, M_BAND, M_WEAPONS, M_SKY };
static int lang_at(void) { int i; for (i = 0; i < g_nlang; i++) if (g_lang[i].code == (menu_now()->extra[EXTRA_LANG] ? menu_now()->extra[EXTRA_LANG] : g_first)) return i; return 0; }
static const char *speech(int code) { return code == 1 ? "English" : code == 3 ? "Deutsch" : code == 4 ? "Fran\xc3\xa7" "ais" : code == 5 ? "Espa\xc3\xb1ol" : code == 6 ? "Italiano" : "-"; }
static void extras_fill(menu_sheet *s, int at)
{
    const int *e = menu_now()->extra;
    S(s->head, "Extras"), S(row(s, ROW_TURN, "Style")->right, "%s", e[EXTRA_STYLE] == 1 ? "N.I.C.E. 2" : e[EXTRA_STYLE] == 2 ? "N.I.C.E. 1" : "World Racing 2"), S(row(s, ROW_TURN, "Language")->right, "%s", g_nlang ? speech(g_lang[lang_at()].code) : "-");
    S(row(s, ROW_TURN, "Film at the start")->right, "%s", !e[EXTRA_INTRO] ? "Off" : e[EXTRA_INTRO] == 1 ? "Once" : "Always"), S(row(s, ROW_TURN, "Race to watch")->right, "%s", e[EXTRA_WATCH] ? "After a minute" : "Off"), S(row(s, ROW_TURN, "Tips while loading")->right, "%s", e[EXTRA_TIPS] ? "On" : "Off");
    S(row(s, ROW_TURN, "Street and lost cars")->right, "%s", e[EXTRA_NO_GUESTS] ? "Off" : "On"), S(row(s, ROW_TURN, "Traffic on race circuits")->right, "%s", e[EXTRA_RINGS] ? "On" : "Off"), S(row(s, ROW_TURN, "Night sky, N.I.C.E. 1")->right, "%s", e[EXTRA_GREY] == 1 ? "Its own" : e[EXTRA_GREY] == 2 ? "Its own, grey" : "Stars");
    S(row(s, ROW_TURN, "Messages while racing")->right, "%s", e[EXTRA_NO_LINE] ? "Off" : "On"), S(row(s, ROW_TURN, "Replay of great moments")->right, "%s", e[EXTRA_NO_MOMENT] ? "Off" : "On"), S(row(s, ROW_TURN, "Opponents adapt")->right, "%s", e[EXTRA_BAND] == 2 ? "Race to race" : e[EXTRA_BAND] ? "In the race" : "Off"), S(row(s, ROW_TURN, "Weapon shapes")->right, "%s", e[EXTRA_OWN_ARMS] ? "Own" : "Original"), S(row(s, ROW_TURN, "Weather in the career")->right, "%s", e[EXTRA_CAREER_SKY] ? "As chosen" : "Dry");
    S(s->note, "%s", at == M_STYLE ? "Pictures, letters and sounds of the older games' menus, where they are installed. The pages stay the same." : at == M_LANG ? "That of the game's own texts. What openWR2CE adds is English." : at == M_INTRO ? "Any time: Films, music in the main menu." : at == M_WATCH ? "When nobody touches anything in the main menu, the computer drives. Any key ends it." : at == M_GUESTS ? "Street vehicles of World Racing 2, a camper and other cars that N.I.C.E. 2 has, but never let anybody drive." : at == M_RINGS ? "Hockenheim and the test centre have streets for it, but the original never uses them. How much: Traffic, as elsewhere." : at == M_GREY ? "Its own is the red one of the original. China and Cactus have a grey one as well, which the game never shows." : at == M_LINE ? "The line at the foot of the picture: praise, and points taken off for driving errors, short cuts and unfair driving. The points count either way." : at == M_MOMENT ? "After a long drift, a big jump, a ride on two wheels or a hard crash the race waits and shows it again. Any key goes on." : at == M_WEAPONS ? "Original: rockets, mines and the rest as N.I.C.E. 2 and N.I.C.E. 1 show them, from the installed game. Own: openWR2CE's shapes." : at == M_SKY ? "The career of World Racing 2, whose tables name no weather. As chosen: that of the last single race. From the next race on. The older games' careers have weather of their own." : at == M_BAND ? (e[EXTRA_BAND] == 2 ? "As in World Racing 2: those ahead ease off, those behind try harder, and your last five races set their strength for the next one, 40 to 100 %. Setting it yourself starts afresh." : "Opponents ahead of you ease off, those behind try harder. On the tracks of N.I.C.E. they wait while you are last and 600 m behind. From the next race on.") : "");
}
static int extras_act(int r, int by)
{
    int *e = menu_now()->extra;
    if (!by) by = 1;
    if (r == M_STYLE) { int i; for (i = 0; i < 3; i++) if (e[EXTRA_STYLE] = (e[EXTRA_STYLE] + by + 3) % 3, menu_style(e[EXTRA_STYLE])) break; }
    else if (r == M_LANG && g_nlang) e[EXTRA_LANG] = g_lang[(lang_at() + by + g_nlang) % g_nlang].code, more_language();
    else if (r == M_INTRO) e[EXTRA_INTRO] = (e[EXTRA_INTRO] + by + 3) % 3, e[EXTRA_SHOWN] = 0;
    else if (r == M_WATCH) e[EXTRA_WATCH] = !e[EXTRA_WATCH]; else if (r == M_TIPS) e[EXTRA_TIPS] = !e[EXTRA_TIPS]; else if (r == M_GUESTS) e[EXTRA_NO_GUESTS] = !e[EXTRA_NO_GUESTS], menu_cars_again(); else if (r == M_RINGS) e[EXTRA_RINGS] = !e[EXTRA_RINGS]; else if (r == M_GREY) e[EXTRA_GREY] = (e[EXTRA_GREY] + by + 3) % 3; else if (r == M_LINE) e[EXTRA_NO_LINE] = !e[EXTRA_NO_LINE]; else if (r == M_MOMENT) e[EXTRA_NO_MOMENT] = !e[EXTRA_NO_MOMENT]; else if (r == M_BAND) e[EXTRA_BAND] = (e[EXTRA_BAND] + by + 3) % 3; else if (r == M_WEAPONS) e[EXTRA_OWN_ARMS] = !e[EXTRA_OWN_ARMS]; else if (r == M_SKY) e[EXTRA_CAREER_SKY] = !e[EXTRA_CAREER_SKY];
    return MENU_CHANGED;
}
static const menu_leaf g_extras = {"extras", extras_fill, extras_act};

void more_open(const char *game)
{
    snprintf(g_game, sizeof g_game, "%s", game), g_there = rest_load(game, &g), g_nlang = rest_languages(game, g_lang, &g_first), g_nwho = wr2_load_drivers(game, g_who, (int)SDL_arraysize(g_who));
    pages_add(&g_ranking), pages_add(&g_demo), pages_add(&g_extras);
}
int more_language(void) { return !menu_now()->extra[EXTRA_LANG] ? 1 : rest_load_texts(g_game, menu_now()->extra[EXTRA_LANG], ((wr2_front *)menu_front())->text); }
int more_tip(void) { menu_choice *m = menu_now(); return g_there && m->extra[EXTRA_TIPS] ? rest_tip(&g, m->extra[EXTRA_TOLD]++) : 0; }
int more_film(int which, char *path, int size)
{
    SDL_PathInfo i;
    return g_there && which >= 0 && which < REST_FILMS && g.film[which][0] && snprintf(path, (size_t)size, "%s/%s", g_game, g.film[which]) < size && SDL_GetPathInfo(path, &i) && i.type == SDL_PATHTYPE_FILE;
}
int more_champion(void)
{
    menu_choice *m = menu_now(); const wr2_front *f = menu_front();
    if (!m->career || m->extra[EXTRA_CROWNED] || f->nmissions < 1 || !rest_champion(m->career->mission, f)) return 0;
    return m->extra[EXTRA_CROWNED] = 1;
}
int more_attract(void)
{
    menu_choice *m = menu_now(); const wr2_front *f = menu_front(); rest_attract a;
    if (!g_there || !rest_attract_race(f, (unsigned)SDL_rand_bits() | 1, &a) || a.track < 0 || a.track >= f->ntracks) return 0;
    snprintf(m->scenery, sizeof m->scenery, "%s", f->track[a.track].place), m->track = f->track[a.track].number, m->way = 0, m->laps = a.laps, m->rivals = SDL_max(a.cars - 1, 0), m->knock = 0, m->others = 0, m->weather = 1 + SDL_rand(3);
    snprintf(m->car, sizeof m->car, "@%s", f->car[a.car[0]].code), m->paint = 0, m->attract = 1;
    return 1;
}
