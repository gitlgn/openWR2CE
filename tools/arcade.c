/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - plays thousands of whole arcade games by lot: do the rules hold, does a saved game come back as it was, do damaged ones do no harm?
 *   arcade <folder of N.I.C.E. 2> [games]
 * build: gcc -Isrc tools/arcade.c src/arcade.c src/nice2.c src/finer.c src/wr2.c src/n2track.c src/films.c $(pkg-config --cflags --libs sdl3) -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/arcade.h"
#include "../src/films.h"
#include "../src/weather.h"
static int g_bad, g_checks;
#define CHECK(c) ((void)(g_checks++, (c) || (g_bad++ < 40 && printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c))))
static void line(const char *what) { static int was; printf("%s: %s\n", what, g_bad == was ? "ok" : "FAILED"); was = g_bad; }
static arcade_model m[ARCADE_CARS];
static n2track_entry t[ARCADE_TRACKS];
static int nm, nt;
static char A[ARCADE_TEXT], B[ARCADE_TEXT];

static int car_at(const char *code) { int i; for (i = 0; i < nm; i++) if (!strcmp(m[i].code, code)) return i; return -1; }
static int perm(const int *p, int n) { int i, seen = 0; for (i = 0; i < n; i++) if (p[i] < 1 || p[i] > n || seen >> p[i] & 1) return 0; else seen |= 1 << p[i]; return 1; }

static void check_new(const arcade *a)
{
    int i, k, per_folder[ARCADE_TRACKS] = {0}, per_track[ARCADE_TRACKS] = {0}, sky[ARCADE_SKIES] = {0}, hot_snow = 0, lo = 999, hi = 0, eligible = 0, open = 0, seen[ARCADE_CARS] = {0}, nf = 0, first[ARCADE_TRACKS];
    CHECK(a->on && a->nplan == 4 * a->per && !a->next && !a->level && !a->score);
    for (k = 0; k < nt; k++) if (!k || strcmp(t[k].folder, t[k - 1].folder)) first[nf++] = k;
    for (i = 0; i < a->nplan; i++) {
        const arcade_race *r = &a->plan[i]; int f = 0;
        for (k = 0; k < nt && (strcmp(t[k].folder, r->folder) || strcmp(t[k].level, r->level)); k++) ;
        CHECK(k < nt && !r->done && r->conditions >= 0 && r->conditions < ARCADE_SKIES);
        if (k == nt) return;
        per_track[k]++; while (f + 1 < nf && first[f + 1] <= k) f++;
        per_folder[f]++, sky[r->conditions]++;
        hot_snow += r->conditions == ARCADE_SNOW && (!strcmp(r->folder, "Hawaii") || !strcmp(r->folder, "Arizona") || !strcmp(r->folder, "Austral") || !strcmp(r->folder, "AustKang") || !strcmp(r->folder, "Egypt"));
    }
    for (i = 0; i < nf; i++) lo = per_folder[i] < lo ? per_folder[i] : lo, hi = per_folder[i] > hi ? per_folder[i] : hi;
    CHECK(hi - lo <= 1);
    for (i = 0; i < nf; i++) {
        int l = 999, h = 0;
        for (k = first[i]; k < (i + 1 < nf ? first[i + 1] : nt); k++) l = per_track[k] < l ? per_track[k] : l, h = per_track[k] > h ? per_track[k] : h;
        CHECK(h - l <= 1);
    }
    CHECK(!hot_snow && sky[ARCADE_DAY] >= sky[ARCADE_NIGHT]);
    for (i = 0; i < nm; i++) eligible += m[i].klass >= 0 && m[i].klass <= 15;
    CHECK(a->ncars == eligible);
    for (i = 0; i < a->ncars; i++) {
        const arcade_car *c = &a->car[i]; const int j = car_at(c->code);
        CHECK(j >= 0 && !seen[j] && m[j].klass == c->klass); if (j < 0) continue; seen[j] = 1;
        CHECK(c->need >= 0 && c->need < a->nplan && (!i || c->need >= a->car[i - 1].need) && c->open == !c->need), open += c->open;
        for (k = 0; k < i; k++) if (a->car[k].klass == c->klass) CHECK(m[car_at(a->car[k].code)].power <= m[j].power);
    }
    CHECK(open > 0);
}
/* a choice by lot; 0 = the game offers nothing */
static int choose(const arcade *a, arcade_start *o, int *model)
{
    static const int lowest[4] = {40, 60, 80, 90};
    int open[3], way[4], won[ARCADE_CARS], n = arcade_open(a, open), nw = arcade_won(a, m, nm, won), ny = arcade_ways(a, way), i, pick, w, paint, grid[8], paints[8] = {0};
    arcade_start again;
    if (!n || !nw) return 0;
    pick = rand() % n, *model = won[rand() % nw], paint = rand() % m[*model].paints, w = way[rand() % ny];
    CHECK(ny == (a->level == 0 ? 1 : a->level == 1 ? 2 : a->level == 2 ? 3 : 4));
    CHECK(!arcade_next(a, m, nm, n, *model, paint, w, o) && !arcade_next(a, m, nm, -1, *model, paint, w, o) && !arcade_next(a, m, nm, pick, *model, m[*model].paints, w, o) && !arcade_next(a, m, nm, pick, -1, paint, w, o) && !arcade_next(a, m, nm, pick, *model, paint, 5, o));
    if (!arcade_next(a, m, nm, pick, *model, paint, w, o)) { CHECK(!"the choice is refused"); return 0; }
    CHECK(arcade_next(a, m, nm, pick, *model, paint, w, &again) && !memcmp(o, &again, sizeof again));
    CHECK(o->race == open[pick] && o->level == a->level && o->track == w && o->laps >= 3 && o->laps <= 24 && !strncmp(o->scenery, "n2_", 3));
    CHECK(o->light >= 1 && o->light <= 4 && ((o->rain >= WEATHER_DRY && o->rain <= WEATHER_HEAVY) || o->rain == WEATHER_SNOW || o->rain == WEATHER_FOG) && o->strength >= lowest[a->level] && o->strength <= 100 && o->weapons == (m[*model].klass == 9));
    CHECK(!strcmp(o->driver[0].car, m[*model].code) && o->driver[0].paint == paint);
    for (i = 0; i < 8; i++) {
        const int j = car_at(o->driver[i].car); int k, have = 0;
        CHECK(j >= 0); if (j < 0) return 0;
        CHECK(o->driver[i].paint >= 0 && o->driver[i].paint < m[j].paints && o->driver[i].name[0]);
        CHECK(m[j].klass == m[*model].klass && (a->kind || j == *model));
        for (k = 0; k < nw; k++) have |= won[k] == j;
        CHECK(have), grid[i] = o->driver[i].grid, paints[o->driver[i].paint & 7]++;
    }
    CHECK(perm(grid, 8));
    if (!a->next) for (i = 0; i < 8; i++) CHECK(grid[i] == i + 1);
    return 1;
}
static void play(int games)
{
    int g, won = 0, over = 0, ups = 0, most = 0, races = 0, saves = 0;
    for (g = 0; g < games; g++) {
        arcade a, b; arcade_start o; arcade_news news; int skill = rand() % 4, model, all;
        arcade_init(&a), a.per = 3 + rand() % 22, a.kind = rand() % 2, a.laps = rand() % 30, a.strength = rand() % 120;
        CHECK(!arcade_new(&a, "Tester", NULL, t, nt, m, nm, (unsigned)rand()));
        check_new(&a);
        for (all = 0; a.on;) {
            arcade_result r = {0}; int i, standing[8], grid[8], tops = a.tops, score = a.score, level = a.level, next = a.next, open = 0, now = 0, was[8];
            static const int points[9] = {0, 10, 6, 4, 3, 2, 1, 0, 0};
            if (!choose(&a, &o, &model)) { CHECK(!"stuck"); break; }
            for (i = 0; i < 8; i++) r.place[i] = i + 1;
            for (i = 7; i > 0; i--) { const int j = rand() % (i + 1), v = r.place[i]; r.place[i] = r.place[j], r.place[j] = v; }
            if (rand() % 4 < skill) for (i = 1; i < 8; i++) if (r.place[i] == 1) { r.place[i] = r.place[0], r.place[0] = 1; break; }
            r.race = o.race, r.given_up = !(rand() % 20);
            for (i = 0; i < 8; i++) was[i] = a.driver[i].points;
            for (i = 0; i < a.ncars; i++) open += a.car[i].open;
            { arcade_result bad = r; arcade copy = a; bad.place[1] = bad.place[2], CHECK(!arcade_done(&a, &bad, &news)); bad = r, bad.race = a.nplan, CHECK(!arcade_done(&a, &bad, &news)), CHECK(!memcmp(&a, &copy, sizeof a)); }
            CHECK(arcade_done(&a, &r, &news)), races++;
            CHECK(arcade_lost(&a) == (news.what == ARCADE_OVER));
            { arcade copy = a; arcade_news none; CHECK(!arcade_done(&a, &r, &none) && !memcmp(&a, &copy, sizeof a)); }
            if (r.given_up) CHECK(news.place == 8 && news.points == 0); else CHECK(news.place == r.place[0]);
            CHECK(news.points == points[news.place] && a.score == score + news.points && a.next == next + 1 && a.plan[r.race].done);
            for (i = 0; i < 8; i++) standing[i] = a.after[i].standing, grid[i] = a.after[i].grid, CHECK(a.after[i].points == was[i] + points[a.after[i].grid]);
            CHECK(perm(standing, 8) && perm(grid, 8));
            for (i = 1; i < 8; i++) if (a.after[i].points == a.after[0].points) CHECK(a.after[0].standing < a.after[i].standing);
            CHECK(!(news.what) == (a.next % a.per != 0));
            if (news.what == ARCADE_UP) { ups++, CHECK(a.level == level + 1 && a.after[0].standing < 4 && a.on); for (i = 0; i < 8; i++) CHECK(!a.driver[i].points); }
            if (news.what == ARCADE_OVER) over++, CHECK(!a.on && a.after[0].standing >= 4);
            if (news.what == ARCADE_WON) { won++, CHECK(!a.on && a.next == a.nplan); CHECK(a.fame[0].score == a.score); }
            if (news.what != ARCADE_WON) CHECK(!a.fame[0].score);
            for (i = 0; i < a.ncars; i++) now += a.car[i].open;
            CHECK(now == open + news.nfresh);
            if (a.on) { CHECK(a.tops == tops + (news.place < 4)); if (news.place < 4) for (i = 0; i < a.ncars; i++) CHECK(a.car[i].open == (a.car[i].need <= a.tops)); }
            else CHECK(!news.nfresh);
            if (a.on && !(rand() % 5)) {                 /* saved and read back */
                arcade_start p, q; int won_[ARCADE_CARS], open_[3];
                const int n = arcade_save(&a, A, sizeof A);
                CHECK(n > 0), memset(&b, 7, sizeof b), CHECK(arcade_load(&b, A)), CHECK(arcade_save(&b, B, sizeof B) == n && !strcmp(A, B)), saves++;
                CHECK(b.on && b.next == a.next);
                if (arcade_open(&a, open_) && arcade_won(&a, m, nm, won_)) CHECK(arcade_next(&a, m, nm, 0, won_[0], 0, 1, &p) && arcade_next(&b, m, nm, 0, won_[0], 0, 1, &q) && !memcmp(&p, &q, sizeof p));
                a = b;
            }
        }
        for (all = 0; all < a.ncars; all++) most += a.car[all].open;
        CHECK(!arcade_open(&a, (int[3]){0}));
    }
    printf("%d games, %d races: %d won, %d over, %d promotions, %d times saved and read, %d cars won at the end on average\n", games, races, won, over, ups, saves, most / games);
    CHECK(won > 0 && over > 0 && ups > 0);
}
static void fame(void)                                   /* ten places, the best first, over many games */
{
    arcade a; int g, i;
    arcade_init(&a), a.per = 3;
    for (g = 0; g < 40; g++) {
        arcade_start o; arcade_news news; int model;
        CHECK(!arcade_new(&a, "Fame", NULL, t, nt, m, nm, (unsigned)g));
        while (a.on) {
            arcade_result r = {0}; int i;
            if (!choose(&a, &o, &model)) break;
            r.race = o.race; for (i = 0; i < 8; i++) r.place[i] = i + 1;
            if (rand() % 2) r.place[0] = 3, r.place[2] = 1;
            CHECK(arcade_done(&a, &r, &news));
        }
        for (i = 1; i < ARCADE_FAME; i++) CHECK(a.fame[i - 1].score >= a.fame[i].score);
    }
    for (i = 0; i < ARCADE_FAME; i++) CHECK(a.fame[i].score > 0 && !strcmp(a.fame[i].name, "Fame"));
    CHECK(arcade_save(&a, A, sizeof A) > 0), a.fame[0].score = 0, CHECK(arcade_load(&a, A) && a.fame[0].score > 0 && !a.on);
}
static void damaged(int rounds)
{
    arcade a, b; int i, k, taken = 0, running = 0;
    arcade_init(&a), a.per = 24, CHECK(!arcade_new(&a, "Damage", NULL, t, nt, m, nm, 5));
    CHECK(!arcade_load(&b, NULL) && !arcade_load(&b, "") && !arcade_load(&b, "openwr2ce series 1\n"));
    CHECK(arcade_save(&a, B, 100) == 0);
    for (i = 0; i < rounds; i++) {
        const int n = arcade_save(&a, A, sizeof A); char *cut; int len = n, how = rand() % 4;
        for (k = 1 + rand() % 4; k-- > 0;) {
            const int at = rand() % n;
            if (how == 0) A[at] = (char)(1 + rand() % 255);
            else if (how == 1) { if (A[at] >= '0' && A[at] <= '9') A[at] = (char)('0' + rand() % 10); else if (A[at] == ' ') A[at] = '-'; }
            else if (how == 2) len = at;
            else memmove(A + at, A + at + 1, (size_t)(n - at));
        }
        A[len] = 0;
        cut = malloc(strlen(A) + 1), strcpy(cut, A);     /* to the byte, for the sanitizer */
        if (arcade_load(&b, cut)) {
            arcade_start o; arcade_news news; int model = 0, open[3], won[ARCADE_CARS];
            taken++;
            CHECK(b.per >= 3 && b.per <= 24 && b.laps >= 3 && b.laps <= 24 && b.ncars <= ARCADE_CARS && b.nplan <= ARCADE_RACES);
            if (b.on && arcade_open(&b, open) && arcade_won(&b, m, nm, won)) {
                running++, model = won[0];
                if (arcade_next(&b, m, nm, 0, model, 0, 1, &o)) { arcade_result r = {0}; r.race = o.race; for (k = 0; k < 8; k++) r.place[k] = k + 1; CHECK(arcade_done(&b, &r, &news)); }
            }
            CHECK(arcade_save(&b, B, sizeof B) > 0);
        }
        free(cut);
    }
    printf("%d damaged saves: %d taken, %d of them with a game still running\n", rounds, taken, running);
}
int main(int argc, char **argv)
{
    arcade a, b; int i, games = argc > 2 ? atoi(argv[2]) : 3000, classes[16] = {0};
    if (argc < 2) { fprintf(stderr, "arcade <folder of N.I.C.E. 2> [games]\n"); return 1; }
    nm = arcade_read_cars(argv[1], m, ARCADE_CARS), nt = n2track_list(argv[1], t, ARCADE_TRACKS);
    for (i = 0; i < nm; i++) CHECK(m[i].paints >= 1 && m[i].paints <= 10 && m[i].title[0] && m[i].power > 0 && m[i].klass >= 0 && m[i].klass <= 15), classes[m[i].klass & 15]++;
    printf("%d cars, classes", nm); for (i = 0; i < 16; i++) if (classes[i]) printf(" %d:%d", i, classes[i]); printf("\n");
    CHECK(nm > 7 && nt > 7);
    line("cars");
    { char full[600]; CHECK(films_file(argv[1], ARCADE_FILM_START, full, sizeof full)), CHECK(films_file(argv[1], ARCADE_FILM_OVER, full, sizeof full)); }
    line("films: both are in the game");
    for (i = 0; i < nt; i++) {                           /* every track is there both ways */
        char p[200]; size_t n; uint8_t *f;
        snprintf(p, sizeof p, "%s/%s.LVL", t[i].folder, t[i].level), f = n2track_read_game(argv[1], p, &n), CHECK(f != NULL), free(f);
        snprintf(p, sizeof p, "%s/R%s.LVL", t[i].folder, t[i].level + 1), f = n2track_read_game(argv[1], p, &n), CHECK(f != NULL), free(f);
    }
    printf("%d tracks\n", nt), line("tracks, also the other way round");
    arcade_init(&a), arcade_init(&b);
    CHECK(!arcade_new(&a, "Same", NULL, t, nt, m, nm, 99) && !arcade_new(&b, "Same", NULL, t, nt, m, nm, 99) && !memcmp(&a, &b, sizeof a));
    CHECK(arcade_new(&a, "x", NULL, t, 0, m, nm, 1) && arcade_new(&a, "x", NULL, t, nt, m, 0, 1));
    line("the same seed, the same game");
    srand(1), play(games), line("whole games");
    fame(), line("Hall of Fame");
    damaged(games * 4), line("damaged saves");
    n2track_forget();
    if (g_bad) printf("%d faults of %d checks\n", g_bad, g_checks); else printf("%d checks\nall fine\n", g_checks);
    return g_bad != 0;
}
