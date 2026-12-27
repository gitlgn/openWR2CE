/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the arcade game of N.I.C.E. 2, see arcade.h. From opennice, game/arcade.c (addresses: n2_arc 1.0.4). */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arcade.h"
#include "folders.h"
#include "nice2.h"
#include "weather.h"

/* ---- lots ---- */
static int draw(unsigned *lot) { *lot = *lot * 214013u + 2531011u; return *lot >> 16 & 0x7fff; }       /* the one of the original's run time */
static int least(unsigned *lot, const int *count, int n)         /* 0x4076a0: one of the rarest, by lot */
{
    int i, low = count[0], found = 0, pick;
    for (i = 1; i < n; i++) low = count[i] < low ? count[i] : low;
    for (i = 0; i < n; i++) found += count[i] == low;
    for (pick = draw(lot) % found, i = 0; i < n; i++) if (count[i] == low && pick-- == 0) return i;
    return 0;
}
typedef struct { int key, id; } item;
static void sort(item *a, int n)                         /* 0x413a70: the greatest first; the way it treats equal ones matters */
{
    int i, k;
    for (i = 1; i < n; i++) {
        const item x = a[i];
        if (a[i - 1].key >= x.key) continue;
        for (k = i; k > 0 && a[k - 1].key <= x.key; k--) a[k] = a[k - 1];
        a[k] = x;
    }
}
static int in(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ---- the cars ---- */
/* out of <car>.txt: "!code,title", then sections of one line: #TEXT paints, #NMKU torque every 1000 rpm, #GRIP (1st, 5th, 6th number), #KLAS class */
static int describe(char *t, arcade_model *m)
{
    char *line, *next, *f, *e; int key = 0, i; float torque[16] = {0}, grip = 0, part = 0, weight = 0, most = 0, p;
    for (line = t; line && *line; line = next) {
        if ((next = strpbrk(line, "\r\n"))) *next++ = 0;
        line += *line == '"';                            /* some files quote everything */
        if (*line == '#') { key = !strncmp(line, "#TEXT", 5) ? 1 : !strncmp(line, "#NMKU", 5) ? 2 : !strncmp(line, "#GRIP", 5) ? 3 : !strncmp(line, "#KLAS", 5) ? 4 : 0; continue; }
        if (*line == '!' && (f = strchr(line, ','))) {
            char old[48]; int o = 0;
            f += 1 + strspn(f + 1, " \""), snprintf(old, sizeof old, "%.*s", (int)strcspn(f, "\",\t"), f);
            for (i = 0; old[i] && o < (int)sizeof m->title - 3; i++) {                     /* Latin-1 in the file */
                const unsigned char c = (unsigned char)old[i];
                if (c < 128) m->title[o++] = (char)c; else m->title[o++] = (char)(0xc0 | c >> 6), m->title[o++] = (char)(0x80 | (c & 63));
            }
            m->title[o] = 0;
        }
        if (!key || !*line || *line == '!') continue;
        for (i = 0, f = line; f; f = e, i++) {
            if ((e = strchr(f, ','))) *e++ = 0;
            f += strspn(f, " \"\t"), f[strcspn(f, " \"\t")] = 0;
            if (key == 1 && *f && m->paints < 10) m->paints++;
            if (key == 2 && i < 16) torque[i] = (float)atof(f);
            if (key == 3 && i == 0) grip = (float)atof(f);
            if (key == 3 && i == 4) part = (float)atof(f);
            if (key == 3 && i == 5) weight = (float)atof(f);
            if (key == 4 && !i) m->klass = atoi(f);
        }
        key = 0;
    }
    for (i = 0; i < 16; i++) if ((p = torque[i] * (float)i) > most) most = p;         /* 0x406f02: the best of torque x speed, over two more figures */
    p = (float)((double)grip * most / ((double)part + .5));
    p = weight > 0 ? (float)((double)p / weight) : 0;
    m->power = p > 0 && p < 1e8f ? (int)p : 0;
    return m->paints > 0;
}
static int by_title(const void *a, const void *b)
{
    const arcade_model *x = a, *y = b; const int c = SDL_strcasecmp(x->title, y->title);
    return c ? c : SDL_strcasecmp(x->code, y->code);
}
int arcade_read_cars(const char *game, arcade_model *m, int most)
{
    char dir[600]; folders l; int i, n = 0;
    snprintf(dir, sizeof dir, "%s/Autos", game), l = folders_in(dir);
    for (i = 0; i < l.n && n < most; i++) {
        float lo[3], hi[3]; char *t;
        if (!SDL_strcasecmp(l.name[i], "cheat") || !(t = nice2_drive_text(game, l.name[i], lo, hi))) continue;
        memset(&m[n], 0, sizeof *m), snprintf(m[n].code, sizeof m[n].code, "%.31s", l.name[i]);
        if (describe(t, &m[n])) { if (!m[n].title[0]) snprintf(m[n].title, sizeof m[n].title, "%s", m[n].code); n++; }
        free(t);
    }
    SDL_free(l.name);
    if (n) qsort(m, (size_t)n, sizeof *m, by_title);
    return n;
}
static int model_of(const arcade_model *m, int nm, const char *code) { int i; for (i = 0; i < nm; i++) if (!SDL_strcasecmp(m[i].code, code)) return i; return -1; }

/* ---- a new game ---- */
void arcade_init(arcade *a) { memset(a, 0, sizeof *a), a->per = 6 /* 0x40772e */, a->kind = 1, a->laps = 5 /* the original's */, a->strength = 80; }

static void plan(arcade *a, const n2track_entry *t, int nt)      /* 0x407310: every place and track about as often as the others */
{
    static const int sky[14] = {0, 0, 0, 0, 0, 0, 0, 0, 6, 1, 2, 4, 5, 3};       /* 0x46b448; mostly day, snow last */
    static const char *const warm[] = {"Austral", "Egypt", "Hawaii", "Arizona", "AustKang"};
    int used[ARCADE_TRACKS] = {0}, skies[14] = {0}, i, k;
    for (i = 0; i < a->nplan; i++) {
        int first[ARCADE_TRACKS], count[ARCADE_TRACKS], n = 0, at, len, hot = 0;
        arcade_race *r = &a->plan[i];
        for (k = 0; k < nt; k++) {                       /* places are groups of tracks */
            if (!k || strcmp(t[k].folder, t[k - 1].folder)) first[n] = k, count[n++] = 0;
            count[n - 1] += used[k];
        }
        at = least(&a->lot, count, n);
        len = (at + 1 < n ? first[at + 1] : nt) - first[at];
        k = first[at] + least(&a->lot, used + first[at], len), used[k]++;
        snprintf(r->folder, sizeof r->folder, "%.23s", t[k].folder), snprintf(r->level, sizeof r->level, "%.23s", t[k].level);
        for (k = 0; k < 5; k++) hot |= !SDL_strcasecmp(r->folder, warm[k]);      /* 0x407240: no snow there */
        k = least(&a->lot, skies, hot ? 13 : 14), skies[k]++;
        r->conditions = sky[k], r->done = 0;
    }
}
static void win_cars(arcade *a, const arcade_model *m, int nm)   /* 0x406e70: which car after how many good races */
{
    item list[16][ARCADE_CARS], order[16];
    int count[16] = {0}, taken[16] = {0}, n = 0, all = 0, i, k, at = 0;
    for (i = 0; i < nm; i++) {
        const int c = m[i].klass;
        if (c < 0 || c > 15 || count[c] == ARCADE_CARS || all == ARCADE_CARS) continue;
        list[c][count[c]].key = -m[i].power, list[c][count[c]++].id = i, all++;       /* the weakest first */
    }
    for (k = 0; k < 16; k++) if (count[k]) sort(list[k], count[k]), order[n].key = count[k], order[n++].id = k;
    sort(order, n);                                      /* the class with most cars first, then in turn */
    for (i = 0; i < all; i++) {
        arcade_car *c = &a->car[i];
        float x = (float)i / (float)all;
        for (; taken[order[at].id] == count[order[at].id]; at = (at + 1) % n) ;
        k = order[at].id;
        at = (at + 1) % n;
        snprintf(c->code, sizeof c->code, "%.31s", m[list[k][taken[k]++].id].code);
        x *= x;
        c->klass = k, c->need = (int)(x * a->nplan / (2 * (1 - x) + x)), c->open = c->need == 0;
    }
    a->ncars = all;
}
const char *arcade_new(arcade *a, const char *player, const char *const *others, const n2track_entry *t, int nt, const arcade_model *m, int nm, unsigned seed)
{
    arcade_score fame[ARCADE_FAME]; const int per = in(a->per, 3, 24), kind = a->kind != 0, laps = in(a->laps, 3, 24), strength = in(a->strength, 20, 100);
    char name[24]; int i, fit = 0;
    for (i = 0; i < nm; i++) fit += m[i].klass >= 0 && m[i].klass <= 15;
    if (nt < 1 || nt > ARCADE_TRACKS) return "no tracks found";
    if (!fit) return "no cars found";
    snprintf(name, sizeof name, "%.19s", player && *player ? player : "Player"), memcpy(fame, a->fame, sizeof fame);
    arcade_init(a), memcpy(a->fame, fame, sizeof fame), memcpy(a->name, name, sizeof name);
    a->per = per, a->kind = kind, a->laps = laps, a->strength = strength, a->lot = seed, a->nplan = 4 * per;
    for (i = 0; i < ARCADE_DRIVERS; i++) {
        arcade_driver *d = &a->driver[i];
        d->grid = i + 1, d->standing = 8;
        if (!i) snprintf(d->name, sizeof d->name, "%s", name);
        else if (others && others[i - 1] && *others[i - 1]) snprintf(d->name, sizeof d->name, "%.23s", others[i - 1]);
        else snprintf(d->name, sizeof d->name, "Driver %d", i + 1);
    }
    memcpy(a->after, a->driver, sizeof a->after);
    plan(a, t, nt);
    win_cars(a, m, nm);
    a->on = 1;
    return NULL;
}

/* ---- races ---- */
int arcade_open(const arcade *a, int race[3])            /* 0x4051a6 */
{
    int i, n = 0;
    for (i = 0; a->on && i < a->nplan && n < 3; i++) if (!a->plan[i].done) race[n++] = i;
    return n;
}
int arcade_ways(const arcade *a, int way[4])             /* 0x40573d: mirrored from the second level on, the other way from the third, both in the last */
{
    int n = 0;
    way[n++] = 1;
    if (a->level == 2 || a->level == 3) way[n++] = 2;
    if (a->level >= 1) way[n++] = 3;
    if (a->level == 3) way[n++] = 4;
    return n;
}
int arcade_won(const arcade *a, const arcade_model *m, int nm, int *model)
{
    int c, i, k, n = 0;
    for (c = 0; c < 16; c++) for (i = 0; i < a->ncars; i++) if (a->car[i].open && a->car[i].klass == c && n < ARCADE_CARS && (k = model_of(m, nm, a->car[i].code)) >= 0) model[n++] = k;
    return n;
}
static void field(const arcade *a, const arcade_model *m, int nm, unsigned lot, int car, int paint, int *cars, int *paints)        /* 0x405d70 */
{
    int near_by[ARCADE_CARS], used[ARCADE_CARS] = {0}, paint_used[8] = {0}, n = 0, at = 0, from, to, i, k;
    for (i = 0; i < a->ncars; i++)                       /* the cars of the class won so far, weakest first */
        if (a->car[i].open && a->car[i].klass == m[car].klass && (k = model_of(m, nm, a->car[i].code)) >= 0) at = k == car ? n : at, near_by[n++] = k;
    from = at > 2 ? at - 2 : 0, to = at + 2 < n ? at + 2 : n - 1;                 /* two places up and down */
    cars[0] = car, paints[0] = paint, paint_used[paint & 7] = 1;
    if (n) used[at - from] = 1;
    for (i = 1; i < ARCADE_DRIVERS; i++) {
        cars[i] = car;
        if (a->kind && n) k = least(&lot, used, to - from + 1), used[k]++, cars[i] = near_by[from + k];
        k = least(&lot, paint_used, 8), paint_used[k]++;
        paints[i] = k < m[cars[i]].paints ? k : m[cars[i]].paints - 1;
    }
}
int arcade_next(const arcade *a, const arcade_model *m, int nm, int pick, int model, int paint, int way, arcade_start *o)
{
    static const int lowest[4] = {40, 60, 80, 90};       /* 0x4051f0 */
    /* ours: there is no snow and no fog here. 0x42ec60 has its own picture for each; rain and snow also put on rain tyres */
    static const int light[ARCADE_SKIES] = {2, 4, 2, 2, 1, 3, 1}, rain[ARCADE_SKIES] = {WEATHER_DRY, WEATHER_DRY, WEATHER_HEAVY, WEATHER_LIGHT, WEATHER_DRY, WEATHER_DRY, WEATHER_DRY};
    int open[3], won[ARCADE_CARS], way_[4], cars[ARCADE_DRIVERS], paints[ARCADE_DRIVERS], i, n = arcade_open(a, open), nw = arcade_won(a, m, nm, won), ok = 0;
    const arcade_race *r;
    if (pick < 0 || pick >= n) return 0;
    for (i = 0; i < nw; i++) ok |= won[i] == model;
    if (!ok || paint < 0 || paint >= m[model].paints) return 0;
    for (ok = 0, i = arcade_ways(a, way_); i-- > 0;) ok |= way_[i] == way;
    if (!ok) return 0;
    r = &a->plan[open[pick]];
    memset(o, 0, sizeof *o), o->race = open[pick], o->level = a->level;
    snprintf(o->scenery, sizeof o->scenery, "n2_%.23s", r->level);
    o->track = way, o->laps = in(a->laps, 3, 24), o->conditions = r->conditions, o->light = light[r->conditions], o->rain = rain[r->conditions];
    /* the same opponents for the same race and car, however often it is asked */
    field(a, m, nm, a->lot + (unsigned)a->next * 40503u + (unsigned)o->race * 9973u, model, paint, cars, paints);
    for (i = 0; i < ARCADE_DRIVERS; i++) {
        snprintf(o->driver[i].car, sizeof o->driver[i].car, "%s", m[cars[i]].code), snprintf(o->driver[i].name, sizeof o->driver[i].name, "%s", a->driver[i].name);
        o->driver[i].paint = paints[i], o->driver[i].grid = a->driver[i].grid;    /* as the last race ended */
    }
    o->strength = in(a->strength, lowest[a->level & 3], 100);
    o->weapons = m[model].klass == 9;                    /* 0x405d92 */
    return 1;
}

static void rank(arcade *a)                              /* 0x408de5: equal points: the player first */
{
    item x[ARCADE_DRIVERS];
    int i;
    for (i = 0; i < ARCADE_DRIVERS; i++) x[i].key = 2 * a->driver[i].points + !i, x[i].id = i;
    sort(x, ARCADE_DRIVERS);
    for (i = 0; i < ARCADE_DRIVERS; i++) a->driver[x[i].id].standing = i + 1;
}
static void hall_of_fame(arcade *a)                      /* 0x4090e0 */
{
    int i, k;
    for (i = 0; i < ARCADE_FAME && a->fame[i].score >= a->score; i++) ;
    if (i == ARCADE_FAME) return;
    for (k = ARCADE_FAME - 1; k > i; k--) a->fame[k] = a->fame[k - 1];
    snprintf(a->fame[i].name, sizeof a->fame[i].name, "%s", a->name), a->fame[i].score = a->score;
}
static int whole(const int *p)                           /* every place from 1 to 8 once */
{
    int i, seen = 0;
    for (i = 0; i < ARCADE_DRIVERS; i++) if (p[i] < 1 || p[i] > ARCADE_DRIVERS || seen >> p[i] & 1) return 0; else seen |= 1 << p[i];
    return 1;
}
int arcade_lost(const arcade *a) { return !a->on && a->next > 0 && a->driver[0].standing >= 4; }

int arcade_done(arcade *a, const arcade_result *r, arcade_news *news)    /* 0x405bf2 */
{
    static const int points[ARCADE_DRIVERS + 1] = {0, 10, 6, 4, 3, 2, 1, 0, 0};
    int place[ARCADE_DRIVERS], open[3], i, k, level, n = arcade_open(a, open), ok = 0;
    memset(news, 0, sizeof *news);
    for (i = 0; i < n; i++) ok |= open[i] == r->race;
    if (!ok || !whole(r->place)) return 0;
    memcpy(place, r->place, sizeof place);
    if (r->given_up) {                                   /* behind all others */
        for (i = 1; i < ARCADE_DRIVERS; i++) place[i] -= place[i] > place[0];
        place[0] = ARCADE_DRIVERS;
    }
    for (i = 0; i < ARCADE_DRIVERS; i++) a->driver[i].grid = place[i], a->driver[i].points += points[place[i]];
    news->place = place[0], news->points = points[place[0]];
    a->score += points[place[0]];
    rank(a);
    memcpy(a->after, a->driver, sizeof a->after);
    a->plan[r->race].done = 1;
    a->lot += 2531011u, draw(&a->lot);
    level = ++a->next / a->per;
    if (level > a->level) {
        if (a->driver[0].standing >= 4) news->what = ARCADE_OVER, a->on = 0;
        else if (a->next == a->nplan) news->what = ARCADE_WON, a->on = 0, hall_of_fame(a);       /* only a finished game, 0x405d34 */
        else for (news->what = ARCADE_UP, a->level = level, k = 0; k < ARCADE_DRIVERS; k++) a->driver[k].points = 0, a->driver[k].standing = 8;
    }
    if (a->on && place[0] < 4)
        for (a->tops++, i = 0; i < a->ncars; i++) if (!a->car[i].open && a->car[i].need <= a->tops) a->car[i].open = 1, news->fresh[news->nfresh++] = i;
    return 1;
}

/* ---- as text ---- */
int arcade_save(const arcade *a, char *to, int size)
{
    int i, n = snprintf(to, size, "openwr2ce arcade 1\ngame %d %d %d %d %d %d %d %d %d %u\nplayer %s\n", a->on, a->per, a->kind, a->laps, a->strength, a->next, a->level, a->tops, a->score, a->lot, a->name);
    for (i = 0; i < ARCADE_DRIVERS && n < size; i++) n += snprintf(to + n, size - n, "driver %d %d %d %s\n", a->driver[i].points, a->driver[i].standing, a->driver[i].grid, a->driver[i].name);
    for (i = 0; i < ARCADE_DRIVERS && n < size; i++) n += snprintf(to + n, size - n, "after %d %d %d %s\n", a->after[i].points, a->after[i].standing, a->after[i].grid, a->after[i].name);
    for (i = 0; i < a->nplan && n < size; i++) n += snprintf(to + n, size - n, "race %s %s %d %d\n", a->plan[i].folder, a->plan[i].level, a->plan[i].conditions, a->plan[i].done);
    for (i = 0; i < a->ncars && n < size; i++) n += snprintf(to + n, size - n, "car %s %d %d %d\n", a->car[i].code, a->car[i].klass, a->car[i].need, a->car[i].open);
    for (i = 0; i < ARCADE_FAME && n < size; i++) n += snprintf(to + n, size - n, "fame %d %s\n", a->fame[i].score, a->fame[i].name);
    return n < size ? n : 0;
}
static int plain(const char *t) { return t[0] && !strpbrk(t, "/\\:."); }       /* it becomes part of a path */
static int sane(const arcade *a, int drivers)            /* a damaged file must not get into a race */
{
    int i, k, open = 0, done = 0;
    if (drivers != ARCADE_DRIVERS || a->nplan != 4 * a->per || a->next >= a->nplan || a->next / a->per != a->level || !a->ncars) return 0;
    for (i = 0; i < ARCADE_DRIVERS; i++) for (k = 0; k < i; k++) if (a->driver[k].grid == a->driver[i].grid) return 0;
    for (i = 0; i < a->nplan; i++) done += a->plan[i].done;
    for (i = 0; i < a->ncars; i++) open += a->car[i].open;
    return open && done == a->next;
}
int arcade_load(arcade *a, const char *t)
{
    arcade q; char line[160], w[32], w2[32]; int first = 1, drivers = 0, afters = 0, fame = 0, broken = 0, v[10];
    if (!t) return 0;
    for (arcade_init(&q); *t;) {
        const int n = (int)strcspn(t, "\r\n"), k = n < (int)sizeof line - 1 ? n : (int)sizeof line - 1; int at = 0;
        memcpy(line, t, k), line[k] = 0, t += n, t += strspn(t, "\r\n");
        if (first) { if (strcmp(line, "openwr2ce arcade 1")) return 0; first = 0; continue; }
        if (sscanf(line, "game %d %d %d %d %d %d %d %d %d %u", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, &q.lot) == 10)
            q.on = v[0] == 1, q.per = in(v[1], 3, 24), q.kind = v[2] != 0, q.laps = in(v[3], 3, 24), q.strength = in(v[4], 20, 100), q.next = in(v[5], 0, ARCADE_RACES), q.level = in(v[6], 0, 3), q.tops = in(v[7], 0, ARCADE_RACES), q.score = in(v[8], 0, 100000);
        else if (!strncmp(line, "player ", 7)) snprintf(q.name, sizeof q.name, "%.23s", line + 7);
        else if ((sscanf(line, "driver %d %d %d %n", v, v + 1, v + 2, &at) == 3 && at && drivers < ARCADE_DRIVERS) || (sscanf(line, "after %d %d %d %n", v, v + 1, v + 2, &at) == 3 && at && afters < ARCADE_DRIVERS)) {
            arcade_driver *d = *line == 'd' ? &q.driver[drivers++] : &q.after[afters++];
            d->points = in(v[0], 0, 240), d->standing = in(v[1], 1, 8), d->grid = in(v[2], 1, 8), snprintf(d->name, sizeof d->name, "%.23s", line + at);
        } else if (sscanf(line, "race %23s %23s %d %d", w, w2, v, v + 1) == 4) {
            arcade_race *r = &q.plan[q.nplan < ARCADE_RACES ? q.nplan : 0];
            if (q.nplan >= ARCADE_RACES || !plain(w) || !plain(w2)) { broken = 1; continue; }
            snprintf(r->folder, sizeof r->folder, "%.23s", w), snprintf(r->level, sizeof r->level, "%.23s", w2), r->conditions = in(v[0], 0, ARCADE_SKIES - 1), r->done = v[1] == 1, q.nplan++;
        } else if (sscanf(line, "car %31s %d %d %d", w, v, v + 1, v + 2) == 4) {
            arcade_car *c = &q.car[q.ncars < ARCADE_CARS ? q.ncars : 0];
            if (q.ncars >= ARCADE_CARS || !plain(w)) { broken = 1; continue; }
            snprintf(c->code, sizeof c->code, "%.31s", w), c->klass = in(v[0], 0, 15), c->need = in(v[1], 0, ARCADE_RACES), c->open = v[2] == 1, q.ncars++;
        } else if (sscanf(line, "fame %d %n", v, &at) == 1 && at && fame < ARCADE_FAME)
            q.fame[fame].score = in(v[0], 0, 100000), snprintf(q.fame[fame].name, sizeof q.fame[0].name, "%.23s", line + at), fame++;
    }
    if (first) return 0;
    if (!q.on || broken || !sane(&q, drivers)) q.on = q.next = q.level = q.tops = q.score = q.nplan = q.ncars = 0, memset(q.driver, 0, sizeof q.driver), memset(q.after, 0, sizeof q.after), memset(q.plan, 0, sizeof q.plan), memset(q.car, 0, sizeof q.car);
    *a = q;
    return 1;
}
