/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see media.h. The pictures of a film go to the card through draw_menu_film, its sound is asked for by the mixer (sound.c). */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "draw.h"
#include "films.h"
#include "media.h"
#include "menu.h"
#include "music.h"
#include "sound.h"
#include "tables.h"
#include "video.h"
#include "wr2rest.h"

static char g_game[300], g_nice2[300], g_nice1[300];
#define S(to, ...) pages_say(to, sizeof to, __VA_ARGS__)
static sheet_row *row(menu_sheet *s, int can, const char *left)
{
    static sheet_row none; sheet_row *r = s->n < SHEET_ROWS ? &s->r[s->n++] : &none;
    memset(r, 0, sizeof *r), r->can = can, S(r->left, "%s", left);
    return r;
}

/* ---- one film. The lock is for its sound alone: the pictures have a reader of their own (video.h) */
static video *g_v; static SDL_Mutex *g_lock; static int g_heard, g_still, g_picture, g_over; static double g_at; static Uint64 g_last; static void (*g_after)(void);
static const unsigned char *turned(const unsigned char *p, int n)        /* the reader gives red first, the card takes blue first */
{
    static Uint32 *to; static int room; const Uint32 *from = (const Uint32 *)p; int i;
    if (n > room) { SDL_free(to), to = SDL_malloc((size_t)n * 4), room = to ? n : 0; if (!to) return NULL; }
    for (i = 0; i < n; i++) to[i] = (from[i] & 0xff00ff00u) | (from[i] >> 16 & 255) | (from[i] & 255) << 16;
    return (const unsigned char *)to;
}
static void film_fill(menu_sheet *s, int at)
{
    int w = 0, h = 0, fresh = 0; const unsigned char *p; const Uint64 now = SDL_GetTicksNS();
    (void)at;
    if (!g_v) return;
    if (!g_still) g_at += SDL_min((now - g_last) / 1e9, .25);          /* the first picture of a long film takes a moment */
    g_last = now, video_size(g_v, &w, &h), p = video_at(g_v, g_at, &fresh);
    if (p && (fresh || !g_picture)) p = turned(p, w * h);
    if (p && (fresh || !g_picture)) { const int k = draw_menu_film(0, p, w, h); if (k) g_picture = k; }
    g_over = !g_still && video_ended(g_v), s->film = g_picture ? g_picture : -1, s->shape = h > 0 ? (float)w / h : 4 / 3.f, s->over = g_over;
    if (g_still) S(s->note, "%d:%02d / %d:%02d   Space goes on   Left, Right 10 s   Esc ends", (int)g_at / 60, (int)g_at % 60, (int)video_length(g_v) / 60, (int)video_length(g_v) % 60);
}
static void film_close(void)
{
    video *v = g_v;
    if (g_lock) SDL_LockMutex(g_lock);
    g_v = NULL, g_heard = 0;
    if (g_lock) SDL_UnlockMutex(g_lock);
    video_close(v), draw_menu_film(0, NULL, 0, 0), g_picture = 0, music_duck(1);
}
static int film_act(int r, int by)
{
    (void)r;
    if (by && g_v) { g_at = SDL_clamp(g_at + 10 * by, 0, SDL_max(video_length(g_v) - 1, 0)), video_sound_seek(g_v, g_at), g_last = SDL_GetTicksNS(); return MENU_STAY; }
    { void (*after)(void) = g_after; pages_back(); if (after) after(); }
    return MENU_STAY;
}
static int film_key(int key) { if (key != ' ') return 0; g_still = !g_still, g_heard = !g_still && g_v && video_has_sound(g_v), g_last = SDL_GetTicksNS(); return 1; }
static const menu_leaf g_film = {"film", film_fill, film_act, film_close, film_key};
static void heard(float *stereo, int frames)
{
    static float b[2 * 4096]; int n, i; const float loud = menu_now() ? menu_now()->sound / 100.f : 0;
    if (!g_lock) return;
    SDL_LockMutex(g_lock);
    if (g_v && g_heard) while (frames > 0 && (n = video_sound(g_v, b, SDL_min(frames, 4096))) > 0) for (frames -= n, i = 0; i < 2 * n; i++) *stereo++ += b[i] * loud;
    SDL_UnlockMutex(g_lock);
}

int media_play(const char *path, void (*after)(void))
{
    char why[300]; video *v;
    if (pages_top() == &g_film) return 0;
    if (!(v = video_open(path, why, sizeof why))) { fprintf(stderr, "%s\n", why); return 0; }
    if (!pages_open(&g_film)) { video_close(v); return 0; }
    if (!g_lock) g_lock = SDL_CreateMutex();
    SDL_LockMutex(g_lock), g_at = 0, g_still = g_picture = g_over = 0, g_after = after, g_last = SDL_GetTicksNS(), g_v = v, g_heard = video_has_sound(v), SDL_UnlockMutex(g_lock), sound_beside(heard), music_duck(0);
    return 1;
}
/* ---- the films there are */
static films g_l; static int g_looked, g_group;
static void said(film *f, void *arg)                     /* what is said in it is its best title */
{
    char id[16], t[220]; int i;
    (void)arg;
    if (!f->said) return;
    snprintf(id, sizeof id, "%d", f->said), table_text("GERMAN", table_find("GERMAN", "Index", id), "AusgabeText", t, sizeof t);
    for (i = 0; t[i]; i++) if (t[i] == '|' || t[i] == '\n' || t[i] == '\r') t[i] = ' ';
    if (t[0]) snprintf(f->text, sizeof f->text, "%s", t);
}
static void look(void)
{
    if (g_looked) return;
    g_looked = 1, g_l = films_find(g_game, g_nice2, g_nice1);
    if (g_nice2[0] && tables_load(g_nice2)) films_name(&g_l, said, NULL);
}
static int count(int group) { int i, n = 0; for (i = 0; i < g_l.n; i++) n += g_l.f[i].group == group; return n; }
static film *nth(int group, int k) { int i; for (i = 0; i < g_l.n; i++) if (g_l.f[i].group == group && !k--) return &g_l.f[i]; return NULL; }
static void group_fill(menu_sheet *s, int at)
{
    int k; film *f; S(s->head, "%s", films_group_name(g_group)), S(s->ok, "Play");
    for (k = 0; (f = nth(g_group, k)) && s->n < SHEET_ROWS; k++) row(s, ROW_OK, f->title);
    if ((f = nth(g_group, at))) S(s->note, "%s", f->text[0] ? f->text : f->name);
}
static int group_act(int r, int by) { film *f = nth(g_group, r); if (!by && f) media_play(f->path, NULL); return MENU_STAY; }
static const menu_leaf g_group_ = {"filmgroup", group_fill, group_act};
static int g_groups[FILM_GROUPS], g_ngroups;
static void films_fill(menu_sheet *s, int at)
{
    int g;
    (void)at, look(), S(s->head, "Films");
    for (g_ngroups = g = 0; g < FILM_GROUPS; g++) if (count(g)) S(row(s, ROW_OK, films_group_name(g))->right, "%d", count(g)), g_groups[g_ngroups++] = g;
    if (!g_ngroups) row(s, ROW_TEXT, "None found");
    S(s->note, "The films of the installed games. While one runs: Space stops it, Left and Right jump 10 seconds, Esc ends it.");
}
static int films_act(int r, int by) { if (!by && r < g_ngroups) g_group = g_groups[r], pages_open(&g_group_); return MENU_STAY; }
static const menu_leaf g_films = {"films", films_fill, films_act};

/* ---- the music */
enum { U_NOW, U_NEXT, U_BEFORE, U_LOUD, U_PIECES };
static int g_quiet;
static const char *source(int from) { return from == MUSIC_WR2 ? "World Racing 2" : from == MUSIC_NICE2 ? "N.I.C.E. 2" : from == MUSIC_NICE1 ? "N.I.C.E. 1" : "Your own"; }
static void music_fill(menu_sheet *s, int at)
{
    int i; const int now = music_now(), n = music_count(); float t = 0, l = 0;
    S(s->head, "Music");
    if (!n) { row(s, ROW_TEXT, "None found"); return; }
    music_time(&t, &l), S(row(s, ROW_OK, g_quiet ? "Go on" : "Stop")->right, "%s", now >= 0 ? music_title(now) : "-"), row(s, ROW_OK, "Next"), row(s, ROW_OK, "The one before"), S(row(s, ROW_TURN, "Volume")->right, "%d %%", menu_now()->music);
    for (i = 0; i < n && s->n < SHEET_ROWS; i++) { sheet_row *r = row(s, ROW_TURN, music_title(i)); S(r->right, "%s", i == now ? "Plays" : music_allowed(i) ? source(music_from(i)) : "Off"), r->mark = i == now, r->dim = !music_allowed(i); }
    if (now >= 0) { S(s->fact[0][0], "Now"), S(s->fact[0][1], "%s", music_title(now)), S(s->fact[1][0], "From"), S(s->fact[1][1], "%s", source(music_from(now))), S(s->fact[2][0], "Time"), S(s->fact[2][1], l > 0 ? "%d:%02d / %d:%02d" : "%d:%02d", (int)t / 60, (int)t % 60, (int)l / 60, (int)l % 60), s->nfacts = 3; }
    if (at >= U_PIECES) { const int k = at - U_PIECES; S(s->fact[s->nfacts][0], "Chosen"), S(s->fact[s->nfacts++][1], "%s", source(music_from(k))); }
    S(s->note, "Enter plays a piece at once. Left or Right takes it out of the choice by lot, or back in. Which games the lot chooses from is set under Options, Music.");
}
static void (*g_keep)(void);
static int music_act(int r, int by)
{
    static const int loud[] = {0, 25, 50, 75, 100}; menu_choice *m = menu_now(); int i, k = 0;
    if (r == U_NOW) { if (!by) music_pause(g_quiet = !g_quiet); return MENU_STAY; }
    if (r == U_NEXT || r == U_BEFORE) { if (!by) music_skip(r == U_NEXT ? 1 : -1), g_quiet = 0; return MENU_STAY; }
    if (r == U_LOUD) { for (i = 0; i < 5; i++) if (loud[i] == m->music) k = i; m->music = loud[(k + (by ? by : 1) + 5) % 5], music_volume(m->music); return MENU_CHANGED; }
    if (!by) { music_play(r - U_PIECES), g_quiet = 0; return MENU_STAY; }
    music_allow(r - U_PIECES, !music_allowed(r - U_PIECES));
    if (g_keep) g_keep();
    return MENU_STAY;
}
static const menu_leaf g_music = {"music", music_fill, music_act};
void media_keep(void (*keep)(void)) { g_keep = keep; }

/* ---- the credits run by themselves: ours, then the game's own out of its file */
static int nothing(int r, int by) { (void)r; if (!by) pages_back(); return MENU_STAY; }
static Uint64 g_from;
static void credits_close(void) { g_from = 0; }
static void credits_fill(menu_sheet *s, int at)
{
    static const struct { const char *t; int big; } ours[] = {{"openWR2CE", 1}, {"A free program that plays the data of the installed games", 0}, {"Made with Claude", 0}, {"", 0}, {"Rules and formats of N.I.C.E.", 1}, {"opennice", 0}, {"", 0}, {"World Racing 2, N.I.C.E. 1 and 2", 1}, {"Synetic GmbH", 0}, {"", 0}, {"", 0}};
    static rest_credits c; static rest_game g; static int read; const int own = (int)SDL_arraysize(ours); int i, k, n, all;
    (void)at;
    if (!read) read = rest_load(g_game, &g) && rest_credits_read(g_game, &g, &c) ? 1 : -1;
    if (!g_from) g_from = SDL_GetTicks();
    S(s->head, "Credits"), s->wide = 1, all = own + (read > 0 ? c.nlines : 0), k = (int)((SDL_GetTicks() - g_from) / 700) % SDL_max(all, 1);
    for (n = 0; n < 14; n++) {
        char t[200] = ""; int big = 0;
        if ((i = k + n) < own) S(t, "%s", ours[i].t), big = ours[i].big;
        else if (i < all) { const rest_line *l = &c.line[i - own]; int j; for (j = 0; j < l->n; j++) { const rest_piece *p = &c.piece[l->first + j]; const size_t m = strlen(t); snprintf(t + m, sizeof t - m, "%s", p->text), big |= p->size > 21; } }
        row(s, ROW_TEXT, t)->mark = big;
    }
}
static const menu_leaf g_credits = {"credits", credits_fill, nothing, credits_close};

static void media_fill(menu_sheet *s, int at)
{
    (void)at, S(s->head, "Films, music"), row(s, ROW_OK, "Films"), row(s, ROW_OK, "Music"), row(s, ROW_OK, "Credits"), row(s, ROW_OK, menu_front()->text[REST_TEXT_DEMO]);
    S(s->note, "The films and the music of the installed games, and who made them.");
}
static int media_act(int r, int by) { if (!by && r == 3) pages_named("demo"); else if (!by) pages_open(r == 0 ? &g_films : r == 1 ? &g_music : &g_credits); return MENU_STAY; }
static const menu_leaf g_media = {"media", media_fill, media_act};

void media_open(const char *game, const char *nice2, const char *nice1)
{
    static const menu_leaf *const all[] = {&g_media, &g_films, &g_group_, &g_music, &g_credits}; int i;
    snprintf(g_game, sizeof g_game, "%s", game), snprintf(g_nice2, sizeof g_nice2, "%s", nice2), snprintf(g_nice1, sizeof g_nice1, "%s", nice1);
    for (i = 0; i < (int)SDL_arraysize(all); i++) pages_add(all[i]);
}
