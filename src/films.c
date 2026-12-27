/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see films.h. Folders, sorting by the beginning of the file's name and the numbers of the texts: from opennice
 * (game/films.c, same owner). Its labels are its own words, not the game's. */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "films.h"

#define MOST 600

/* ---- finding, whatever the upper and lower case; not SDL_GlobDirectory, see folders.h */
typedef struct { const char *want; char found[64]; } seek;
static SDL_EnumerationResult SDLCALL same(void *to, const char *dir, const char *name)
{
    seek *s = to; (void)dir;
    if (SDL_strcasecmp(name, s->want)) return SDL_ENUM_CONTINUE;
    snprintf(s->found, sizeof s->found, "%s", name);
    return SDL_ENUM_SUCCESS;
}
static int inside(const char *root, const char *rel, char *out, size_t size)     /* rel: folders with "/" */
{
    char part[64];
    if (!root || !root[0] || snprintf(out, size, "%s", root) >= (int)size) return 0;
    while (*rel) {
        const size_t n = strcspn(rel, "/"), at = strlen(out);
        seek s = {part, ""};
        snprintf(part, sizeof part, "%.*s", (int)n, rel);
        rel += n + (rel[n] == '/');
        SDL_EnumerateDirectory(out, same, &s);
        if (!s.found[0] || snprintf(out + at, size - at, "/%s", s.found) >= (int)(size - at)) return 0;
    }
    return 1;
}

int films_file(const char *root, const char *rel, char *out, int size) { return inside(root, rel, out, (size_t)size); }

/* ---- what a clip is called */
static const struct { const char *start; int group, said; const char *title; } kind[] = {     /* title "" = from the name */
    {"spstar", FILM_MENUS, 386, ""}, {"anfang", FILM_MENUS, 391, ""}, {"auffor", FILM_MENUS, 738, ""}, {"beend_", FILM_MENUS, 689, "Goodbye"}, {"tipdtg", FILM_MENUS, 746, "Tip of the day"},
    {"drink", FILM_MENUS, 0, "Break: a drink"}, {"niesen", FILM_MENUS, 0, "Break: sneezing"}, {"rasieren", FILM_MENUS, 0, "Break: shaving"},
    {"ducken", FILM_MENUS, 0, "Break: ducking"}, {"lesen", FILM_MENUS, 0, "Break: reading"}, {"rein_", FILM_MENUS, 0, "Eddi comes"},
    {"raus_", FILM_MENUS, 0, "Eddi goes"}, {"reden_", FILM_MENUS, 0, "Eddi talks"}, {"pause_", FILM_MENUS, 0, "Eddi waits"},
    {"allgem", FILM_REMARKS, 738, "Remark"}, {"fehler", FILM_REMARKS, 701, "Mistake"}, {"geld", FILM_REMARKS, 716, "Money"}, {"spiler", FILM_REMARKS, 722, ""}, {"willis", FILM_REMARKS, 761, ""},
    {"pl1_", FILM_AFTER, 0, "Place 1"}, {"pl2_", FILM_AFTER, 0, "Place 2"}, {"pl3_", FILM_AFTER, 0, "Place 3"}, {"pl45_", FILM_AFTER, 0, "Places 4 and 5"},
    {"pl67_", FILM_AFTER, 0, "Places 6 and 7"}, {"pl8_", FILM_AFTER, 0, "Place 8"}, {"wk_", FILM_AFTER, 680, ""},
    {"sieger", FILM_AFTER, 0, "On the podium, place"}, {"looser", FILM_AFTER, 0, "The loser"}, {"autoweg", FILM_AFTER, 0, "The car is gone"}, {"gameover", FILM_AFTER, 0, "Game over"},
    {"m1_", FILM_CHAMPION, 668, ""}, {"m23_", FILM_CHAMPION, 671, ""}, {"m456_", FILM_CHAMPION, 674, ""}, {"m78_", FILM_CHAMPION, 677, ""}, {"go_", FILM_CHAMPION, 686, ""}, {"spg_", FILM_CHAMPION, 695, ""},
    {"edinbox", FILM_CHAMPION, 0, "Not promoted"}, {"key_b", FILM_CHAMPION, 0, "Key: Rookie"}, {"key_s", FILM_CHAMPION, 0, "Key: Amateur"},
    {"key_g", FILM_CHAMPION, 0, "Key: Pro"}, {"key_r", FILM_CHAMPION, 0, "Key: Master"}, {"meistakl", FILM_CHAMPION, 0, "Champion of all classes"}, {"ed_end", FILM_CHAMPION, 0, "Thank you, Eddi"},
    {"szenen", FILM_TRACKS, 728, "Scene"}, {"fahrer", FILM_TRACKS, 0, "About a driver"},
    {"n2_intro", FILM_OPENINGS, 0, "Intro N.I.C.E. 2"}, {"spintro", FILM_OPENINGS, 0, "Opening"}, {"intarcad", FILM_OPENINGS, 0, "Arcade opening"},
    {"edhimsel", FILM_OPENINGS, 0, "Eddi introduces himself"}, {"synetic", FILM_OPENINGS, 0, "Synetic"}, {"firmen", FILM_OPENINGS, 0, "The companies"}, {"mbyte", FILM_OPENINGS, 0, "The publisher"},
    {"v8", FILM_TUNING, 0, "Engine V8"}, {"v12", FILM_TUNING, 0, "Engine V12"}, {"reifen", FILM_TUNING, 0, "Tyres"}, {"bremse", FILM_TUNING, 0, "Brakes"},
    {"fahrwerk", FILM_TUNING, 0, "Suspension"}, {"armor", FILM_TUNING, 0, "Body armour"}, {"nitro", FILM_TUNING, 0, "Nitro booster"}, {"kommplt", FILM_TUNING, 0, "Complete set"},
    {"mg", FILM_TUNING, 0, "Machine gun"}, {"mines", FILM_TUNING, 0, "Mines"}, {"raketen", FILM_TUNING, 0, "Rockets"}, {"emp", FILM_TUNING, 0, "EMP"},
    {"nagwerf", FILM_TUNING, 0, "Nail thrower"}, {"oelwerf", FILM_TUNING, 0, "Oil thrower"}, {"repair", FILM_TUNING, 0, "Repair"}};
static const struct { const char *name, *title; } n1_title[] = {
    {"INTRO", "Intro N.I.C.E. 1"}, {"TPINTRO", "Intro Track Pack"}, {"EXTRO", "End of the game"}, {"IMPALA", "Impala"}, {"HELLCAT", "Hellcat"},
    {"DANCE", "The pilot dances"}, {"DRUNKEN", "The pilot staggers"}, {"MBYTE", "The publisher"},
    {"MOTOR", "Engine"}, {"BREMSE", "Brakes"}, {"FAHRWERK", "Suspension"}, {"REIFEN", "Tyres"}, {"VERST", "Roll cage"}, {"KOMPLSET", "Complete set"}, {"NITRO", "Nitro"},
    {"LEITPLF", "Crash barrier deflector"}, {"SUCCER", "Suction device"}, {"KUGELW", "Ball bearings"}, {"NAGELW", "Nails"}, {"OELWERF", "Oil"}, {"MINE", "Mine"}, {"MGUN", "Machine gun"},
    {"EMP", "EMP"}, {"RAKWERF", "Rockets"}, {"REPAIR", "Overhaul"}, {"FIRSTAID", "First aid"}, {"WHEEL", "Wheel"}, {"AUSVERK", "Sold out"}, {"BLEIFUSS", "Lead foot"}, {"FUCHSS", "Fox tail"},
    {"PEZ", "Sweet dispenser"}, {"SCHAEDEL", "Skull gear knob"}, {"SKOPF", "Shrunken head"}, {"TOILETTE", "Toilet roll cover"}, {"WUERFEL", "Dice for the mirror"}, {"ZIGARRE", "Cigar"}};

static void tidy(const char *name, char *out, size_t size)    /* "wr2_champion" -> "Champion", "willis03" -> "Willis 3" */
{
    size_t i = 0, k;
    if (!SDL_strncasecmp(name, "wr2_", 4)) name += 4;
    for (k = 0; name[k] && i + 2 < size; k++) {
        const unsigned char c = (unsigned char)name[k];
        if (c == '_') { if (i && out[i - 1] != ' ') out[i++] = ' '; continue; }
        if (isdigit(c) && k && isalpha((unsigned char)name[k - 1]) && i) out[i++] = ' ';
        if (c == '0' && (!k || !isdigit((unsigned char)name[k - 1])) && isdigit((unsigned char)name[k + 1])) continue;
        out[i] = (char)(i ? tolower(c) : toupper(c)), i++;
    }
    out[i] = 0;
}
static void describe(film *f)
{
    size_t digits = strlen(f->name), i;
    int n;
    tidy(f->name, f->title, sizeof f->title);
    while (digits && isdigit((unsigned char)f->name[digits - 1])) digits--;
    n = atoi(f->name + digits);
    if (f->group == FILM_N1_PILOT && n) snprintf(f->title, sizeof f->title, "Remark (%d)", n);
    if (f->game == FILM_GAME_NICE1)
        for (i = 0; i < SDL_arraysize(n1_title); i++)
            if (!SDL_strcasecmp(f->name, n1_title[i].name)) snprintf(f->title, sizeof f->title, "%s", n1_title[i].title);
    if (f->game != FILM_GAME_NICE2 || f->group == FILM_SPONSORS) return;
    for (i = 0; i < SDL_arraysize(kind); i++) {
        const size_t len = strlen(kind[i].start);
        const char last = kind[i].start[len - 1];
        /* a whole word: "mg" is not the beginning of another name */
        if (SDL_strncasecmp(f->name, kind[i].start, len) || (f->group == FILM_TUNING) != (kind[i].group == FILM_TUNING)
            || (f->group == FILM_TUNING && f->name[len]) || (last != '_' && f->name[len] && !isdigit((unsigned char)f->name[len]) && f->name[len] != '_'))
            continue;
        f->group = kind[i].group;
        if (kind[i].said && n) f->said = kind[i].said + n - 1;
        if (!kind[i].title[0]) return;
        if (!n || f->group == FILM_TUNING || f->group == FILM_OPENINGS) snprintf(f->title, sizeof f->title, "%s", kind[i].title);
        else snprintf(f->title, sizeof f->title, !SDL_strcasecmp(kind[i].start, "sieger") ? "%s %d" : "%s (%d)", kind[i].title, n);
        return;
    }
}

/* ---- the list */
static const struct { int game, group; const char *rel, *ending; } place[] = {
    {FILM_GAME_WR2, FILM_WR2, "Videos", ".wmv"},
    {FILM_GAME_NICE2, FILM_REMARKS, "EddiAVIs", ".avi"}, {FILM_GAME_NICE2, FILM_OPENINGS, "DivAVIs", ".avi"},
    {FILM_GAME_NICE2, FILM_TUNING, "Tune_upS/TuneAVIs", ".avi"}, {FILM_GAME_NICE2, FILM_SPONSORS, "Sponsor/SponAVIs", ".avi"},
    {FILM_GAME_NICE1, FILM_N1, "VIDEOS", ".avi"}, {FILM_GAME_NICE1, FILM_N1_PILOT, "VIDEOS/HELLPILOT", ".avi"}, {FILM_GAME_NICE1, FILM_N1_SHOP, "A", ".fli"}};
typedef struct { films *l; int k; char dir[460]; } into;
static SDL_EnumerationResult SDLCALL one(void *to, const char *unused, const char *file)
{
    into *t = to; films *l = t->l;
    const char *dot = strrchr(file, '.');
    film *f;
    int i;
    (void)unused;
    if (l->n >= MOST) return SDL_ENUM_SUCCESS;
    if (!dot || dot == file || SDL_strcasecmp(dot, place[t->k].ending) || dot - file >= (int)sizeof f->name) return SDL_ENUM_CONTINUE;
    f = &l->f[l->n];
    memset(f, 0, sizeof *f);
    snprintf(f->name, sizeof f->name, "%.*s", (int)(dot - file), file);
    f->game = place[t->k].game, f->group = place[t->k].group;
    /* N.I.C.E. 1's credits are left out, as in opennice: names of people */
    if (f->game == FILM_GAME_NICE1 && !SDL_strcasecmp(f->name, "synetic")) return SDL_ENUM_CONTINUE;
    if (snprintf(f->path, sizeof f->path, "%s/%s", t->dir, file) >= (int)sizeof f->path) return SDL_ENUM_CONTINUE;
    describe(f);
    for (i = 0; i < l->n; i++)                           /* twice in one folder, written differently */
        if (l->f[i].game == f->game && !SDL_strcasecmp(l->f[i].name, f->name) && !SDL_strncasecmp(l->f[i].path, f->path, strlen(t->dir) + 1)) return SDL_ENUM_CONTINUE;
    l->n++;
    return SDL_ENUM_CONTINUE;
}
static int SDLCALL order(const void *a, const void *b)
{
    const film *x = a, *y = b;
    const int c = x->group - y->group;
    return c ? c : SDL_strcasecmp(x->name, y->name) ? SDL_strcasecmp(x->name, y->name) : strcmp(x->path, y->path);
}
films films_find(const char *wr2, const char *nice2, const char *nice1)
{
    films l = {SDL_calloc(MOST, sizeof(film)), 0};
    const char *root[3];
    int k;
    root[0] = wr2, root[1] = nice2, root[2] = nice1;
    if (!l.f) return l;
    for (k = 0; k < (int)SDL_arraysize(place); k++) {
        into t; t.l = &l, t.k = k;
        if (inside(root[place[k].game], place[k].rel, t.dir, sizeof t.dir)) SDL_EnumerateDirectory(t.dir, one, &t);
    }
    if (l.n) SDL_qsort(l.f, (size_t)l.n, sizeof *l.f, order);
    return l;
}
void films_free(films *l) { SDL_free(l->f), l->f = NULL, l->n = 0; }
const char *films_group_name(int g)
{
    static const char *const name[FILM_GROUPS] = {"World Racing 2", "Eddi: menus and tips", "Eddi: remarks", "After the race", "Championship", "Tracks and drivers",
        "Openings and companies", "Tuning and weapons", "Sponsors", "N.I.C.E. 1: films", "N.I.C.E. 1: the Hellcat pilot", "N.I.C.E. 1: shop"};
    return g >= 0 && g < FILM_GROUPS ? name[g] : "";
}
void films_name(films *l, films_namer *namer, void *arg)
{
    int i;
    for (i = 0; namer && i < l->n; i++) namer(&l->f[i], arg);
}
static int of_moment(const char *name, const char *m)
{
    while (*m) {
        const size_t n = strcspn(m, "|");
        if (n && !SDL_strncasecmp(name, m, n)) {
            const char *rest = name + n;
            rest += *rest == '_';
            while (isdigit((unsigned char)*rest)) rest++;
            if (!*rest) return 1;
        }
        m += n + (m[n] == '|');
    }
    return 0;
}
const film *films_pick(const films *l, const char *moment, unsigned seed)
{
    int i, n = 0, want;
    for (i = 0; i < l->n; i++) n += of_moment(l->f[i].name, moment);
    if (!n) return NULL;
    for (want = (int)(seed % (unsigned)n), i = 0; i < l->n; i++)
        if (of_moment(l->f[i].name, moment) && !want--) return &l->f[i];
    return NULL;
}
