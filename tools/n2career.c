/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - plays careers of N.I.C.E. 2 by lot: does the money add up with the account, do points only grow in a season, are there eight drivers,
 * does the save text give the same career, do damaged texts and a damaged nice_2.dat do no harm?
 *   n2career <folder of N.I.C.E. 2> [scratch folder] [careers]
 *   build: gcc -Isrc tools/n2career.c src/n2career.c src/n2track.c src/wr2.c src/films.c $(pkg-config --cflags --libs sdl3) -lm
 *   (tables.c is taken in below) */
#define _CRT_SECURE_NO_WARNINGS
#include "../src/tables.c"
#include "../src/n2career.h"
#include "../src/n2track.h"
#include "../src/films.h"

static int g_bad;
#define CHECK(c) ((void)((c) || (g_bad++ < 40 && printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c))))
static unsigned g_r = 12345;
static int rnd(int n) { g_r = g_r * 1103515245u + 12345u; return (int)((g_r >> 8) % (unsigned)(n > 0 ? n : 1)); }
static void line(const char *what, int before) { printf("%-64s %s\n", what, g_bad == before ? "ok" : "FAULTS"); }

static char g_lv[64][24], g_cr[64][32];
static const char *g_lvp[64], *g_crp[64];
static int g_nlv, g_ncr;
static struct { int done[4], kinds[4], bought, used, sold, tuned, repaired, armed, signed_, seasons, keys12, ko_out, refused; } g_n;

static double sv_of(const char *name) { const int r = table_find("SV", "VarName", name); char s[30]; table_text("SV", r, "StringWert", s, sizeof s); return table_number("SV", r, s[0] ? "StringWert" : "StandardWert"); }
static int there(const char *game, char *name)            /* a film a table names: 1 = it is in the game */
{
    char full[600], *s;
    for (s = name; *s; s++) if (*s == '\\') *s = '/';
    if (films_file(game, name, full, sizeof full)) return 1;
    printf("  missing: %s\n", name), CHECK(!"film");
    return 0;
}
static void same_again(const n2career *c)
{
    static char a[N2C_SAVE], b[N2C_SAVE];
    static n2career q;
    const int n = n2career_save(c, a, sizeof a);
    CHECK(n > 0);
    memset(&q, 0, sizeof q), q.adapt = c->adapt, q.paid_repair = c->paid_repair;
    if (!n2career_load(&q, a)) { CHECK(!"load"); return; }
    CHECK(n2career_save(&q, b, sizeof b) == n && !strcmp(a, b));
    CHECK(!memcmp(&q, c, sizeof q));
    if (memcmp(&q, c, sizeof q) && g_bad < 8) { size_t i = 0; while (((char *)&q)[i] == ((const char *)c)[i]) i++; printf("differs at %zu of %zu: class0 %zu car %zu item %zu book %zu used %zu news %zu clip %zu\n%s\n---\n%s\n", i, sizeof q, offsetof(n2career, c), offsetof(n2career, car), offsetof(n2career, item), offsetof(n2career, book), offsetof(n2career, used), offsetof(n2career, news), offsetof(n2career, clip), strcmp(a, b) ? a : "", strcmp(a, b) ? b : ""); }
    CHECK(!n2career_save(c, b, n));                       /* no room: 0 */
}

static void invariants(const n2career *was, const n2career *c)
{
    int i, k, moved = c->booked - was->booked, sum = 0;
    CHECK(moved >= 0 && moved <= N2C_BOOK_LINES && c->nbook <= N2C_BOOK_LINES);
    for (i = 0; i < moved && i < c->nbook; i++) sum += c->book[c->nbook - 1 - i].amount;
    CHECK(c->money - was->money == sum);
    CHECK((c->keys & was->keys) == was->keys && n2career_keys(c) <= 12);
    CHECK(c->ncar >= 0 && c->ncar <= N2C_CARS && c->nused >= 0 && c->nused <= N2C_USED);
    for (i = 0; i < 4; i++) CHECK(c->use[i] >= -1 && c->use[i] < c->ncar && (c->use[i] < 0 || n2career_class_of(c->car[c->use[i]].car) == i));
    for (i = 0; i < c->ncar; i++) {
        for (k = 0; k < N2C_PARTS; k++) CHECK(c->car[i].part[k] >= 0 && c->car[i].part[k] <= 5);
        for (k = 0; k < N2C_WEAR; k++) CHECK(c->car[i].wear[k] >= 0 && c->car[i].wear[k] <= 100);
    }
    for (i = 0; i < 3; i++) {
        const n2career_class *l = &c->c[i], *o = &was->c[i];
        CHECK(l->league >= 0 && l->league <= 3 && l->next >= 0 && l->next < n2career_races(c, i));
        CHECK(n2career_left(c, i) >= 1 && n2career_left(c, i) <= 8);
        for (k = 1; k < N2C_DRIVERS; k++) {
            int j;
            CHECK(l->who[k] >= 0 && l->who[k] < n2career_drivers() && l->who[k] != c->driver);
            for (j = 1; j < k; j++) CHECK(l->who[j] != l->who[k]);
            CHECK(l->rival[k][0] && n2career_class_of(l->rival[k]) == i);
        }
        for (k = 0; k < N2C_DRIVERS; k++) if (l->season == o->season) CHECK(l->points[k] >= o->points[k]);
        CHECK(n2career_standing(c, i, 0) >= 1 && n2career_standing(c, i, 0) <= 8);
    }
    for (i = 0; i < 24; i++) CHECK(!c->set[i / 8][i % 8] || c->item[c->set[i / 8][i % 8] - 1] > 0);
}

static void drive(n2career *c, int event)
{
    n2career_choice ch;
    n2career_task t, u;
    n2career_result r;
    static char text[N2C_SAVE];
    static n2career q, before;
    int i, k, left, who[N2C_DRIVERS];
    memset(&ch, 0, sizeof ch), memset(&r, 0, sizeof r);
    ch.event = event, ch.laps = 1 + rnd(12), ch.track = 1 + rnd(4), ch.weather = rnd(8), ch.weapons = rnd(2), ch.hunter = rnd(2);
    snprintf(ch.level, sizeof ch.level, "%s", g_lv[rnd(g_nlv)]), snprintf(ch.car, sizeof ch.car, "%s", g_cr[rnd(g_ncr)]);
    if (!n2career_task_make(c, &ch, &t)) { g_n.refused++; return; }
    CHECK(n2career_task_make(c, &ch, &u) && !memcmp(&t, &u, sizeof t));
    CHECK(t.ncars >= 1 && t.ncars <= 8 && t.track >= 1 && t.track <= 4 && !strncmp(t.scenery, "n2_", 3) && t.car[0].car[0]);
    for (i = 0; i < t.ncars; i++) {
        CHECK(t.car[i].car[0] && t.car[i].grid >= 1 && t.car[i].grid <= t.ncars && (event == N2C_TEST || t.car[i].strength >= (i ? 1 : 0)));
        for (k = 0; k < i; k++) CHECK(t.car[i].grid != t.car[k].grid);
        for (k = 0; k < N2C_ITEMS; k++) CHECK(t.load[i][k] >= -1 && t.load[i][k] < 999);
    }
    if (event == N2C_TEST) return;
    CHECK(n2career_save(c, text, sizeof text) > 0);       /* the program may start anew between */
    memset(&q, 0, sizeof q), q.adapt = c->adapt, q.paid_repair = c->paid_repair;
    CHECK(n2career_load(&q, text) && n2career_task_make(&q, &ch, &u) && !memcmp(&t, &u, sizeof t));
    for (i = 0; i < t.ncars; i++) who[i] = i + 1;
    for (i = t.ncars - 1; i > 0; i--) k = rnd(i + 1), left = who[i], who[i] = who[k], who[k] = left;
    for (i = 0; i < t.ncars; i++) r.place[i] = who[i];
    if (!rnd(3)) { for (i = 0; i < t.ncars; i++) if (r.place[i] == 1) r.place[i] = r.place[0]; r.place[0] = 1; }      /* a good driver */
    r.laps = t.laps, r.lap_points = rnd(t.laps * t.ncars + 1), r.out = rnd(8) ? 0 : 1 + rnd(2), r.km = rnd(200), r.won = rnd(2);
    for (i = 0; i < N2C_WEAR; i++) r.wear[i] = rnd(4) ? t.wear[i] : rnd(101);
    for (i = 0; i < N2C_ITEMS; i++) r.ammo[i] = t.load[0][i] > 0 ? rnd(t.load[0][i] + 1) : -1;
    before = *c;
    CHECK(n2career_done(c, &t, &r));
    if (event == N2C_CHAMPIONSHIP) g_n.seasons += c->ended, g_n.ko_out += c->ended && before.c[t.cls].ko & N2C_KO;
    g_n.done[event]++, g_n.kinds[t.kind]++;
    q = *c;
    CHECK(!n2career_done(c, &t, &r) && !memcmp(&q, c, sizeof q));        /* once only */
}

static void turn(n2career *c)                             /* one thing a player does */
{
    static n2career was;
    char path[64], words[160];
    n2career_item it;
    int i, what = rnd(40), car = c->ncar ? rnd(c->ncar) : 0, money, done;
    const char *code = g_cr[rnd(g_ncr)];
    was = *c, money = c->money;
    if (what < 12) drive(c, N2C_CHAMPIONSHIP);
    else if (what < 15) drive(c, N2C_SERIES);
    else if (what < 19) drive(c, N2C_SPECIAL);
    else if (what == 19) { n2career_look(c, rnd(3)); if (!n2career_mine(c)) for (i = 0; i < 20 && !n2career_buy(c, g_cr[rnd(g_ncr)], rnd(8)); i++) ; }
    else if (what == 20) { done = n2career_buy(c, code, rnd(8)); g_n.bought += done; if (done) CHECK(c->money == money - n2career_price(code)); }
    else if (what == 21) { if (n2career_used_count(c, code)) g_n.used += n2career_buy_used(c, code, 0); }
    else if (what == 22) n2career_hire(c, code, 0);
    else if (what == 23) { if (c->ncar > 1 && !rnd(3)) { const int worth = n2career_worth(&c->car[car]); g_n.sold += done = n2career_sell(c, car); CHECK(!done || c->money == money + worth); } }
    else if (what == 24) { if (c->ncar) { done = n2career_tune(c, car, rnd(N2C_PARTS)); g_n.tuned += done; } }
    else if (what == 25) { if (c->ncar && !rnd(3)) n2career_tune_set(c, car); if (c->ncar && !rnd(4)) n2career_nitro(c, car); }
    else if (what == 26) { if (c->ncar) { const int cost = n2career_repair_cost(&c->car[car]); g_n.repaired += done = n2career_repair(c, car); CHECK(!done || c->money == money - cost); } }
    else if (what == 27) { i = rnd(N2C_ITEMS); g_n.armed += n2career_arm(c, i); if (n2career_goods(i, &it)) CHECK(c->item[i] <= it.full + 1 || c->item[i] <= 100); }
    else if (what == 28) n2career_set_next(c, rnd(3), rnd(8)), n2career_set_active(c, rnd(3));
    else if (what == 29) g_n.signed_ += n2career_sign(c, rnd(n2career_sponsors()));
    else if (what == 30) n2career_mode(c, rnd(4));
    else if (what == 31) n2career_choose_driver(c, rnd(n2career_drivers()));
    else if (what == 32) { if (!rnd(8)) g_n.seasons += n2career_season_end(c); }
    else if (what == 33) { if (n2career_test_drive(c, code)) { CHECK(c->money == money - n2career_fee(code)); drive(c, N2C_TEST); } }
    else if (what == 34) { if (!rnd(20)) n2career_cheat(c, rnd(5)); }
    else if (what == 35) n2career_use(c, car);
    else drive(c, N2C_CHAMPIONSHIP);
    for (i = 0; i < c->nnews; i++) { n2career_news_text(c, &c->news[i], words, sizeof words); CHECK(words[0]); }
    while (n2career_clip_next(c, path, sizeof path)) CHECK(path[0] && !strchr(path, '\\') && !strstr(path, ".."));
    invariants(&was, c);
}

static void use_all(n2career *c)                          /* after a damaged text or table: nothing may crash */
{
    int i, k;
    char path[64], words[160], name[40];
    n2career_item it;
    n2career_sponsor s;
    for (i = 0; i < 60; i++) {
        n2career_choice ch;
        n2career_task t;
        n2career_result r;
        memset(&ch, 0, sizeof ch), memset(&r, 0, sizeof r);
        ch.event = rnd(5), ch.laps = rnd(200) - 3, ch.track = rnd(9), snprintf(ch.level, sizeof ch.level, "%s", g_lv[rnd(g_nlv)]), snprintf(ch.car, sizeof ch.car, "%s", g_cr[rnd(g_ncr)]);
        if (n2career_task_make(c, &ch, &t)) {
            for (k = 0; k < 8; k++) r.place[k] = rnd(12) - 2;
            r.lap_points = rnd(100000), r.laps = rnd(100), r.out = rnd(3), r.km = rnd(1000);
            n2career_done(c, &t, &r);
        }
        n2career_buy(c, g_cr[rnd(g_ncr)], 0), n2career_used_count(c, g_cr[0]), n2career_buy_used(c, g_cr[rnd(g_ncr)], rnd(2)), n2career_hire(c, g_cr[rnd(g_ncr)], 0);
        if (c->ncar) k = rnd(c->ncar), n2career_tune(c, k, rnd(5)), n2career_tune_set(c, k), n2career_nitro(c, k), n2career_repair(c, k), n2career_worth(&c->car[k]), rnd(4) ? 0 : n2career_sell(c, k);
        n2career_arm(c, rnd(22)), n2career_goods(rnd(22), &it), n2career_set_next(c, rnd(3), rnd(8)), n2career_sign(c, rnd(8)), n2career_offer(rnd(10), rnd(3), &s);
        n2career_look(c, rnd(3)), n2career_mode(c, rnd(4)), n2career_special(c, name, sizeof name, &k, NULL, NULL), n2career_pot(c, g_lv[rnd(g_nlv)], rnd(6), rnd(100), rnd(2));
        if (!rnd(20)) n2career_season_end(c);
        for (k = 0; k < c->nnews; k++) n2career_news_text(c, &c->news[k], words, sizeof words);
        while (n2career_clip_next(c, path, sizeof path)) ;
    }
}

static int exists(const char *folder, const char *name) { char p[600]; int n; uint8_t *b; snprintf(p, sizeof p, "%s/%s", folder, name); b = wr2_load_file(p, &n); free(b); return b != NULL; }

int main(int argc, char **argv)
{
    static n2career c, q, was;
    static char text[N2C_SAVE], hurt[N2C_SAVE];
    static n2track_entry entry_[64];
    const char *game = argc > 1 ? argv[1] : NULL, *scratch = argc > 2 ? argv[2] : "local/n2c_tmp";
    const int careers = argc > 3 ? atoi(argv[3]) : 30;
    int i, k, m, at, total = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!game || !tables_load(game)) { printf("no nice_2.dat: give the folder of N.I.C.E. 2\n"); return 2; }

    at = g_bad;
    CHECK(table_rows("SV") > 0 && table_rows("AutoDB") > 0 && table_rows("EddiDB") > 0 && table_rows("Sponsoren") > 0 && table_rows("FahrerDB") >= 8);
    CHECK(!table_rows("nothing") && table_find("SV", "VarName", "STARTKAPITAL") >= 0 && table_find("SV", "VarName", "startkapital") >= 0);
    CHECK(sv_of("STARTKAPITAL") > 0 && sv_of("FAKTORMEISTER") > sv_of("FAKTORROOKIE") && sv_of("FAKTORAMATEUR") > 1 && sv_of("FAKTORAMATEUR") < 2);      /* decimal comma */
    for (i = 0, k = 0; i < table_rows("FahrerDB"); i++) {
        char s[64];
        const unsigned char *p;
        table_text("FahrerDB", i, "Nachname", s, sizeof s);
        for (p = (const unsigned char *)s; *p; p++) if (*p >= 0x80) { CHECK(*p >= 0xc2 && (p[1] & 0xc0) == 0x80); while ((p[1] & 0xc0) == 0x80) p++; k++; }
        table_text("FahrerDB", i, "Nachname", s, 3), CHECK(strlen(s) < 3);
    }
    CHECK(k > 0);
    line("tables: rows, decimal comma, UTF-8", at);

    g_nlv = n2track_list(game, entry_, 64);
    for (i = 0; i < g_nlv; i++) snprintf(g_lv[i], sizeof g_lv[i], "%.23s", entry_[i].level), g_lvp[i] = g_lv[i];
    for (i = 0; i < table_rows("AutoDB") && g_ncr < 64; i++) {
        char s[32], p[80];
        table_text("AutoDB", i, "InternerAutoname", s, sizeof s);
        snprintf(p, sizeof p, "Autos/%s/%s.SYN", s, s);
        if (exists(game, p)) snprintf(g_cr[g_ncr], sizeof g_cr[0], "%s", s), g_crp[g_ncr] = g_cr[g_ncr], g_ncr++;
    }
    at = g_bad;
    CHECK(g_nlv >= 20 && g_ncr >= 30);
    CHECK(n2career_world(g_lvp, g_nlv, g_crp, g_ncr));
    for (i = 0, k = 0; i < g_nlv; i++) k += table_find("StreckenDB", "RealNameEngine", g_lv[i]) >= 0;
    line("installed tracks and cars", at);
    printf("  %d tracks (%d in StreckenDB), %d cars of AutoDB\n", g_nlv, k, g_ncr);
    if (g_bad) return 1;

    at = g_bad;
    for (m = 0; m < careers; m++) {
        memset(&c, 0, sizeof c), c.adapt = m & 1, c.paid_repair = m >> 1 & 1;
        CHECK(n2career_new(&c, 4 + rnd(13), rnd(29), rnd(4), rnd(4), (unsigned)rnd(1000000000)));
        same_again(&c);
        for (k = 0; k < 3; k++) { n2career_look(&c, k); for (i = 0; i < 200 && !n2career_mine(&c); i++) { was = c; n2career_buy(&c, g_cr[rnd(g_ncr)], rnd(8)); invariants(&was, &c); } }
        if (m % 3 == 0) for (k = 0; k < 5; k++) { was = c; n2career_cheat(&c, N2C_HILDEGARD); invariants(&was, &c); }
        for (k = 0; k < 400; k++, total++) {
            turn(&c);
            if (k % 23 == 0) same_again(&c);
            if (g_bad > 20) break;
        }
        same_again(&c);
        g_n.keys12 += n2career_keys(&c) == 12;
    }
    line("careers by lot: money = account, 8 drivers, points, leagues, save", at);
    printf("  %d careers, %d actions; championship %d, series %d, special %d; kinds normal %d knock-out %d fox %d death %d\n",
           careers, total, g_n.done[0], g_n.done[1], g_n.done[2], g_n.kinds[0], g_n.kinds[1], g_n.kinds[2], g_n.kinds[3]);
    printf("  bought %d, used %d, sold %d, parts %d, repairs %d, weapons %d, contracts %d, seasons ended %d (knock-out %d), refused tasks %d\n",
           g_n.bought, g_n.used, g_n.sold, g_n.tuned, g_n.repaired, g_n.armed, g_n.signed_, g_n.seasons, g_n.ko_out, g_n.refused);

    at = g_bad;                                           /* films: each moment its own, and every name is in the game */
    {
        static const char *const asked[] = {"keinFahrzeug", "SpielNeustart", "SaisonBeenden", "SaisonEnde", "DankeEddi", "keinMoos", "Probefahrt", "KOGameOver", "LigaAufstieg", "LigaErhalt", "LigaAbstieg", "PremMeister", "ClassMeister", "BonsMeister"};
        static const char *const group[] = {"Spielstart", "SpStartMSchaft", "Wrecked", "RAbbruch", "Sieger1", "Sieger2", "Sieger3", "Looser", "RPlatz1", "RPlatz2", "RPlatz3", "RPlatz45", "RPlatz67", "RPlatz8", "MSchaftPlatz1", "MSchaftPlatz23", "MSchaftPlatz456", "MSchaftPlatz78", "KeyRookie", "KeyAmateur", "KeyProfi", "KeyMeister", "KeinLigaAufstieg", "Spielziel", "KlassenMeister", "DankeEddi"};
        char p[128], full[600], name[128], g_[64];
        int n = 0, rows = table_rows("EddiDB"), have;
        memset(&c, 0, sizeof c);
#define ONE(file) (c.nclip == 1 && n2career_clip_next(&c, p, sizeof p) && films_file(game, p, full, sizeof full) && (!(file) || strstr(p, file)))
#define THERE(f) (n += there(game, f))
        for (i = 0; i < (int)(sizeof asked / sizeof *asked); i++) { c.nclip = 0, n2career_ask(&c, asked[i]), CHECK(ONE(NULL)); }
        for (i = 0; i < n2career_drivers(); i++) { c.nclip = 0, n2career_driver_clip(&c, i), CHECK(ONE("fahrer")); }
        for (i = 0; i < 40; i++) { const unsigned seed = c.seed; c.nclip = 0, n2career_greet(&c, (unsigned)i), CHECK(ONE("spstar") && c.seed == seed); }
        for (i = 0; i < (int)(sizeof group / sizeof *group); i++) {
            for (have = 0, k = 0; k < rows; k++) { table_text("EddiDB", k, "AVIGruppe", g_, sizeof g_); if (!strcmp(g_, group[i])) table_text("EddiDB", k, "AVIDateiname", name, sizeof name), THERE(name), have++; }
            CHECK(have);
        }
        for (i = 0; i < table_rows("Requester"); i++) { table_text("Requester", i, "EddiAVIs", name, sizeof name); if (name[0]) THERE(name); }
        for (i = 0; i < table_rows("FahrerDB"); i++) { table_text("FahrerDB", i, "EddiAVI", name, sizeof name); if (name[0]) THERE(name); }
        /* a season to its end asks the question and then tells the place; a new career begins with its clip */
        memset(&c, 0, sizeof c), CHECK(n2career_new(&c, 4, 0, 0, 0, 3)), CHECK(c.nclip == 1 && !strcmp(c.clip[0], "SpStartMSchaft"));
        for (i = 0; i < 500 && !n2career_mine(&c); i++) n2career_cheat(&c, N2C_HILDEGARD), n2career_buy(&c, g_cr[rnd(g_ncr)], 0);
        for (i = 0; i < 4; i++) {
            n2career_choice ch; n2career_task t; n2career_result r;
            memset(&ch, 0, sizeof ch), memset(&r, 0, sizeof r), ch.laps = 3;
            CHECK(n2career_task_make(&c, &ch, &t));
            for (k = 0; k < t.ncars; k++) r.place[k] = k + 1;
            r.lap_points = 24, c.nclip = 0, CHECK(n2career_done(&c, &t, &r));
        }
        for (i = 0, k = 0; i < c.nclip; i++) if (strstr(c.clip[i], "willis05")) k = i + 1;
        CHECK(k && k < c.nclip && !strcmp(c.clip[k], "MSchaftPlatz1"));
        same_again(&c);
#undef ONE
#undef THERE
        line("films: each moment its own, all in the game", at);
        printf("  %d names of the tables found\n", n);
    }

    at = g_bad;                                           /* to the end of the game: always first */
    memset(&c, 0, sizeof c), n2career_new(&c, 8, 0, 0, 0, 7);
    for (k = 0; k < 3; k++) { n2career_look(&c, k); for (i = 0; i < 500 && c.use[k] < 0; i++) { n2career_cheat(&c, N2C_HILDEGARD); n2career_buy(&c, g_cr[rnd(g_ncr)], 0); } }
    for (m = 0; m < 3 * 4 * 8; m++) {
        n2career_choice ch;
        n2career_task t;
        n2career_result r;
        memset(&ch, 0, sizeof ch), memset(&r, 0, sizeof r), ch.laps = 3, n2career_look(&c, m / 32);
        was = c;
        if (!n2career_task_make(&c, &ch, &t)) { printf("no task at race %d, class %d, car %d, next %d\n", m, c.cls, c.use[c.cls], c.c[c.cls].next); CHECK(!"task"); break; }
        for (i = 0; i < t.ncars; i++) r.place[i] = i + 1;
        r.lap_points = 3 * 8;
        CHECK(n2career_done(&c, &t, &r));
        invariants(&was, &c);
    }
    CHECK(n2career_keys(&c) == 12 && c.c[0].league == 3 && c.tally[N2C_TALLY_TITLES] == 12);
    line("twelve seasons won: twelve keys", at);

    at = g_bad;
    memset(&c, 0, sizeof c), n2career_new(&c, 8, 1, 3, 1, 99);
    for (k = 0; k < 600; k++) turn(&c);
    {
        const int n = n2career_save(&c, text, sizeof text);
        int loaded = 0;
        CHECK(n > 0);
        for (i = 0; i < 4000; i++) {
            memcpy(hurt, text, (size_t)n + 1);
            for (m = 1 + rnd(8); m > 0; m--) {
                const int p = rnd(n);
                if (rnd(2)) hurt[p] = (char)(1 + rnd(255)); else { static const char *d = "-9999999999 \n"; int j; for (j = 0; d[j] && p + j < n; j++) hurt[p + j] = d[j]; }
            }
            if (!rnd(5)) hurt[rnd(n)] = 0;
            memset(&q, 0, sizeof q), q.money = 4711;
            if (n2career_load(&q, hurt)) { loaded++; if (i < 250) use_all(&q); }
            else CHECK(q.money == 4711 && !q.on);
        }
        CHECK(!n2career_load(&q, NULL) && !n2career_load(&q, "") && !n2career_load(&q, "openwr2ce n2career 1\nend\n"));
        line("damaged save texts", at);
        printf("  4000 texts of %d bytes, %d loaded\n", n, loaded);
    }

    at = g_bad;
    {
        char path[600], out[600];
        int n = 0, loads = 0, careers_ = 0;
        uint8_t *raw, *plain_, *d;
        size_t size = 0;
        FILE *f;
        snprintf(path, sizeof path, "%s/nice_2.dat", game), snprintf(out, sizeof out, "%s/nice_2.dat", scratch);
        raw = wr2_load_file(path, &n);
        CHECK(raw != NULL);
        plain_ = raw && n > 15 ? unlzw(raw + 15, (size_t)n - 15, &size) : NULL;
        CHECK(plain_ && size > 1000);
        d = plain_ ? malloc(size > (size_t)n ? size : (size_t)n) : NULL;
        for (i = 0; d && i < 160; i++) {
            const int packed = i % 4 == 0;                /* the file as it is, or unpacked, which the reader takes too */
            size_t len = packed ? (size_t)n : size;
            memcpy(d, packed ? raw : plain_, len);
            if (i % 3 == 0) len = (size_t)rnd((int)len);
            else
                for (m = 1 + rnd(i % 7 ? 40 : 4000); m > 0; m--) {
                    size_t p = (size_t)rnd((int)len);
                    if (!packed && i % 5 == 0) p = 15 + (size_t)rnd(40);                 /* the counts at the head */
                    if (!packed && i % 5 == 1) p = size - 1 - (size_t)rnd((int)size / 2);    /* the tables' pictures */
                    d[p] = (uint8_t)rnd(256);
                }
            if (!(f = fopen(out, "wb"))) { CHECK(!"scratch folder"); break; }
            fwrite(d, 1, len, f), fclose(f);
            if (!tables_load(scratch)) continue;
            loads++;
            if (!n2career_world(g_lvp, g_nlv, g_crp, g_ncr)) continue;
            memset(&c, 0, sizeof c);
            if (n2career_new(&c, 8, 2, rnd(4), rnd(4), (unsigned)i)) careers_++, use_all(&c);
            if (tables_load(game)) { memset(&q, 0, sizeof q); tables_load(scratch); if (n2career_load(&q, text)) use_all(&q); }
        }
        remove(out), free(d), free(plain_), free(raw);
        line("damaged nice_2.dat", at);
        printf("  160 files, %d read, %d careers begun with them\n", loads, careers_);
    }
    tables_free();
    if (g_bad) printf("%d faults\n", g_bad); else printf("all fine\n");
    return g_bad != 0;
}
