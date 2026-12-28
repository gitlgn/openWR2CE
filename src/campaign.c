/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see campaign.h. The order of the pages is ours: those of the originals hang on their pictures. */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arcade.h"
#include "campaign.h"
#include "art.h"
#include "films.h"
#include "media.h"
#include "menu.h"
#include "n1career.h"
#include "n2career.h"
#include "n2track.h"
#include "race.h"
#include "nice1/nice1.h"
#include "nice2.h"
#include "tables.h"
#include "wr2.h"

static char g_nice2[300]; static const char *(*g_beside)(const char *); static int g_keep;
static campaign_race g_race;                             /* the one the menu wants */
static n2track_entry g_track[64]; static int g_ntracks, g_nall /* behind g_ntracks: those that are not the game's own */; static arcade_model g_car[ARCADE_CARS]; static int g_ncars;
static int g_sure = -1;                                  /* this row was asked for once */
static struct { int laps, clips, adapt, paid, races, driver, mode, league, way, light, weapons, hunter, track; } g_want = {3, 1, 0, 0, N2C_SEASON_RACES, 0, 0, 0, 1, 0, 0, 0, 0};

/* ---- helpers for pages */
#define S(to, ...) pages_say(to, sizeof to, __VA_ARGS__)
static sheet_row *row(menu_sheet *s, int can, const char *left)
{
    static sheet_row none; sheet_row *r = s->n < SHEET_ROWS ? &s->r[s->n++] : &none;
    memset(r, 0, sizeof *r), r->can = can, S(r->left, "%s", left);
    return r;
}
static void fact(menu_sheet *s, const char *label, const char *format, ...)
{
    va_list a;
    if (s->nfacts == SHEET_FACTS) return;
    S(s->fact[s->nfacts][0], "%s", label), va_start(a, format), vsnprintf(s->fact[s->nfacts++][1], sizeof s->fact[0][1], format, a), va_end(a);
}
static const char *cash(int v)                           /* 1 234 567 $ */
{
    static char t[8][24]; static int at; char d[16], *o = t[at = (at + 1) & 7]; int i, n, k = 0;
    snprintf(d, sizeof d, "%d", v < 0 ? -v : v), n = (int)strlen(d);
    if (v < 0) o[k++] = '-';
    for (i = 0; i < n; i++) { if (i && !((n - i) % 3)) o[k++] = ' '; o[k++] = d[i]; }
    o[k++] = ' ', o[k++] = '$', o[k] = 0;
    return o;
}
static int sure(int r) { if (g_sure == r) { g_sure = -1; return 1; } g_sure = r; return 0; }
static const char *asks(int r, const char *text) { return g_sure == r ? "Sure?" : text; }
static int step(int v, int by, int lo, int hi) { return v + by < lo ? hi : v + by > hi ? lo : v + by; }
static const char *car_title(const char *code) { int i; for (i = 0; i < g_ncars; i++) if (!SDL_strcasecmp(g_car[i].code, code)) return g_car[i].title; return code; }
static int car_paints(const char *code) { int i; for (i = 0; i < g_ncars; i++) if (!SDL_strcasecmp(g_car[i].code, code)) return SDL_max(g_car[i].paints, 1); return 1; }
static const char *level_title(const char *level) { int i; for (i = 0; i < g_nall; i++) if (!SDL_strcasecmp(g_track[i].level, level)) return g_track[i].title; return level; }
static const char *const g_ways[5] = {"", "As it lies", "Reversed", "Mirrored", "Mirrored, reversed"}, *const g_parts[N2C_PARTS] = {"Engine", "Tyres", "Brakes", "Suspension", "Body"}, *const g_classes[4] = {"Premium", "Classic", "Bonsai", "Weapon cars"};
static const char *const g_skies[8] = {"Day", "Night", "Rain", "Snow", "Fog", "Evening", "Morning", "Night, rain"};
/* the original's weathers with ours */
static void sky(int weather, int32_t *light, int32_t *rain)
{
    static const int l[8] = {2, 4, 2, 1, 2, 3, 1, 4}, r[8] = {WEATHER_DRY, WEATHER_DRY, WEATHER_HEAVY, WEATHER_SNOW, WEATHER_FOG, WEATHER_DRY, WEATHER_DRY, WEATHER_HEAVY};
    *light = l[weather & 7], *rain = r[weather & 7];
}
static const char *me(void) { const menu_choice *m = menu_now(); return m && m->who && m->who->name[0] ? m->who->name : "Player"; }
static int go(void)                                      /* the menu shall load g_race */
{
    menu_choice *m = menu_now();
    if (!m || g_race.cars < 1) return MENU_STAY;
    menu_take(1), snprintf(m->scenery, sizeof m->scenery, "%s", g_race.scenery), snprintf(m->car, sizeof m->car, "%s", g_race.car[0].car);
    m->paint = g_race.car[0].paint, m->track = g_race.track, m->weather = g_race.light, m->rain = g_race.rain, m->laps = g_race.endless && g_race.of != CAMPAIGN_NICE1 /* whose test drive counts its laps, for the records */ ? 0 : g_race.laps, m->rivals = g_race.cars - 1, m->knock = g_race.kind, m->traffic = 0;
    return MENU_GO;
}
static const char *where_(const char *file)              /* for tests: in a folder of their own */
{
    static char t[640]; const char *in_ = SDL_getenv("OPENWR2CE_CAMPAIGN");
    if (!in_) return g_keep ? g_beside(file) : NULL;
    S(t, "%s/%s", in_, file);
    return t;
}
static void keep(const char *file, const char *text, int n)
{
    const char *to = where_(file);
    if (to && n > 0 && !SDL_SaveFile(to, text, (size_t)n)) fprintf(stderr, "%s could not be written: %s\n", file, SDL_GetError());
}
static char *kept(const char *file) { const char *f = where_(file); return f ? SDL_LoadFile(f, NULL) : NULL; }
static void damaged(const char *file) { char a[640], b[640]; snprintf(a, sizeof a, "%s", where_(file)), snprintf(b, sizeof b, "%s.damaged", a), SDL_RenamePath(a, b); }
static void wants(int write)                             /* what was set on the pages */
{
    int *v = (int *)&g_want, i; const int n = (int)(sizeof g_want / sizeof(int)); char t[400], *b, *p;
    if (write) { int k = snprintf(t, sizeof t, "openwr2ce campaigns 1"); for (i = 0; i < n; i++) k += snprintf(t + k, sizeof t - k, " %d", v[i]); keep("openwr2ce-campaigns.txt", t, k); return; }
    if ((b = kept("openwr2ce-campaigns.txt")) && !strncmp(b, "openwr2ce campaigns 1", 21)) for (p = b + 21, i = 0; i < n && *p; i++) { char *e; const long x = strtol(p, &e, 10); if (e == p) break; v[i] = (int)SDL_clamp(x, 0, 255), p = e; }
    SDL_free(b);
    g_want.laps = SDL_clamp(g_want.laps, 1, 30), g_want.races = SDL_clamp(g_want.races, 4, N2C_RACES), g_want.league = SDL_clamp(g_want.league, 0, 3), g_want.mode = SDL_clamp(g_want.mode, 0, 3), g_want.way = SDL_clamp(g_want.way, 1, 4), g_want.light &= 7;
}

/* ---- the career of N.I.C.E. 2 */
static n2career g_c; static int g_can; static n2career_task g_task; static char g_shown[32]; static int g_shown_paint, g_at_car;
static void keep_c(void) { static char t[N2C_SAVE]; if (g_c.on) keep("openwr2ce-nice2.txt", t, n2career_save(&g_c, t, sizeof t)); }
/* a film of one of the games on the screen, if films are wanted and the file is there; after: once it is closed */
static int show_film(const char *folder, const char *file, void (*after)(void))
{
    char full[500];
    return g_want.clips && films_file(folder, file, full, sizeof full) && media_play(full, after);
}
static void next_clip(void)
{
    char p[128]; int taken = 0;
    while (n2career_clip_next(&g_c, p, sizeof p)) { taken = 1; if (show_film(g_nice2, p, next_clip)) break; }
    if (taken) keep_c();                                 /* shown once, also after the program has started anew */
}
static int did(int ok) { if (ok) keep_c(); next_clip(); return ok ? MENU_CHANGED : MENU_STAY; }
static int race_n2(const n2career_choice *q)
{
    int i, k; const n2career_task *t = &g_task;
    if (!n2career_task_make(&g_c, q, &g_task)) return MENU_STAY;
    if (SDL_getenv("OPENWR2CE_KIND")) g_task.kind = SDL_clamp(atoi(SDL_getenv("OPENWR2CE_KIND")), 0, 3);     /* for tests: another kind of race, N2C_... */
    memset(&g_race, 0, sizeof g_race), g_race.of = CAMPAIGN_NICE2, snprintf(g_race.scenery, sizeof g_race.scenery, "%s", t->scenery), g_race.track = t->track, g_race.laps = t->laps, sky(t->weather, &g_race.light, &g_race.rain);
    g_race.kind = t->kind == N2C_KNOCKOUT ? RACE_KNOCK : t->kind == N2C_FOX ? q->hunter ? RACE_CHASE : RACE_FLEE : t->kind == N2C_DEATH ? RACE_DEATH : RACE_LAPS;
    g_race.cars = SDL_clamp(t->ncars, 1, DRIVE_CARS), g_race.nitro = t->nitro ? 100 : 0, g_race.breaks = t->damage, g_race.arms = t->weapons, g_race.endless = t->endless;
    { const int from[6] = {0, 1, 2, 3, 4, 8}; for (i = 0; i < 6; i++) g_race.worn[i] = t->wear[from[i]]; g_race.worn[3] = SDL_max(g_race.worn[3], t->wear[7]); }
    for (i = 0; i < g_race.cars; i++) {
        campaign_car *c = &g_race.car[i]; const n2career_entry *e = &t->car[i];
        snprintf(c->car, sizeof c->car, "%s", e->car), snprintf(c->name, sizeof c->name, "%s", i ? e->name : me()), c->paint = e->paint % car_paints(e->car), c->grid = e->grid, c->strength = i ? e->strength : 100, memcpy(c->part, e->part, sizeof c->part);
        for (k = 0; k < ARMS_ALL; k++) c->load[k] = k < N2C_ITEMS ? t->load[i][k] : -1;
    }
    return go();
}
static void about_car(menu_sheet *s, const n2career_car *c)
{
    S(s->car, "%s", c->car), s->paint = c->paint;
    fact(s, "Car", "%s", car_title(c->car));
}

static void champ_rows(menu_sheet *s)
{
    const n2career_class *k = &g_c.c[g_c.cls]; const n2career_car *c = n2career_mine(&g_c);
    if (c) about_car(s, c);
    fact(s, "Money", "%s", cash(g_c.money)), fact(s, "League", "%s, %d of 4", g_classes[g_c.cls], k->league + 1), fact(s, "Season", "%d, race %d of %d", k->season, SDL_min(k->next + 1, n2career_races(&g_c, g_c.cls)), n2career_races(&g_c, g_c.cls));
    fact(s, "Standing", "%d., %d points", n2career_standing(&g_c, g_c.cls, 0), k->points[0]), fact(s, "Keys", "%d of 12", n2career_keys(&g_c));
}
enum { H_CLASS, H_RACE, H_SERIES, H_SPECIAL, H_CARS, H_DEALER, H_ARMS, H_SPONSOR, H_TABLE, H_SEASON, H_BOOK, H_MORE, HOME_ROWS };
static const menu_leaf g_cars, g_car_, g_dealer, g_deal, g_used, g_arms, g_sponsors, g_table, g_season, g_books, g_more, g_event, g_new, g_newsleaf;
static int g_sets;                                       /* of the race's page: N2C_ ... */
static void home_fill(menu_sheet *s, int at)
{
    char t[80]; int k, fox, death, prize; const n2career_class *c = &g_c.c[g_c.cls];
    (void)at, S(s->head, "N.I.C.E. 2");
    if (!g_can) { row(s, ROW_TEXT, "Needs an installed N.I.C.E. 2"); return; }
    if (!g_c.on) { row(s, ROW_OK, "New career"); return; }
    champ_rows(s);
    S(row(s, ROW_TURN, "Championship")->right, "%s", g_classes[g_c.cls]);
    k = c->next < N2C_RACES ? c->next : 0, S(row(s, ROW_OK, "Next race")->right, "%s", n2career_mine(&g_c) ? level_title(c->plan[k].level) : "Buy a car first");
    row(s, ROW_OK, "Race series");
    prize = n2career_special(&g_c, t, sizeof t, &k, &fox, &death);
    { sheet_row *r = row(s, prize || fox || death ? ROW_OK : ROW_TEXT, "Special race"); S(r->right, "%s", prize || fox || death ? t : "None now"); }
    S(row(s, ROW_OK, "Garage")->right, "%d cars", g_c.ncar), row(s, ROW_OK, "Dealer"), S(row(s, ROW_OK, "Weapons")->right, "%d", n2career_armed(&g_c));
    { n2career_sponsor q; if (g_c.sponsor >= 0) n2career_offer(g_c.sponsor, g_c.cls, &q); S(row(s, ROW_OK, "Sponsor")->right, "%s", g_c.sponsor >= 0 ? q.name : n2career_may_sign(&g_c) ? "None yet" : "None"); }
    row(s, ROW_OK, "Standings"), row(s, ROW_OK, "Season"), row(s, ROW_OK, "Account"), row(s, ROW_OK, "Settings");
}
static int home_act(int r, int by)
{
    static const menu_leaf *const to[HOME_ROWS] = {[H_CARS] = &g_cars, [H_DEALER] = &g_dealer, [H_ARMS] = &g_arms, [H_SPONSOR] = &g_sponsors, [H_TABLE] = &g_table, [H_SEASON] = &g_season, [H_BOOK] = &g_books, [H_MORE] = &g_more};
    g_sure = -1;
    if (!g_c.on) return pages_open(&g_new), MENU_STAY;
    if (r == H_CLASS) { n2career_look(&g_c, step(g_c.cls, by ? by : 1, 0, 2)), keep_c(); return MENU_STAY; }
    if (r == H_RACE && !n2career_mine(&g_c)) { pages_open(&g_dealer), n2career_ask(&g_c, "keinFahrzeug"), next_clip(); return MENU_STAY; }
    if (r == H_RACE || r == H_SERIES || r == H_SPECIAL) { g_sets = r == H_RACE ? N2C_CHAMPIONSHIP : r == H_SERIES ? N2C_SERIES : N2C_SPECIAL, pages_open(&g_event); return MENU_STAY; }
    if (r > 0 && r < HOME_ROWS && to[r]) pages_open(to[r]);
    return MENU_STAY;
}
static int home_key(int key)                             /* the words of the original, typed blind */
{
    static char typed[16]; static const char *const word[] = {"HILDEGARD", "LISELOTTE", "ARMANDA", "LIKEPAMELA"}; int i, n;
    if (key < 'a' || key > 'z' || !g_c.on) return 0;
    memmove(typed, typed + 1, sizeof typed - 2), typed[sizeof typed - 2] = (char)(key - 32), n = sizeof typed - 1;
    for (i = 0; i < 4; i++) { const int l = (int)strlen(word[i]); if (!memcmp(typed + n - l, word[i], (size_t)l)) { did(n2career_cheat(&g_c, i == 1 && pages_top() == &g_arms ? N2C_LISELOTTE_ARMS : N2C_HILDEGARD + i)), memset(typed, 0, sizeof typed); break; } }
    return key != 'l';                                   /* L paints the car as well */
}
static const menu_leaf g_home = {"nice2", home_fill, home_act, NULL, home_key};

/* a race before it starts */
enum { V_GO, V_LAPS, V_TRACK, V_WAY, V_LIGHT, V_WEAPONS };
static void event_choice(n2career_choice *q)
{
    memset(q, 0, sizeof *q), q->event = g_sets, q->laps = g_want.laps, q->hunter = g_want.hunter;
    if (g_sets == N2C_SERIES && g_ntracks) snprintf(q->level, sizeof q->level, "%s", g_track[g_want.track % g_ntracks].level), q->track = g_want.way, q->weather = g_want.light, q->weapons = g_want.weapons;
}
static void event_fill(menu_sheet *s, int at)
{
    n2career_choice q; n2career_task t; int ok, i; char name[64] = ""; int klass = 0, fox = 0, death = 0, prize = 0;
    (void)at, event_choice(&q), ok = n2career_task_make(&g_c, &q, &t);
    if (g_sets == N2C_SPECIAL) prize = n2career_special(&g_c, name, sizeof name, &klass, &fox, &death);
    S(s->head, "%s", g_sets == N2C_CHAMPIONSHIP ? "Championship" : g_sets == N2C_SERIES ? "Race series" : "Special race");
    if (!ok) row(s, ROW_TEXT, n2career_mine(&g_c) ? "Not possible now" : "Buy a car first");
    else S(row(s, ROW_OK, "Start")->right, "%s", car_title(t.car[0].car)), S(s->scenery, "%s", t.scenery), s->track = t.track, S(s->ok, "Start");
    S(row(s, ROW_TURN, "Laps")->right, "%d", g_want.laps);
    if (g_sets == N2C_SERIES) {
        S(row(s, ROW_TURN, "Track")->right, "%s", level_title(q.level)), S(row(s, ROW_TURN, "Direction")->right, "%s", g_ways[g_want.way]), S(row(s, ROW_TURN, "Light, weather")->right, "%s", g_skies[g_want.light]), S(row(s, ROW_TURN, "Weapons")->right, "%s", g_want.weapons ? "Yes" : "No");
    } else if (fox) S(row(s, ROW_TURN, "You are")->right, "%s", g_want.hunter ? "A hunter" : "The fox");
    if (!ok) return;
    fact(s, "Track", "%s", level_title(t.scenery + 3)), fact(s, "Direction", "%s", g_ways[t.track & 7 ? SDL_clamp(t.track, 1, 4) : 1]), fact(s, "Weather", "%s", g_skies[t.weather & 7]);
    if (g_sets == N2C_SPECIAL) fact(s, "Race", "%s", name);
    fact(s, "Prize money", "%s", cash(g_sets == N2C_SPECIAL ? prize : n2career_pot(&g_c, t.scenery + 3, t.track, t.laps, g_sets == N2C_SERIES)));
    row(s, ROW_TEXT, "");
    for (i = 0; i < t.ncars; i++) { int k; for (k = 0; k < t.ncars; k++) if (t.car[k].grid == i + 1) { sheet_row *r = row(s, ROW_TEXT, ""); S(r->left, "%d. %s", i + 1, k ? t.car[k].name : me()), S(r->right, "%s", car_title(t.car[k].car)), r->mark = !k; } }
}
static int event_act(int r, int by)
{
    n2career_choice q; int klass, fox = 0, death; char name[64];
    event_choice(&q);
    if (r == V_GO) return by ? MENU_STAY : race_n2(&q);
    if (!by) by = 1;
    if (r == V_LAPS) g_want.laps = step(g_want.laps, by, 1, 30);
    else if (g_sets == N2C_SERIES) { if (r == V_TRACK) g_want.track = step(g_want.track, by, 0, g_ntracks - 1); else if (r == V_WAY) g_want.way = step(g_want.way, by, 1, 4); else if (r == V_LIGHT) g_want.light = step(g_want.light, by, 0, 7); else if (r == V_WEAPONS) g_want.weapons = !g_want.weapons; }
    else if (n2career_special(&g_c, name, sizeof name, &klass, &fox, &death), fox) g_want.hunter = !g_want.hunter;
    wants(1);
    return MENU_STAY;
}
static const menu_leaf g_event = {"nice2race", event_fill, event_act};

/* a new career */
enum { N_GO, N_RACES, N_LEAGUE, N_MODE, N_DRIVER };
/* ---- pictures of the older games on the pages (art.h): where their own pages show them, in our layout */
static sheet_pic *picture_on(menu_sheet *s, int slot, int game, int how, float x, float y, float w, float h)
{
    sheet_pic *p = &s->pic[slot]; memset(p, 0, sizeof *p), p->game = game, p->how = how, p->x = x, p->y = y, p->w = w, p->h = h;
    return p;
}
/* "folder/%s.tga" with the word in a column of a table of nice_2.dat; "" = the table says none */
static void table_file(char *to, int size, const char *folder, const char *table, int row_, const char *column)
{
    char t[40]; table_text(table, row_, column, t, sizeof t);
    if (t[0] && !strchr(t, '/') && !strchr(t, '.') && !strchr(t, '\\')) snprintf(to, (size_t)size, "%s/%s.tga", folder, t); else to[0] = 0;
}
static void plain_lines(char *t) { char *o = t, *i = t; for (; *i; i++) if (*i != '\r') *o++ = *i; while (o > t && o[-1] == '\n') o--; *o = 0; }
/* a driver of FahrerDB: the portrait (312 x 435), or the cut-out figure of the standings, its two halves one below the other (140 x 340) */
static int driver_art(menu_sheet *s, int d, int figure, float x, float y, float w, float h)
{
    sheet_pic *p = picture_on(s, 0, 2, figure ? PIC_CUT : PIC_FIT, x, y, w, h);
    if (figure) table_file(p->file[0], sizeof p->file[0], "Gegner/gru_foto", "FahrerDB", d, "ProfilOben"), table_file(p->file[1], sizeof p->file[1], "Gegner/gru_foto", "FahrerDB", d, "ProfilUnten");
    else table_file(p->file[0], sizeof p->file[0], "MSchaft/Fahrer_g", "FahrerDB", d, "Bildindex");
    p->instead = 1;
    return p->file[0][0] && art_there(2, p->file[0]);
}
static void driver_words(int d, char *name, int size, char *saying, int n)
{
    char a[48], b[48], c[48], e[48], f[48];
    table_text("FahrerDB", d, "Vorname", a, sizeof a), table_text("FahrerDB", d, "Nachname", b, sizeof b), table_text("FahrerDB", d, "Spitzname", c, sizeof c), table_text("FahrerDB", d, "Alter", e, sizeof e), table_text("FahrerDB", d, "Nationalit\xe4t", f, sizeof f);
    snprintf(name, (size_t)size, "%s %s%s%s%s\n%s%s%s", a, b, c[0] ? "\n\"" : "", c, c[0] ? "\"" : "", e, e[0] && f[0] ? ", " : "", f);
    table_text("FahrerDB", d, "Spruchindex", saying, n), plain_lines(saying);
}
static void new_fill(menu_sheet *s, int at)
{
    static const char *const mode[4] = {"Points", "Knock-out", "Weapons", "Knock-out, weapons"}, *const league[4] = {"Rookie", "Semi-Pro", "Pro", "Master"}; char t[48];
    (void)at, S(s->head, "New career"), g_want.driver = SDL_clamp(g_want.driver, 0, SDL_max(n2career_drivers() - 1, 0)), table_text("FahrerDB", g_want.driver, "Vorname", t, sizeof t);
    S(row(s, ROW_OK, "Begin")->right, "%s", g_c.on ? asks(N_GO, "Ends the one now") : ""), S(row(s, ROW_TURN, "Races in a season")->right, "%d", g_want.races), S(row(s, ROW_TURN, "First league")->right, "%s", league[g_want.league]), S(row(s, ROW_TURN, "Championships")->right, "%s", mode[g_want.mode]), S(row(s, ROW_TURN, "Driver")->right, "%s", t);
    S(s->note, "Three championships at once: Premium, Classic and Bonsai. Win a season to get its key and move up a league. Twelve keys win the game. Cars, tuning, repairs and weapons are bought with prize money; sponsors help.");
    if (driver_art(s, g_want.driver, 0, 176, 52, 108, 152)) {
        char name[200], saying[300]; driver_words(g_want.driver, name, sizeof name, saying, sizeof saying);
        static char both[600]; snprintf(both, sizeof both, "%s\n\n%s", saying, s->note), S(s->note, "%s", both);      /* what Eddi says, then how it goes */
        S(s->side, "%s", name), s->side_at[0] = 292, s->side_at[1] = 70, s->side_at[2] = 150, s->pic[0].below = 208;
    }
}
static int new_act(int r, int by)
{
    if (r == N_GO) {
        if (by) return MENU_STAY;
        if (g_c.on && !sure(N_GO)) { n2career_ask(&g_c, "SpielNeustart"), next_clip(); return MENU_STAY; }
        if (!n2career_new(&g_c, g_want.races, g_want.driver, g_want.mode, g_want.league, (unsigned)SDL_rand_bits() | 1)) return MENU_STAY;
        n2career_driver_clip(&g_c, g_c.driver);
        g_c.adapt = g_want.adapt, g_c.paid_repair = g_want.paid, pages_clear(), pages_named("nice"), pages_open(&g_home);
        return did(1);
    }
    if (!by) by = 1;
    if (r == N_RACES) g_want.races = step(g_want.races, by, 4, N2C_RACES); else if (r == N_LEAGUE) g_want.league = step(g_want.league, by, 0, 3); else if (r == N_MODE) g_want.mode = step(g_want.mode, by, 0, 3); else if (r == N_DRIVER) g_want.driver = step(g_want.driver, by, 0, SDL_max(n2career_drivers() - 1, 0));
    wants(1);
    return MENU_STAY;
}
static const menu_leaf g_new = {"nice2new", new_fill, new_act};

/* the garage */
static void cars_fill(menu_sheet *s, int at)
{
    int i;
    S(s->head, "Garage"), fact(s, "Money", "%s", cash(g_c.money));
    for (i = 0; i < g_c.ncar; i++) { const n2career_car *c = &g_c.car[i]; const int k = n2career_class_of(c->car); sheet_row *r = row(s, ROW_OK, car_title(c->car)); S(r->right, "%s%s", k >= 0 && k < 4 ? g_classes[k] : "", k >= 0 && k < 4 && g_c.use[k] == i ? " *" : ""); }
    if (!g_c.ncar) row(s, ROW_TEXT, "No car yet");
    else { const n2career_car *c = &g_c.car[SDL_clamp(at, 0, g_c.ncar - 1)]; about_car(s, c), fact(s, "Driven", "%d km", c->km), fact(s, "Worth", "%s", c->hired ? "Hired" : cash(n2career_worth(c))), fact(s, "Repair", "%s", cash(n2career_repair_cost(c))); S(s->note, "* drives the championship of its class"); }
}
static int cars_act(int r, int by) { if (!by && r < g_c.ncar) g_at_car = r, g_sure = -1, pages_open(&g_car_); return MENU_STAY; }
static const menu_leaf g_cars = {"nice2garage", cars_fill, cars_act, NULL, home_key};
enum { K_USE, K_REPAIR, K_PART, K_SET = K_PART + N2C_PARTS, K_NITRO, K_SELL };
static void car_fill(menu_sheet *s, int at)
{
    const n2career_car *c = &g_c.car[SDL_clamp(g_at_car, 0, N2C_CARS - 1)]; int i, k, cost; sheet_row *r;
    (void)at;
    if (g_at_car >= g_c.ncar) { row(s, ROW_TEXT, "Sold"); return; }
    S(s->head, "%s", car_title(c->car)), about_car(s, c), s->nfacts = 0, fact(s, "Money", "%s", cash(g_c.money)), k = n2career_class_of(c->car);
    r = row(s, ROW_OK, "Drive this one"), S(r->right, "%s", k >= 0 && k < 4 && g_c.use[k] == g_at_car ? "It is" : ""), cost = n2career_repair_cost(c), r = row(s, ROW_OK, "Repair"), S(r->right, "%s", cost ? cash(cost) : "All whole"), r->dim = !cost;
    for (i = 0; i < N2C_PARTS; i++) cost = n2career_part_cost(c, i), r = row(s, ROW_OK, ""), S(r->left, "%s, level %d", g_parts[i], c->part[i]), S(r->right, "%s", cost ? cash(cost) : "Best"), r->dim = !cost || cost > g_c.money;
    cost = n2career_set_cost(c), r = row(s, ROW_OK, "All one level up"), S(r->right, "%s", cost ? cash(cost) : "-"), r->dim = !cost || cost > g_c.money;
    cost = n2career_nitro_cost(c), r = row(s, ROW_OK, "Nitro"), S(r->right, "%s", cost ? cash(cost) : "Built in"), r->dim = !cost || cost > g_c.money;
    S(row(s, ROW_OK, c->hired ? "Give it back" : "Sell")->right, "%s", asks(K_SELL, c->hired ? "" : cash(n2career_worth(c))));
    {
        static const struct { const char *name; int at; } w[] = {{"Engine", 0}, {"Tyres", 1}, {"Brakes", 2}, {"Suspension", 3}, {"Body", 4}, {"Gearbox", 8}};
        for (i = 0; i < 6; i++) fact(s, w[i].name, c->wear[w[i].at] ? "%d %% worn" : "Whole", c->wear[w[i].at]);
    }
}
static int car_act(int r, int by)
{
    if (by || g_at_car >= g_c.ncar) return MENU_STAY;
    if (r != K_SELL) g_sure = -1;
    if (r == K_USE) return did(n2career_use(&g_c, g_at_car));
    if (r == K_REPAIR) return did(n2career_repair(&g_c, g_at_car));
    if (r >= K_PART && r < K_SET) return did(n2career_tune(&g_c, g_at_car, r - K_PART));
    if (r == K_SET) return did(n2career_tune_set(&g_c, g_at_car));
    if (r == K_NITRO) return did(n2career_nitro(&g_c, g_at_car));
    if (r == K_SELL && sure(K_SELL)) { const int ok = n2career_sell(&g_c, g_at_car); if (ok) pages_back(); return did(ok); }
    return MENU_STAY;
}
static const menu_leaf g_car_ = {"nice2car", car_fill, car_act, NULL, home_key};

/* the dealer: the cars of the championship looked at, the weapon cars behind them */
static int g_stock[ARCADE_CARS], g_nstock;
static int by_price(const void *a, const void *b) { const char *x = g_car[*(const int *)a].code, *y = g_car[*(const int *)b].code; const int k = n2career_class_of(x) - n2career_class_of(y), d = n2career_price(x) - n2career_price(y); return k ? k : d ? d : SDL_strcasecmp(x, y); }
static void stock(void)
{
    int i, k;
    for (g_nstock = i = 0; i < g_ncars; i++) if ((k = n2career_class_of(g_car[i].code)) == g_c.cls || k == 3) g_stock[g_nstock++] = i;
    qsort(g_stock, (size_t)g_nstock, sizeof *g_stock, by_price);
}
static void about_model(menu_sheet *s, const char *code, int paint)
{
    S(s->car, "%s", code), s->paint = paint, fact(s, "Money", "%s", cash(g_c.money));
    fact(s, "Power", "%d hp", n2career_fact(code, "Leistung")), fact(s, "Top speed", "%d km/h", n2career_fact(code, "TopSpeed")), fact(s, "Weight", "%d kg", n2career_fact(code, "AutoGewicht")), fact(s, "Gears", "%d", n2career_fact(code, "AnzahlGaenge"));
}
static void dealer_fill(menu_sheet *s, int at)
{
    int i;
    stock(), S(s->head, "Dealer");
    for (i = 0; i < g_nstock; i++) { const char *code = g_car[g_stock[i]].code; const int p = n2career_price(code); sheet_row *r = row(s, ROW_OK, g_car[g_stock[i]].title); S(r->right, "%s", n2career_class_of(code) == 3 ? "To hire" : cash(p)), r->dim = n2career_class_of(code) != 3 && p > g_c.money; }
    if (g_nstock) {                                      /* the dealer's own picture of it (320 x 240), where there is one */
        const char *code = g_car[g_stock[SDL_clamp(at, 0, g_nstock - 1)]].code; sheet_pic *p = picture_on(s, 0, 2, PIC_FIT, 188, 52, 240, 180);
        about_model(s, code, 0), table_file(p->file[0], sizeof p->file[0], "FahrKauf/Fzeuge_h", "AutoDB", table_find("AutoDB", "InternerAutoname", code), "Bildindex"), p->instead = 1, p->below = 248;
    } else row(s, ROW_TEXT, "Nothing for this championship");
}
static int dealer_act(int r, int by) { if (!by && r < g_nstock) S(g_shown, "%s", g_car[g_stock[r]].code), g_shown_paint = 0, g_sure = -1, pages_open(&g_deal); return MENU_STAY; }
static const menu_leaf g_dealer = {"nice2dealer", dealer_fill, dealer_act, NULL, home_key};
enum { B_BUY, B_PAINT, B_USED, B_TEST };
static void deal_fill(menu_sheet *s, int at)
{
    const int arms = n2career_class_of(g_shown) == 3, p = n2career_price(g_shown); sheet_row *r;
    (void)at, S(s->head, "%s", car_title(g_shown)), about_model(s, g_shown, g_shown_paint);
    r = row(s, ROW_OK, arms ? "Hire it" : "Buy it"), S(r->right, "%s", asks(B_BUY, arms ? "Free" : cash(p))), r->dim = !arms && p > g_c.money;
    S(row(s, ROW_TURN, "Paint")->right, "%d of %d", g_shown_paint + 1, car_paints(g_shown));
    if (!arms) { const int n = n2career_used_count(&g_c, g_shown); r = row(s, n ? ROW_OK : ROW_TEXT, "Used ones"), S(r->right, "%d", n); r = row(s, ROW_OK, "Test drive"), S(r->right, "%s", asks(B_TEST, cash(n2career_fee(g_shown)))), r->dim = n2career_fee(g_shown) > g_c.money; }
}
static int deal_act(int r, int by)
{
    if (r == B_PAINT) { g_shown_paint = step(g_shown_paint, by ? by : 1, 0, car_paints(g_shown) - 1); return MENU_STAY; }
    if (by) return MENU_STAY;
    if (r == B_USED) return pages_open(&g_used), MENU_STAY;
    if (!sure(r)) return MENU_STAY;
    if (r == B_BUY) { const int ok = n2career_class_of(g_shown) == 3 ? n2career_hire(&g_c, g_shown, g_shown_paint) : n2career_buy(&g_c, g_shown, g_shown_paint); if (ok) pages_back(); return did(ok); }
    if (r == B_TEST && n2career_test_drive(&g_c, g_shown)) { n2career_choice q = {N2C_TEST, 1}; keep_c(), S(q.car, "%s", g_shown); return race_n2(&q); }
    next_clip();
    return MENU_STAY;
}
static const menu_leaf g_deal = {"nice2deal", deal_fill, deal_act};
static void used_fill(menu_sheet *s, int at)
{
    int i, k; const int n = n2career_used_count(&g_c, g_shown); const n2career_car *c;
    S(s->head, "Used cars");
    for (i = 0; i < n; i++) if ((c = n2career_used(&g_c, g_shown, i))) { const int p = n2career_used_price(c); sheet_row *r = row(s, ROW_OK, ""); S(r->left, "%d km", c->km), S(r->right, "%s", asks(i, cash(p))), r->dim = p > g_c.money; }
    if (!n || !(c = n2career_used(&g_c, g_shown, SDL_clamp(at, 0, n - 1)))) { row(s, ROW_TEXT, "None there"); return; }
    about_car(s, c), fact(s, "Money", "%s", cash(g_c.money));
    for (i = 0; i < N2C_PARTS; i++) fact(s, g_parts[i], "Level %d", c->part[i]);
    for (k = 0, i = 0; i < N2C_WEAR; i++) k = SDL_max(k, c->wear[i]);
    fact(s, "Worn", "up to %d %%", k), fact(s, "Nitro", "%s", c->nitro ? "Yes" : "No");
}
static int used_act(int r, int by) { if (by || !sure(r)) return MENU_STAY; if (!n2career_buy_used(&g_c, g_shown, r)) { next_clip(); return MENU_STAY; } pages_back(); return did(1); }
static const menu_leaf g_used = {"nice2used", used_fill, used_act};

/* weapons and accessories */
static int g_goods[N2C_ITEMS], g_ngoods;
static void arms_fill(menu_sheet *s, int at)
{
    int i, k; n2career_item q;
    S(s->head, "Weapons");
    for (g_ngoods = i = 0; i < N2C_ITEMS; i++) if (n2career_goods(i, &q)) {
        const int cost = g_c.item[i] ? n2career_load_cost(&g_c, i) : q.price; sheet_row *r = row(s, ROW_OK, q.name);
        if (g_c.item[i]) S(r->right, q.full > 1 ? "%d of %d, %s" : "There", g_c.item[i] - 1, q.full, cost ? cash(cost) : "full"); else S(r->right, "%s", cash(cost));
        r->mark = g_c.item[i] > 0, r->dim = !g_c.item[i] && cost > g_c.money, g_goods[g_ngoods++] = i;
    }
    S(row(s, ROW_TURN, "Set for the races")->right, "%d", g_c.active + 1);
    for (k = 0; k < 8; k++) { const int w = g_c.set[g_c.active][k]; char t[32]; S(t, "Place %d", k + 1), S(row(s, ROW_TURN, t)->right, "%s", w && n2career_goods(w - 1, &q) ? q.name : "-"); }
    fact(s, "Money", "%s", cash(g_c.money));
    if (at < g_ngoods && n2career_goods(g_goods[SDL_clamp(at, 0, g_ngoods - 1)], &q)) { fact(s, "Price", "%s", cash(q.price)); if (q.full > 1) fact(s, "One shot", "%s", cash(q.ammo)), fact(s, "Holds", "%d", q.full); if (!q.rivals) fact(s, "Opponents", "do not use it"); }
    S(s->note, "They belong to the driver, not to a car. Bought ones wait in the store; put them into a set of eight to have them in a race.");
    if (at < g_ngoods) {                                 /* the weapon shop's picture (320 x 240) and words for it */
        char t[12], text[600]; int r; S(t, "%d", g_goods[SDL_clamp(at, 0, g_ngoods - 1)]), r = table_find("Tuningteile", "NummerdesTuningteils", t);
        if (r >= 0) {
            sheet_pic *p = picture_on(s, 0, 2, PIC_FIT, 236, 50, 150, 112); p->instead = 1, p->below = 170;
            table_file(p->file[0], sizeof p->file[0], "Tune_upS/Stillpic", "Tuningteile", r, "Bildindex"), table_text("Tuningteile", r, "Funktionsbeschreibung", text, sizeof text), plain_lines(text);
            if (text[0]) S(s->note, "%s", text);
        }
    }
}
static int arms_act(int r, int by)
{
    if (r < g_ngoods) return by ? MENU_STAY : did(n2career_arm(&g_c, g_goods[r]));
    if (r == g_ngoods) return did(n2career_set_active(&g_c, step(g_c.active, by ? by : 1, 0, 2)));
    n2career_set_next(&g_c, g_c.active, r - g_ngoods - 1);
    return did(1);
}
static const menu_leaf g_arms = {"nice2arms", arms_fill, arms_act, NULL, home_key};

static void sponsors_fill(menu_sheet *s, int at)
{
    int i; n2career_sponsor q; const int may = n2career_may_sign(&g_c);
    S(s->head, "Sponsors");
    for (i = 0; i < n2career_sponsors(); i++) n2career_offer(i, g_c.cls, &q), S(row(s, ROW_OK, q.name)->right, "%s", i == g_c.sponsor ? "Yours" : asks(i, "")), s->r[s->n - 1].dim = !may;
    if (!s->n) return;
    n2career_offer(SDL_clamp(at, 0, s->n - 1), g_c.cls, &q), fact(s, "Each season", "%s", cash(q.basic)), fact(s, "A win", "%s", cash(q.win)), fact(s, "2nd or 3rd", "%s", cash(q.second)), fact(s, "4th to 6th", "%s", cash(q.fourth)), fact(s, "Bonus", "%s", cash(q.bonus)), fact(s, "for place", "%d or better", q.place), fact(s, "in", "%d %% of the races", q.share);
    S(s->note, "%s%s", q.slogan, may ? "" : "\nA contract runs until the season ends.");
    {   /* its lorry, and the car in its colours */
        const int r = table_find("Sponsoren", "SponsorName", q.name); sheet_pic *p = picture_on(s, 0, 2, PIC_FIT, 176, 54, 264, 80), *l = picture_on(s, 1, 2, PIC_FIT, 196, 134, 224, 64);
        table_file(p->file[0], sizeof p->file[0], "Sponsor", "Sponsoren", r, "TruckGrafik"), table_file(l->file[0], sizeof l->file[0], "Sponsor", "Sponsoren", r, "LogoGrafik"), p->instead = l->instead = 1;
    }
}
static int sponsors_act(int r, int by) { if (by || !n2career_may_sign(&g_c) || !sure(r)) return MENU_STAY; return did(n2career_sign(&g_c, r)); }
static const menu_leaf g_sponsors = {"nice2sponsors", sponsors_fill, sponsors_act};

static int g_prof;                                        /* whose profile is open: index into FahrerDB */
static const menu_leaf g_profile;
static void table_fill(menu_sheet *s, int at)
{
    int p, i; const n2career_class *c = &g_c.c[g_c.cls]; sheet_pic keep_pic = {0};
    S(s->head, "%s", g_classes[g_c.cls]), s->wide = 1;
    for (p = 1; p <= N2C_DRIVERS; p++) for (i = 0; i < N2C_DRIVERS; i++) if (n2career_standing(&g_c, g_c.cls, i) == p) {
        const int d = i ? c->who[i] : g_c.driver, shown = driver_art(s, d, 1, 176, 56, 112, 272), chosen = p - 1 == SDL_clamp(at, 0, N2C_DRIVERS - 1);
        sheet_pic was = s->pic[0]; char n[48]; sheet_row *r; const n2career_car *m = n2career_mine(&g_c);
        if (chosen) keep_pic = was;
        r = row(s, (i && g_want.clips) || shown ? ROW_OK : ROW_TEXT, "");
        if (i) table_text("FahrerDB", c->who[i], "Vorname", n, sizeof n); else S(n, "%s", me());
        S(r->left, "%d.   %s", p, n), r->mark = !i, S(r->right, c->out[i] ? "%s     out" : "%s     %d", i ? car_title(c->rival[i]) : m ? car_title(m->car) : "-", c->points[i]);
    }
    s->pic[0] = keep_pic;                                  /* the figure of the one chosen; the player's is the one taken at the start */
    row(s, ROW_TEXT, ""), S(row(s, ROW_TEXT, "Races driven, won, on the podium")->right, "%d,  %d,  %d", g_c.tally[N2C_TALLY_RACES], g_c.tally[N2C_TALLY_WINS], g_c.tally[N2C_TALLY_PODIUM]);
    S(row(s, ROW_TEXT, "Seasons, titles")->right, "%d,  %d", g_c.tally[N2C_TALLY_SEASONS], g_c.tally[N2C_TALLY_TITLES]), S(row(s, ROW_TEXT, "Prize money so far")->right, "%s", cash(g_c.tally[N2C_TALLY_PRIZE]));
}
static int nothing(int r, int by) { (void)r; if (!by) pages_back(); return MENU_STAY; }
static int table_act(int r, int by)                      /* a driver: the profile; without its picture, what Eddi knows about a rival */
{
    int i; static menu_sheet probe;
    for (i = 0; !by && i < N2C_DRIVERS; i++) if (n2career_standing(&g_c, g_c.cls, i) == r + 1) {
        g_prof = i ? g_c.c[g_c.cls].who[i] : g_c.driver;
        if (driver_art(&probe, g_prof, 0, 0, 0, 1, 1)) return pages_open(&g_profile), MENU_STAY;
        if (i && g_want.clips) { n2career_driver_clip(&g_c, g_prof), next_clip(); return MENU_STAY; }
    }
    return nothing(r, by);
}
static void profile_fill(menu_sheet *s, int at)
{
    char name[200], saying[300], first[48];
    (void)at, table_text("FahrerDB", g_prof, "Vorname", first, sizeof first), S(s->head, "%s", first), row(s, ROW_OK, "Back");
    if (g_want.clips) row(s, ROW_OK, "Play the film");
    driver_words(g_prof, name, sizeof name, saying, sizeof saying), driver_art(s, g_prof, 0, 178, 54, 140, 196);
    S(s->side, "%s", name), s->side_at[0] = 326, s->side_at[1] = 70, s->side_at[2] = 116, S(s->note, "%s", saying), s->pic[0].below = 260;
}
static int profile_act(int r, int by)
{
    if (by) return MENU_STAY;
    if (r == 1 && g_want.clips) n2career_driver_clip(&g_c, g_prof), next_clip(); else pages_back();
    return MENU_STAY;
}
static const menu_leaf g_profile = {"nice2driver", profile_fill, profile_act};
static const menu_leaf g_table = {"nice2table", table_fill, table_act};
static void season_fill(menu_sheet *s, int at)
{
    const n2career_class *c = &g_c.c[g_c.cls]; int i;
    (void)at, S(s->head, "Season"), s->wide = 1;
    for (i = 0; i < n2career_races(&g_c, g_c.cls) && i < N2C_RACES; i++) {
        sheet_row *r = row(s, ROW_TEXT, ""); S(r->left, "%d.   %s", i + 1, level_title(c->plan[i].level));
        if (i < c->nnow) { const n2career_run *q = &c->now[i]; if (q->place > 0) S(r->right, "%d. place, %s", q->place, cash(q->prize)); else S(r->right, "Retired"); } else S(r->right, "%s", i == c->next ? "Next" : ""), r->mark = i == c->next;
    }
}
static const menu_leaf g_season = {"nice2season", season_fill, nothing};
static void books_fill(menu_sheet *s, int at)
{
    static const char *const what[] = {"Car bought", "Car sold", "Test drive", "Travel", "Repair", "Tuning", "Nitro", "Weapons", "A present", "Prize money", "Sponsor", "Sponsor's bonus", "Race series", "Special race", "Fox hunt"}; int i;
    (void)at, S(s->head, "Account"), s->wide = 1, S(row(s, ROW_OK, "Money")->right, "%s", cash(g_c.money));
    for (i = SDL_min(g_c.nbook, (int)SDL_arraysize(g_c.book)) - 1; i >= 0; i--) { const n2career_booking *b = &g_c.book[i]; sheet_row *r = row(s, ROW_OK, ""); const char *of = b->kind == N2C_BOOK_BUY || b->kind == N2C_BOOK_SELL || b->kind == N2C_BOOK_TEST ? car_title(b->what) : b->kind == N2C_BOOK_PRIZE || b->kind == N2C_BOOK_TRAVEL ? level_title(b->what) : ""; S(r->left, "%s%s%s", b->kind >= 0 && b->kind < (int)SDL_arraysize(what) ? what[b->kind] : "", of[0] ? ": " : "", of), S(r->right, "%s", cash(b->amount)); }
}
static const menu_leaf g_books = {"nice2account", books_fill, nothing};
enum { Q_CLIPS, Q_ADAPT, Q_PAID, Q_MODE, Q_END, Q_NEW };
static void more_fill(menu_sheet *s, int at)
{
    const n2career_class *c = &g_c.c[g_c.cls]; static const char *const mode[4] = {"Points", "Knock-out", "Weapons", "Knock-out, weapons"};
    S(s->head, "Settings"), S(row(s, ROW_TURN, "Films in the career")->right, "%s", g_want.clips ? "On" : "Off"), S(row(s, ROW_TURN, "Opponents adapt")->right, "%s", g_want.adapt ? "On" : "Off"), S(row(s, ROW_TURN, "Repairs after races")->right, "%s", g_want.paid ? "Paid" : "Original");
    S(row(s, c->next ? ROW_TEXT : ROW_TURN, "This season")->right, "%s", mode[c->ko & 3]), S(row(s, c->next ? ROW_OK : ROW_TEXT, "End the season now")->right, "%s", asks(Q_END, "")), row(s, ROW_OK, "New career");
    S(s->note, "%s", at == Q_ADAPT ? "Ours: opponents get a little stronger when you win and weaker when you come in last." : at == Q_PAID ? "In the original a wrecked car is mended for nothing after the race. Paid: it stays broken until you have it repaired." : at == Q_MODE ? "Can be changed before the first race of a season." : "");
}
static int more_act(int r, int by)
{
    if (r != Q_END) g_sure = -1;
    if (r == Q_CLIPS) g_want.clips = !g_want.clips; else if (r == Q_ADAPT) g_c.adapt = g_want.adapt = !g_want.adapt; else if (r == Q_PAID) g_c.paid_repair = g_want.paid = !g_want.paid;
    else if (r == Q_MODE) return did(n2career_mode(&g_c, step(g_c.c[g_c.cls].ko & 3, by ? by : 1, 0, 3)));
    else if (r == Q_END && !by) { if (!sure(Q_END)) { if (g_c.c[g_c.cls].next) n2career_ask(&g_c, "SaisonBeenden"), next_clip(); return MENU_STAY; } if (n2career_season_end(&g_c)) pages_back(), pages_open(&g_newsleaf); return did(1); }
    else if (r == Q_NEW && !by) pages_open(&g_new);
    wants(1);
    return MENU_STAY;
}
static const menu_leaf g_more = {"nice2settings", more_fill, more_act};
static void news_fill(menu_sheet *s, int at)
{
    int i; char t[200];
    (void)at, S(s->head, "After the race"), champ_rows(s), s->car[0] = 0;
    row(s, ROW_OK, "On");
    for (i = 0; i < g_c.nnews && i < N2C_NEWS; i++) n2career_news_text(&g_c, &g_c.news[i], t, sizeof t), strncat(s->note, t, sizeof s->note - strlen(s->note) - 2), strcat(s->note, "\n");
}
static int news_act(int r, int by) { (void)r; if (!by) pages_back(), next_clip(); return MENU_STAY; }
static const menu_leaf g_newsleaf = {"nice2news", news_fill, news_act};

/* ---- the arcade game */
static arcade g_a; static arcade_start g_start; static struct { int pick, model, paint, way; } g_pick;
static void keep_a(void) { static char t[ARCADE_TEXT]; keep("openwr2ce-arcade.txt", t, arcade_save(&g_a, t, sizeof t)); }
static const menu_leaf g_plan, g_fame, g_atable;
static int ask_next(arcade_start *o)
{
    int race[3], way[4], model[ARCADE_CARS]; const int n = arcade_open(&g_a, race), w = arcade_ways(&g_a, way), m = arcade_won(&g_a, g_car, g_ncars, model);
    if (n < 1 || w < 1 || m < 1) return 0;
    g_pick.pick = (g_pick.pick + n) % n, g_pick.way = (g_pick.way + w) % w, g_pick.model = (g_pick.model + m) % m, g_pick.paint = (g_pick.paint + car_paints(g_car[model[g_pick.model]].code)) % car_paints(g_car[model[g_pick.model]].code);
    return arcade_next(&g_a, g_car, g_ncars, g_pick.pick, model[g_pick.model], g_pick.paint, way[g_pick.way], o);
}
enum { A_GO, A_RACE, A_WAY, A_CAR, A_COLOUR, A_TABLE, A_FAME, A_NEW };
static void arcade_fill(menu_sheet *s, int at)
{
    arcade_start o;
    (void)at, S(s->head, "Arcade game");
    if (!g_ncars) { row(s, ROW_TEXT, "Needs an installed N.I.C.E. 2"); return; }
    if (g_a.on && ask_next(&o)) {
        S(row(s, ROW_OK, "Start")->right, "Race %d of %d", g_a.next % SDL_max(g_a.per, 1) + 1, g_a.per), S(row(s, ROW_TURN, "Track")->right, "%s", level_title(o.scenery + 3)), S(row(s, ROW_TURN, "Direction")->right, "%s", g_ways[SDL_clamp(o.track, 1, 4)]), S(row(s, ROW_TURN, "Car")->right, "%s", car_title(o.driver[0].car)), S(row(s, ROW_TURN, "Paint")->right, "%d of %d", o.driver[0].paint + 1, car_paints(o.driver[0].car));
        row(s, ROW_OK, "Standings"), row(s, ROW_OK, "Hall of Fame"), row(s, ROW_OK, "New game");
        if (at == A_RACE || at == A_WAY) S(s->scenery, "%s", o.scenery), s->track = o.track; else S(s->car, "%s", o.driver[0].car), s->paint = o.driver[0].paint;
        fact(s, "Level", "%d of 4", g_a.level + 1), fact(s, "Score", "%d", g_a.score), fact(s, "Standing", "%d., %d points", g_a.driver[0].standing, g_a.driver[0].points), fact(s, "Laps", "%d", o.laps), fact(s, "Weather", "%s", ((const char *const[]){"Day", "Night", "Rain", "Snow", "Fog", "Evening", "Morning"})[SDL_clamp(o.conditions, 0, 6)]), fact(s, "Weapons", "%s", o.weapons ? "Yes" : "No");
        S(s->ok, at == A_GO ? "Start" : "");
    } else row(s, ROW_OK, "New game"), row(s, ROW_OK, "Hall of Fame");
}
static int race_a(void)
{
    int i, k;
    if (!ask_next(&g_start)) return MENU_STAY;
    memset(&g_race, 0, sizeof g_race), g_race.of = CAMPAIGN_ARCADE, S(g_race.scenery, "%s", g_start.scenery), g_race.track = g_start.track, g_race.laps = g_start.laps, g_race.light = g_start.light, g_race.rain = g_start.rain, g_race.kind = RACE_LAPS, g_race.cars = ARCADE_DRIVERS, g_race.nitro = 100, g_race.breaks = 1, g_race.arms = g_start.weapons;
    for (i = 0; i < ARCADE_DRIVERS; i++) { campaign_car *c = &g_race.car[i]; S(c->car, "%s", g_start.driver[i].car), S(c->name, "%s", i ? g_start.driver[i].name : me()), c->paint = g_start.driver[i].paint, c->grid = g_start.driver[i].grid, c->strength = g_start.strength; for (k = 0; k < ARMS_ALL; k++) c->load[k] = -2; /* as arms.c hands them out */ }
    return go();
}
static int arcade_act(int r, int by)
{
    arcade_start o;
    if (!(g_a.on && ask_next(&o))) { if (!by) pages_open(r ? &g_fame : &g_plan); return MENU_STAY; }
    if (r == A_GO) return by ? MENU_STAY : race_a();
    if (r == A_TABLE || r == A_FAME || r == A_NEW) { if (!by) pages_open(r == A_TABLE ? &g_atable : r == A_FAME ? &g_fame : &g_plan); return MENU_STAY; }
    if (!by) by = 1;
    if (r == A_RACE) g_pick.pick += by; else if (r == A_WAY) g_pick.way += by; else if (r == A_CAR) g_pick.model += by, g_pick.paint = 0; else if (r == A_COLOUR) g_pick.paint += by;
    return ask_next(&o), MENU_STAY;
}
static const menu_leaf g_arcade = {"arcade", arcade_fill, arcade_act};
static void plan_fill(menu_sheet *s, int at)
{
    (void)at, S(s->head, "New arcade game");
    S(row(s, ROW_OK, "Begin")->right, "%s", g_a.on ? asks(0, "Ends the one now") : ""), S(row(s, ROW_TURN, "Races in a level")->right, "%d", g_a.per), S(row(s, ROW_TURN, "Opponents' cars")->right, "%s", g_a.kind ? "Your class" : "Yours"), S(row(s, ROW_TURN, "Laps")->right, "%d", g_a.laps), S(row(s, ROW_TURN, "Opponents")->right, "%d %%", g_a.strength);
    S(s->note, "Four levels. Each race among the first three brings a new car. The first four of a level go on to the next.");
}
static int plan_act(int r, int by)
{
    if (r == 0) {
        static char name[7][24]; const char *others[7], *bad; int i, n;
        if (by || (g_a.on && !sure(0))) return MENU_STAY;
        for (n = table_rows("FahrerDB"), i = 0; i < 7; i++) S(name[i], "Driver %d", i + 2), others[i] = name[i];
        if (n >= 14) { const int from = (int)(SDL_rand_bits() % (unsigned)(n / 7)); for (i = 0; i < 7; i++) table_text("FahrerDB", from + i * (n / 7), "Vorname", name[i], sizeof name[i]); }
        if ((bad = arcade_new(&g_a, me(), others, g_track, g_ntracks, g_car, g_ncars, (unsigned)SDL_rand_bits() | 1))) { fprintf(stderr, "%s\n", bad); return MENU_STAY; }
        memset(&g_pick, 0, sizeof g_pick), pages_clear(), pages_named("nice"), pages_open(&g_arcade), keep_a(), show_film(g_nice2, ARCADE_FILM_START, NULL);
        return MENU_CHANGED;
    }
    if (!by) by = 1;
    if (r == 1) g_a.per = step(g_a.per, by, 3, 24); else if (r == 2) g_a.kind = !g_a.kind; else if (r == 3) g_a.laps = step(g_a.laps, by, 3, 24); else if (r == 4) g_a.strength = step(g_a.strength / 5, by, 4, 20) * 5;
    return MENU_STAY;
}
static const menu_leaf g_plan = {"arcadenew", plan_fill, plan_act};
static void fame_fill(menu_sheet *s, int at)
{
    int i;
    (void)at, S(s->head, "Hall of Fame"), s->wide = 1;
    for (i = 0; i < ARCADE_FAME; i++) { sheet_row *r = row(s, ROW_TEXT, ""); S(r->left, "%d.   %s", i + 1, g_a.fame[i].name), S(r->right, "%d", g_a.fame[i].score); }
}
static const menu_leaf g_fame = {"arcadefame", fame_fill, nothing};
static void atable_rows(menu_sheet *s, const arcade_driver *d)
{
    int p, i;
    for (p = 1; p <= ARCADE_DRIVERS; p++) for (i = 0; i < ARCADE_DRIVERS; i++) if (d[i].standing == p) { sheet_row *r = row(s, ROW_TEXT, ""); S(r->left, "%d.   %s", p, i ? d[i].name : me()), S(r->right, "%d", d[i].points), r->mark = !i; }
}
static void atable_fill(menu_sheet *s, int at) { (void)at, S(s->head, "Standings"), s->wide = 1, atable_rows(s, g_a.driver); }
static const menu_leaf g_atable = {"arcadetable", atable_fill, nothing};
static void anews_fill(menu_sheet *s, int at)
{
    (void)at, S(s->head, "After the race"), row(s, ROW_OK, "On"), row(s, ROW_TEXT, ""), atable_rows(s, g_a.after);
    fact(s, "Score", "%d", g_a.score), fact(s, "Level", "%d of 4", g_a.level + 1), fact(s, "Races", "%d of %d", g_a.next, g_a.nplan);
    S(s->note, "%s", !g_a.on ? "The game is over. The score is in the Hall of Fame if it is among the best ten." : g_a.next && !(g_a.next % SDL_max(g_a.per, 1)) ? "The next level begins, all points start at zero." : "");
}
static int anews_act(int r, int by) { (void)r; if (!by) { pages_back(); if (arcade_lost(&g_a)) show_film(g_nice2, ARCADE_FILM_OVER, NULL); } return MENU_STAY; }
static const menu_leaf g_anews = {"arcadenews", anews_fill, anews_act};

/* ---- the career of N.I.C.E. 1 */
static n1career g_n; static n1book g_book; static n1race g_nrace; static int g_non, g_has1; static n1verdict g_verdict; static struct { int rival, cash, bet, track, night, all, laps; } g_side = {1, 1, 50, 0, 0, 0, 3};
static const char *const g_leagues[3] = {"Impala", "Mustang", "Hellcat"}, *const g_n1kind[4] = {"League", "Duel", "Qualification", "Test drive"};
static n1records g_records; static int g_new_record /* ms, of the race just driven */;   /* lap records: a file of their own, a new career keeps them */
static void keep_records(void) { static char t[16384]; const int n = n1records_save(&g_records, t, sizeof t); if (n) keep("openwr2ce-nice1records.txt", t, n); }
static void keep_n(void) { static char t[16384]; if (g_non) keep("openwr2ce-nice1.txt", t, n1career_save(&g_n, t, sizeof t)); }
static void next_clip1(void)
{
    char p[64]; int taken = 0;
    while (n1career_clip_next(&g_n, p, sizeof p)) { taken = 1; if (show_film(nice1_folder(), p, next_clip1)) break; }
    if (taken) keep_n();
}
static int did1(int ok) { if (ok) keep_n(), next_clip1(); return ok ? MENU_CHANGED : MENU_STAY; }
static const char *n1name(int car) { const int who = g_n.car[car].who; return !car || who < 0 || who >= N1C_PEOPLE ? me() : g_book.name[who]; }
static const char *n1track(int track) { static char t[4][72]; static int at; char s[32]; at = (at + 1) & 3, n1career_scenery(track, s, sizeof s), S(t[at], "%s", level_title(s + 3)); if (!strncmp(t[at], "N.I.C.E. 1: ", 12)) memmove(t[at], t[at] + 12, strlen(t[at] + 12) + 1); return t[at]; }
static int race_n1(void)
{
    const n1race *t = &g_nrace; int i, k;
    g_new_record = 0, memset(&g_race, 0, sizeof g_race), g_race.of = CAMPAIGN_NICE1, S(g_race.scenery, "%s", t->scenery), g_race.track = t->way, g_race.laps = t->laps, g_race.light = t->night ? 4 : 2, g_race.rain = WEATHER_DRY;
    g_race.kind = RACE_LAPS, g_race.cars = SDL_clamp(t->cars, 1, DRIVE_CARS), g_race.breaks = 1, g_race.endless = t->kind == N1C_TEST, g_race.fierce = t->fierce, g_race.once = 1;
    for (i = 0; i < 6; i++) g_race.worn[i] = (int)SDL_clamp(t->car[0].hurt, 0, 99);
    for (i = 0; i < g_race.cars; i++) {
        const n1start *q = &t->car[i]; campaign_car *c = &g_race.car[i]; const float by[5] = {q->power, q->grip, q->brakes, q->stiff, q->body};
        S(c->car, "%s", q->model), S(c->name, "%s", i ? q->name : me()), c->paint = q->paint, c->grid = q->grid, c->strength = 100;          /* the power has their strength in it */
        c->tank = SDL_clamp(q->load[0], 0, 5) * 20, g_race.nitro = SDL_max(g_race.nitro, c->tank);     /* five shots a full tank */
        for (k = 0; k < 5; k++) c->times[k] = (int)SDL_clamp(by[k] * 1000 + .5f, 300, 3000);
        for (k = 0; k < ARMS_ALL; k++) c->load[k] = -1;
        for (k = 0; k < N1C_FITTED; k++) { const int arm = n1career_arm(N1C_NITRO + k); if (arm >= 0 && q->load[k] >= 0) c->load[arm] = q->load[k], g_race.arms = 1; }
    }
    return go();
}
static void n1facts(menu_sheet *s)
{
    const n1driver *d = &g_n.car[0]; int who[N1C_CARS], i, place = 1;
    for (n1career_order(&g_n, who), i = 0; i < N1C_CARS; i++) if (!who[i]) place = i + 1;
    fact(s, "Money", "%s", cash(d->cash)), fact(s, "Points", "%d, %d. place", d->points, place), fact(s, "Damage", "%d %%", d->hurt / 100), fact(s, "Season", "%d, %s", g_n.season, g_leagues[g_n.league]);
}
static void n1stage(menu_sheet *s) { static const char *const model[3] = {"N1Impala", "N1Mustang", "N1Hellcat"}; S(s->car, "%s", model[g_n.league]), s->paint = g_n.paint; }
static int puzzle_there(void);
static const menu_leaf g_n1puzzle, g_n1new, g_n1shop, g_n1mend, g_n1table, g_n1season, g_n1records, g_n1duel, g_n1test, g_n1race, g_n1home;
enum { I_GO, I_SHOP, I_MEND, I_TABLE, I_SEASON, I_RECORDS, I_DUEL, I_TEST, I_NEW, I_CHOICE };
static void n1home_fill(menu_sheet *s, int at)
{
    int can; sheet_row *r;
    (void)at, S(s->head, "N.I.C.E. 1");
    if (!g_has1) { row(s, ROW_TEXT, "Needs an installed N.I.C.E. 1 and 2"); return; }
    if (!g_non) { row(s, ROW_OK, "New career"); return; }
    n1stage(s), n1facts(s);
    if (g_n.state == N1C_OVER) {
        can = n1career_offers(&g_n), S(s->head, "The season is over");
        r = row(s, can & N1C_STAY ? ROW_OK : ROW_TEXT, "Another season here"), r->dim = !(can & N1C_STAY), r = row(s, can & N1C_UP ? ROW_OK : ROW_TEXT, "Move up a league"), r->dim = !(can & N1C_UP), r = row(s, can & N1C_TRY ? ROW_OK : ROW_TEXT, "Drive to qualify"), r->dim = !(can & N1C_TRY), r = row(s, can & N1C_END ? ROW_OK : ROW_TEXT, "End as champion"), r->dim = !(can & N1C_END);
        row(s, ROW_OK, "Standings"), row(s, ROW_OK, "New career"), row(s, ROW_OK, "Lap records");
        if (puzzle_there()) row(s, ROW_OK, "Puzzle");
        S(s->note, "The first three may move up. Places four to six may try a lap against the clock. Every season begins with fresh money and a bare car.");
        return;
    }
    if (g_n.state == N1C_DONE) { S(row(s, ROW_TEXT, "Score of the career")->right, "%d", g_n.score), row(s, ROW_TEXT, ""), row(s, ROW_TEXT, ""), row(s, ROW_TEXT, ""), row(s, ROW_OK, "Standings"), row(s, ROW_OK, "New career"), row(s, ROW_OK, "Lap records"); if (puzzle_there()) row(s, ROW_OK, "Puzzle"); return; }
    S(row(s, ROW_OK, g_n.state == N1C_QUALIFY ? "Qualification" : "Next race")->right, "%s", g_n.state == N1C_QUALIFY ? "" : n1track(g_n.race[SDL_clamp(g_n.at, 0, N1C_RACES - 1)].track));
    row(s, ROW_OK, "Shop"), row(s, ROW_OK, "Repair, reload"), row(s, ROW_OK, "Standings"), row(s, ROW_OK, "Season"), row(s, ROW_OK, "Lap records"), row(s, ROW_OK, "Duel"), s->r[s->n - 1].dim = !g_n.at || g_n.state != N1C_SEASON, row(s, ROW_OK, "Test drive"), row(s, ROW_OK, "New career");
    if (puzzle_there()) row(s, ROW_OK, "Puzzle");
    S(s->note, "Puzzle: %d of %d pieces", g_n.pieces, N1C_PIECES);
}
static int n1home_act(int r, int by)
{
    static const menu_leaf *const to[] = {&g_n1race, &g_n1shop, &g_n1mend, &g_n1table, &g_n1season, &g_n1records, &g_n1duel, &g_n1test, &g_n1new};
    g_sure = -1;
    if (by) return MENU_STAY;
    if (!g_non) return pages_open(&g_n1new), MENU_STAY;
    if (g_n.state == N1C_OVER || g_n.state == N1C_DONE) { static const int what[4] = {N1C_STAY, N1C_UP, N1C_TRY, N1C_END}; if (r == 7) return pages_open(&g_n1puzzle), MENU_STAY; if (r >= 4 && r <= 6) return pages_open(r == 4 ? &g_n1table : r == 5 ? &g_n1new : &g_n1records), MENU_STAY; return r < 4 ? did1(n1career_choose(&g_n, &g_book, what[r])) : MENU_STAY; }
    if (r == I_GO) { if (!n1career_next(&g_n, &g_book, &g_nrace)) return MENU_STAY; keep_n(); }
    if (r == I_DUEL && (!g_n.at || g_n.state != N1C_SEASON)) return MENU_STAY;
    if (r < (int)SDL_arraysize(to)) pages_open(to[r]); else if (r == I_CHOICE) pages_open(&g_n1puzzle);
    return MENU_STAY;
}
static const menu_leaf g_n1home = {"nice1", n1home_fill, n1home_act};
static struct { int league, test; } g_view;
static void clock_(char *to, int size, int ms) { snprintf(to, (size_t)size, "%d:%05.2f", ms / 60000, ms % 60000 / 1000.f); }
static void record_fact(menu_sheet *s, int track, int test)
{
    const n1record *q = n1record_of(&g_book, &g_records, g_n.league, track, test); char time_[16];
    if (q->ms) clock_(time_, sizeof time_, q->ms), fact(s, "Lap record", "%s", time_), fact(s, "by", "%.40s", q->name);
}
static void n1records_fill(menu_sheet *s, int at)
{
    int t;
    (void)at, S(s->head, "Lap records"), s->wide = 1;
    S(row(s, ROW_TURN, "League")->right, "%s", g_leagues[g_view.league]), S(row(s, ROW_TURN, "Driven in")->right, "%s", g_view.test ? "Test drives" : "Races");
    for (t = 0; t < N1C_TRACKS; t++) {                   /* the game's own twelve, and those of the TRACK PACK once somebody has driven one */
        const n1record *q = n1record_of(&g_book, &g_records, g_view.league, t, g_view.test); char time_[16]; sheet_row *r;
        if (t >= N1C_TRACKS / 2 && !q->ms) continue;
        r = row(s, ROW_TEXT, n1track(t));
        if (q->ms) clock_(time_, sizeof time_, q->ms), S(r->right, "%s  %.38s", time_, q->name), r->mark = !strcmp(q->name, me()); else S(r->right, "-");
    }
}
static int n1records_act(int r, int by) { if (r == 0) g_view.league = step(g_view.league, by ? by : 1, 0, N1C_LEAGUES - 1); else if (r == 1) g_view.test = !g_view.test; return r < 2 ? MENU_CHANGED : MENU_STAY; }
static const menu_leaf g_n1records = {"nice1records", n1records_fill, n1records_act};
/* pictures of N.I.C.E. 1 (folder P): faces of the drivers (fictional ones), the tracks, the things in the shop */
static void preview(menu_sheet *s, int track, int night)     /* 640 x 480, of the track instead of its map */
{
    static const char *const place[12] = {"EGYPT", "MAYA", "ARCTIC", "CHICAGO", "CACTUS", "CHINA", "greece", "future", "schott", "swiss", "moskau", "malta"};
    const int t = SDL_clamp(track, 0, N1C_TRACKS - 1), p = t / 12 * 6 + t % 6, num = 1 + t % 12 / 6; sheet_pic *q = picture_on(s, 0, 1, PIC_FIT, 178, 56, 256, 192);
    if (night && p == 3) snprintf(q->file[0], sizeof q->file[0], "P/CHICAG%dN.TGA", num); else snprintf(q->file[0], sizeof q->file[0], p < 6 ? "P/%s%d%s.TGA" : "P/%s%d%s.tga", place[p], num, !night ? "" : p < 6 ? "N" : "n");
    q->instead = 1, q->below = 258;
}
static void faces(menu_sheet *s, int first_row, const int face[N1C_CARS])      /* 0 .. 19 beside eight rows, -1 = the player */
{
    sheet_pic *p = picture_on(s, SHEET_PICS - 1, 1, PIC_COLUMN, 0, 0, 20, 22.4f * SHEET_FILES); int i;
    for (i = 0; i < N1C_CARS && i < SHEET_FILES; i++) if (face[i] >= 0) snprintf(p->file[i], sizeof p->file[i], "P/FACE_%02d.TGA", face[i] + 1);
    p->rows = first_row;
}
static const char *goods_picture(int good)                  /* as the original's advertisements show them; NULL = it has none */
{
    switch (good) {
    case N1C_NITRO: return "P/BLEIFUSS.TGA"; case N1C_OIL: return "P/OEL.TGA"; case N1C_NAILS: return "P/NAGEL.TGA"; case N1C_MINES: return "P/MINE.TGA";
    case N1C_GUN: return "P/GUN.TGA"; case N1C_EMP: return "P/EMP.TGA"; case N1C_ROCKETS: return "P/RAKETE.TGA"; case N1C_BARRIER: return "P/LEITPL.TGA";
    case N1C_SUCTION: return "P/SAUGER.TGA"; case N1C_SLASHER: return "P/RMESSER.TGA"; case N1C_REPAIR: return "P/AID.TGA";
    }
    return NULL;
}
static void n1race_fill(menu_sheet *s, int at)
{
    const n1race *t = &g_nrace; int i, k;
    (void)at, S(s->head, "%s", g_n1kind[t->kind & 3]), S(s->scenery, "%s", t->scenery), s->track = t->way, S(s->ok, "Start"), S(row(s, ROW_OK, "Start")->right, "%s", n1track(t->track)), row(s, ROW_TEXT, "");
    {
        int face[N1C_CARS]; const int first = s->n; for (i = 0; i < N1C_CARS; i++) face[i] = -1;
        for (i = 1; i <= t->cars; i++) for (k = 0; k < t->cars; k++) if (t->car[k].grid == i) { sheet_row *r = row(s, ROW_TEXT, ""); S(r->left, "%d. %s", i, k ? t->car[k].name : me()), r->mark = !k; if (s->n - 1 - first < N1C_CARS) face[s->n - 1 - first] = t->car[k].face; }
        faces(s, first, face), preview(s, t->track, t->night);
    }
    fact(s, "Laps", "%d", t->laps), fact(s, "Light", "%s", t->night ? "Night" : "Day");
    if (t->kind == N1C_LEAGUE) for (k = 0; k < 3; k++) fact(s, k == 0 ? "First" : k == 1 ? "Second" : "Third", "%s", cash(g_book.prize[g_n.league][k]));
    if (t->kind == N1C_DUEL) fact(s, "At stake", t->for_cash ? "%d $" : "%d points", t->bet);
    if (t->limit) fact(s, "Lap to beat", "%d:%05.2f", t->limit / 60000, t->limit % 60000 / 1000.f);
    if (t->kind == N1C_LEAGUE) record_fact(s, t->track, 0);
}
static int n1race_act(int r, int by) { return r || by ? MENU_STAY : race_n1(); }
static const menu_leaf g_n1race = {"nice1race", n1race_fill, n1race_act};
enum { W_GO, W_LEAGUE, W_PAINT, W_PLAN, W_STRENGTH, W_LAPS, W_ARMS, W_FIERCE, W_PACE, W_TRACKS };
static n1career g_wish; static int g_wished, g_own[N1C_RACES] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static void n1new_fill(menu_sheet *s, int at)
{
    static const char *const plan[5] = {"12 races", "First half", "Second half", "Track pack", "Own"}, *const hard[3] = {"Easy", "Middle", "Hard"}, *const arms[4] = {"None", "On the road", "That shoot", "All"}, *const model[3] = {"N1Impala", "N1Mustang", "N1Hellcat"}; int i;
    if (!g_wished) n1career_new(&g_wish), g_wish.arms = 3, g_wished = 1;
    S(s->head, "New career"), S(s->car, "%s", model[g_wish.league]), s->paint = g_wish.paint;
    S(row(s, ROW_OK, "Begin")->right, "%s", g_non ? asks(W_GO, "Ends the one now") : ""), S(row(s, ROW_TURN, "League")->right, "%s", g_leagues[g_wish.league]), S(row(s, ROW_TURN, "Paint")->right, "%d of %d", g_wish.paint + 1, n1career_paints(g_wish.league)), S(row(s, ROW_TURN, "Season")->right, "%s", plan[g_wish.plan]);
    S(row(s, ROW_TURN, "Opponents")->right, "%s", hard[g_wish.strength]), S(row(s, ROW_TURN, "Laps")->right, "%d", g_wish.laps), S(row(s, ROW_TURN, "Weapons")->right, "%s", arms[g_wish.arms & 3]), S(row(s, ROW_TURN, "Their damage")->right, "%s", g_wish.fierce ? "2.5 times" : "Normal"), S(row(s, ROW_TURN, "Time to qualify")->right, g_wish.pace == 100 ? "Normal" : "%d %%", g_wish.pace);
    if (g_wish.plan == N1C_OWN) for (i = 0; i < N1C_RACES; i++) { char t[24]; S(t, "Race %d", i + 1), S(row(s, ROW_TURN, t)->right, "%s", g_own[i] >= 0 ? n1track(g_own[i]) : "-"); }
    else S(s->note, "%s", at == W_LEAGUE ? "The original begins with the Impala league." : "Three leagues, one car for each. Points and money for every race, equipment and weapons in the shop, duels between the races.");
}
static int n1new_act(int r, int by)
{
    n1career *w = &g_wish;
    if (r == W_GO) {
        static n1career c; int i;
        if (by || (g_non && !sure(W_GO))) return MENU_STAY;
        n1career_new(&c), c.league = w->league, c.plan = w->plan, c.strength = w->strength, c.laps = w->laps, c.arms = w->arms, c.fierce = w->fierce, c.paint = w->paint, c.pace = w->pace;
        if (w->plan == N1C_OWN) for (i = 0; i < N1C_RACES; i++) if (g_own[i] >= 0) n1career_add(&c, g_own[i], N1C_BY_LOT);
        if (!n1career_begin(&c, (int)(SDL_rand_bits() & 0x3fffffff) + 1)) return MENU_STAY;
        g_n = c, g_non = 1, pages_clear(), pages_named("nice"), pages_open(&g_n1home);
        return did1(1);
    }
    if (!by) by = 1;
    if (r == W_LEAGUE) w->league = step(w->league, by, 0, 2), w->paint = SDL_min(w->paint, n1career_paints(w->league) - 1); else if (r == W_PAINT) w->paint = step(w->paint, by, 0, n1career_paints(w->league) - 1); else if (r == W_PLAN) w->plan = step(w->plan, by, 0, N1C_PLANS - 1);
    else if (r == W_STRENGTH) w->strength = step(w->strength, by, 0, 2); else if (r == W_LAPS) w->laps = step(w->laps, by, 3, 20); else if (r == W_ARMS) w->arms = step(w->arms, by, 0, 3); else if (r == W_FIERCE) w->fierce = !w->fierce; else if (r == W_PACE) w->pace = step(w->pace / 5, by, 18, 30) * 5;
    else if (r >= W_TRACKS && r < W_TRACKS + N1C_RACES) g_own[r - W_TRACKS] = step(g_own[r - W_TRACKS], by, -1, N1C_TRACKS - 1);
    return MENU_STAY;
}
static const menu_leaf g_n1new = {"nice1new", n1new_fill, n1new_act};
static int g_shelf[N1C_GOODS], g_nshelf;
static void n1shop_fill(menu_sheet *s, int at)
{
    int i; const n1driver *d = &g_n.car[0];
    S(s->head, "Shop"), n1stage(s), n1facts(s);
    for (g_nshelf = i = 0; i < N1C_REPAIR + 1; i++) if (n1career_sold(&g_n, i)) {
        const int p = n1career_price(&g_n, &g_book, i); sheet_row *r = row(s, ROW_TURN, n1career_good(i));
        if (i < N1C_PARTS) S(r->left, "%s, level %d", n1career_good(i), d->part[i]); else if (i >= N1C_NITRO && d->load[i - N1C_NITRO] >= 0) S(r->left, "%s, %d", n1career_good(i), d->load[i - N1C_NITRO]), r->mark = 1;
        S(r->right, "%s", p ? cash(p) : "Has it"), r->dim = !p || p > d->cash, g_shelf[g_nshelf++] = i;
    }
    if (at < g_nshelf && goods_picture(g_shelf[at])) { sheet_pic *p = picture_on(s, 0, 1, PIC_FIT, 212, 50, 184, 144); S(p->file[0], "%s", goods_picture(g_shelf[at])), p->instead = 1; }
    if (at < g_nshelf) { const int w = n1career_worth(&g_n, &g_book, g_shelf[at]); if (w) fact(s, "Sells for", "%s", cash(w)); }
    S(s->note, "%s", g_sure >= 0 ? "Left once more sells it." : "Enter buys, Left sells what is there.");
}
static int n1shop_act(int r, int by)
{
    if (r >= g_nshelf) return MENU_STAY;
    if (by < 0) return n1career_worth(&g_n, &g_book, g_shelf[r]) && sure(r) ? did1(n1career_sell(&g_n, &g_book, g_shelf[r])) : MENU_STAY;
    g_sure = -1;
    return did1(!by && n1career_buy(&g_n, &g_book, g_shelf[r]));
}
static const menu_leaf g_n1shop = {"nice1shop", n1shop_fill, n1shop_act};
static void n1mend_fill(menu_sheet *s, int at)
{
    int i; const n1driver *d = &g_n.car[0]; const int hurt = (d->hurt + 99) / 100;
    (void)at, S(s->head, "Repair, reload"), n1stage(s), n1facts(s), g_nshelf = 0;
    S(row(s, ROW_OK, "Everything")->right, "%s", cash(n1career_overhaul_cost(&g_n, &g_book))), S(row(s, ROW_OK, "Repair it all")->right, "%s", cash(n1career_mend_cost(&g_n, &g_book, hurt))), S(row(s, ROW_OK, "Repair 10 %")->right, "%s", cash(n1career_mend_cost(&g_n, &g_book, SDL_min(hurt, 10)))), S(row(s, ROW_OK, "Reload all")->right, "%s", cash(n1career_load_cost(&g_n, &g_book)));
    for (i = N1C_NITRO; i < N1C_GOODS; i++) if (d->load[i - N1C_NITRO] >= 0 && g_book.good[i].clip) { const int room = n1career_room(&g_n, &g_book, i); sheet_row *r = row(s, ROW_OK, ""); S(r->left, "%s, %d", n1career_good(i), d->load[i - N1C_NITRO]), S(r->right, "%s", room ? cash(g_book.good[i].round) : "Full"), r->dim = !room, g_shelf[g_nshelf++] = i; }
}
static int n1mend_act(int r, int by)
{
    const int hurt = (g_n.car[0].hurt + 99) / 100;
    if (by) return MENU_STAY;
    return did1(r == 0 ? n1career_overhaul(&g_n, &g_book) : r == 1 ? n1career_mend(&g_n, &g_book, hurt) : r == 2 ? n1career_mend(&g_n, &g_book, SDL_min(hurt, 10)) : r == 3 ? n1career_load_all(&g_n, &g_book) : r - 4 < g_nshelf ? n1career_load(&g_n, &g_book, g_shelf[r - 4]) : 0);
}
static const menu_leaf g_n1mend = {"nice1repair", n1mend_fill, n1mend_act};
static const char *const g_puzzle_of[3] = {"I", "M", "H"};
static int puzzle_there(void) { char f[32]; S(f, "P/%s_PTEILE.TGA", g_puzzle_of[SDL_clamp(g_n.league, 0, 2)]); return art_there(1, "P/P_RUECKS.TGA") && art_there(1, f); }
static void puzzle_fill(menu_sheet *s, int at)
{
    sheet_pic *p = picture_on(s, 0, 1, PIC_PUZZLE, 176, 52, 260, 296);
    (void)at, S(s->head, "Puzzle"), row(s, ROW_OK, "Back");
    S(p->file[0], "P/P_RUECKS.TGA"), S(p->file[1], "P/%s_PTEILE.TGA", g_puzzle_of[SDL_clamp(g_n.league, 0, 2)]), p->n = g_n.pieces, p->seed = (unsigned)g_n.seed, p->instead = 1, p->below = 352;
    S(s->note, "%d of %d pieces", g_n.pieces, N1C_PIECES);
}
static int puzzle_act(int r, int by) { (void)r; if (!by) pages_back(); return MENU_STAY; }
static const menu_leaf g_n1puzzle = {"nice1puzzle", puzzle_fill, puzzle_act};
static void n1table_rows(menu_sheet *s)
{
    int who[N1C_CARS], face[N1C_CARS], i; const int first = s->n; n1career_order(&g_n, who);
    for (i = 0; i < N1C_CARS; i++) face[i] = who[i] && g_n.car[who[i]].who >= 0 ? g_n.car[who[i]].who / 2 : -1;
    faces(s, first, face);
    for (i = 0; i < N1C_CARS; i++) { sheet_row *r = row(s, ROW_TEXT, ""); S(r->left, "%d.   %s", i + 1, n1name(who[i])), S(r->right, "%d", g_n.car[who[i]].points), r->mark = !who[i]; }
}
static void n1table_fill(menu_sheet *s, int at) { (void)at, S(s->head, "%s", g_leagues[g_n.league]), s->wide = 1, n1table_rows(s), row(s, ROW_TEXT, ""), S(row(s, ROW_TEXT, "Duels won, titles")->right, "%d,  %d", g_n.duels, g_n.titles), S(row(s, ROW_TEXT, "Worth of the career")->right, "%d", n1career_score(&g_n, &g_book)); }
static const menu_leaf g_n1table = {"nice1table", n1table_fill, nothing};
static void n1season_fill(menu_sheet *s, int at)
{
    int i; (void)at, S(s->head, "Season"), s->wide = 1;
    for (i = 0; i < g_n.n && i < N1C_RACES; i++) { const n1event *e = &g_n.race[i]; sheet_row *r = row(s, ROW_TEXT, ""); S(r->left, "%d.   %s", i + 1, n1track(e->track)), r->mark = i == g_n.at; if (e->place) S(r->right, "%d. place, %d points, %s", e->place, e->points, cash(e->cash)); else S(r->right, "%s", i == g_n.at ? "Next" : ""); }
}
static const menu_leaf g_n1season = {"nice1season", n1season_fill, nothing};
static void n1duel_fill(menu_sheet *s, int at)
{
    const n1driver *d = &g_n.car[g_side.rival]; const int yes = n1career_dares(&g_n, g_side.rival, g_side.bet, g_side.cash);
    (void)at, S(s->head, "Duel"), n1stage(s), n1facts(s), s->paint = d->paint;
    S(row(s, ROW_OK, "Challenge")->right, "%s", yes ? "Accepts" : "Refuses"), s->r[0].dim = !yes, S(row(s, ROW_TURN, "Rival")->right, "%s", n1name(g_side.rival)), S(row(s, ROW_TURN, "For")->right, "%s", g_side.cash ? "Money" : "Points"), S(row(s, ROW_TURN, "Bet")->right, "%s%s", g_side.cash ? cash(g_side.bet) : "", g_side.cash ? "" : "points"), S(row(s, ROW_TURN, "Laps")->right, "%d", g_side.laps);
    if (!g_side.cash) S(s->r[3].right, "%d", g_side.bet);
    if (d->who >= 0) { sheet_pic *p = picture_on(s, 0, 1, PIC_FIT, 232, 48, 138, 144); snprintf(p->file[0], sizeof p->file[0], "P/FACE_%02d.TGA", d->who / 2 + 1), p->instead = 1; }
    fact(s, "Rival's money", "%s", cash(d->cash)), fact(s, "Points", "%d", d->points);
}
static int n1duel_act(int r, int by)
{
    const int one = g_side.cash ? 50 : 1;
    if (r == 0) { if (by || !n1career_duel(&g_n, &g_book, g_side.rival, g_side.bet, g_side.cash, g_side.laps, &g_nrace)) return MENU_STAY; return pages_open(&g_n1race), MENU_STAY; }
    if (!by) by = 1;
    if (r == 1) g_side.rival = step(g_side.rival, by, 1, N1C_CARS - 1); else if (r == 2) g_side.cash = !g_side.cash, g_side.bet = g_side.cash ? 50 : 1; else if (r == 3) g_side.bet = SDL_max(one, SDL_min(g_side.bet + by * one, SDL_max(one, (g_side.cash ? g_n.car[0].cash : g_n.car[0].points) / one * one))); else if (r == 4) g_side.laps = step(g_side.laps, by, 3, 20);
    return MENU_STAY;
}
static const menu_leaf g_n1duel = {"nice1duel", n1duel_fill, n1duel_act};
static void n1test_fill(menu_sheet *s, int at)
{
    (void)at, S(s->head, "Test drive"), n1career_scenery(g_side.track, s->scenery, sizeof s->scenery), s->track = 1, n1facts(s), record_fact(s, g_side.track, 1), preview(s, g_side.track, g_side.night), S(row(s, ROW_OK, "Drive")->right, "%s", cash(g_side.all ? 10 : 5)), S(row(s, ROW_TURN, "Track")->right, "%s", n1track(g_side.track)), S(row(s, ROW_TURN, "Light")->right, "%s", g_side.night ? "Night" : "Day"), S(row(s, ROW_TURN, "Weapons")->right, "%s", g_side.all ? "All to try" : "Own");
}
static int n1test_act(int r, int by)
{
    if (r == 0) { if (by || !n1career_test(&g_n, &g_book, g_side.track, g_side.night, g_side.all, &g_nrace)) return MENU_STAY; keep_n(); return race_n1(); }
    if (r == 1) g_side.track = step(g_side.track, by ? by : 1, 0, N1C_TRACKS - 1); else if (r == 2) g_side.night = !g_side.night; else g_side.all = !g_side.all;
    return MENU_STAY;
}
static const menu_leaf g_n1test = {"nice1test", n1test_fill, n1test_act};
static void n1news_fill(menu_sheet *s, int at)
{
    const n1verdict *v = &g_verdict; const int k = g_nrace.kind;
    (void)at, S(s->head, "After the race"), row(s, ROW_OK, "On"), row(s, ROW_TEXT, ""), n1table_rows(s);
    if (v->place) fact(s, "Place", "%d", v->place);
    if (k == N1C_LEAGUE && v->place) { fact(s, "Points", "%d", v->points), fact(s, "Prize money", "%s", cash(v->prize)), fact(s, "Start money", "%s", cash(v->fee)); if (v->fast) fact(s, "Fastest lap", "extra"); if (v->pieces) fact(s, "Puzzle pieces", "%d", v->pieces); if (v->puzzle) fact(s, "Puzzle complete", "%s", cash(v->puzzle)); }
    if (k == N1C_DUEL) fact(s, v->won ? "Won" : "Lost", g_nrace.for_cash ? "%d $" : "%d points", v->bet);
    if (k == N1C_LIMIT) fact(s, "Qualification", "%s", v->won ? "Passed" : "Not passed");
    if (g_new_record) { char time_[16]; clock_(time_, sizeof time_, g_new_record), fact(s, "Lap record", "%s", time_); }
    if (v->over) fact(s, "The season", "%d. place, %s", v->season_place, cash(v->season_prize));
    fact(s, "Money", "%s", cash(g_n.car[0].cash)), fact(s, "Damage", "%d %%", g_n.car[0].hurt / 100);
    if (v->lost) S(s->note, "%s", v->lost > 1 ? "A wreck: the equipment is lost, and the parts are a level down." : "So badly damaged that the equipment is lost.");
}
/* the program starts anew after a race: what is to be told goes with it */
static void told_n1(int write)
{
    int v[2 + sizeof g_verdict / sizeof(int)], i; const int n = (int)SDL_arraysize(v); char t[400], *b, *p, *e;
    if (write) {
        int k = snprintf(t, sizeof t, "openwr2ce n1news 1");
        for (v[0] = g_nrace.kind, v[1] = g_nrace.for_cash, memcpy(v + 2, &g_verdict, sizeof g_verdict), i = 0; i < n; i++) k += snprintf(t + k, sizeof t - k, " %d", v[i]);
        keep("openwr2ce-nice1news.txt", t, k); return;
    }
    if ((b = kept("openwr2ce-nice1news.txt")) && !strncmp(b, "openwr2ce n1news 1", 18)) {
        for (p = b + 18, i = 0; i < n; i++, p = e) { v[i] = (int)SDL_clamp(strtol(p, &e, 10), -100000000L, 100000000L); if (e == p) break; }
        if (i == n) g_nrace.kind = v[0] & 3, g_nrace.for_cash = v[1] != 0, memcpy(&g_verdict, v + 2, sizeof g_verdict);
    }
    SDL_free(b);
}
float campaign_record(void)
{
    const n1record *r;
    if (g_race.of != CAMPAIGN_NICE1 || (g_nrace.kind != N1C_LEAGUE && g_nrace.kind != N1C_TEST)) return 0;      /* duels and the qualification set none */
    r = n1record_of(&g_book, &g_records, g_n.league, g_nrace.track, g_nrace.kind == N1C_TEST);
    return r->ms ? r->ms / 1000.f : 1e6f;
}
void campaign_lap(float seconds)
{
    if (campaign_record() > 0 && n1record_beat(&g_book, &g_records, g_n.league, g_nrace.track, g_nrace.kind == N1C_TEST, seconds, me()))
        g_new_record = (int)(seconds * 1000 + .5f), keep_records();
}
float campaign_limit(void) { return g_nrace.kind == N1C_LIMIT ? g_nrace.limit / 1000.f : 0; }
static int n1news_act(int r, int by) { (void)r; if (!by) pages_back(), next_clip1(); return MENU_STAY; }
static const menu_leaf g_n1news = {"nice1news", n1news_fill, n1news_act};
static void done_n1(const campaign_race *r, const campaign_drive *d)
{
    n1drive q = {{{0}}}; int i, k;
    for (i = 0; i < r->cars; i++) {
        q.car[i].place = d->place[i], q.car[i].out = d->of[i].out == 1, q.car[i].lap = d->of[i].best, q.car[i].hurt = d->of[i].hurt;
        for (k = 0; k < N1C_FITTED; k++) { const int arm = n1career_arm(N1C_NITRO + k), had = g_nrace.car[i].load[k]; q.car[i].load[k] = had < 0 ? -1 : arm >= 0 ? SDL_clamp(d->of[i].shots[arm], 0, had) : k ? had : SDL_min(had, (int)ceilf(d->of[i].tank * 5 - .05f)); }
    }
    q.left = d->out == 2, n1career_settle(&g_n, &g_book, &g_nrace, &q, &g_verdict), keep_n(), told_n1(1);
}
static void open_n1(void)
{
    const char *f = nice1_folder(); uint8_t *a, *t; int n = 0, m = 0; char path[600], *b;
    n1book_new(&g_book), g_has1 = f && f[0] && nice1_cars() > 0;
    if (!g_has1) return;
    snprintf(path, sizeof path, "%s/niceaio.exe", f); if (!(a = wr2_load_file(path, &n))) snprintf(path, sizeof path, "%s/nice1.exe", f), a = wr2_load_file(path, &n);
    snprintf(path, sizeof path, "%s/nr2.txt", f), t = wr2_load_file(path, &m);
    if (a) n1book_read(&g_book, a, (size_t)n, t, (size_t)m);
    free(a), free(t);
    if ((b = kept("openwr2ce-nice1.txt")) && !(g_non = n1career_load_file(&g_n, b))) damaged("openwr2ce-nice1.txt");
    SDL_free(b), told_n1(0);
    if ((b = kept("openwr2ce-nice1records.txt")) && !n1records_load(&g_records, b)) damaged("openwr2ce-nice1records.txt");
    SDL_free(b);
}

/* ---- all of them */
static void nice_fill(menu_sheet *s, int at)
{
    (void)at, S(s->head, "N.I.C.E."), S(row(s, ROW_OK, "N.I.C.E. 2 career")->right, "%s", g_c.on ? cash(g_c.money) : g_can ? "New" : "Not installed"), S(row(s, ROW_OK, "N.I.C.E. 2 arcade game")->right, "%s", !g_ncars ? "Not installed" : g_a.on ? "Runs" : "New");
    S(row(s, ROW_OK, "N.I.C.E. 1 career")->right, "%s", !g_has1 ? "Not installed" : g_non ? g_leagues[g_n.league] : "New");
    S(row(s, ROW_TURN, "Films in the career")->right, "%s", g_want.clips ? "On" : "Off");
    S(row(s, ROW_OK, "Folder of N.I.C.E. 2")->right, "%s", nice2_is_game(g_nice2) ? "Found" : "Choose ..."), S(row(s, ROW_OK, "Folder of N.I.C.E. 1")->right, "%s", nice1_is_game(nice1_folder()) ? "Found" : "Choose ...");
    if (at == 4 || at == 5) S(s->note, "Games from Steam and GOG are found by themselves. For another one, or another version, choose its folder here. Everything of it appears in the menus then.");
    else S(s->note, "The careers of the older games, with their cars and tracks, prices and rules, driven here.");
}
static int nice_act(int r, int by)
{
    static int greeted;                                  /* once for each start of the program */
    if (r == 3) { g_want.clips = !g_want.clips, wants(1); return MENU_STAY; }
    if (by) return MENU_STAY;
    if (r == 4 || r == 5 || (r < 2 && !nice2_is_game(g_nice2)) || (r == 2 && !nice1_is_game(nice1_folder()))) return r == 4 || r < 2 ? MENU_NICE2 : MENU_NICE1;
    g_sure = -1, pages_open(r == 0 ? &g_home : r == 1 ? &g_arcade : &g_n1home);
    if (r == 0 && g_can && g_want.clips && !greeted) greeted = 1, n2career_greet(&g_c, (unsigned)SDL_rand_bits()), next_clip();
    return MENU_STAY;
}
static const menu_leaf g_nice = {"nice", nice_fill, nice_act};

void campaign_open(const char *nice2, const char *(*beside)(const char *name), int keep_)
{
    static const menu_leaf *const all[] = {&g_nice, &g_home, &g_event, &g_new, &g_cars, &g_car_, &g_dealer, &g_deal, &g_used, &g_arms, &g_sponsors, &g_table, &g_profile, &g_season, &g_books, &g_more, &g_newsleaf, &g_arcade, &g_plan, &g_fame, &g_atable, &g_anews, &g_n1home, &g_n1race, &g_n1new, &g_n1shop, &g_n1mend, &g_n1table, &g_n1season, &g_n1records, &g_n1duel, &g_n1test, &g_n1news, &g_n1puzzle};
    const char *level[64], *car[ARCADE_CARS]; char *b; int i;
    snprintf(g_nice2, sizeof g_nice2, "%s", nice2), g_beside = beside, g_keep = keep_, wants(0), arcade_init(&g_a), open_n1(), art_folders(g_nice2, nice1_folder());
    for (i = 0; i < (int)SDL_arraysize(all); i++) pages_add(all[i]);
    if (!nice2[0]) return;
    g_nall = n2track_list(nice2, g_track, (int)SDL_arraysize(g_track)), g_ncars = arcade_read_cars(nice2, g_car, ARCADE_CARS);
    for (g_ntracks = i = 0; i < g_nall; i++) if (SDL_strcasecmp(g_track[i].level, "Austria4") && SDL_strncasecmp(g_track[i].level, "N1", 2)) {      /* the career and the arcade game drive on the tracks they always did */
        const n2track_entry t = g_track[i]; int k; for (k = i; k > g_ntracks; k--) g_track[k] = g_track[k - 1];
        g_track[g_ntracks++] = t;
    }
    for (i = 0; i < g_ntracks; i++) level[i] = g_track[i].level;
    for (i = 0; i < g_ncars; i++) car[i] = g_car[i].code;
    if ((g_can = tables_load(nice2) && n2career_world(level, g_ntracks, car, g_ncars))) {
        if ((b = kept("openwr2ce-nice2.txt")) && !n2career_load(&g_c, b)) damaged("openwr2ce-nice2.txt");
        SDL_free(b), g_c.adapt = g_want.adapt, g_c.paid_repair = g_want.paid;
    }
    if ((b = kept("openwr2ce-arcade.txt")) && !arcade_load(&g_a, b)) damaged("openwr2ce-arcade.txt");
    SDL_free(b);
}
const campaign_race *campaign_now(void) { return g_race.of ? &g_race : NULL; }
static int g_settled;                                    /* the race has counted; else one comes back to where it is still ahead */
void campaign_done(const campaign_race *r, const campaign_drive *d)
{
    int i;
    if (r->endless) return;
    g_settled = 1;
    if (r->of == CAMPAIGN_NICE1) { done_n1(r, d); return; }
    if (r->of == CAMPAIGN_NICE2) {
        n2career_result q = {{0}}; static const int to[6] = {0, 1, 2, 3, 4, 8};
        for (i = 0; i < N2C_DRIVERS; i++) q.place[i] = i < r->cars ? d->place[i] : i + 1;
        q.lap_points = d->lap_points, q.laps = d->laps, q.out = d->out, q.km = (int)(d->km + .5f), q.won = d->won, memcpy(q.wear, g_task.wear, sizeof q.wear);
        for (i = 0; i < 6; i++) q.wear[to[i]] = d->worn[i];
        for (q.wear[7] = d->worn[3], i = 0; i < N2C_ITEMS; i++) q.ammo[i] = d->shots[i];
        if (n2career_done(&g_c, &g_task, &q)) keep_c(); else fprintf(stderr, "the career did not take the race\n");
    } else if (r->of == CAMPAIGN_ARCADE) {
        arcade_result q = {g_start.race}; arcade_news n;
        for (i = 0; i < ARCADE_DRIVERS; i++) q.place[i] = d->place[i];
        q.given_up = d->out == 2;
        if (arcade_done(&g_a, &q, &n)) keep_a(); else fprintf(stderr, "the arcade game did not take the race\n");
    }
}
int campaign_show(const char *name)
{
    static const char *const below[][2] = {{"nice2", "nice2"}, {"arcade", "arcade"}, {"nice1", "nice1"}}; int i;
    if (strncmp(name, "nice", 4) && strncmp(name, "arcade", 6)) return 0;
    pages_clear(), pages_named("nice");
    for (i = 0; i < 3; i++) if (!strncmp(name, below[i][0], strlen(below[i][0])) && strcmp(name, below[i][1])) pages_named(below[i][1]);
    return !strcmp(name, "nice") || pages_named(name);
}
const char *campaign_page(int of) { return g_race.endless || !g_settled ? of == CAMPAIGN_NICE1 ? "nice1" : of == CAMPAIGN_ARCADE ? "arcade" : "nice2" : of == CAMPAIGN_NICE2 ? "nice2news" : of == CAMPAIGN_ARCADE ? "arcadenews" : "nice1news"; }
static int in(int32_t x, int32_t a, int32_t b) { return x >= a && x <= b; }
static int plain(const char *s, int size) { return memchr(s, 0, (size_t)size) && !strpbrk(s, "/\\:"); }
int campaign_fits(const campaign_race *r)
{
    int i, k, ok = in(r->of, 1, CAMPAIGNS - 1) && plain(r->scenery, sizeof r->scenery) && !strchr(r->scenery, '.') && in(r->track, 1, 32) && in(r->light, 1, 4) && in(r->rain, 0, WEATHER_RAINS - 1) && in(r->laps, 0, 99) && in(r->kind, 0, RACE_KINDS - 1) && in(r->cars, 1, DRIVE_CARS) && in(r->nitro, 0, 100) && in(r->breaks, 0, 1) && in(r->arms, 0, 1) && in(r->endless, 0, 1) && in(r->fierce, 0, 1) && in(r->once, 0, 1);
    for (i = 0; i < 6; i++) ok = ok && in(r->worn[i], 0, 100);
    for (i = 0; i < DRIVE_CARS; i++) {
        const campaign_car *c = &r->car[i];
        ok = ok && plain(c->car, sizeof c->car) && !strchr(c->car, '.') && memchr(c->name, 0, sizeof c->name) && in(c->paint, 0, 99) && in(c->grid, 0, DRIVE_CARS) && in(c->strength, 0, 200) && in(c->tank, 0, 100);
        for (k = 0; k < 5; k++) ok = ok && in(c->part[k], 0, 5) && (!c->times[k] || in(c->times[k], 300, 3000));
        for (k = 0; k < ARMS_ALL; k++) ok = ok && in(c->load[k], -2, 9999);
    }
    return ok;
}
