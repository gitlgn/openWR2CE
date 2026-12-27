/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the career of N.I.C.E. 2, see n2career.h. From opennice (game/career.c; the set-up of a race and its end from game/main.c). Addresses
 * are those of the original's n2_std.exe (German 1.0.4) as read there. "ours": not in the original; "as opennice": its way where the original's differs
 * or was not read. */
#define _CRT_SECURE_NO_WARNINGS
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "n2career.h"
#include "tables.h"

#define MONEY 1000000000
static char g_level[N2C_WORLD][24], g_cars[N2C_WORLD][32];
static int g_nlevels, g_ncars;

static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int toint(double v) { return v >= MONEY ? MONEY : v <= -MONEY ? -MONEY : v == v ? (int)v : 0; }
static void copy(char *to, size_t size, const char *from) { size_t n = strlen(from); if (n > size - 1) n = size - 1; memset(to, 0, size), memcpy(to, from, n); }
static int same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) if ((*a >= 'a' && *a <= 'z' ? *a - 32 : *a) != (*b >= 'a' && *b <= 'z' ? *b - 32 : *b)) return 0;
    return *a == *b;
}
static int lot_of(unsigned *seed, int n) { *seed = *seed * 1664525u + 1013904223u; return n > 0 ? (int)((*seed >> 8) % (unsigned)n) : 0; }
static int lot(n2career *c, int n) { return lot_of(&c->seed, n); }

/* ---- the player's nice_2.dat ---- */
static int num(const char *table, int row, const char *column, int lo, int hi) { return clampi(toint(table_number(table, row, column)), lo, hi); }
static double constant(const char *name, double most)     /* of the table SV; 0 .. most */
{
    char s[30];
    const int r = table_find("SV", "VarName", name);
    double v;
    table_text("SV", r, "StringWert", s, sizeof s);
    v = table_number("SV", r, s[0] ? "StringWert" : "StandardWert");
    return v < 0 ? 0 : v > most ? most : v;
}
static int sv(const char *name, int fallback) { return table_find("SV", "VarName", name) >= 0 ? (int)constant(name, 1e6) : fallback; }      /* 0x4846e0 */

static int car_row(const char *car) { return table_find("AutoDB", "InternerAutoname", car); }
int n2career_fact(const char *car, const char *column) { return num("AutoDB", car_row(car), column, 0, 10000000); }
int n2career_price(const char *car) { return n2career_fact(car, "Preis"); }
static int klass_of(const char *car) { return num("AutoDB", car_row(car), "Klassenzugehoerigkeit", 0, 99); }
int n2career_class_of(const char *car) { const int k = klass_of(car); return k >= 1 && k <= 3 ? k - 1 : k == 9 ? 3 : -1; }
static const char *world_car(const char *car) { int i; for (i = 0; i < g_ncars; i++) if (same(g_cars[i], car)) return g_cars[i]; return NULL; }
/* installed cars of a class, at most N2C_WORLD */
static int cars_of(int klass, int *list) { int i, n = 0; for (i = 0; i < g_ncars; i++) if (klass_of(g_cars[i]) == klass) list[n++] = i; return n; }

int n2career_world(const char *const *level, int nlevels, const char *const *car, int ncars)
{
    int i, list[N2C_WORLD], some = 0;
    memset(g_level, 0, sizeof g_level), memset(g_cars, 0, sizeof g_cars), g_nlevels = g_ncars = 0;
    for (i = 0; i < nlevels && g_nlevels < N2C_WORLD; i++)
        if (level[i][0] && strlen(level[i]) < sizeof g_level[0] && !strpbrk(level[i], " /\\:.\r\n\t")) copy(g_level[g_nlevels++], sizeof g_level[0], level[i]);
    for (i = 0; i < ncars && g_ncars < N2C_WORLD; i++)
        if (car[i][0] && strlen(car[i]) < sizeof g_cars[0] && !strpbrk(car[i], " /\\:.\r\n\t") && car_row(car[i]) >= 0 && klass_of(car[i]) != 5) copy(g_cars[g_ncars++], sizeof g_cars[0], car[i]);      /* class 5 (bus, funny car) is in no list */
    for (i = 1; i <= 3; i++) some += cars_of(i, list) > 0;
    return g_nlevels > 0 && some == 3 && table_rows("SV") && table_rows("Sponsoren") && table_rows("FahrerDB") >= N2C_DRIVERS && table_rows("EddiDB");
}
static int possible(void) { int i, list[N2C_WORLD], some = 0; for (i = 1; i <= 3; i++) some += cars_of(i, list) > 0; return g_nlevels > 0 && some == 3 && table_rows("SV") && table_rows("FahrerDB") >= N2C_DRIVERS; }

/* ---- news and clips ---- */
static void news(n2career *c, int what, int a, int b)
{
    if (c->nnews < N2C_NEWS) c->news[c->nnews].what = what, c->news[c->nnews].a = a, c->news[c->nnews].b = b, c->nnews++;
}
static void quiet(n2career *c) { memset(c->news, 0, sizeof c->news), c->nnews = 0; }

static int safe_path(const char *s)                       /* relative, stays inside the folder, no blank */
{
    const char *p;
    if (!s[0] || s[0] == '/' || s[0] == '\\' || strstr(s, "..") || strchr(s, ':')) return 0;
    for (p = s; *p; p++) if ((unsigned char)*p <= ' ') return 0;
    return 1;
}
static void clip(n2career *c, const char *s)
{
    if (c->nclip < N2C_CLIPS && strlen(s) < sizeof c->clip[0] && safe_path(s)) copy(c->clip[c->nclip++], sizeof c->clip[0], s);
}
void n2career_clip(n2career *c, const char *group_or_file) { clip(c, group_or_file); }
static void answer(n2career *c, const char *name)         /* Eddi's clip of a message (table Requester) */
{
    char s[64];
    table_text("Requester", table_find("Requester", "Name", name), "EddiAVIs", s, sizeof s);
    if (s[0]) clip(c, s);
}
void n2career_ask(n2career *c, const char *requester) { answer(c, requester); }
void n2career_driver_clip(n2career *c, int driver)
{
    char s[64];
    table_text("FahrerDB", driver, "EddiAVI", s, sizeof s);
    if (s[0]) clip(c, s);
}
void n2career_greet(n2career *c, unsigned which)
{
    char g[64], file[64] = "";
    int i, n = table_rows("EddiDB"), have = 0;
    for (i = 0; i < n; i++) { table_text("EddiDB", i, "AVIGruppe", g, sizeof g); have += !strcmp(g, "Spielstart"); }
    for (i = 0, which %= (unsigned)(have ? have : 1); i < n; i++) {
        table_text("EddiDB", i, "AVIGruppe", g, sizeof g);
        if (!strcmp(g, "Spielstart") && !which--) { table_text("EddiDB", i, "AVIDateiname", file, sizeof file); break; }
    }
    if (file[0]) clip(c, file);
}
int n2career_clip_next(n2career *c, char *path, int size)
{
    while (c->nclip) {
        char name[64], file[64] = "", g[64], *p;
        int i, n = table_rows("EddiDB"), found = 0;
        copy(name, sizeof name, c->clip[0]);
        memmove(c->clip[0], c->clip[1], sizeof c->clip - sizeof c->clip[0]), memset(c->clip[--c->nclip], 0, sizeof c->clip[0]);
        if (strchr(name, '.')) copy(file, sizeof file, name);
        else
            for (i = 0; i < n; i++) {                     /* one of them by lot */
                table_text("EddiDB", i, "AVIGruppe", g, sizeof g);
                if (!strcmp(g, name) && lot(c, ++found) == 0) table_text("EddiDB", i, "AVIDateiname", file, sizeof file);
            }
        for (p = file; *p; p++) if (*p == '\\') *p = '/';
        if (safe_path(file) && size > 0) { snprintf(path, (size_t)size, "%s", file); return 1; }
    }
    return 0;
}
static void place_clip(n2career *c, int p, int out)
{
    char s[16];
    if (out) { clip(c, out == 1 ? "Wrecked" : "RAbbruch"); return; }
    if (lot(c, 2)) snprintf(s, sizeof s, p < 4 ? "RPlatz%d" : p < 6 ? "RPlatz45" : p < 8 ? "RPlatz67" : "RPlatz8", p);
    else snprintf(s, sizeof s, p < 4 ? "Sieger%d" : "Looser", p);
    clip(c, s);
}

/* ---- money ---- */
static void add(n2career *c, int kind, int amount, const char *what)     /* every change of the money, for the account */
{
    n2career_booking *b;
    const long long to = (long long)c->money + amount;
    const int now = to > MONEY ? MONEY : to < -MONEY ? -MONEY : (int)to, moved = (int)((long long)now - c->money);
    if (!moved) return;
    c->money = now;
    if (c->nbook == N2C_BOOK_LINES) memmove(c->book, c->book + 1, sizeof *c->book * (N2C_BOOK_LINES - 1)), c->nbook--;
    b = &c->book[c->nbook++];
    memset(b, 0, sizeof *b);
    b->kind = kind, b->cls = c->cls, b->amount = moved, copy(b->what, sizeof b->what, what);
    c->booked = c->booked < MONEY ? c->booked + 1 : MONEY;
}
static int pay(n2career *c, int sum, int kind, const char *what)
{
    if (!c->on || sum < 0) return 0;
    if (sum > c->money) { answer(c, "keinMoos"); return 0; }
    add(c, kind, -sum, what);
    return 1;
}

static int part_worth(const char *car, int part, int level)     /* 0x48ebe0: (1 + r / 1000) multiplied level times, - 1, x price, cut to whole $ */
{
    static const int rise[7] = {100, 5, 10, 20, 10, -1, 10};     /* 0x5848a8 by the part's number; 6 = nitro */
    const double step = 1.0 - rise[part] * -0.001;
    double f = 1;
    int k;
    for (k = 0; k < level && k < 5; k++) f *= step;
    return toint((f - 1) * n2career_price(car));
}
int n2career_part_cost(const n2career_car *m, int part) { return part >= 0 && part < N2C_PARTS && m->part[part] < 5 ? part_worth(m->car, part, m->part[part] + 1) : 0; }    /* PreisNeu<part> (0x4a2e1d), paid at 0x531db3 */
int n2career_nitro_cost(const n2career_car *m) { return m->nitro ? 0 : part_worth(m->car, 6, 1); }
int n2career_set_cost(const n2career_car *m) { int k, sum = 0; for (k = 0; k < N2C_PARTS; k++) sum += n2career_part_cost(m, k); return sum; }    /* PreisKompSet (0x4a2f44) */
int n2career_repair_cost(const n2career_car *m)           /* 0x48ecf0 */
{
    static const int rate[N2C_WEAR] = {35, 5, 12, 7, 25, 0, 12, 7, 16, 0, 0, 0},      /* 0x5848c0 and the jump table 0x48ee8c, by damage */
                     part[N2C_WEAR] = {N2C_ENGINE, N2C_TYRES, N2C_BRAKES, N2C_SUSPENSION, N2C_BODY, -1, -1, N2C_SUSPENSION, -1, -1, -1, -1};
    static const int item[7] = {0, 1, 2, 4, 3, 8, 6};     /* the total 0x48e0cf: these items, each cut to whole $; 7 is not in it */
    const int price = n2career_price(m->car);
    int k, sum = 0;
    for (k = 0; k < 7; k++) {
        const int i = item[k];
        const double q = (double)20 * rate[i] * clampi(m->wear[i], 0, 100) * 1e-6;       /* RepSatz% (20 unless set) x rate x damage x 1e-6 */
        sum += toint((price + (part[i] >= 0 ? part_worth(m->car, part[i], m->part[part[i]]) : 0)) * q);
    }
    return sum;
}
static int value(const n2career_car *m, int share)        /* 0x48f040 (Verk% 60) and 0x48eed0 (Kauf% 90): whole $ all the way */
{
    int v = n2career_price(m->car), k;
    long long r;
    for (k = 0; k < N2C_PARTS; k++) v += part_worth(m->car, k, m->part[k]);
    v += part_worth(m->car, 6, m->nitro != 0);
    r = (long long)share * v / 100 - (m->km >> 1) - n2career_repair_cost(m);
    return r > 0 && !m->hired ? r > MONEY ? MONEY : (int)r : 0;
}
int n2career_worth(const n2career_car *m) { return value(m, 60); }
int n2career_used_price(const n2career_car *m) { const int r = value(m, 90); return r > 1000 ? r : 1000; }
int n2career_fee(const char *car) { return n2career_price(car) / 100; }           /* 0x48f2f0 (Leihpreis 10 of 1000), 0x52df4c */

static int owned(const n2career *c, int u) { return c->on && u >= 0 && u < c->ncar ? u : -1; }
n2career_car *n2career_mine(n2career *c) { const int u = owned(c, c->use[c->cls]); return u < 0 ? NULL : &c->car[u]; }
n2career_car *n2career_weapon_car(n2career *c) { const int u = owned(c, c->use[3]); return u < 0 ? NULL : &c->car[u]; }

/* ---- the season as it stands ---- */
int n2career_races(const n2career *c, int cls) { return c->c[cls].ko & N2C_KO ? 7 : c->races; }
int n2career_left(const n2career *c, int cls) { int k, n = 0; for (k = 0; k < N2C_DRIVERS; k++) n += !c->c[cls].out[k]; return n; }
int n2career_standing(const n2career *c, int cls, int d)
{
    const n2career_class *l = &c->c[cls];
    int k, s = 1;
    if (l->out[d]) return l->out[d];
    for (k = 0; k < N2C_DRIVERS; k++)
        s += k != d && !l->out[k] && (l->points[k] > l->points[d] || (l->points[k] == l->points[d] && l->grid[k] < l->grid[d]));
    return s;
}
int n2career_keys(const n2career *c) { int i, n = 0; for (i = 0; i < 12; i++) n += c->keys >> i & 1; return n; }
int n2career_drivers(void) { return table_rows("FahrerDB"); }

/* ---- sponsors ---- */
int n2career_sponsors(void) { return table_rows("Sponsoren"); }
void n2career_offer(int n, int cls, n2career_sponsor *s)
{
    /* the table holds the Bonsai amounts; Classic and Premium are them x SPONFAKTCLASSIC / SPONFAKTPREMIUM, whole numbers (0x4c1fd0 .. 0x4c300d) */
    const int f = cls == 2 ? 1 : (int)constant(cls ? "SPONFAKTCLASSIC" : "SPONFAKTPREMIUM", 100);
    memset(s, 0, sizeof *s);
    table_text("Sponsoren", n, "SponsorName", s->name, sizeof s->name);
    table_text("Sponsoren", n, "Slogan", s->slogan, sizeof s->slogan);
    s->basic = num("Sponsoren", n, "Grundpr\xe4mie", 0, 1000000) * f;
    s->win = num("Sponsoren", n, "MSPlatz1Pr\xe4mie", 0, 1000000) * f, s->second = num("Sponsoren", n, "MSPlatz2u3Pr\xe4mie", 0, 1000000) * f;
    s->fourth = num("Sponsoren", n, "MSPlatz4u5Pr\xe4mie", 0, 1000000) * f, s->bonus = num("Sponsoren", n, "Vertragspr\xe4mie", 0, 1000000) * f;
    s->place = num("Sponsoren", n, "Rennplazierung", 0, 8), s->share = num("Sponsoren", n, "Plazierungsh\xe4ufigkeit", 0, 100);
    s->standing = num("Sponsoren", n, "Meisterschaftsplazierung", 0, 8);
}
static void book_sponsor(n2career *c, int kind, int amount) { char s[12]; snprintf(s, sizeof s, "%d", c->sponsor); add(c, kind, amount, s); }
static void basic_pay(n2career *c, int cls)               /* 0x4959a0 from N2Saison (0x466932): when a class's season begins with the contract */
{
    n2career_sponsor o;
    const int was = c->cls;
    if (c->sponsor < 0 || c->use[cls] < 0 || c->c[cls].basic) return;     /* ours: once a season, however often the sponsor is changed before it */
    n2career_offer(c->sponsor, cls, &o);
    c->c[cls].basic = 1, c->cls = cls, book_sponsor(c, N2C_BOOK_SPONSOR, o.basic), c->cls = was;
    news(c, N2C_NEWS_SPONSOR, o.basic, c->sponsor);
}
/* 0x4966c0 / 0x496770: the contract bonus, once a season, when the place in the standings and the share of good races are reached */
static void contract_bonus(n2career *c, int cls, const n2career_sponsor *o, int standing)
{
    n2career_class *l = &c->c[cls];
    if (l->paid || standing > o->standing || l->placed < (n2career_races(c, cls) * o->share + 99) / 100) return;
    l->paid = 1, book_sponsor(c, N2C_BOOK_BONUS, o->bonus);
    news(c, N2C_NEWS_BONUS, o->bonus, c->sponsor);
}
int n2career_may_sign(const n2career *c) { return c->on && (c->sponsor < 0 || (!c->c[0].next && !c->c[1].next && !c->c[2].next)); }
int n2career_sign(n2career *c, int n)
{
    char s[64], file[24];
    int k;
    if (n < 0 || n >= n2career_sponsors() || n == c->sponsor || !n2career_may_sign(c)) return 0;
    quiet(c);
    c->sponsor = n;
    for (k = 0; k < 3; k++) basic_pay(c, k);
    table_text("Sponsoren", n, "SponsorAVI", file, sizeof file);
    snprintf(s, sizeof s, "Sponsor/SponAVIs/%s.avi", file);
    if (file[0]) clip(c, s);
    return 1;
}

/* ---- a season ---- */
static void plan_season(n2career *c, int cls)             /* tracks, rivals and their cars */
{
    n2career_class *l = &c->c[cls];
    int i, k, n = 0, t, list[N2C_WORLD], used[N2C_WORLD] = {0};
    const int races = n2career_races(c, cls), drivers = n2career_drivers();
    memset(l->plan, 0, sizeof l->plan), memset(l->rival, 0, sizeof l->rival), memset(l->out, 0, sizeof l->out), memset(l->points, 0, sizeof l->points);
    for (i = 0; i < races && g_nlevels; i++) {            /* every track once before one comes again */
        do k = lot(c, g_nlevels); while (used[k] > i / g_nlevels);
        used[k]++;
        copy(l->plan[i].level, sizeof l->plan[i].level, g_level[k]);
        l->plan[i].weather = lot(c, 3) ? 0 : lot(c, 8);
    }
    for (i = 0; i < drivers && n < N2C_WORLD; i++) if (i != c->driver) list[n++] = i;
    for (k = 0; k < N2C_DRIVERS; k++) l->who[k] = -1;
    for (k = 1; k < N2C_DRIVERS && n >= k; k++) {         /* seven others by lot */
        i = k - 1 + lot(c, n - k + 1), t = list[k - 1], list[k - 1] = list[i], list[i] = t;
        l->who[k] = list[k - 1];
    }
    n = cars_of(cls + 1, list);
    for (i = n - 1; i > 0; i--) t = list[i], k = lot(c, i + 1), list[i] = list[k], list[k] = t;
    for (k = 0; k < N2C_DRIVERS; k++) {
        l->grid[k] = k ? k : 8;
        if (n) copy(l->rival[k], sizeof l->rival[k], g_cars[list[k % n]]);
    }
}
static void new_season(n2career *c, int cls)
{
    n2career_class *l = &c->c[cls];
    l->next = l->placed = l->paid = l->series = l->basic = 0, l->season += l->season < 1000000;
    memcpy(l->before, l->now, sizeof l->now), l->nbefore = l->nnow, l->nnow = 0, memset(l->now, 0, sizeof l->now);
    basic_pay(c, cls);
    plan_season(c, cls);
}
int n2career_mode(n2career *c, int ko)
{
    n2career_class *l = &c->c[c->cls];
    if (!c->on || l->next || l->ko == (ko & 3)) return 0;
    l->ko = ko & 3;
    plan_season(c, c->cls);                               /* other races, so a new plan */
    return 1;
}
int n2career_choose_driver(n2career *c, int d)
{
    int i, k;
    if (!c->on || d < 0 || d >= n2career_drivers() || d == c->driver) return 0;
    for (i = 0; i < 3; i++)
        for (k = 1; k < N2C_DRIVERS; k++) if (c->c[i].who[k] == d) c->c[i].who[k] = c->driver;
    c->driver = d;
    return 1;
}
int n2career_look(n2career *c, int cls) { if (cls < 0 || cls > 2) return 0; c->cls = cls; return 1; }
int n2career_use(n2career *c, int car)
{
    const int k = owned(c, car) < 0 ? -1 : n2career_class_of(c->car[car].car);
    if (k < 0) return 0;
    c->use[k] = car;
    return 1;
}

int n2career_new(n2career *c, int races, int driver, int ko, int league, unsigned seed)
{
    const int adapt = c->adapt, paid = c->paid_repair;
    int i;
    if (!possible()) return 0;
    memset(c, 0, sizeof *c);
    c->adapt = adapt, c->paid_repair = paid, c->seed = seed;
    c->on = 1, c->races = clampi(races, 4, N2C_RACES), c->money = (int)constant("STARTKAPITAL", 1e8), c->sponsor = -1;
    c->driver = clampi(driver, 0, n2career_drivers() - 1);
    c->str[0] = 66, c->str[1] = 64, c->str[2] = 62, c->str[3] = 66;       /* the defaults of n2game.opt (0x47df40) */
    for (i = 0; i < 4; i++) c->use[i] = -1;
    for (i = 0; i < 3; i++) c->c[i].ko = ko & 3, c->c[i].league = clampi(league, 0, 3), new_season(c, i);
    clip(c, "SpStartMSchaft");
    return 1;
}

int n2career_cheat(n2career *c, int word)                 /* docs of opennice, features.md */
{
    n2career_car *m = c->on ? n2career_mine(c) : NULL;
    int i;
    if (!c->on) return 0;
    if (word == N2C_HILDEGARD) add(c, N2C_BOOK_CHEAT, 250000, "");                /* 0x4beb72 */
    else if ((word == N2C_LISELOTTE || word == N2C_LIKEPAMELA) && m && !m->hired) {      /* 0x5320e0: all parts level 5 and nitro, free */
        for (i = 0; i < N2C_PARTS; i++) m->part[i] = 5;
        m->nitro = 1;
    } else if (word == N2C_LISELOTTE_ARMS) {              /* 0x4f32f3 */
        for (i = 0; i < N2C_ITEMS; i++) if (c->item[i]) c->item[i] = 100;
    } else if (word == N2C_ARMANDA)                       /* 0x499da0: each class one league up, at most the last */
        for (i = 0; i < 3; i++) c->c[i].league += c->c[i].league < 3;
    else return 0;
    return 1;
}

/* ---- the dealer ---- */
int n2career_buy(n2career *c, const char *car, int paint)
{
    const char *w = world_car(car);
    const int cls = w ? n2career_class_of(w) : -1, price = w ? n2career_price(w) : 0;
    n2career_car *m;
    if (price <= 0 || cls < 0 || cls > 2 || c->ncar >= N2C_CARS || !pay(c, price, N2C_BOOK_BUY, w)) return 0;        /* class 9 is only hired (0x52d559) */
    m = &c->car[c->ncar];
    memset(m, 0, sizeof *m), copy(m->car, sizeof m->car, w), m->paint = clampi(paint, 0, 999);
    c->use[cls] = c->ncar++, c->cls = cls;
    return 1;
}

/* the used cars (N2_FAHRZEUGMARKT1, 0x48c390 and 0x48f830) */
static void used_make(n2career *c, const char *car)       /* 0x48f830 with "used" */
{
    static const int lo[6] = {0, 0, 20, 30, 40, 50}, span[6] = {20, 20, 10, 10, 10, 49}, slot[6] = {0, 1, 2, 3, 4, 8};     /* 0x48fa60..0x48fd8c */
    n2career_car *m;
    int band[6] = {0, 1, 2, 3, 4, 5}, k;
    if (c->nused >= N2C_USED) return;
    m = &c->used[c->nused];
    memset(m, 0, sizeof *m), copy(m->car, sizeof m->car, car), m->paint = lot(c, 8);
    for (k = 5; k > 0; k--) { const int j = lot(c, k + 1), t = band[k]; band[k] = band[j], band[j] = t; }      /* each part its own band of damage */
    for (k = 0; k < 6; k++) m->wear[slot[k]] = lo[band[k]] + span[band[k]] * lot(c, 101) / 100;
    m->wear[7] = m->wear[3];                              /* both damages of the suspension */
    for (k = 0; k < N2C_PARTS; k++) m->part[k] = lot(c, 6);
    m->nitro = lot(c, 2);
    m->km = clampi(toint((double)value(m, 90) * (lot(c, 10) + 1) / 50), 0, 100000000);       /* 0x48fdb4 */
    c->used_age[c->nused++] = 0;
}
static void used_drop(n2career *c, int i)
{
    memmove(&c->used[i], &c->used[i + 1], sizeof *c->used * (size_t)(c->nused - i - 1));
    memmove(&c->used_age[i], &c->used_age[i + 1], sizeof *c->used_age * (size_t)(c->nused - i - 1));
    c->nused--, memset(&c->used[c->nused], 0, sizeof *c->used), c->used_age[c->nused] = 0;
}
static int used_count(const n2career *c, const char *car) { int i, n = 0; for (i = 0; i < c->nused; i++) n += same(c->used[i].car, car); return n; }
static void market_step(n2career *c)                      /* 0x48c390, after a race */
{
    const int last = sv("Angebotsdauer", 8), share = sv("Geb/Neu", 3);
    int i, k, cls;
    c->market = 1;                                        /* as opennice: a race before the first look opens the market, too */
    for (i = k = 0; i < c->nused; i++)                    /* an offer grows older and goes after Angebotsdauer races */
        if (++c->used_age[i] <= last) c->used[k] = c->used[i], c->used_age[k++] = c->used_age[i];
    for (i = k; i < c->nused; i++) memset(&c->used[i], 0, sizeof *c->used), c->used_age[i] = 0;
    c->nused = k;
    for (cls = 0; cls < 3; cls++) {                       /* each class keeps models / Geb/Neu used offers; the hired class 9 none (0x490520) */
        int model[N2C_WORLD], key[N2C_WORLD], have[N2C_WORLD], m = 0, used = 0, want;
        for (i = 0; i < g_ncars; i++)                     /* ours: installed cars only */
            if (n2career_class_of(g_cars[i]) == cls && n2career_price(g_cars[i]) > 0) model[m] = i, have[m] = used_count(c, g_cars[i]), used += have[m], m++;
        want = share > 0 ? m / share : 0;
        if (used < want) {                                /* 0x490360: models in a random order, those with more used offers first; one each */
            for (i = 0; i < m; i++) key[i] = i;
            for (i = m - 1; i > 0; i--) { const int j = lot(c, i + 1), t = key[i]; key[i] = key[j], key[j] = t; }
            for (i = 1; i < m; i++)                       /* insertion sort as the comparator 0x490210 */
                for (k = i; k > 0 && (have[k] > have[k - 1] || (have[k] == have[k - 1] && key[k] > key[k - 1])); k--) {
                    int t = model[k]; model[k] = model[k - 1], model[k - 1] = t;
                    t = have[k], have[k] = have[k - 1], have[k - 1] = t;
                    t = key[k], key[k] = key[k - 1], key[k - 1] = t;
                }
            for (i = 0; i < want - used && i < m; i++) used_make(c, g_cars[model[i]]);
        }
        while (used > want) {                             /* too many: random used offers of the class go */
            int at[N2C_USED], na = 0;
            for (i = 0; i < c->nused; i++) if (n2career_class_of(c->used[i].car) == cls) at[na++] = i;
            if (!na) break;
            used_drop(c, at[lot(c, na)]), used--;
        }
    }
}
static void market_open(n2career *c) { if (c->on && !c->market) c->market = 1, market_step(c); }      /* the first look (0x48bf00 -> 0x48c390) */
int n2career_used_count(n2career *c, const char *car) { market_open(c); return used_count(c, car); }
static int used_at(const n2career *c, const char *car, int n) { int i; for (i = 0; i < c->nused; i++) if (same(c->used[i].car, car) && n-- == 0) return i; return -1; }
const n2career_car *n2career_used(n2career *c, const char *car, int n) { int i; market_open(c); i = used_at(c, car, n); return i < 0 ? NULL : &c->used[i]; }
int n2career_buy_used(n2career *c, const char *car, int n)
{
    int i, cls;
    market_open(c);
    i = used_at(c, car, n), cls = i < 0 || !world_car(car) ? -1 : n2career_class_of(car);
    if (cls < 0 || (cls == 3 && c->use[3] >= 0) || c->ncar >= N2C_CARS || !pay(c, n2career_used_price(&c->used[i]), N2C_BOOK_BUY, c->used[i].car)) return 0;
    c->car[c->ncar] = c->used[i];
    c->use[cls] = c->ncar++, c->cls = cls < 3 ? cls : c->cls;
    used_drop(c, i);
    return 1;
}
int n2career_hire(n2career *c, const char *car, int paint)
{
    const char *w = world_car(car);
    n2career_car *m;
    if (!c->on || !w || n2career_price(w) <= 0 || n2career_class_of(w) != 3 || c->use[3] >= 0 || c->ncar >= N2C_CARS) return 0;     /* only class 9: column Mietwagen, 0x48f290 */
    if (n2career_fee(w) > c->money) { answer(c, "keinMoos"); return 0; }         /* as opennice: the fee must be there, it is not charged */
    m = &c->car[c->ncar];
    memset(m, 0, sizeof *m), copy(m->car, sizeof m->car, w), m->paint = clampi(paint, 0, 999), m->hired = 1;
    c->use[3] = c->ncar++;
    return 1;
}
int n2career_test_drive(n2career *c, const char *car)
{
    const char *w = world_car(car);
    if (!w || n2career_price(w) <= 0 || !pay(c, n2career_fee(w), N2C_BOOK_TEST, w)) return 0;
    answer(c, "Probefahrt");
    return 1;
}
int n2career_sell(n2career *c, int n)
{
    int i, k, cls;
    if (owned(c, n) < 0) return 0;
    cls = n2career_class_of(c->car[n].car);
    add(c, N2C_BOOK_SELL, n2career_worth(&c->car[n]), c->car[n].car);
    memmove(&c->car[n], &c->car[n + 1], sizeof *c->car * (size_t)(c->ncar - n - 1)), c->ncar--;
    memset(&c->car[c->ncar], 0, sizeof *c->car);
    for (i = 0; i < 4; i++) c->use[i] = c->use[i] == n ? -1 : c->use[i] - (c->use[i] > n);
    for (k = 0; k < c->ncar && cls >= 0 && c->use[cls] < 0; k++) if (n2career_class_of(c->car[k].car) == cls) c->use[cls] = k;
    return 1;
}

/* ---- the workshop ---- */
int n2career_repair(n2career *c, int n)
{
    int cost;
    if (owned(c, n) < 0 || (cost = n2career_repair_cost(&c->car[n])) <= 0 || !pay(c, cost, N2C_BOOK_REPAIR, c->car[n].car)) return 0;
    memset(c->car[n].wear, 0, sizeof c->car[n].wear);
    return 1;
}
static void tune_clip(n2career *c, const char *name) { char s[64]; snprintf(s, sizeof s, "Tune_upS/TuneAVIs/%s.avi", name); clip(c, s); }
int n2career_tune(n2career *c, int n, int part)
{
    static const char *const name[N2C_PARTS] = {"v8", "reifen", "bremse", "fahrwerk", "armor"};
    n2career_car *m;
    if (owned(c, n) < 0 || part < 0 || part >= N2C_PARTS) return 0;
    m = &c->car[n];
    if (m->hired || m->part[part] > 4 || !pay(c, n2career_part_cost(m, part), N2C_BOOK_TUNE, m->car)) return 0;
    m->part[part]++;
    tune_clip(c, part == N2C_ENGINE && m->part[part] > 2 ? "v12" : name[part]);
    return 1;
}
int n2career_tune_set(n2career *c, int n)                 /* 0x531f26: every part one level up, those at 5 stay */
{
    n2career_car *m;
    int k, full = 0;
    if (owned(c, n) < 0) return 0;
    m = &c->car[n];
    for (k = 0; k < N2C_PARTS; k++) full += m->part[k] >= 5;
    if (m->hired || full == N2C_PARTS || !pay(c, n2career_set_cost(m), N2C_BOOK_TUNE, m->car)) return 0;
    for (k = 0; k < N2C_PARTS; k++) m->part[k] += m->part[k] < 5;
    tune_clip(c, "kommplt");
    return 1;
}
int n2career_nitro(n2career *c, int n)
{
    n2career_car *m;
    if (owned(c, n) < 0) return 0;
    m = &c->car[n];
    if (m->hired || m->nitro || !pay(c, n2career_nitro_cost(m), N2C_BOOK_NITRO, m->car)) return 0;
    m->nitro = 1;
    tune_clip(c, "nitro");
    return 1;
}

/* ---- weapons and accessories: they belong to the driver, not to a car ---- */
static int goods_row(int n) { char s[12]; snprintf(s, sizeof s, "%d", n); return n >= 0 && n < N2C_ITEMS ? table_find("Tuningteile", "NummerdesTuningteils", s) : -1; }
int n2career_goods(int n, n2career_item *t)
{
    const int r = goods_row(n);
    memset(t, 0, sizeof *t);
    if (r < 0) return 0;
    table_text("Tuningteile", r, "NamedesTuningteils", t->name, sizeof t->name);
    t->price = num("Tuningteile", r, "Kaufpreis", 0, 1000000), t->ammo = num("Tuningteile", r, "Kostenmunition", 0, 100000);
    t->full = num("Tuningteile", r, "AnzahlderMunition", 0, 998), t->rivals = num("Tuningteile", r, "VerwendetvonGegner", 0, 1);
    return t->full > 0;
}
int n2career_armed(const n2career *c) { int i, n = 0; for (i = 0; i < N2C_ITEMS; i++) n += c->item[i] > 0; return n; }
int n2career_load_cost(const n2career *c, int n)
{
    n2career_item t;
    return n >= 0 && n < N2C_ITEMS && c->item[n] && n2career_goods(n, &t) && c->item[n] <= t.full ? (t.full + 1 - c->item[n]) * t.ammo : 0;
}
int n2career_arm(n2career *c, int n)
{
    n2career_item t;
    char name[12];
    int k;
    if (!c->on || !n2career_goods(n, &t) || c->item[n] > t.full) return 0;
    snprintf(name, sizeof name, "%d", n);
    if (!c->item[n]) {
        char avi[16];
        int *slot = c->set[c->active];
        if (!pay(c, t.price, N2C_BOOK_ARMS, name)) return 0;
        c->item[n] = t.full + 1;
        for (k = 0; k < 8 && slot[k]; k++) ;              /* ours: into a free place of the set for the races, else it waits in the store */
        if (k < 8) slot[k] = n + 1;
        table_text("Tuningteile", goods_row(n), "AVIIndex", avi, sizeof avi);
        if (avi[0]) tune_clip(c, avi);
    } else {
        k = t.full + 1 - c->item[n];
        if (t.ammo && (long long)k * t.ammo > c->money) k = c->money > 0 ? c->money / t.ammo : 0;
        if (!pay(c, k ? k * t.ammo : t.ammo, N2C_BOOK_ARMS, name)) return 0;
        c->item[n] += k;
    }
    return 1;
}
int n2career_set_next(n2career *c, int s, int place)      /* ours, in place of the drag and drop of ZSAbstimmung (0x4f3470) */
{
    int *slot, i, k, now;
    if (!c->on || s < 0 || s > 2 || place < 0 || place > 7) return 0;
    slot = c->set[s], now = slot[place];
    for (i = 1; i <= N2C_ITEMS + 1; i++) {
        const int n = (now + i) % (N2C_ITEMS + 1);        /* 1 .. 22 items, 0 empty */
        if (n && !c->item[n - 1]) continue;
        for (k = 0; k < 8 && (!n || k == place || slot[k] != n); k++) ;
        if (k == 8) return slot[place] = n;
    }
    return now;
}
int n2career_set_active(n2career *c, int s) { if (s < 0 || s > 2) return 0; c->active = s; return 1; }

/* 0x4a0a60: the computer drivers have four for everybody and four by lot, all loaded */
static void rival_arms(unsigned *seed, int load[N2C_ITEMS])
{
    static const int fixed[4] = {9, 5, 6, 8};
    n2career_item t;
    int i, n, tries;
    for (i = 0; i < 4; i++) if (n2career_goods(fixed[i], &t)) load[fixed[i]] = t.full;
    for (n = tries = 0; n < 4 && tries < 500; tries++)
        if (n2career_goods(i = lot_of(seed, N2C_ITEMS), &t) && t.rivals && load[i] < 0) load[i] = t.full, n++;
}

/* ---- special races: fox hunting, death match, and cars of other classes lent for the race ---- */
static int extra(const n2career *c) { return c->special - table_rows("SpecialTrophys"); }        /* 1 fox hunt, 2 with weapons, 3 death match */
static int hunt_of(const n2career *c) { return c->special && (extra(c) == 1 || extra(c) == 2) ? extra(c) : 0; }
static int death_of(const n2career *c) { return c->special && extra(c) == 3; }
int n2career_special(const n2career *c, char *name, int size, int *klass, int *fox, int *death)
{
    const int r = c->special - 1;
    int k = 0;
    if (fox) *fox = hunt_of(c);
    if (death) *death = death_of(c);
    if (name && size > 0) name[0] = 0;
    if (klass) *klass = 0;
    if (!c->on || r < 0) return 0;
    if (death_of(c)) {
        if (name && size > 0) snprintf(name, (size_t)size, "DEATH MATCH");
        if (klass) *klass = 9;
        return (int)constant("DMRENNPRAEMIEFKZ9", 1e8);   /* 0x488c99 */
    }
    if (hunt_of(c)) {                                     /* with the own car */
        char v[32];
        if (klass) *klass = c->cls + 1;
        snprintf(v, sizeof v, "FHRENNPRAEMIEFKZ%d", hunt_of(c) > 1 ? 9 : c->cls + 1);        /* 0x488c06 */
        if (name && size > 0) snprintf(name, (size_t)size, "%s", hunt_of(c) > 1 ? "SHOOT OUT - FOX HUNTING" : "FOX HUNTING");
        return (int)constant(v, 1e8);
    }
    k = num("SpecialTrophys", r, "Klassenzugeh\xf6rigkeit", 0, 99);
    if (klass) *klass = k;
    if (name && size > 0) table_text("SpecialTrophys", r, "Rennmodus", name, size);
    return num("SpecialTrophys", r, "RennPraemien", 0, 100000000);
}
static void offer(n2career *c)                            /* ours (as opennice): every second race a new one, in place of the original's calendar */
{
    const int n = table_rows("SpecialTrophys"), was = c->special;
    int r, tries, list[N2C_WORLD];
    c->special = 0, memset(&c->where, 0, sizeof c->where);
    for (tries = 0; tries < 50 && n && g_nlevels && !c->special; tries++) {
        if ((r = lot(c, n + 3)) >= n) {
            if (r + 1 != was && (r - n < 2 || cars_of(9, list))) c->special = r + 1;
        } else if (cars_of(num("SpecialTrophys", r, "Klassenzugeh\xf6rigkeit", 0, 99), list) && (r + 1 != was || n == 1))
            c->special = r + 1;
    }
    if (!c->special) return;
    copy(c->where.level, sizeof c->where.level, g_level[lot(c, g_nlevels)]);
    c->where.weather = lot(c, 3) ? 0 : lot(c, 8);
}

/* ---- the prize money ---- */
static int track_row(const char *level) { return table_find("StreckenDB", "RealNameEngine", level); }        /* -1: the table has no Kanada and Italien */
static int track_rank(const char *level, int track, int klass)    /* StreckenRang of the table Rekorde (0x469600, read by 0x494d10) */
{
    const int row = track_row(level), way = clampi(track, 1, 4) - 1, n = table_rows("Rekorde");
    int i, scene, variant;
    if (row < 0) return 0;
    scene = num("StreckenDB", row, "Szenario", 0, 999), variant = num("StreckenDB", row, "VariantenNummer", 0, 999);
    for (i = 0; i < n; i++)
        if (num("Rekorde", i, "Szenario", 0, 999) == scene && num("Rekorde", i, "VariantenNummer", 0, 999) == variant
            && num("Rekorde", i, "Uhrzeigersinn", 0, 9) == (way & 1) && num("Rekorde", i, "Spiegelung", 0, 9) == way >> 1
            && num("Rekorde", i, "Klassenzugehoerigkeit", 0, 99) == klass)
            return num("Rekorde", i, "StreckenRang", 0, 100);
    return 0;
}
/* 0x489740: every pot x (1 + rank of the track x factor / 100), cut; the factor is the league's in a championship race and 1 in all others */
static int ranked(int pot, const char *level, int track, int klass, float factor) { return toint(pot * (1.0 - track_rank(level, track, klass) * (double)factor * -0.01)); }
static int per_laps(int money, int laps) { return toint((double)laps * money * 0.3333333333333333); }        /* 0x488640 */
static double league_factor(int l)
{
    static const char *const name[4] = {"FAKTORROOKIE", "FAKTORAMATEUR", "FAKTORPROFI", "FAKTORMEISTER"};
    return constant(name[clampi(l, 0, 3)], 10);
}
static int pot_of(const n2career *c, int cls, const char *level, int track, int laps, int series)     /* kinds of race 0 (series) and 1 (championship) */
{
    static const char *const prize[3] = {"SAISONPRAEMIEFKZ1", "SAISONPRAEMIEFKZ2", "SAISONPRAEMIEFKZ3"};
    const int plus = (int)constant("RENNENPLUS", 100), races = n2career_races(c, cls) + plus;
    const int base = toint(constant(prize[cls], 1e8) / (double)(races > 0 ? races : 1));
    return ranked(per_laps(base, clampi(laps, 1, 99)), level, track, cls + 1, series ? 1.0f : (float)league_factor(c->c[cls].league));
}
int n2career_pot(const n2career *c, const char *level, int track, int laps, int series) { return c->on ? pot_of(c, c->cls, level, track, laps, series) : 0; }
/* 0x488faf: races of all kinds but the hunts and the death match pay by the place at the end of every lap: pot x points / all points, cut */
int n2career_share(int pot, int points, int laps, int n, int klass)
{
    const int won = laps > 0 && n > 0 ? toint((double)pot * points / ((double)laps * n * (n + 1) / 2)) : 0;
    /* 0x489075: in the Premium class x (1 - SHWert / 100); a car from AutoDB, which has no such column, gets -1 (0x48e986), so it is x 1.01 */
    return klass == 1 ? toint(won * (1.0 - -1 * 0.01)) : won;
}

/* ---- opponents ---- */
static int strength(const n2career *c, int cls, int index)    /* 0x47e080, dynamic difficulty (the default of n2game.opt); index: class 0 .. 2, other cars 3 */
{
    char a[8], b[8];
    const char letter = "RAPM"[c->c[cls].league & 3];
    int lo, hi, s;
    if (index == 3) {                                     /* the mean of the three, at least 66 (0x47e86c) */
        s = (c->str[0] + c->str[1] + c->str[2] + 3) / 3;
        return s < 66 ? 66 : s;
    }
    snprintf(a, sizeof a, "GSMIN%c", letter), snprintf(b, sizeof b, "GSMAX%c", letter);
    lo = (int)constant(a, 120), hi = (int)constant(b, 120);
    return c->str[index] < lo ? lo : c->str[index] > hi ? hi : c->str[index];     /* the race gives it back unchanged and 0x47e020 keeps it (0x45e3ba) */
}
static void driver_name(int row, char *out, int size) { table_text("FahrerDB", row, "Vorname", out, size); }

/* ---- a race ---- */
static int stamp(const n2career *c, int cls) { return (int)(((unsigned)c->tally[N2C_TALLY_RACES] * 2654435761u + (unsigned)c->c[cls].season * 40503u + (unsigned)c->c[cls].next) & 0x7fffffff); }
static void entry(n2career_entry *e, const char *car, int driver, int of, int paint, int grid, int str)
{
    copy(e->car, sizeof e->car, car), e->driver = driver, e->of = of, e->paint = paint, e->grid = grid, e->strength = str;
    if (of && driver >= 0) driver_name(driver, e->name, sizeof e->name);
}
int n2career_task_make(const n2career *c, const n2career_choice *ch, n2career_task *t)
{
    const int cls = c->cls, ev = ch->event;
    const n2career_class *l = &c->c[cls];
    const n2career_car *m;
    n2career_car *mm, *wm;
    n2career_plan p = {{0}, 0};
    unsigned seed = c->seed ^ ((unsigned)c->tally[N2C_TALLY_RACES] * 2246822519u + (unsigned)ev * 3266489917u + (ev == N2C_TEST ? (unsigned)c->booked * 668265263u : 0));
    int fox = 0, death = 0, klass = 0, track = 1, i, k, n, d, list[N2C_WORLD] = {0}, team, arms = 0;
    memset(t, 0, sizeof *t);
    for (i = 0; i < N2C_DRIVERS; i++) for (k = 0; k < N2C_ITEMS; k++) t->load[i][k] = -1;
    if (!c->on || ev < 0 || ev >= N2C_EVENTS || !g_nlevels) return 0;
    for (i = 0; i < 3; i++) lot_of(&seed, 2);
    mm = n2career_mine((n2career *)c), wm = n2career_weapon_car((n2career *)c), m = mm;
    t->event = ev, t->cls = cls, t->laps = clampi(ch->laps, 1, 99), t->stamp = stamp(c, cls), t->next = l->next, t->damage = 1;
    if (ev == N2C_CHAMPIONSHIP) {
        if (!m || l->next >= n2career_races(c, cls)) return 0;
        p = l->plan[l->next], t->kind = l->ko & N2C_KO ? N2C_KNOCKOUT : N2C_NORMAL, arms = (l->ko & N2C_ARMED) != 0;
    } else if (ev == N2C_SERIES) {
        if (!m || l->series) return 0;
        copy(p.level, sizeof p.level, ch->level), p.weather = clampi(ch->weather, 0, 7), track = clampi(ch->track, 1, 4), arms = ch->weapons != 0;
        for (i = 0; i < g_nlevels && !same(g_level[i], p.level); i++) ;
        if (i == g_nlevels) return 0;
        copy(p.level, sizeof p.level, g_level[i]);
    } else if (ev == N2C_SPECIAL) {
        if (!c->special) return 0;
        n2career_special(c, NULL, 0, &klass, &fox, &death);
        p = c->where;
        if (fox) {
            if (!m) return 0;
            t->kind = N2C_FOX, arms = fox > 1;
        } else if (death) {
            t->kind = N2C_DEATH, arms = 1;
            m = wm && world_car(wm->car) ? wm : NULL;     /* the own weapon car, else a lent one */
        } else
            m = NULL;
    } else {                                              /* a test drive: alone on a track by lot, no damage (0x52e0d9) */
        const char *w = world_car(ch->car);
        if (!w) return 0;
        copy(p.level, sizeof p.level, g_level[lot_of(&seed, g_nlevels)]);
        t->endless = 1, t->damage = 0, t->ncars = 1;
        entry(&t->car[0], w, c->driver, 0, 0, 1, 0);
    }
    if (!p.level[0]) return 0;
    snprintf(t->scenery, sizeof t->scenery, "n2_%s", p.level), t->track = track, t->weather = p.weather;
    if (ev == N2C_TEST) return 1;

    team = ev != N2C_SPECIAL || t->kind == N2C_FOX;       /* the drivers of the championship; else cars of one class by lot */
    n = 0;
    if (!team) {
        n = cars_of(klass, list);
        if (!n) return 0;
    }
    {
        const char *own = m ? (world_car(m->car) ? world_car(m->car) : m->car) : g_cars[list[lot_of(&seed, n)]];
        const int str = t->kind == N2C_FOX || t->kind == N2C_DEATH ? 100 : strength(c, cls, team ? cls : 3);   /* 0x46d254: these kinds at 100 % */
        entry(&t->car[0], own, c->driver, 0, m ? m->paint : 0, 8, 0);
        for (d = 1, t->ncars = 1; d < N2C_DRIVERS; d++) {
            const char *car;
            if (ev == N2C_CHAMPIONSHIP && l->out[d]) continue;
            car = team ? (l->rival[d][0] && world_car(l->rival[d]) ? world_car(l->rival[d]) : own) : g_cars[list[lot_of(&seed, n)]];
            entry(&t->car[t->ncars++], car, l->who[d], d, lot_of(&seed, 1024), d, str);
        }
    }
    if (ev == N2C_CHAMPIONSHIP)                           /* as the last race ended, without gaps */
        for (k = 0; k < t->ncars; k++)
            for (d = 0, t->car[k].grid = 1; d < t->ncars; d++) t->car[k].grid += l->grid[t->car[d].of] < l->grid[t->car[k].of];
    if (t->kind == N2C_FOX) {
        const int hunter = ch->hunter != 0;               /* the fox starts first; a hunter right behind it, as the original since 1.0.1 */
        for (k = 0; k < t->ncars; k++) t->car[k].grid = !hunter ? k + 1 : k == 1 ? 1 : k ? k + 1 : 2;
    }
    if (m) {
        if (ev != N2C_SPECIAL || t->kind == N2C_FOX) memcpy(t->car[0].part, m->part, sizeof m->part), memcpy(t->wear, m->wear, sizeof m->wear), t->nitro = m->nitro;
    }
    if (arms) {
        t->weapons = 1;
        for (k = t->kind == N2C_DEATH ? 0 : 1; k < t->ncars; k++) rival_arms(&seed, t->load[k]);      /* death match: the lent cars come armed, as opennice */
        if (t->kind != N2C_DEATH)
            for (i = 0; i < 8; i++)                       /* the set for the races (player +0x1b0) */
                if ((k = c->set[c->active][i] - 1) >= 0 && k < N2C_ITEMS && c->item[k]) t->load[0][k] = c->item[k] - 1;
    }
    return 1;
}

static void tally(n2career *c, int place, int won, int out)
{
    int *t = c->tally, i;
    const int add_[N2C_TALLIES] = {1, place == 1 && !out, place <= 3 && !out, won, 0, 0, out != 0};
    for (i = 0; i < N2C_TALLIES; i++) t[i] = add_[i] > MONEY - t[i] ? MONEY : t[i] + add_[i];
}
static void driven(n2career_car *m, int km) { if (m) m->km = clampi(m->km + clampi(km, 0, 1000000), 0, 100000000); }

static int condition(const n2career_car *m)               /* 0x48f1b0: 100 - the weighted damages (0x5848d8) / 100; a car never driven 100 */
{
    static const int weight[N2C_WEAR] = {35, 7, 25, 16, 5, 0, 0, 0, 12, 0, 0, 0};
    int k, sum = 0;
    if (!m->km) return 100;
    for (k = 0; k < N2C_WEAR; k++) sum += weight[k] * m->wear[k];
    return sum > 10000 ? -1 : (10000 - sum) / 100;
}
/* 0x487000 after every race: transport costs (0x488d90 -> 0x465d30), then 0x49e6b0 pays them and repairs the car */
static void after_race(n2career *c, n2career_car *m, const char *level)
{
    const int row = track_row(level);
    char col[32];
    int scene, k, cost;
    if (row >= 0) {                                       /* from the place of the last race: TKOSTENPAUSCHALE x StreckenDB[that row]["Szenario" + scene] */
        scene = num("StreckenDB", row, "Szenario", 0, 99);
        snprintf(col, sizeof col, "Szenario%d", scene);
        for (k = 1; scene == 8 && k <= 3; k++)            /* scene 8 has three columns 81 .. 83; the track's own is the one that is 0 in its row */
            if (snprintf(col, sizeof col, "Szenario8%d", k), !table_number("StreckenDB", row, col)) break;
        cost = toint((double)sv("TKOSTENPAUSCHALE", 20) * num("StreckenDB", c->at, col, 0, 100000));
        if (cost > 0) add(c, N2C_BOOK_TRAVEL, -cost, level), news(c, N2C_NEWS_TRANSPORT, cost, 0);
        c->at = row;                                      /* 0x4875af */
    }
    if (!m) return;
    if (m->hired) { memset(m->wear, 0, sizeof m->wear); return; }    /* 0x49e77d: the firm repairs it, free */
    if (condition(m) >= 99) return;
    cost = n2career_repair_cost(m);                       /* 0x49e7a4 */
    if (c->paid_repair) {                                 /* ours, switchable: paid, only when the money is enough */
        if (cost >= c->money) return;
        add(c, N2C_BOOK_REPAIR, -cost, m->car);
    } else if (cost >= c->money)                          /* the original's fault: a repair that can be paid is free, */
        add(c, N2C_BOOK_REPAIR, -cost, m->car);           /* one that cannot is done and charged, into debt */
    else
        cost = 0;
    memset(m->wear, 0, sizeof m->wear);
    news(c, N2C_NEWS_REPAIRED, cost, 0);
}

static void season_end(n2career *c, int cls)
{
    static const char *const key[4] = {"KeyRookie", "KeyAmateur", "KeyProfi", "KeyMeister"}, *const champion[3] = {"PremMeister", "ClassMeister", "BonsMeister"};
    n2career_class *l = &c->c[cls];
    const int place = n2career_standing(c, cls, 0), had = c->keys, all = (1 << 12) - 1;
    if (c->sponsor >= 0) {
        n2career_sponsor o;
        n2career_offer(c->sponsor, cls, &o);
        contract_bonus(c, cls, &o, place);
    }
    c->tally[N2C_TALLY_SEASONS] += c->tally[N2C_TALLY_SEASONS] < MONEY, c->tally[N2C_TALLY_TITLES] += place == 1 && c->tally[N2C_TALLY_TITLES] < MONEY;
    if (!l->best || l->league > l->best_league || (l->league == l->best_league && place < l->best)) l->best = place, l->best_league = l->league;
    clip(c, place == 1 ? "MSchaftPlatz1" : place < 4 ? "MSchaftPlatz23" : place < 7 ? "MSchaftPlatz456" : "MSchaftPlatz78");
    news(c, N2C_NEWS_SEASON, place, 0);
    if (place < 4) {                                      /* 0x47db08 */
        c->keys |= 1 << (cls * 4 + l->league);
        clip(c, key[l->league]);
        if (l->league < 3) l->league++, answer(c, "LigaAufstieg"), news(c, N2C_NEWS_UP, l->league, 0);
        else answer(c, champion[cls]), news(c, N2C_NEWS_MASTER, 3, 0);
        if (c->keys == all && had != all) clip(c, "KlassenMeister"), clip(c, "Spielziel"), clip(c, "DankeEddi"), answer(c, "DankeEddi"), news(c, N2C_NEWS_ALL_KEYS, 0, 0);
    } else if (place < 6)
        answer(c, "LigaErhalt"), news(c, N2C_NEWS_STAY, 0, 0);
    else if (l->league > 0)
        l->league--, answer(c, "LigaAbstieg"), news(c, N2C_NEWS_DOWN, l->league, 0);
    else
        clip(c, "KeinLigaAufstieg"), news(c, N2C_NEWS_NO_UP, 0, 0);
}

static const int g_score[8] = {10, 6, 4, 3, 2, 1, 0, 0};                  /* 0x488de2 */

/* 0x47c40c..0x47c4af: the player is taken out of every race that is left, the others drive them. As opennice: their places by lot,
 * and in a knock-out championship it counts as being out now. */
int n2career_season_end(n2career *c)
{
    const int cls = c->cls;
    n2career_class *l = &c->c[cls];
    int k, i, t, order[7];
    if (!c->on || !l->next) return 0;
    quiet(c), c->ended = 0;
    if (l->ko & N2C_KO) l->out[0] = n2career_left(c, cls);
    for (; !(l->ko & N2C_KO) && l->next < n2career_races(c, cls); l->next++) {
        for (k = 0; k < 7; k++) order[k] = k + 1;
        for (k = 6; k > 0; k--) i = lot(c, k + 1), t = order[i], order[i] = order[k], order[k] = t;
        for (k = 0; k < 7; k++) l->points[order[k]] += g_score[k], l->grid[order[k]] = k + 1;
        l->grid[0] = 8;
        market_step(c);
    }
    season_end(c, cls), new_season(c, cls), c->ended = 1;
    return 1;
}

int n2career_done(n2career *c, const n2career_task *t, const n2career_result *r)
{
    const int cls = t->cls, n = t->ncars, out = clampi(r->out, 0, 2), laps = clampi(r->laps > 0 ? r->laps : t->laps, 1, 99), km = r->km;
    int place[N2C_DRIVERS], points, i, k, p, won, fox = 0, death = 0, klass = 0, prize = 0, own;
    n2career_class *l;
    n2career_car *m;
    char level[24];
    if (!c->on || cls < 0 || cls > 2 || t->event < 0 || t->event >= N2C_TEST || n < 1 || n > N2C_DRIVERS || strncmp(t->scenery, "n2_", 3)) return 0;
    l = &c->c[cls];
    if (t->stamp != stamp(c, cls)) return 0;
    if (t->event == N2C_CHAMPIONSHIP && (t->next != l->next || l->next >= n2career_races(c, cls) || n != n2career_left(c, cls))) return 0;
    if (t->event == N2C_SERIES && l->series) return 0;
    if (t->event == N2C_SPECIAL) {
        if (!c->special) return 0;
        if ((death_of(c) ? N2C_DEATH : hunt_of(c) ? N2C_FOX : N2C_NORMAL) != t->kind) return 0;
    }
    for (i = 0; i < n; i++) if (t->car[i].of < 0 || t->car[i].of >= N2C_DRIVERS) return 0;
    copy(level, sizeof level, t->scenery + 3);
    c->cls = cls;
    quiet(c), c->ended = 0;
    for (i = 0; i < N2C_DRIVERS; i++) place[i] = i < n ? clampi(r->place[i], 1, n) : 0;
    if (out == 2) {                                       /* given up: the last one */
        for (i = 1; i < n; i++) place[i] -= place[i] > place[0];
        place[0] = n;
    }
    p = place[0], points = clampi(r->lap_points, 0, laps * n);
    m = t->kind == N2C_DEATH ? n2career_weapon_car(c) : n2career_mine(c);
    own = t->event != N2C_SPECIAL || t->kind == N2C_FOX;  /* as opennice: damage stays only here; a death match in the own weapon car too leaves none */
    if (own && m) {
        for (i = 0; i < N2C_WEAR; i++) m->wear[i] = clampi(r->wear[i], 0, 100);
    }
    if (own && t->weapons)                                /* opennice empties what was not in the set as well: ours only what came along */
        for (i = 0; i < N2C_ITEMS; i++)
            if (t->load[0][i] >= 0 && r->ammo[i] >= 0 && c->item[i] > 1) c->item[i] = 1 + clampi(r->ammo[i], 0, c->item[i] - 1);

    if (t->event == N2C_CHAMPIONSHIP) {
        const int pot = pot_of(c, cls, level, t->track, laps, 0);
        int last = 0;
        c->str[cls] = strength(c, cls, cls);
        market_step(c);
        l->series = 0;
        won = out == 2 ? 0 : n2career_share(pot, points, laps, n, cls + 1);
        add(c, N2C_BOOK_PRIZE, won, level), tally(c, p, won, out);
        news(c, N2C_NEWS_PRIZE, won, g_score[p - 1]);
        driven(m, km);
        for (i = 0; i < n; i++) {
            k = t->car[i].of;
            last = place[i] == n ? k : last;
            l->points[k] += g_score[place[i] - 1], l->grid[k] = place[i];
        }
        if (c->sponsor >= 0) {
            n2career_sponsor o;
            n2career_offer(c->sponsor, cls, &o);
            l->placed += p <= o.place && l->placed < N2C_RACES;       /* 0x4963a2: by the place alone */
            k = p == 1 ? o.win : p < 4 ? o.second : p < 6 ? o.fourth : 0;
            book_sponsor(c, N2C_BOOK_SPONSOR, k);
            if (k) news(c, N2C_NEWS_SPONSOR, k, c->sponsor);
            contract_bonus(c, cls, &o, n2career_standing(c, cls, 0));    /* 0x4964cf: as soon as both are reached */
        }
        after_race(c, m, level);
        if (c->adapt) {                                   /* ours, switchable: first +10, 2 and 3 +4, 6 to 8 or last -8 of 100 of the league's span */
            char a[8], b[8];
            const char letter = "RAPM"[l->league & 3];
            snprintf(a, sizeof a, "GSMIN%c", letter), snprintf(b, sizeof b, "GSMAX%c", letter);
            c->str[cls] = clampi(c->str[cls] + ((int)constant(b, 120) - (int)constant(a, 120)) * (p == 1 ? 10 : p == n || p > 5 ? -8 : p < 4 ? 4 : 0) / 100, 40, 120);
        }
        if (l->ko & N2C_KO) {                             /* 0x4687b9 */
            l->out[last] = n;
            news(c, N2C_NEWS_OUT, last, last ? l->who[last] : c->driver);
        }
        if (l->out[0] > 3) answer(c, "KOGameOver"); else place_clip(c, p, out);
        if (l->nnow < N2C_RACES) {
            n2career_run *q = &l->now[l->nnow++];
            memset(q, 0, sizeof *q), copy(q->level, sizeof q->level, level);
            q->place = out ? -p : p, q->points = l->points[0], q->standing = n2career_standing(c, cls, 0), q->prize = won;
        }
        if (l->next & 1) offer(c);
        if (++l->next >= n2career_races(c, cls) || l->out[0]) answer(c, "SaisonEnde"), season_end(c, cls), new_season(c, cls), c->ended = 1;
    } else if (t->event == N2C_SERIES) {
        won = out == 2 ? 0 : n2career_share(pot_of(c, cls, level, t->track, laps, 1), points, laps, n, cls + 1);
        add(c, N2C_BOOK_SERIES, won, level), l->series = 1, tally(c, p, won, out);
        driven(m, km);
        news(c, N2C_NEWS_SERIES, won, p);
        after_race(c, m, level);
        place_clip(c, p, out);
    } else {
        prize = n2career_special(c, NULL, 0, &klass, &fox, &death);
        if (fox) {                                        /* 0x488ec0: 90 % for the side that wins, 10 % for the other */
            static const double share[2] = {0.1, 0.9};
            const int pot = ranked(per_laps(prize, laps), level, t->track, klass, 1), as_fox = t->car[0].grid == 1;
            won = out == 2 ? 0 : toint(pot * share[r->won != 0] / (as_fox ? 1 : 7));      /* 0x489168 .. 0x489290 */
            add(c, N2C_BOOK_HUNT, won, level), tally(c, r->won ? 1 : 8, won, out);
            driven(m, km);
            news(c, N2C_NEWS_HUNT, won, (as_fox ? 1 : 0) | (r->won ? 2 : 0));
            c->special = 0, memset(&c->where, 0, sizeof c->where);
            after_race(c, m, level);
            place_clip(c, r->won ? 1 : 8, out);
        } else {
            static const int part[8] = {11, 7, 5, 4, 3, 2, 1, 1};     /* 0x4892b4, of 34: the death match pays by place */
            if (death) won = out == 2 ? 0 : toint(ranked(prize, level, t->track, 9, 1) * (part[p - 1] / 34.0));      /* 0x4893f0: not by the laps */
            else won = out == 2 ? 0 : n2career_share(ranked(per_laps(prize, laps), level, t->track, klass, 1), points, laps, n, klass);
            c->special = 0, memset(&c->where, 0, sizeof c->where);
            tally(c, p, won, out);
            news(c, N2C_NEWS_SPECIAL, won, p);
            after_race(c, m, level);                      /* before the money comes: the repair goes by what was there */
            add(c, N2C_BOOK_SPECIAL, won, level);
            place_clip(c, p, out);
        }
    }
    return 1;
}

void n2career_news_text(const n2career *c, const n2career_news *q, char *out, int size)
{
    static const char *const league[4] = {"Rookie", "Amateur", "Pro", "Master"};
    char who[32] = "";
    n2career_sponsor o;
    (void)c;
    if (size <= 0) return;
    out[0] = 0;
    if (q->what == N2C_NEWS_SPONSOR || q->what == N2C_NEWS_BONUS) n2career_offer(q->b, 0, &o), snprintf(who, sizeof who, "%s", o.name);
    switch (q->what) {
    case N2C_NEWS_TRANSPORT: snprintf(out, (size_t)size, "Transport costs: %d $", q->a); break;
    case N2C_NEWS_REPAIRED: if (q->a) snprintf(out, (size_t)size, "Your car is repaired: %d $", q->a); else snprintf(out, (size_t)size, "Your car is repaired"); break;
    case N2C_NEWS_SPONSOR: snprintf(out, (size_t)size, "%s pays %d $", who, q->a); break;
    case N2C_NEWS_BONUS: snprintf(out, (size_t)size, "%s pays the contract bonus: %d $", who, q->a); break;
    case N2C_NEWS_PRIZE: snprintf(out, (size_t)size, "Prize money: %d $, %d points", q->a, q->b); break;
    case N2C_NEWS_SERIES: snprintf(out, (size_t)size, "Race series: place %d, prize money %d $", q->b, q->a); break;
    case N2C_NEWS_SPECIAL: snprintf(out, (size_t)size, "Special race: place %d, prize money %d $", q->b, q->a); break;
    case N2C_NEWS_HUNT: snprintf(out, (size_t)size, "%s. Prize money: %d $", q->b == 3 ? "You escaped the hunters" : q->b == 1 ? "The hunters have caught you" : q->b == 2 ? "The fox is caught" : "The fox has escaped", q->a); break;
    case N2C_NEWS_OUT:
        if (!q->a) { snprintf(out, (size_t)size, "Knocked out: you are out of the championship"); break; }
        driver_name(q->b, who, sizeof who);
        snprintf(out, (size_t)size, "%s is out of the championship", who);
        break;
    case N2C_NEWS_SEASON: snprintf(out, (size_t)size, "Season over: place %d in the championship", q->a); break;
    case N2C_NEWS_UP: snprintf(out, (size_t)size, "You move up to the %s league and win a key", league[q->a & 3]); break;
    case N2C_NEWS_MASTER: snprintf(out, (size_t)size, "You stay in the Master league and win its key"); break;
    case N2C_NEWS_STAY: snprintf(out, (size_t)size, "You stay in this league"); break;
    case N2C_NEWS_DOWN: snprintf(out, (size_t)size, "You go down to the %s league", league[q->a & 3]); break;
    case N2C_NEWS_NO_UP: snprintf(out, (size_t)size, "No promotion this time"); break;
    case N2C_NEWS_ALL_KEYS: snprintf(out, (size_t)size, "All twelve keys: you have won the game"); break;
    }
}

/* ---- the save text ---- */
typedef struct { char *to; int size, n; } out_text;
static void put(out_text *o, const char *word, const int *v, int nv, const char *tail)
{
    int i;
    if (o->n < o->size) o->n += snprintf(o->to + o->n, (size_t)(o->size - o->n), "%s", word);
    for (i = 0; i < nv && o->n < o->size; i++) o->n += snprintf(o->to + o->n, (size_t)(o->size - o->n), " %d", v[i]);
    if (tail && o->n < o->size) o->n += snprintf(o->to + o->n, (size_t)(o->size - o->n), " %s", tail[0] ? tail : "-");
    if (o->n < o->size) o->n += snprintf(o->to + o->n, (size_t)(o->size - o->n), "\n");
}
static void put_car(out_text *o, const char *word, const n2career_car *m, int age)
{
    int v[22], i, n = 0;
    v[n++] = age, v[n++] = m->paint;
    for (i = 0; i < N2C_PARTS; i++) v[n++] = m->part[i];
    v[n++] = m->nitro, v[n++] = m->km;
    for (i = 0; i < N2C_WEAR; i++) v[n++] = m->wear[i];
    v[n++] = m->hired;
    put(o, word, v, n, m->car);
}
int n2career_save(const n2career *c, char *to, int size)
{
    out_text o = {to, size, 0};
    int i, k;
    if (!c->on || size <= 0) return 0;
    put(&o, "openwr2ce n2career 1", NULL, 0, NULL);
    { const int v[] = {c->on, c->races, c->money, c->str[0], c->str[1], c->str[2], c->str[3], c->sponsor, c->keys, c->use[0], c->use[1], c->use[2], c->use[3],
                       c->at, c->special, c->driver, c->active, c->cls, c->market, (int)c->seed, c->booked, c->ended}; put(&o, "game", v, 22, NULL); }
    put(&o, "where", &c->where.weather, 1, c->where.level);
    for (i = 0; i < 3; i++) {
        const n2career_class *l = &c->c[i];
        { const int v[] = {i, l->league, l->next, l->season, l->placed, l->paid, l->basic, l->series, l->ko, l->best, l->best_league}; put(&o, "class", v, 11, NULL); }
        for (k = 0; k < N2C_DRIVERS; k++) { const int v[] = {i, k, l->points[k], l->grid[k], l->out[k], l->who[k]}; put(&o, "driver", v, 6, l->rival[k]); }
        for (k = 0; k < N2C_RACES; k++) if (l->plan[k].level[0]) { const int v[] = {i, k, l->plan[k].weather}; put(&o, "plan", v, 3, l->plan[k].level); }
        for (k = 0; k < l->nbefore + l->nnow; k++) {
            const int now = k >= l->nbefore;
            const n2career_run *r = now ? &l->now[k - l->nbefore] : &l->before[k];
            const int v[] = {i, now, r->place, r->points, r->standing, r->prize};
            put(&o, "run", v, 6, r->level);
        }
    }
    for (i = 0; i < c->ncar; i++) put_car(&o, "car", &c->car[i], 0);
    for (i = 0; i < c->nused; i++) put_car(&o, "used", &c->used[i], c->used_age[i]);
    for (i = 0; i < N2C_ITEMS; i++) if (c->item[i]) { const int v[] = {i, c->item[i]}; put(&o, "item", v, 2, NULL); }
    for (i = 0; i < 24; i++) if (c->set[i / 8][i % 8]) { const int v[] = {i / 8, i % 8, c->set[i / 8][i % 8]}; put(&o, "set", v, 3, NULL); }
    put(&o, "tally", c->tally, N2C_TALLIES, NULL);
    for (i = 0; i < c->nbook; i++) { const int v[] = {c->book[i].kind, c->book[i].cls, c->book[i].amount}; put(&o, "book", v, 3, c->book[i].what); }
    for (i = 0; i < c->nnews; i++) { const int v[] = {c->news[i].what, c->news[i].a, c->news[i].b}; put(&o, "news", v, 3, NULL); }
    for (i = 0; i < c->nclip; i++) put(&o, "clip", NULL, 0, c->clip[i]);
    put(&o, "end", NULL, 0, NULL);
    return o.n < size ? o.n : 0;
}

/* a line "word number number ... text": 1 = it is this word with so many numbers; tail: the text after them, "" for "-" */
static int get(const char *line, const char *word, int *v, int nv, char *tail, int size)
{
    const size_t w = strlen(word);
    const char *p = line + w;
    int i;
    if (strncmp(line, word, w) || (*p && *p != ' ')) return 0;
    for (i = 0; i < nv; i++) {
        char *e;
        const long long x = strtoll(p, &e, 10);
        if (e == p || (*e && *e != ' ')) return 0;
        v[i] = x > INT_MAX ? INT_MAX : x < INT_MIN ? INT_MIN : (int)x, p = e;
    }
    if (tail) {
        size_t n;
        while (*p == ' ') p++;
        n = strcspn(p, " ");
        if (!n || n >= (size_t)size) return 0;
        memset(tail, 0, (size_t)size), memcpy(tail, p, n);
        if (!strcmp(tail, "-")) tail[0] = 0;
    }
    return 1;
}
static int plain(const char *s) { return !strpbrk(s, "/\\:."); }           /* it becomes part of a path */
static void get_car(n2career_car *m, const int *v, const char *code)
{
    int i, n = 1;
    memset(m, 0, sizeof *m), copy(m->car, sizeof m->car, code);
    m->paint = clampi(v[n++], 0, 999);
    for (i = 0; i < N2C_PARTS; i++) m->part[i] = clampi(v[n++], 0, 5);
    m->nitro = clampi(v[n], 0, 1), n++;
    m->km = clampi(v[n], 0, 100000000), n++;
    for (i = 0; i < N2C_WEAR; i++) m->wear[i] = clampi(v[n++], 0, 100);
    m->hired = clampi(v[n], 0, 1);
}
int n2career_load(n2career *c, const char *text)
{
    static const int bad[4] = {80, 85, 75, 90};           /* 0x47e0b0: a strength out of 40 .. 120 (the last 60 .. 120) becomes this */
    n2career q;
    char line[200], tail[64];
    int v[24], i, k, first = 1, game = 0, classes = 0, ended = 0;
    if (!text || !table_rows("FahrerDB")) return 0;
    memset(&q, 0, sizeof q);
    q.races = N2C_SEASON_RACES, q.sponsor = -1;
    for (i = 0; i < 4; i++) q.use[i] = -1, q.str[i] = bad[i];
    for (i = 0; i < 3; i++) for (k = 0; k < N2C_DRIVERS; k++) q.c[i].who[k] = -1, q.c[i].grid[k] = k ? k : 8;
    while (*text) {
        const size_t n = strcspn(text, "\r\n"), m = n < sizeof line - 1 ? n : sizeof line - 1;
        memcpy(line, text, m), line[m] = 0, text += n, text += strspn(text, "\r\n");
        if (first) { if (strcmp(line, "openwr2ce n2career 1")) return 0; first = 0; continue; }
        if (get(line, "game", v, 22, NULL, 0)) {
            q.on = v[0] != 0, q.races = clampi(v[1], 4, N2C_RACES), q.money = clampi(v[2], -MONEY, MONEY);
            for (i = 0; i < 4; i++) q.str[i] = v[3 + i] >= (i < 3 ? 40 : 60) && v[3 + i] <= 120 ? v[3 + i] : bad[i];
            q.sponsor = clampi(v[7], -1, n2career_sponsors() - 1), q.keys = v[8] & 4095;
            for (i = 0; i < 4; i++) q.use[i] = clampi(v[9 + i], -1, N2C_CARS - 1);
            q.at = clampi(v[13], 0, table_rows("StreckenDB") > 0 ? table_rows("StreckenDB") - 1 : 0);
            q.special = clampi(v[14], 0, table_rows("SpecialTrophys") + 3), q.driver = clampi(v[15], 0, n2career_drivers() - 1);
            q.active = clampi(v[16], 0, 2), q.cls = clampi(v[17], 0, 2), q.market = v[18] != 0, q.seed = (unsigned)v[19], q.booked = clampi(v[20], 0, MONEY), q.ended = v[21] != 0, game = 1;
        } else if (get(line, "where", v, 1, tail, 24)) {
            if (plain(tail)) copy(q.where.level, sizeof q.where.level, tail), q.where.weather = clampi(v[0], 0, 7);
        } else if (get(line, "class", v, 11, NULL, 0)) {
            if (v[0] >= 0 && v[0] < 3) {
                n2career_class *l = &q.c[v[0]];
                classes |= 1 << v[0];
                l->league = clampi(v[1], 0, 3), l->next = clampi(v[2], 0, N2C_RACES - 1), l->season = clampi(v[3], 0, 1000000), l->placed = clampi(v[4], 0, N2C_RACES);
                l->paid = v[5] != 0, l->basic = v[6] != 0, l->series = v[7] != 0, l->ko = v[8] & 3, l->best = clampi(v[9], 0, 8), l->best_league = clampi(v[10], 0, 3);
            }
        } else if (get(line, "driver", v, 6, tail, 32)) {
            if (v[0] >= 0 && v[0] < 3 && v[1] >= 0 && v[1] < N2C_DRIVERS) {
                n2career_class *l = &q.c[v[0]];
                k = v[1];
                l->points[k] = clampi(v[2], 0, 100000), l->grid[k] = clampi(v[3], 1, 8), l->out[k] = k ? clampi(v[4], 0, 8) : 0;
                l->who[k] = clampi(v[5], -1, n2career_drivers() - 1);
                if (plain(tail)) copy(l->rival[k], sizeof l->rival[k], tail);
            }
        } else if (get(line, "plan", v, 3, tail, 24)) {
            if (v[0] >= 0 && v[0] < 3 && v[1] >= 0 && v[1] < N2C_RACES && plain(tail))
                copy(q.c[v[0]].plan[v[1]].level, 24, tail), q.c[v[0]].plan[v[1]].weather = clampi(v[2], 0, 7);
        } else if (get(line, "run", v, 6, tail, 24)) {
            if (v[0] >= 0 && v[0] < 3 && plain(tail)) {
                n2career_class *l = &q.c[v[0]];
                int *count = v[1] ? &l->nnow : &l->nbefore;
                if (*count < N2C_RACES) {
                    n2career_run *r = &(v[1] ? l->now : l->before)[(*count)++];
                    copy(r->level, sizeof r->level, tail);
                    r->place = clampi(v[2], -8, 8), r->points = clampi(v[3], 0, 100000), r->standing = clampi(v[4], 1, 8), r->prize = clampi(v[5], -MONEY, MONEY);
                }
            }
        } else if (get(line, "car", v, 22, tail, 32)) {
            if (q.ncar < N2C_CARS && tail[0] && plain(tail)) get_car(&q.car[q.ncar++], v, tail);
        } else if (get(line, "used", v, 22, tail, 32)) {
            if (q.nused < N2C_USED && tail[0] && plain(tail)) q.used_age[q.nused] = clampi(v[0], 0, 1000), get_car(&q.used[q.nused++], v, tail);
        } else if (get(line, "item", v, 2, NULL, 0)) {
            if (v[0] >= 0 && v[0] < N2C_ITEMS) q.item[v[0]] = clampi(v[1], 0, 999);
        } else if (get(line, "set", v, 3, NULL, 0)) {
            if (v[0] >= 0 && v[0] < 3 && v[1] >= 0 && v[1] < 8) q.set[v[0]][v[1]] = clampi(v[2], 0, N2C_ITEMS);
        } else if (get(line, "tally", v, N2C_TALLIES, NULL, 0)) {
            for (i = 0; i < N2C_TALLIES; i++) q.tally[i] = clampi(v[i], 0, MONEY);
        } else if (get(line, "book", v, 3, tail, 32)) {
            if (q.nbook < N2C_BOOK_LINES) {
                n2career_booking *b = &q.book[q.nbook++];
                b->kind = clampi(v[0], 0, N2C_BOOK_KINDS - 1), b->cls = clampi(v[1], 0, 2), b->amount = clampi(v[2], -2 * MONEY, 2 * MONEY), copy(b->what, sizeof b->what, tail);
            }
        } else if (get(line, "news", v, 3, NULL, 0)) {
            if (q.nnews < N2C_NEWS && v[0] >= 0 && v[0] < N2C_NEWS_KINDS) news(&q, v[0], clampi(v[1], -MONEY, MONEY), clampi(v[2], -1, 1000));
        } else if (get(line, "clip", v, 0, tail, 64))
            clip(&q, tail);
        else if (!strcmp(line, "end")) ended = 1;
    }
    if (first || !game || !q.on || classes != 7 || !ended) return 0;
    for (i = 0; i < 3; i++) {                             /* what a season cannot do without */
        n2career_class *l = &q.c[i];
        const int races = n2career_races(&q, i);
        if (l->next >= races) l->next = races - 1;
        for (k = 0; k < races; k++) if (!l->plan[k].level[0]) return 0;
    }
    for (i = 0; i < 4; i++)
        if (q.use[i] >= q.ncar || (q.use[i] >= 0 && n2career_class_of(q.car[q.use[i]].car) != i)) q.use[i] = -1;
    for (i = 0; i < 24; i++) if (q.set[i / 8][i % 8] && !q.item[q.set[i / 8][i % 8] - 1]) q.set[i / 8][i % 8] = 0;
    q.adapt = c->adapt, q.paid_repair = c->paid_repair;
    *c = q;
    return 1;
}
