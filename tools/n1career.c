/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/n1career.c: careers by lot, the shop, saves (whole, cut, damaged), and what is read from the game.
 * n1career [careers] [folder of N.I.C.E. 1 ...]. Prints one line per check; the last one is "all fine" or the number of faults. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/n1career.h"

static int g_faults, g_said;
static void fault(int line, const char *what) { g_faults++; if (g_said++ < 20) printf("  fault, line %d: %s\n", line, what); }
#define CHECK(x) ((x) ? (void)0 : fault(__LINE__, #x))
static unsigned g_rand = 1;
static int dice(int n) { g_rand ^= g_rand << 13, g_rand ^= g_rand >> 17, g_rand ^= g_rand << 5; return (int)(g_rand % (unsigned)n); }
static void done(const char *what, int before) { printf("%-46s %s\n", what, g_faults == before ? "ok" : "FAULTS"); }
static int within(int v, int a, int b) { return v >= a && v <= b; }

static uint8_t *slurp(const char *folder, const char *name, size_t *n)
{
    char path[1024]; FILE *f; uint8_t *b; long l;
    *n = 0, snprintf(path, sizeof path, "%s/%s", folder, name);
    if (!(f = fopen(path, "rb"))) return NULL;
    fseek(f, 0, SEEK_END), l = ftell(f), rewind(f);
    b = l > 0 ? malloc((size_t)l) : NULL;
    if (b) *n = fread(b, 1, (size_t)l, f);
    fclose(f);
    return b;
}
static void book(const n1book *b)
{
    int i, k, t;
    for (i = 0; i < N1C_GOODS; i++) { CHECK(within(b->good[i].clip, 0, 5) && b->good[i].round >= 0); for (k = 0; k < N1C_LEAGUES; k++) CHECK(b->good[i].price[k] > 0 && b->good[i].price[k] <= 1000000); }
    for (i = 0; i < 9; i++) CHECK(b->prize[i / 3][i % 3] > 0);
    for (i = 0; i < N1C_PEOPLE; i++) { CHECK(b->name[i][0] && memchr(b->name[i], 0, 64)); for (k = 0; k < i; k++) CHECK(strcmp(b->name[i], b->name[k])); }
    for (i = 0; i < 2; i++) for (k = 0; k < 3; k++) for (t = 0; t < N1C_TRACKS; t++) CHECK(!b->limit[i][k][t] || within(b->limit[i][k][t], 30000, 300000));
}
static void state(const n1career *c)
{
    int i, k, who[N1C_CARS], seen = 0, grid = 0, faces = 0;
    CHECK(within(c->league, 0, 2) && within(c->at, 0, c->n) && within(c->pieces, 0, N1C_PIECES));
    n1career_order(c, who);
    for (i = 0; i < N1C_CARS; i++) {
        const n1driver *d = &c->car[i];
        CHECK(within(who[i], 0, 7) && !(seen >> who[i] & 1)), seen |= 1 << who[i];
        if (i) CHECK(c->car[who[i - 1]].points >= c->car[who[i]].points);
        CHECK(within(d->place, 1, 8) && !(grid >> d->place & 1)), grid |= 1 << d->place;
        CHECK(d->cash >= 0 && d->points >= 0 && within(d->hurt, 0, 10000) && (d->who < 0) == !i);
        if (i) CHECK(within(d->who, 0, 39) && !(faces >> (d->who / 2) & 1)), faces |= 1 << (d->who / 2);
        for (k = 0; k < N1C_PARTS; k++) CHECK(within(d->part[k], 0, N1C_LEVELS));
        for (k = 0; k < N1C_FITTED; k++) CHECK(within(d->load[k], -1, 5));
        if (c->league == N1C_HELLCAT) CHECK(d->load[0] < 0);
    }
}
static void saves(const n1career *c)
{
    static char a[8192], b[8192], bad[8192]; n1career q, keep; int n = n1career_save(c, a, sizeof a), i, k;
    CHECK(n > 0 && n == (int)strlen(a));
    memset(&q, 0, sizeof q);
    CHECK(n1career_load_file(&q, a));
    CHECK(n1career_save(&q, b, sizeof b) == n && !strcmp(a, b));
    CHECK(!n1career_save(c, b, n));                      /* one letter too small */
    for (i = 0; i < 4; i++) {
        memcpy(bad, a, (size_t)n + 1);
        if (i == 3) bad[dice(n)] = 0; else for (k = dice(4) + 1; k--;) bad[dice(n)] = (char)(i ? "0123456789- \n"[dice(13)] : dice(255) + 1);
        keep = q;
        if (n1career_load_file(&q, bad)) { if (q.state != N1C_PLAN) state(&q); q = keep; } else CHECK(!memcmp(&q, &keep, sizeof q));
    }
}
static void grid(const n1career *c, const n1race *r)
{
    int i, seen = 0, k;
    CHECK(within(r->cars, 1, 8) && within(r->laps, 1, 20) && within(r->track, 0, 23) && r->way == 1 && !strncmp(r->scenery, "n2_N1", 5));
    for (i = 0; i < r->cars; i++) {
        const n1start *s = &r->car[i];
        CHECK(within(s->grid, 1, r->cars) && !(seen >> s->grid & 1)), seen |= 1 << s->grid;
        CHECK(s->power > .4f && s->power < 1.6f && s->brakes >= 1 && s->grip >= 1 && s->body > .7f && s->stiff >= 1 && s->hurt >= 0 && s->hurt <= 100);
        CHECK((s->car == 0) == !i && (i == 0) == !s->name[0] && within(s->face, -1, 19) && within(s->paint, 0, 22));
        for (k = 0; k < N1C_FITTED; k++) CHECK(s->load[k] <= (r->kind == N1C_TEST ? 5 : c->car[s->car].load[k]));
        if (!(c->arms & 2)) CHECK(s->load[N1C_ROCKETS - N1C_NITRO] < 0 && s->load[N1C_GUN - N1C_NITRO] < 0);
    }
}
static void drive(const n1race *r, n1drive *d, int skill)
{
    int i, k, order[8]; float hurt;
    memset(d, 0, sizeof *d);
    for (i = 0; i < r->cars; i++) order[i] = i;
    for (i = r->cars - 1; i > 0; i--) { k = dice(i + 1); { const int t = order[i]; order[i] = order[k], order[k] = t; } }
    if (dice(100) < skill) for (i = 0; i < r->cars; i++) if (!order[i]) order[i] = order[0], order[0] = 0;
    for (i = 0; i < r->cars; i++) d->car[order[i]].place = i + 1;
    for (i = 0; i < r->cars; i++) {
        hurt = r->car[i].hurt + (float)dice(6000) / 100, d->car[i].hurt = hurt > 100 ? 100 : hurt, d->car[i].out = hurt >= 100, d->car[i].lap = dice(20) ? 60 + (float)dice(60000) / 1000 : 0;
        for (k = 0; k < N1C_FITTED; k++) d->car[i].load[k] = r->car[i].load[k] > 0 ? dice(r->car[i].load[k] + 1) : r->car[i].load[k];
    }
    d->left = !dice(25);
    if (!dice(50)) for (i = 0; i < 8; i++) d->car[i].place = dice(2000) - 500, d->car[i].lap = dice(2) ? NAN : -1, d->car[i].hurt = dice(2) ? NAN : 1e30f, d->car[i].load[dice(N1C_FITTED)] = dice(2) ? 1 << 30 : -9;     /* nonsense */
}
static void shopping(n1career *c, const n1book *b)
{
    int n = dice(8), g, cash, price;
    while (n--) {
        g = dice(N1C_GOODS + 2) - 1, cash = c->car[0].cash;
        switch (dice(6)) {
        case 0: case 1: price = n1career_price(c, b, g); if (n1career_buy(c, b, g)) CHECK(price > 0 && c->car[0].cash == cash - price); else CHECK(c->car[0].cash == cash && (!price || price > cash)); break;
        case 2: if (!dice(4)) { price = n1career_worth(c, b, g); if (n1career_sell(c, b, g)) CHECK(c->car[0].cash == cash + price && !n1career_sell(c, b, g)); else CHECK(!price); } break;
        case 3: if (n1career_load(c, b, g)) CHECK(c->car[0].cash == cash - b->good[g].round); break;
        case 4: price = n1career_mend_cost(c, b, 10); if (n1career_mend(c, b, 10)) CHECK(c->car[0].cash == cash - price); break;
        default: price = n1career_overhaul_cost(c, b); if (n1career_overhaul(c, b)) CHECK(c->car[0].cash == cash - price && !c->car[0].hurt && !n1career_load_cost(c, b)); else CHECK(price > cash || c->state != N1C_SEASON);
        }
        state(c);
    }
}
static int g_seasons, g_races, g_duels, g_won, g_tries, g_ups, g_ends, g_puzzles;
static void career(const n1book *b, int seed)
{
    n1career c, twin; n1race r, r2; n1drive d; n1verdict v; int i, seasons = 0, steps = 0; const int skill = dice(101);
    n1career_new(&c), c.league = dice(3), c.plan = dice(N1C_PLANS), c.strength = dice(3), c.laps = 5 + dice(16), c.arms = dice(4), c.fierce = dice(2), c.paint = dice(23);
    if (c.plan == N1C_OWN) { const int n = 3 + dice(12); for (i = 0; i < n; i++) CHECK(n1career_add(&c, dice(N1C_TRACKS), dice(3)) == (i < N1C_RACES)); }
    saves(&c);
    CHECK(!n1career_next(&c, b, &r) && !n1career_offers(&c));
    CHECK(n1career_begin(&c, seed)), CHECK(!n1career_begin(&c, seed)), state(&c);
    while (c.state != N1C_DONE && seasons < 4 && steps++ < 400) {
        if (c.state == N1C_OVER) {
            const int can = n1career_offers(&c); int what;
            CHECK(can & N1C_STAY); CHECK(!n1career_choose(&c, b, 16) && !n1career_choose(&c, b, 0) && !n1career_choose(&c, b, 3));
            what = can & N1C_UP ? N1C_UP : can & N1C_TRY ? N1C_TRY : can & N1C_END && dice(2) ? N1C_END : N1C_STAY;
            { const int score = n1career_score(&c, b), league = c.league; CHECK(n1career_choose(&c, b, what)); if (what != N1C_TRY) CHECK(c.score == score); if (what == N1C_UP) CHECK(c.league == league + 1), g_ups++; if (what == N1C_END) g_ends++; }
            seasons++, g_seasons++, saves(&c);
            continue;
        }
        if (c.state == N1C_SEASON) {
            shopping(&c, b);
            if (dice(3) == 0) { const int rival = 1 + dice(7), cash = dice(2), bet = dice(cash ? 3000 : 12);
                if (n1career_duel(&c, b, rival, bet, cash, dice(30), &r)) {
                    const int mine = c.car[0].cash, points = c.car[0].points + c.car[rival].points;
                    CHECK(r.cars == 2 && !r.night), grid(&c, &r), drive(&r, &d, skill), n1career_settle(&c, b, &r, &d, &v), g_duels++;
                    if (cash) CHECK(c.car[0].cash == mine + v.bet); else CHECK(c.car[0].points + c.car[rival].points == points);
                    state(&c);
                } else CHECK(!n1career_dares(&c, rival, bet, cash)); }
            if (!dice(6) && n1career_test(&c, b, dice(24), dice(2), dice(2), &r)) grid(&c, &r), drive(&r, &d, 0), twin = c, n1career_settle(&c, b, &r, &d, &v), CHECK(!memcmp(&twin, &c, sizeof c));
        }
        CHECK(n1career_next(&c, b, &r)), twin = c, CHECK(n1career_next(&c, b, &r2) && !memcmp(&r, &r2, sizeof r) && !memcmp(&twin, &c, sizeof c));
        if (!c.at) CHECK(r.car[0].grid == 1);
        if (r.kind == N1C_LEAGUE && c.at) CHECK(r.car[0].grid == c.race[c.at - 1].place);
        if (!dice(10)) n1career_again(&r), CHECK(r.car[0].grid == r.cars);
        grid(&c, &r), drive(&r, &d, skill);
        if (r.kind == N1C_LIMIT) {
            const int league = c.league; CHECK(r.cars == 3 && r.limit == b->limit[c.league][c.strength][r.track]);
            n1career_settle(&c, b, &r, &d, &v), CHECK(c.league == league + v.won && c.state == N1C_SEASON), g_tries++, g_won += v.won;
        } else {
            int points = c.car[0].points, sum = 0, before = 0, at = c.at; const int cash = c.car[0].cash;
            CHECK(r.cars == 8); for (i = 0; i < 8; i++) before += c.car[i].points;
            n1career_settle(&c, b, &r, &d, &v), g_races++, g_puzzles += v.puzzle > 0;
            for (i = 0; i < 8; i++) sum += c.car[i].points;
            CHECK(sum == before + 26 + (v.fast != 0) && c.at == at + 1 && c.car[0].points == points + v.points);
            CHECK(c.car[0].cash == cash + v.prize + v.fee + v.fast + v.puzzle + v.season_prize && v.over == (c.state == N1C_OVER));
            twin = c, n1career_settle(&c, b, &r, &d, &v); if (twin.state == N1C_OVER) CHECK(!memcmp(&twin, &c, sizeof c)); else c = twin;
        }
        state(&c);
        if (!dice(4)) saves(&c);
    }
}
static void files(const char *folder)
{
    size_t n = 0, m = 0, k; uint8_t *e = slurp(folder, "niceaio.exe", &n), *t = slurp(folder, "nr2.txt", &m), *x; n1book b; int i, from, before = g_faults, times = 0, get;
    if (!e) e = slurp(folder, "nice1.exe", &n);
    if (!e) { printf("no program in the folder: skipped\n"); free(t); return; }
    from = n1book_read(&b, e, n, t, m), book(&b);
    for (i = 0; i < 2 * 3 * N1C_TRACKS; i++) times += b.limit[i / 72][i / N1C_TRACKS % 3][i % N1C_TRACKS] > 0;
    printf("read: prices %d, prizes %d, times %d (%d), names %d\n", from & 1, from >> 1 & 1, from >> 2 & 1, times, from >> 3 & 1);
    CHECK(from == 15);
    for (i = 0; i < 300; i++) career(&b, i);
    if ((x = malloc(n))) for (i = 0; i < 12; i++) {      /* cut, and bytes changed */
        const size_t part = i % 3 ? n : (size_t)dice((int)n) + 1; uint8_t *y;
        memcpy(x, e, n); if (i % 3 == 1) for (get = 0; get < 2000; get++) x[dice((int)n)] = (uint8_t)dice(256); else if (i % 3 == 2) for (get = 0; get < 100000; get++) x[dice((int)n)] = (uint8_t)dice(256);
        y = malloc(part); if (y) { memcpy(y, x, part), n1book_read(&b, y, part, t, m), book(&b); free(y); }
        if (t && m && (y = malloc(m))) { memcpy(y, t, m); for (get = 0; get < (i < 6 ? 3 : 500); get++) y[dice((int)m)] = (uint8_t)dice(256); k = i % 2 ? m : (size_t)dice((int)m) + 1; { uint8_t *z = malloc(k); if (z) memcpy(z, y, k), n1book_read(&b, e, n, z, k), book(&b), free(z); } free(y); }
    }
    free(x), free(e), free(t), done("files of the game, whole, cut, damaged", before);
}
int main(int argc, char **argv)
{
    const int n = argc > 1 ? atoi(argv[1]) : 3000; int i, before = 0; n1book b; uint8_t junk[4096];
    n1book_new(&b), book(&b), CHECK(!n1book_read(&b, NULL, 0, NULL, 0)), CHECK(!n1book_read(&b, junk, 0, junk, 0));
    for (i = 0; i < (int)sizeof junk; i++) junk[i] = (uint8_t)dice(256);
    CHECK(!n1book_read(&b, junk, sizeof junk, junk, sizeof junk)), done("own prices and names", before), before = g_faults;
    for (i = 0; i < n; i++) career(&b, i * 7919);
    printf("%d careers: %d seasons, %d races, %d duels, %d up, %d qualifications (%d won), %d puzzles, %d ended\n", n, g_seasons, g_races, g_duels, g_ups, g_tries, g_won, g_puzzles, g_ends);
    done("careers by lot, shop, saves", before);
    for (i = 2; i < argc; i++) files(argv[i]);
    if (g_faults) printf("%d faults\n", g_faults); else printf("all fine\n");
    return g_faults != 0;
}
