/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see wr2rest.h. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include "wr2.h"
#include "wr2rest.h"
#include "wr2table.h"
#define ROWS 1300

static int number_of(span s) { int i = 0, n = 0; while (i < s.n && s.b[i] != '[') i++; for (i++; i < s.n && s.b[i] >= '0' && s.b[i] <= '9' && n < 100000; i++) n = 10 * n + s.b[i] - '0'; return n < FRONT_TEXTS ? n : 0; }
static int tables(const char *game, uint8_t **b, span *all)
{
    char path[600]; int n;
    snprintf(path, sizeof path, "%s/FrontEnd/WR2.ds", game);
    if (!(*b = wr2_load_file(path, &n))) return 0;
    all->b = *b, all->n = n;
    return 1;
}
static int table(span all, const char *name, span *x) { return piece(all, "NDTBVAEn", name, x); }
/* the track of a row's "Index" in TracksDB */
static rest_place place_of(span tracks, int index)
{
    rest_place p = {0, 0}; float s, t; const int k = index > 0 ? row_of(tracks, "Index", (float)index) : -1;
    if (k >= 0 && cell(tracks, "SceneryID", k, &s, NULL) && cell(tracks, "TrackNo", k, &t, NULL) && s >= 1 && s <= 6 && t >= 1 && t <= 32) p.scenery = (int)s, p.number = (int)t;
    return p;
}
/* the number the script gives a cell right after a mark: "Gleich(<cell>,N)" */
static int script_number(const char *from, const char *cell_name)
{
    char find[48]; const char *p; int n = 0;
    snprintf(find, sizeof find, "Gleich(%s,", cell_name);
    if (!from || !(p = strstr(from, find)) || p - from > 4000) return 0;
    for (p += strlen(find); *p >= '0' && *p <= '9' && n < 100000; p++) n = 10 * n + *p - '0';
    return n;
}
static void film_of(span s, char *to, int size)          /* "Videos\name" below the game folder; nothing that leads out of it */
{
    int i;
    to[0] = 0;
    if (s.n < 1 || s.n >= size) return;
    utf8(to, size, s);
    for (i = 0; to[i]; i++) if (to[i] == '\\') to[i] = '/';
    if (to[0] == '/' || strchr(to, ':') || strstr(to, "..")) to[0] = 0;
}
int rest_load(const char *game, rest_game *g)
{
    uint8_t *b; span all, x, tracks, cars, shapes, *a; float *v, *w; int i, k, n, m, got = 0; char path[600]; char *script;
    memset(g, 0, sizeof *g);
    if (!tables(game, &b, &all)) return 0;
    a = calloc(ROWS, sizeof *a), v = calloc(ROWS, sizeof *v), w = calloc(ROWS, sizeof *w);
    if (!a || !v || !w || !table(all, "InitGameplayDB", &x) || !table(all, "TracksDB", &tracks)) goto out;
    n = cells(x, "LevelMinScore", NULL, v, ROWS);
    for (i = 0; i < REST_DRIVERS && i + 1 < n; i++) g->score[i] = v[i + 1] > 0 && v[i + 1] < 1e8f ? (int)v[i + 1] : 0;
    got = i == REST_DRIVERS;
    n = cells(x, "TracksTestDrive", NULL, v, ROWS), m = cells(x, "TxtsTestDTracks", a, NULL, ROWS);
    for (i = 0; i < 3; i++) { if (i + 1 < n) g->test[i] = place_of(tracks, (int)v[i + 1]); if (i + 1 < m) g->test_name[i] = number_of(a[i + 1]); }
    if (table(all, "TipsDB", &x)) {
        n = cells(x, "TextID", a, NULL, ROWS), m = cells(x, "MenuIndex", NULL, v, ROWS);
        for (i = 1; i < n && i < m && g->ntips < REST_TIPS; i++) if (v[i] == 1 && (k = number_of(a[i])) > 0) g->tip[g->ntips++] = k;
    }
    if (table(all, "VideosDB", &x)) for (n = cells(x, "VideoFile", a, NULL, ROWS), i = 0; i < REST_FILMS && i + 1 < n; i++) film_of(a[i + 1], g->film[i], sizeof g->film[i]);
    snprintf(path, sizeof path, "%s/FrontEnd/runtime.fxp", game);
    if ((script = (char *)wr2_load_file(path, &n))) {
        const char *p = strstr(script, "Gleich(2:3:2,\"QuickRace\")"); float f;
        g->demo = place_of(tracks, script_number(p, "20:1:18"));
        if ((k = script_number(p, "20:1:19")) > 0 && table(all, "CarsDB", &cars) && table(all, "_3DCarsDB", &shapes) && (k = row_of(cars, "Index", (float)k)) >= 0 && cell(cars, "_3DCarID", k, &f, NULL)) {
            span s;
            if ((k = row_of(shapes, "Index", f)) >= 0 && cell(shapes, "EngineName", k, NULL, &s) && s.n > 0 && s.n < (int)sizeof g->demo_car) utf8(g->demo_car, sizeof g->demo_car, s);
        }
        free(script);
    }
out:
    free(a), free(v), free(w), free(b);
    return got;
}
int rest_rank(const rest_game *g, int score, int *next)
{
    int i, place = 1, up = 0;
    for (i = 0; i < REST_DRIVERS; i++) if (g->score[i] > score) place++, up = !up || g->score[i] < up ? g->score[i] : up;
    if (next) *next = up;
    return place;
}
int rest_champion(const career_mission *mission, const wr2_front *f)
{
    int i, n = 0;
    for (i = 1; i < f->nmissions && i < FRONT_MISSIONS; i++) if (f->mission[i].races) { if (!mission[i].medal) return 0; n++; }      /* rows without a race cannot be won */
    return n > 0;
}
int rest_rent_offered(int car_score, int money, int owned) { return !owned && car_score >= 0 && money > 0 && car_score < 100LL * money; }
int rest_tip(const rest_game *g, int shown) { return g->ntips > 0 && g->ntips <= REST_TIPS ? g->tip[(unsigned)shown % (unsigned)g->ntips] : 0; }
int rest_next_light(int last) { return last >= 1 && last < 3 ? last + 1 : 1; }

static unsigned lot(unsigned *s) { unsigned z = (*s += 0x9e3779b9u); z = (z ^ z >> 16) * 0x85ebca6bu, z = (z ^ z >> 13) * 0xc2b2ae35u; return z ^ z >> 16; }
int rest_attract_race(const wr2_front *f, unsigned seed, rest_attract *a)
{
    int i, k, n = 0, want; const int tracks = f->ntracks < FRONT_TRACKS ? f->ntracks : FRONT_TRACKS, cars = f->ncars < 160 ? f->ncars : 160;
    memset(a, 0, sizeof *a);
    for (i = 0; i < tracks; i++) n += !f->track[i].way;
    if (!n || cars < 1) return 0;
    for (k = (int)(lot(&seed) % (unsigned)n), i = 0; i < tracks; i++) if (!f->track[i].way && !k--) a->track = i;
    a->car[0] = (int)(lot(&seed) % (unsigned)cars), a->cars = 1, a->laps = 1;
    for (want = cars < 6 ? cars : 6; a->cars < want;) {          /* the others: cars of about the same value, each once */
        int best = -1, spread = 0; const int mine = f->car[a->car[0]].score, from = (int)(lot(&seed) % (unsigned)cars);
        for (i = 0; i < cars; i++) {
            const int c = (from + i) % cars; int d = f->car[c].score - mine;
            for (k = 0; k < a->cars && a->car[k] != c; k++) ;
            if (k < a->cars) continue;
            d = d < 0 ? -d : d;
            if (best < 0 || d < spread) best = c, spread = d;
        }
        a->car[a->cars++] = best;
    }
    return 1;
}

/* ---- the credits: text with tags [size=N] [color=RRGGBB] [u] [/u]; [size] and [color] alone = 20 and white */
static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 55 : c >= 'a' && c <= 'f' ? c - 87 : -1; }
static void tag(const char *t, int n, float *size, unsigned *color, int *under)
{
    int k = 0, i;
    while (k < n && t[k] != '=') k++;
    i = k + (k < n);
    if (k == 4 && !memcmp(t, "size", 4)) { int v = 0; for (; i < n && t[i] >= '0' && t[i] <= '9' && v < 1000; i++) v = 10 * v + t[i] - '0'; *size = v > 0 ? (float)(v < 200 ? v : 200) : 20; }
    else if (k == 5 && !memcmp(t, "color", 5)) { unsigned v = 0; int any = 0; for (; i < n && hex(t[i]) >= 0; i++, any = 1) v = v << 4 | (unsigned)hex(t[i]); *color = any ? v | 0xff000000u : 0xffffffffu; }
    else if (k == 1 && t[0] == 'u') *under = 1;
    else if (k == 2 && !memcmp(t, "/u", 2)) *under = 0;
}
int rest_credits_parse(rest_credits *c, const char *text, int length)
{
    int i = 0, open = -1, from = -1, first = 0, under = 0, k; float size = 20, y = 0; unsigned color = 0xffffffffu;
    c->nlines = c->npieces = c->used = 0, c->height = 0;
    if (length >= 3 && !memcmp(text, "\xef\xbb\xbf", 3)) i = 3;
    for (; i <= length; i++) {
        const int end = i == length || !text[i]; const char ch = end ? '\n' : text[i];
        if (from >= 0 && (ch == '[' || ch == '\n' || ch == '\r')) {          /* a piece is over */
            int n = i - from;
            if (n > REST_POOL - 1 - c->used) n = REST_POOL - 1 - c->used;
            if (n > 0 && c->npieces < REST_PIECES) {
                rest_piece *p = &c->piece[c->npieces++];
                memcpy(c->pool + c->used, text + from, n), c->pool[c->used + n] = 0;
                p->text = c->pool + c->used, p->size = size, p->color = color, p->underline = under, p->y = 0, c->used += n + 1;
            }
            from = -1;
        }
        if (ch == '\n') {
            float high = 0;
            if (end && c->npieces == first) break;
            if (c->nlines >= REST_LINES) break;
            for (k = first; k < c->npieces; k++) if (c->piece[k].size > high) high = c->piece[k].size;
            if (high == 0) high = size;
            for (k = first; k < c->npieces; k++) c->piece[k].y = y + high - c->piece[k].size;           /* on one base line */
            c->line[c->nlines].first = first, c->line[c->nlines].n = c->npieces - first, c->line[c->nlines].y = y, c->line[c->nlines].height = high, c->nlines++;
            y += high, first = c->npieces, open = -1;
            if (end) break;
        } else if (ch == '[') open = i + 1;
        else if (ch == ']' && open >= 0) tag(text + open, i - open, &size, &color, &under), open = -1;
        else if (ch != '\r' && open < 0 && from < 0) from = i;
    }
    c->height = y;
    return c->nlines > 0;
}
int rest_credits_read(const char *game, const rest_game *g, rest_credits *c)
{
    char path[700]; uint8_t *b; int n, ok;
    c->nlines = c->npieces = c->used = 0, c->height = 0;
    if (!g->film[REST_FILM_CREDITS][0]) return 0;
    snprintf(path, sizeof path, "%s/%s", game, g->film[REST_FILM_CREDITS]);
    if (!(b = wr2_load_file(path, &n))) return 0;
    ok = n > 0 && n < (1 << 20) && rest_credits_parse(c, (const char *)b, n);
    free(b);
    return ok;
}
float rest_credits_shift(float t, float view) { return 55 * t - view; }                                 /* starts below the bottom edge, 55 units a second */
int rest_credits_done(const rest_credits *c, float t, float view) { return rest_credits_shift(t, view) >= c->height; }

/* ---- languages: columns of the table Texte */
static const struct { int code, name; const char *column; } speech[REST_LANGUAGES] = {{1, 848, "English"}, {3, 850, "Deutsch"}, {4, 849, "French"}, {5, 851, "Spanish"}, {6, 852, "Italian"}};
static int said(span s) { return s.n > 0 && s.b[0] && !(s.n > 2 && !memcmp(s.b, "---", 3)); }                      /* "---leer---" = not translated */
int rest_languages(const char *game, rest_language out[REST_LANGUAGES], int *installed)
{
    uint8_t *b; span all, x, *a; int i, k, n, got = 0; char path[600]; float w[2];
    if (installed) {
        uint8_t *t; *installed = 1;
        snprintf(path, sizeof path, "%s/WR2-Configs/Language/Language.wr2", game);
        if ((t = wr2_load_file(path, &n))) {
            all.b = t, all.n = n;
            if (table(all, "Language", &x) && cells(x, "Language", NULL, w, 2) == 2) for (k = 0; k < REST_LANGUAGES; k++) if (w[1] == (float)speech[k].code) *installed = speech[k].code;
            free(t);
        }
    }
    if (!tables(game, &b, &all)) return 0;
    if ((a = calloc(ROWS, sizeof *a)) && table(all, "Texte", &x)) for (k = 0; k < REST_LANGUAGES; k++) {
        int texts = 0;
        for (n = cells(x, speech[k].column, a, NULL, ROWS), i = 1; i < n; i++) texts += said(a[i]);
        if (texts) out[got].code = speech[k].code, out[got].name = speech[k].name, out[got].texts = texts, got++;
    }
    free(a), free(b);
    return got;
}
int rest_load_texts(const char *game, int code, char *text[FRONT_TEXTS])
{
    uint8_t *b; span all, x, *a, *e; int i, k, n, m, ok = 0;
    for (k = 0; k < REST_LANGUAGES && speech[k].code != code; k++) ;
    if (k == REST_LANGUAGES || !tables(game, &b, &all)) return 0;
    a = calloc(ROWS, sizeof *a), e = calloc(ROWS, sizeof *e);
    if (a && e && table(all, "Texte", &x) && (n = cells(x, speech[k].column, a, NULL, ROWS)) > 1 && (m = cells(x, "English", e, NULL, ROWS)) > 1) {
        for (i = 0; i < n && i < m && i < FRONT_TEXTS; i++) {
            const span *s = said(a[i]) ? &a[i] : &e[i]; char *t = NULL;
            if (s->n > 0 && s->b[0] && s->n < (1 << 16) && (t = malloc((size_t)s->n * 2 + 4))) utf8(t, s->n * 2 + 4, *s);
            if (text[i] && text[i][0]) free(text[i]);
            text[i] = t ? t : (char *)"";
        }
        ok = 1;
    }
    free(a), free(e), free(b);
    return ok;
}
