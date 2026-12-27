/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the league career of N.I.C.E. 1, see n1career.h. "Ours" marks what the original does not do or what is not known of it. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "n1career.h"
#include "arms.h"

#define FIT(good) ((good) - N1C_NITRO)
#define CASH_MOST 50000000
/* the original's rules */
static const int g_points[6] = {10, 6, 4, 3, 2, 1};      /* pieces of the puzzle, too */
static const int g_begin[N1C_LEAGUES] = {4000, 6000, 9000}, g_fee[N1C_LEAGUES] = {2500, 4000, 5500}, g_puzzle[N1C_LEAGUES] = {9000, 13000, 19000};
static const int g_season[N1C_LEAGUES][3] = {{5000, 3000, 2000}, {8000, 5000, 3000}, {12000, 7000, 5000}};
static const signed char g_order[N1C_RACES] = {1, 4, 0, 2, 3, 5, 7, 10, 6, 8, 9, 11};
static const signed char g_wants[N1C_FITTED] = {N1C_REPAIR, N1C_NITRO, N1C_GUN, N1C_OIL, N1C_NAILS, N1C_BALLS, N1C_MINES, N1C_EMP, N1C_ROCKETS, N1C_SLASHER, N1C_BARRIER, N1C_SUCTION};      /* the computer drivers, in this order */
static const float g_weight[N1C_FITTED] = {.01f, .005f, .005f, .005f, .01f, .01f, .02f, .02f, .005f, .01f, .005f, 0};       /* of the power */
static const char *const g_model[N1C_LEAGUES] = {"N1Impala", "N1Mustang", "N1Hellcat"};
static const signed char g_paints[N1C_LEAGUES] = {21, 23, 20};      /* one more than there: "NUKE1" is in the Impala's folder, but in none of its lists */
static const char *const g_place[N1C_TRACKS / 2] = {"Egypt", "Maya", "Arctic", "Chicago", "Cactus", "China", "Greece", "SciFi", "Scotland", "Swiss", "Moscow", "Malta"};

static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int in(int v, int a, int b) { return v >= a && v <= b; }
/* the same number for the same career, season and thing each time: the program starts anew between two races */
static unsigned lot(const n1career *c, int season, int what) { unsigned h = (unsigned)c->seed * 2654435761u + (unsigned)season * 40503u + (unsigned)what * 9973u; h ^= h >> 15, h *= 0x85ebca6bu, h ^= h >> 13, h *= 0xc2b2ae35u; return h ^ h >> 16; }

/* ---- films. Which one when: as in the original's program (niceaio.exe, docs/formats.md) */
static void film(n1career *c, int what) { if (c->nclip < N1C_CLIPS) c->clip[c->nclip++] = what; }
static const char *const g_shop_film[N1C_GOODS] = {"MOTOR", "BREMSE", "REIFEN", "VERST", "FAHRWERK", "KOMPLSET", "NITRO", "OELWERF", "KUGELW", "NAGELW", "MINE", "MGUN", "EMP", "RAKWERF", "LEITPLF", "SUCCER", "WHEEL", "FIRSTAID"};
static int film_known(int v) { return in(v, 1, 55) || in(v, N1C_FILM_IMPALA, N1C_FILM_REPAIR) || in(v, N1C_FILM_SHOP, N1C_FILM_SHOP + N1C_GOODS - 1); }
static void pilot(n1career *c, int from, int to) { film(c, from + (int)(lot(c, c->season, 300 + c->at + 97 * c->duels + 1009 * from) % (unsigned)(to - from + 1))); }     /* one of them by lot */
int n1career_clip_next(n1career *c, char *path, int size)
{
    static const char *const named[5] = {"IMPALA", "HELLCAT", "EXTRO", "DRUNKEN"};
    int v;
    if (c->nclip <= 0) return 0;
    v = c->clip[0];
    memmove(c->clip, c->clip + 1, sizeof c->clip - sizeof c->clip[0]), c->clip[N1C_CLIPS - 1] = 0, c->nclip--;
    if (in(v, 1, 55)) snprintf(path, (size_t)size, "VIDEOS/HELLPILOT/HELLP%02d.AVI", v);
    else if (v == N1C_FILM_REPAIR) snprintf(path, (size_t)size, "A/REPAIR.FLI");
    else if (in(v, N1C_FILM_SHOP, N1C_FILM_SHOP + N1C_GOODS - 1)) snprintf(path, (size_t)size, "A/%s.FLI", g_shop_film[v - N1C_FILM_SHOP]);
    else snprintf(path, (size_t)size, "VIDEOS/%s.AVI", in(v, N1C_FILM_IMPALA, N1C_FILM_DRUNKEN) ? named[v - N1C_FILM_IMPALA] : "");
    return 1;
}

/* ---- what is read from the game */
void n1book_new(n1book *b)                               /* all ours */
{
    static const int part[N1C_PARTS][N1C_LEAGUES] = {{3600, 5600, 8600}, {1800, 2800, 4200}, {900, 900, 900}, {2700, 4200, 6400}, {2500, 4000, 6000}};
    static const int fit[N1C_FITTED][3] = {{2400, 5, 110}, {1800, 5, 60}, {1600, 5, 90}, {2300, 5, 90}, {5000, 2, 650}, {900, 5, 50}, {4200, 2, 900}, {5200, 2, 700}, {14000, 0, 0}, {11000, 0, 0}, {2200, 0, 0}, {300, 5, 60}};
    static const int prize[N1C_LEAGUES][3] = {{7500, 5500, 3500}, {9500, 7000, 5500}, {12500, 9500, 7500}};
    static const char *const first[20] = {"Alan", "Bea", "Carl", "Dora", "Evan", "Fay", "Greg", "Holly", "Ian", "Judy", "Kurt", "Lena", "Milo", "Nora", "Otto", "Pia", "Quinn", "Rosa", "Sven", "Tess"};
    static const char *const last[20] = {"Asher", "Bolt", "Crane", "Dunn", "Ember", "Frost", "Gable", "Hook", "Irons", "Jolt", "Kessel", "Lark", "Moss", "Nock", "Orr", "Pike", "Quill", "Rook", "Stark", "Thorn"};
    int i, k;
    memset(b, 0, sizeof *b);
    for (k = 0; k < N1C_LEAGUES; k++) {
        for (i = 0; i < N1C_PARTS; i++) b->good[i].price[k] = part[i][k], b->good[N1C_SET].price[k] += part[i][k];
        for (i = 0; i < N1C_FITTED; i++) b->good[N1C_NITRO + i].price[k] = fit[i][0], b->good[N1C_NITRO + i].clip = fit[i][1], b->good[N1C_NITRO + i].round = fit[i][2];
    }
    memcpy(b->prize, prize, sizeof prize);
    for (i = 0; i < N1C_PEOPLE; i++) snprintf(b->name[i], sizeof b->name[i], "%s %s", first[i % 20], last[(i * 7 + i / 20 * 5) % 20]);
}
static int word(const uint8_t *p) { return (int)(p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24); }
/* 26 goods of 21 bytes: number, price by league, rounds, price of a round. The numbers are what it is known by */
#define GOODS_LONG (26 * 21)
static size_t goods(n1book *b, const uint8_t *e, size_t n)       /* where it ends, 0 = not found */
{
    static const uint8_t id[26] = {0, 1, 2, 3, 4, 16, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 20, 21, 22, 23, 24, 25};
    size_t at; int i, k;
    for (at = 0; at + GOODS_LONG <= n; at++) {
        const uint8_t *p = e + at; n1book q = *b; int good = 1;
        for (i = 0; i < 26 && p[i * 21] == id[i]; i++) ;
        if (i < 26) continue;
        for (i = 0; i < 26; i++) {
            const uint8_t *s = p + i * 21 + 1; const int what = id[i] < 5 ? id[i] : id[i] == 16 ? N1C_SET : id[i] <= 15 ? N1C_NITRO + id[i] - 5 : id[i] == 20 ? N1C_REPAIR : -1;
            if (what < 0) continue;
            for (k = 0; k < N1C_LEAGUES; k++) { q.good[what].price[k] = word(s + (what < N1C_NITRO ? k * 4 : 0)); good &= in(q.good[what].price[k], 1, 1000000); }
            q.good[what].clip = what < N1C_NITRO ? 0 : word(s + 12), q.good[what].round = q.good[what].clip ? word(s + 16) : 0;
            good &= in(q.good[what].clip, 0, 5) && in(q.good[what].round, 0, 100000);
        }
        if (good) { *b = q; return at + GOODS_LONG; }
    }
    return 0;
}
static int prizes(n1book *b, const uint8_t *e, size_t n) /* they stand between the points and the pieces, which are the same numbers */
{
    size_t at; int i;
    for (at = 0; at + 23 * 4 <= n; at++) {
        for (i = 0; i < 6 && word(e + at + i * 4) == g_points[i] && word(e + at + (17 + i) * 4) == g_points[i]; i++) ;
        if (i < 6) continue;
        for (i = 0; i < 9 && in(word(e + at + (8 + i) * 4), 1, 1000000); i++) ;
        if (i < 9) continue;
        for (i = 0; i < 9; i++) b->prize[i / 3][i % 3] = word(e + at + (8 + i) * 4);
        return 1;
    }
    return 0;
}
static int limits(n1book *b, const uint8_t *e, size_t n, size_t at)        /* right behind the goods, on the next multiple of four */
{
    int skip, i, k, t;
    for (skip = 0; skip < 4; skip++) {
        for (i = 0; at + skip + (i + 1) * 4u <= n && i <= 144 && in(word(e + at + skip + i * 4), 30000, 300000); i++) ;
        if (i != 72 && i != 144) continue;               /* without or with the TRACK PACK */
        for (k = 0; k < 6; k++) for (t = 0; t < i / 6; t++) b->limit[k / 3][k % 3][t] = word(e + at + skip + (k * (i / 6) + t) * 4);
        return 1;
    }
    return 0;
}
static int say(char *to, int size, const char *t)        /* Windows' letters to UTF-8 */
{
    int n = 0;
    for (; *t && n < size - 3; t++) { const uint8_t c = (uint8_t)*t; if (c < 0x20 || c == 0x7f || in(c, 0x80, 0x9f)) continue; if (c < 0x80) to[n++] = (char)c; else to[n++] = (char)(0xc0 | c >> 6), to[n++] = (char)(0x80 | (c & 63)); }
    to[n] = 0;
    return n;
}
static void called(char to[64], const char *first, const char *last, const char *nick)
{
    char a[42], b[42], c[42];
    say(a, sizeof a, first), say(b, sizeof b, last), say(c, sizeof c, nick);
    if (strlen(a) + strlen(b) + strlen(c) + 5 > 64) c[0] = 0, a[20] = 0;                   /* cannot be with names of 19 letters without accents */
    while (a[0] && (a[strlen(a) - 1] & 0xc0) == 0xc0) a[strlen(a) - 1] = 0;                /* no half letter */
    snprintf(to, 64, c[0] ? "%s \"%s\" %s" : "%s%s %s", a, c, b);
}
static int people(n1book *b, const uint8_t *e, size_t n) /* the English one: 40 records, each with the number of a face, two people have the same, and three names of 20 bytes */
{
    enum { LONG = 0x224 }; size_t at; int i, k, f;
    for (at = 0; at + N1C_PEOPLE * LONG <= n; at++) {
        if (e[at] || e[at + LONG] || e[at + 2 * LONG] != 1) continue;
        for (i = 0; i < N1C_PEOPLE; i++) {
            const uint8_t *p = e + at + i * LONG;
            if (word(p) != i / 2) break;
            for (f = 0; f < 3; f++) { const uint8_t *t = p + 4 + f * 20; for (k = 0; k < 20 && t[k]; k++) if (t[k] < 0x20) break; if (!k || k == 20 || t[k]) break; }
            if (f < 3) break;
        }
        if (i < N1C_PEOPLE) continue;
        for (i = 0; i < N1C_PEOPLE; i++) { const char *p = (const char *)e + at + i * LONG + 4; called(b->name[i], p, p + 20, p + 40); }
        return 1;
    }
    return 0;
}
/* The German one has them in its file of texts, which is written with a key that stands in the program. Any word of it is tried: with the right one
 * the file begins with numbers. A text is its number, how many lines, a line we do not need, then the lines in quotes */
#define TEXT_FIRST 258                                   /* first name, last name, nick name of driver 0 */
#define TEXT_LAST (TEXT_FIRST + 3 * N1C_PEOPLE)
static int texts(n1book *b, const char *t, size_t m)
{
    char (*w)[20] = calloc(TEXT_LAST - TEXT_FIRST, 20); size_t at = 0; int count, id, lines, k, got = 0;
#define LINE(s, l) { s = t + at; while (at < m && t[at] != '\n') at++; l = (int)(t + at - s); if (at < m) at++; while (l && (s[l - 1] == '\r' || s[l - 1] == ' ')) l--; while (l && *s == ' ') s++, l--; }
    const char *s; int l;
    if (!w) return 0;
    LINE(s, l) count = l && l < 7 ? atoi(s) : 0;
    while (at < m && in(count, TEXT_LAST, 100000)) {
        LINE(s, l) if (!l || l > 6 || !in(*s, '0', '9')) break;
        id = atoi(s);
        LINE(s, l) if (!l || l > 3 || !in(*s, '0', '9')) break;
        lines = atoi(s);
        LINE(s, l)
        for (k = 0; k < lines && at < m; k++) {
            LINE(s, l)
            if (in(id, TEXT_FIRST, TEXT_LAST - 1) && lines == 1 && l > 2 && l < 22 && s[0] == '"' && s[l - 1] == '"' && !w[id - TEXT_FIRST][0]) memcpy(w[id - TEXT_FIRST], s + 1, (size_t)l - 2), got++;
        }
    }
#undef LINE
    if (got == TEXT_LAST - TEXT_FIRST) for (k = 0; k < N1C_PEOPLE; k++) called(b->name[k], w[k * 3], w[k * 3 + 1], w[k * 3 + 2]);
    free(w);
    return got == TEXT_LAST - TEXT_FIRST;
}
/* The records the game comes with. The English program has them as 36 records of 168 bytes (league * 12 + track): a name of 80 bytes and
 * the time in ms of the test drive, the same of the race. */
static int lap_ms(int v) { return in(v, 20000, 600000); }
static int records(n1book *b, const uint8_t *e, size_t n)
{
    enum { ONE = 168, ALL = 36 };
    size_t at; int k;
    for (at = 0; at + (size_t)ONE * ALL <= n; at++) {
        for (k = 0; k < ALL * 2; k++) {
            const uint8_t *p = e + at + k * (ONE / 2), *q = memchr(p, 0, 80);
            if (!q || q - p < 3 || !memchr(p, '"', (size_t)(q - p)) || !lap_ms(word(p + 80))) break;
        }
        if (k < ALL * 2) continue;
        for (k = 0; k < ALL * 2; k++) { const uint8_t *p = e + at + k * (ONE / 2); n1record *r = &b->record.r[k / 24][k / 2 % 12][k % 2]; r->ms = word(p + 80), say(r->name, sizeof r->name, (const char *)p); }
        return 1;
    }
    return 0;
}
/* The German one has the times in its code and the names in nr2.txt, two texts in a row for each of the 36: for every record
 * "mov ecx, eax; mov eax, <text of the test drive's>; mov ebx, <its time>; call", and shortly before it "push <the race's time>".
 * Gives the number of the first text, the times in ms; 0 = not found */
static int record_times(const uint8_t *e, size_t n, int ms[36][2])
{
    int id[36], t0[36], t1[36], got = 0, first = 1 << 30, i, k; size_t at, back;
    for (at = 80; at + 13 <= n && got < 36; at++) {
        if (e[at] != 0x89 || e[at + 1] != 0xc1 || e[at + 2] != 0xb8 || e[at + 7] != 0xbb || e[at + 12] != 0xe8) continue;
        const int text = word(e + at + 3), a = word(e + at + 8);
        if (!in(text, 1, 30000) || !lap_ms(a)) continue;
        for (back = 5; back <= 80 && !(e[at - back] == 0x68 && lap_ms(word(e + at - back + 1))); back++) ;
        if (back > 80) continue;
        id[got] = text, t0[got] = a, t1[got] = word(e + at - back + 1), got++;
    }
    if (got != 36) return 0;
    for (i = 0; i < 36; i++) first = id[i] < first ? id[i] : first;
    memset(ms, 0, sizeof(int[36][2]));
    for (i = 0; i < 36; i++) { k = id[i] - first; if (k % 2 || k / 2 >= 36 || ms[k / 2][0]) return 0; ms[k / 2][0] = t0[i], ms[k / 2][1] = t1[i]; }
    return first;
}
static void record_names(n1book *b, const char *t, size_t m, const uint8_t *e, size_t n)
{
    int ms[36][2], got[72] = {0}, count = 0, i; const int first = record_times(e, n, ms); size_t at = 0;
#define LINE(s, l) { s = t + at; while (at < m && t[at] != '\n') at++; l = (int)(t + at - s); if (at < m) at++; while (l && (s[l - 1] == '\r' || s[l - 1] == ' ')) l--; while (l && *s == ' ') s++, l--; }
    if (!first) return;
    while (at < m) {
        const char *s; int l, id, k;
        LINE(s, l) if (!l || l > 6 || !in(*s, '0', '9')) continue;
        id = atoi(s); if (!in(id, first, first + 71)) continue;
        LINE(s, l) if (l != 1 || *s != '1') continue;
        LINE(s, l)
        LINE(s, l) k = id - first;
        if (l > 2 && l < 66 && s[0] == '"' && s[l - 1] == '"' && !got[k]) {
            char one[66]; n1record *r = &b->record.r[k / 24][k / 2 % 12][k % 2];
            memcpy(one, s + 1, (size_t)l - 2), one[l - 2] = 0, say(r->name, sizeof r->name, one), got[k] = 1, count++;
        }
    }
#undef LINE
    if (count != 72) { memset(&b->record, 0, sizeof b->record); return; }
    for (i = 0; i < 72; i++) b->record.r[i / 24][i / 2 % 12][i % 2].ms = ms[i / 2][i % 2];
    b->from |= N1C_RECORDS;
}
static int coded(n1book *b, const uint8_t *e, size_t n, const uint8_t *text, size_t m)
{
    size_t at, l, i; char *t = m > 64 && m < 4000000 ? malloc(m + 1) : NULL; int tries = 0, done = 0;
    if (!t) return 0;
    for (at = 0; at < n && !done && tries < 50; at += l + 1) {
        for (l = 0; at + l < n && e[at + l]; l++) ;
        if (l < 16 || at + l == n) continue;
        for (i = 0; i < 16; i++) { const int c = text[i] ^ e[at + i % l]; if (!in(c, '0', '9') && c != ' ' && c != '\r' && c != '\n' && c != '"') break; }
        if (i < 16) continue;
        for (tries++, i = 0; i < m; i++) t[i] = (char)(text[i] ^ e[at + i % l]);
        t[m] = 0, done = texts(b, t, m);
        if (done) record_names(b, t, m, e, n);
    }
    free(t);
    return done;
}
/* what a strong computer driver needs here for a lap in the Mustang, 1/10 s, measured: see to_beat */
static const short g_lap[N1C_TRACKS] = {2030, 2194, 1672, 2013, 1793, 1985, 2127, 1964, 1853, 1824, 2197, 1992, 1562, 1935, 1904, 1809, 1725, 1674, 1878, 1527, 1305, 1956, 1299, 1572};
/* ours: the records are for the speeds of the original as well, no car gets round here so quickly. The names stay, the times are those of a strong driver here,
 * and as much less without opponents as there */
static void records_here(n1book *b)
{
    static const float of[N1C_LEAGUES] = {1.03f, 1, .945f}; int l, t;
    for (l = 0; l < N1C_LEAGUES; l++) for (t = 0; t < 12; t++) {
        n1record *r = b->record.r[l][t]; const float race = g_lap[t] * 100 * of[l], less = r[1].ms > 0 ? clamp((int)(1000.f * r[0].ms / r[1].ms), 900, 1000) / 1000.f : 1;
        if (r[1].ms > 0) r[1].ms = (int)race; if (r[0].ms > 0) r[0].ms = (int)(race * less);
    }
}
int n1book_read(n1book *b, const uint8_t *exe, size_t n, const uint8_t *text, size_t m)
{
    size_t end;
    n1book_new(b);
    if (!exe) return 0;
    if ((end = goods(b, exe, n))) b->from |= N1C_PRICES | (limits(b, exe, n, end) ? N1C_TIMES : 0);
    if (prizes(b, exe, n)) b->from |= N1C_PRIZES;
    if (people(b, exe, n) || (text && coded(b, exe, n, text, m))) b->from |= N1C_NAMES;
    if (records(b, exe, n)) b->from |= N1C_RECORDS;      /* the German ones have come with the names above */
    if (b->from & N1C_RECORDS) records_here(b);
    return b->from;
}

/* ---- cars and money */
static int allowed(const n1career *c, int good)          /* the Hellcat takes no nitro */
{
    if (good == N1C_NITRO) return c->league != N1C_HELLCAT;
    if (good == N1C_OIL || good == N1C_BALLS || good == N1C_NAILS || good == N1C_MINES) return c->arms & 1;
    if (good == N1C_GUN || good == N1C_EMP || good == N1C_ROCKETS) return c->arms >> 1 & 1;
    return good != N1C_SLASHER || c->arms;
}
static void pay(n1driver *d, int cash) { d->cash = clamp(d->cash + cash, 0, CASH_MOST); }
static int full(const n1book *b, int good) { return b->good[good].clip ? b->good[good].clip : 5; }                     /* no clip: five uses */
static int fitted(const n1career *c, const n1book *b, int good) { return b->good[good].price[c->league] + b->good[good].clip * b->good[good].round; }       /* with a full clip */
static int mend(const n1career *c, const n1book *b, const n1driver *d, int percent)       /* the parts cost nothing: half the price of what is fitted for 100 % */
{
    int i, sum = 0;
    for (i = 0; i < N1C_FITTED; i++) if (d->load[i] >= 0) sum += b->good[N1C_NITRO + i].price[c->league] * percent / 200;
    return sum;
}
static int value(const n1career *c, const n1book *b, const n1driver *d, int good)         /* all of it, as new */
{
    if (good < N1C_PARTS) return b->good[good].price[c->league] * d->part[good];
    return good >= N1C_NITRO && d->load[FIT(good)] >= 0 ? b->good[good].price[c->league] + (b->good[good].clip ? d->load[FIT(good)] * b->good[good].round : 0) : 0;
}
static int worth(const n1career *c, const n1book *b, const n1driver *d, int good) { const int v = value(c, b, d, good); return good < N1C_PARTS ? v / 2 : (int)(v * (long long)(100 - d->hurt / 100) / 200); }

/* a computer driver between two races. After one: mended, loaded, repair kit and nitro. Before the next the same, then who was among the first
 * three fits what is missing, and the others, or who has all, make the car better */
static void shop(const n1career *c, const n1book *b, n1driver *d, int before)
{
    int i, p, missing = 0;
    if (before && !c->at) { for (i = 0; i < N1C_FITTED; i++) { const int g = g_wants[i]; if (allowed(c, g) && d->load[FIT(g)] < 0 && fitted(c, b, g) <= d->cash) pay(d, -fitted(c, b, g)), d->load[FIT(g)] = full(b, g); } return; }
    for (p = 0; p < d->hurt / 100 && mend(c, b, d, p + 1) <= d->cash; p++) ;
    pay(d, -mend(c, b, d, p)), d->hurt -= p * 100;
    for (i = 0; i < N1C_FITTED; i++) {
        const int g = g_wants[i]; int *l = &d->load[FIT(g)];
        if (!allowed(c, g) || *l < 0) continue;
        if (!b->good[g].clip) { *l = full(b, g); continue; }
        while (*l < b->good[g].clip && b->good[g].round <= d->cash) ++*l, pay(d, -b->good[g].round);
    }
    for (i = 0; i < 2; i++) { const int g = g_wants[i]; if (allowed(c, g) /* ours: there the Hellcats get their nitro */ && d->load[FIT(g)] < 0 && fitted(c, b, g) <= d->cash) pay(d, -fitted(c, b, g)), d->load[FIT(g)] = full(b, g); }
    if (!before) return;
    if (d->place <= 3) {
        for (i = 0; i < N1C_FITTED; i++) { const int g = g_wants[i]; if (!allowed(c, g) || d->load[FIT(g)] >= 0) continue; missing = 1; if (fitted(c, b, g) <= d->cash) pay(d, -fitted(c, b, g)), d->load[FIT(g)] = full(b, g); }
        if (missing) return;
    }
    for (i = 0; i < N1C_PARTS; i++) if (d->part[i] < N1C_LEVELS) { if (b->good[i].price[c->league] > d->cash) return; d->part[i]++, pay(d, -b->good[i].price[c->league]); }
}

/* ---- seasons */
void n1career_new(n1career *c) { memset(c, 0, sizeof *c), c->strength = 1, c->laps = 3 /* ours: they last twice as long here */, c->arms = 3, c->pace = 100; }
int n1career_add(n1career *c, int track, int light)
{
    if (c->state != N1C_PLAN || c->n >= N1C_RACES || !in(track, 0, N1C_TRACKS - 1) || !in(light, N1C_BY_LOT, N1C_NIGHT)) return 0;
    memset(&c->race[c->n], 0, sizeof *c->race), c->race[c->n].track = track, c->race[c->n++].light = light, c->plan = N1C_OWN;
    return 1;
}
static void season(n1career *c, int league)              /* all begin anew: money, cars, opponents; only the score stays */
{
    int i, k, n = 1, taken[N1C_PEOPLE / 2] = {0}, paint[32] = {0};
    c->league = league, c->season++, c->at = c->ready = c->solved = c->duels = 0, c->pieces = 2 /* a gift */, c->state = N1C_SEASON;
    for (i = 0; i < c->n; i++) c->race[i].place = c->race[i].cash = c->race[i].points = c->race[i].fast = 0;
    c->paint = clamp(c->paint, 0, g_paints[league] - 1), paint[c->paint] = 1;
    for (i = 0; i < N1C_CARS; i++) {
        n1driver *d = &c->car[i];
        memset(d, 0, sizeof *d), d->who = -1, d->paint = c->paint, d->cash = g_begin[league], d->place = i + 1;      /* the player starts in front, later all as the last race ended */
        for (k = 0; k < N1C_FITTED; k++) d->load[k] = -1;
        if (!i) continue;
        do d->who = (int)(lot(c, c->season, 100 + n++) % N1C_PEOPLE); while (taken[d->who / 2]);         /* two by two they are the same person */
        do d->paint = (int)(lot(c, c->season, 100 + n++) % (unsigned)g_paints[league]); while (paint[d->paint]);
        taken[d->who / 2] = paint[d->paint] = 1;
    }
}
int n1career_begin(n1career *c, int seed)
{
    int i;
    if (c->state != N1C_PLAN || !in(c->league, 0, N1C_LEAGUES - 1) || !in(c->plan, 0, N1C_PLANS - 1) || (c->plan == N1C_OWN && c->n < 3)) return 0;
    if (c->plan != N1C_OWN) {
        c->n = c->plan == N1C_FIRST || c->plan == N1C_SECOND ? N1C_RACES / 2 : N1C_RACES;
        for (i = 0; i < c->n; i++) memset(&c->race[i], 0, sizeof *c->race), c->race[i].track = g_order[i + (c->plan == N1C_SECOND ? 6 : 0)] + (c->plan == N1C_PACK ? 12 : 0);
    }
    c->seed = seed & 0xffffff, c->score = c->season = 0, season(c, c->league);
    return 1;
}
void n1career_order(const n1career *c, int *who)         /* with equal points who has the higher number comes first: the player is always behind, as there */
{
    int i, k, n;
    for (i = 0; i < N1C_CARS; i++) { for (n = k = 0; k < N1C_CARS; k++) n += k != i && (c->car[k].points > c->car[i].points || (c->car[k].points == c->car[i].points && k > i)); who[n] = i; }
}
static int rank(const n1career *c, int car) { int who[N1C_CARS], i; for (n1career_order(c, who), i = 0; who[i] != car; i++) ; return i + 1; }
static void up_film(n1career *c) { film(c, c->league == N1C_IMPALA ? N1C_FILM_IMPALA : N1C_FILM_HELLCAT); }          /* the one of the league just left */
/* the pilot when a season is over, by the place in its standings; 4th to 6th below the Hellcats hear nothing until they have chosen */
static void season_film(n1career *c, int place)
{
    if (place <= 3) {
        static const signed char from[3] = {28, 31, 34};
        if (c->league == N1C_HELLCAT && place == 1) pilot(c, 49, 52); else pilot(c, from[place - 1], from[place - 1] + 2);
    } else if (c->league == N1C_HELLCAT) pilot(c, 38, 39);
    else if (place > 6) pilot(c, 37, 39);
}
int n1career_score(const n1career *c, const n1book *b)
{
    const n1driver *d = &c->car[0]; int i, sum = d->cash;
    if (c->state == N1C_PLAN || c->state == N1C_DONE) return c->score;
    for (i = 0; i < N1C_GOODS; i++) if (i != N1C_SET) sum += worth(c, b, d, i);
    return clamp(c->score + sum / 1000 + d->points, 0, CASH_MOST);
}
int n1career_offers(const n1career *c)
{
    const int place = c->state == N1C_OVER ? rank(c, 0) : 0;
    if (!place) return 0;
    if (c->league == N1C_HELLCAT) return N1C_STAY | (place <= 3 ? N1C_END : 0);
    return N1C_STAY | (place <= 3 ? N1C_UP : place <= 6 ? N1C_TRY : 0);
}
int n1career_choose(n1career *c, const n1book *b, int what)
{
    if (!(n1career_offers(c) & what) || (what & (what - 1))) return 0;
    if (what == N1C_TRY) { pilot(c, 40, 42), c->state = N1C_QUALIFY; return 1; }
    c->score = n1career_score(c, b);
    if (what == N1C_UP) up_film(c);
    else if (what == N1C_END) film(c, N1C_FILM_END), film(c, N1C_FILM_DRUNKEN);
    else if (c->league != N1C_HELLCAT && rank(c, 0) <= 6) pilot(c, rank(c, 0) <= 3 ? 37 : 38, 39);        /* staying although one might go up, or try */
    if (what == N1C_END) c->titles++, c->state = N1C_DONE; else season(c, c->league + (what == N1C_UP));
    return 1;
}

/* ---- races */
static void start(const n1career *c, const n1book *b, n1race *r, int car, int league, int grid, int plain)
{
    static const signed char hard[3] = {80, 90, 100};    /* the power of the others by strength */
    n1start *s = &r->car[r->cars++]; const n1driver *d = &c->car[car]; const int strong = clamp(c->strength, 0, 2); int i;
    memset(s, 0, sizeof *s), s->car = car, s->model = g_model[league], s->paint = clamp(car ? d->paint : c->paint, 0, g_paints[league] - 1), s->grid = grid, s->face = car ? d->who / 2 : -1;
    if (car) snprintf(s->name, sizeof s->name, "%s", b->name[d->who]);
    s->strength = car ? hard[strong] : 100, s->hurt = plain ? 0 : d->hurt / 100.f;
    for (i = 0; i < N1C_PARTS; i++) s->part[i] = plain ? 0 : d->part[i];
    s->power = 1 + .1f * s->part[N1C_ENGINE] - .05f * s->part[N1C_BODY], s->brakes = 1 + .1f * s->part[N1C_BRAKES], s->grip = 1 + .05f * s->part[N1C_TYRES];
    s->stiff = 1 + .05f * s->part[N1C_SPRINGS], s->body = 1 + .2f * s->part[N1C_BODY] - .05f * s->part[N1C_SPRINGS];
    for (i = 0; i < N1C_FITTED; i++) {
        s->load[i] = plain || !allowed(c, N1C_NITRO + i) ? -1 : d->load[i];
        if (s->load[i] >= 0) s->power -= g_weight[i];
        /* weaker opponents have weapons but do not use them all */
        if (car && s->load[i] > 0 && ((strong < 2 && (i == FIT(N1C_ROCKETS) || i == FIT(N1C_EMP))) || (!strong && (i == FIT(N1C_OIL) || i == FIT(N1C_MINES) || i == FIT(N1C_NAILS) || i == FIT(N1C_BALLS))))) s->load[i] = 0;
    }
    s->power *= s->strength / 100.f;
}
static void where(const n1career *c, n1race *r, int kind, int track, int night, int laps)
{
    memset(r, 0, sizeof *r), r->kind = kind, r->track = track, r->way = 1, r->laps = clamp(laps, 1, 20), r->night = night, r->fierce = c->fierce != 0;
    snprintf(r->scenery, sizeof r->scenery, "n2_N1%s%d", g_place[track / 12 * 6 + track % 6], 1 + track % 12 / 6);
}
/* the lap to beat, ms. Ours: the original's times are for its own speeds, 2.2 to 2.5 times quicker than any car gets round here. So: what a computer
 * driver needs here in the Mustang (1/10 s, measured; the Hellcat takes .945 of it), and the steps between the strengths as the original has them */
static int to_beat(const n1book *b, int league, int strength, int track)
{
    const int k = clamp(league, 0, 1), t = clamp(track, 0, N1C_TRACKS - 1), own = b->limit[k][strength][t], middle = b->limit[k][1][t]; static const float step[3] = {1.045f, 1, .97f};
    return (int)(g_lap[t] * 100 * (k ? .945f : 1) * (own > 0 && middle > 0 ? clamp(1000 * own / middle, 900, 1100) / 1000.f : step[strength]));
}
int n1career_next(n1career *c, const n1book *b, n1race *r)
{
    int i, who[N1C_CARS];
    if (c->state == N1C_SEASON) {
        const n1event *e = &c->race[c->at];
        if (!c->ready) for (c->ready = i = 1; i < N1C_CARS; i++) shop(c, b, &c->car[i], 1);
        where(c, r, N1C_LEAGUE, e->track, e->light ? e->light == N1C_NIGHT : (int)(lot(c, c->season, c->at) & 1), c->laps);
        for (i = 0; i < N1C_CARS; i++) start(c, b, r, i, c->league, c->car[i].place, 0);
        return 1;
    }
    if (c->state != N1C_QUALIFY) return 0;
    /* in the car of the next league, all as built, against two from place 5 on */
    i = (int)(lot(c, c->season, 50) % 12) + (c->plan == N1C_PACK ? 12 : 0);
    where(c, r, N1C_LIMIT, i, (int)(lot(c, c->season, 51) & 1), c->laps < 3 ? c->laps : 3 /* ours: a lap lasts so much longer */), r->limit = (int)((long long)to_beat(b, c->league, clamp(c->strength, 0, 2), i) * clamp(c->pace, 50, 200) / 100);
    start(c, b, r, 0, c->league + 1, 3, 1);
    for (n1career_order(c, who), i = 4; i < 7 && r->cars < 3; i++) if (who[i]) start(c, b, r, who[i], c->league + 1, 3 - r->cars, 1);
    return 1;
}
void n1career_again(n1race *r)
{
    int i; const int had = r->car[0].grid;
    for (i = 1; i < r->cars && i < N1C_CARS; i++) if (r->car[i].grid == r->cars) r->car[i].grid = had, r->car[0].grid = r->cars;
}
static int stake(const n1driver *d, int for_cash) { return for_cash ? d->cash : d->points; }
int n1career_dares(const n1career *c, int rival, int bet, int for_cash)   /* less than three quarters of what it has, and not against somebody far better */
{
    const n1driver *d = &c->car[clamp(rival, 1, N1C_CARS - 1)];
    if (!in(rival, 1, N1C_CARS - 1) || c->state != N1C_SEASON || !c->at || bet < 1 || bet > stake(&c->car[0], for_cash)) return 0;
    if (rank(c, 0) + 2 <= rank(c, rival) && c->car[0].place + 2 <= d->place) return 0;
    return bet < (long long)stake(d, for_cash) * 75 / 100;
}
int n1career_duel(n1career *c, const n1book *b, int rival, int bet, int for_cash, int laps, n1race *r)
{
    if (!n1career_dares(c, rival, bet, for_cash)) return 0;
    where(c, r, N1C_DUEL, c->race[c->at - 1].track, 0, clamp(laps, 3, 20) /* ours: there from 5 on */), r->bet = bet, r->for_cash = for_cash != 0;     /* on the last track, by day */
    start(c, b, r, 0, c->league, 2, 0), start(c, b, r, rival, c->league, 1, 0);
    return 1;
}
int n1career_test(n1career *c, const n1book *b, int track, int night, int all, n1race *r)
{
    int i;
    if (c->state != N1C_SEASON || !in(track, 0, N1C_TRACKS - 1) || c->car[0].cash < (all ? 10 : 5)) return 0;
    pay(&c->car[0], all ? -10 : -5), where(c, r, N1C_TEST, track, night != 0, 20), start(c, b, r, 0, c->league, 1, 0), r->car[0].hurt = 0;
    if (all) for (i = 0; i < N1C_FITTED; i++) r->car[0].load[i] = allowed(c, N1C_NITRO + i) ? full(b, N1C_NITRO + i) : -1;
    return 1;
}
/* what the race did to a car: over 90 % all that is fitted is gone, but it is mended; a wreck loses a level of each part as well */
static int suffers(const n1book *b, n1driver *d, const n1start *s, int out, float hurt, const int *left)
{
    const int most = 5 - d->hurt / 2000; int i, lost = out ? 3 : hurt > 90 ? 1 : 0;       /* a car that went damaged into the race keeps fewer rounds */
    for (i = 0; i < N1C_FITTED; i++) {
        if (lost) { d->load[i] = -1; continue; }
        if (d->load[i] > 0 && s->load[i] > 0) d->load[i] = clamp(left[i], 0, d->load[i]);
        if (b->good[N1C_NITRO + i].clip && d->load[i] > most) d->load[i] = most;
    }
    if (out) for (i = 0; i < N1C_PARTS; i++) if (d->part[i]) d->part[i]--;
    d->hurt = lost || !(hurt > 0) ? 0 : (int)(hurt * 100);
    return lost;
}
static void pieces(n1career *c, int n, n1verdict *v)
{
    const int had = c->pieces;
    c->pieces = clamp(had + n, 0, N1C_PIECES), v->pieces += c->pieces - had;
    if (c->pieces == N1C_PIECES && !c->solved) c->solved = 1, v->puzzle = g_puzzle[c->league], pay(&c->car[0], v->puzzle);  /* ours: nobody has to lay them */
}
void n1career_settle(n1career *c, const n1book *b, const n1race *r, const n1drive *q, n1verdict *v)
{
    int i, k, n, place[N1C_CARS], best = -1, lost; float lap[N1C_CARS]; n1driver *me = &c->car[0];
    memset(v, 0, sizeof *v);
    n = clamp(r->cars, 0, N1C_CARS);
    if (!n || r->kind == N1C_TEST) return;
    if (r->car[0].car || (r->kind == N1C_LIMIT ? c->state != N1C_QUALIFY : c->state != N1C_SEASON)) return;
    for (i = 0; i < n; i++) if (!in(r->car[i].car, 0, N1C_CARS - 1)) return;
    for (i = 0; i < n; i++) {                            /* each a place of its own, whatever we are told; who left comes last and has no lap, a wreck keeps its place */
        const int mine = !i && q->left ? 1000 : q->car[i].place > 0 && q->car[i].place < 1000 ? q->car[i].place : 999;
        for (place[i] = 1, k = 0; k < n; k++) if (k != i) { const int its = !k && q->left ? 1000 : q->car[k].place > 0 && q->car[k].place < 1000 ? q->car[k].place : 999; place[i] += its < mine || (its == mine && k < i); }
        lap[i] = q->car[i].lap > 0 && !q->car[i].out && !(!i && q->left) ? q->car[i].lap : 0;
        if (lap[i] > 0 && (best < 0 || lap[i] < lap[best])) best = i;
    }
    v->place = place[0];
    if (q->car[0].out) pilot(c, 43, 48); else if (q->left) pilot(c, 53, 55);      /* wrecked, given up: in any race */
    if (r->kind == N1C_LIMIT) {                          /* the lap counts, not the place; ours: without a time to beat one has to win */
        v->won = r->limit > 0 ? lap[0] > 0 && lap[0] * 1000 <= r->limit : place[0] == 1 && !q->left && !q->car[0].out;
        if (v->won) up_film(c); else pilot(c, 37, 39);
        c->score = n1career_score(c, b), season(c, clamp(c->league + v->won, 0, N1C_LEAGUES - 1));
        return;
    }
    if (r->kind == N1C_DUEL) {
        const int rival = r->car[1].car; n1driver *d = &c->car[rival]; int bet, *mine = r->for_cash ? &me->cash : &me->points, *its = r->for_cash ? &d->cash : &d->points;
        if (n < 2 || !rival) return;
        v->lost = suffers(b, me, &r->car[0], q->car[0].out, q->car[0].hurt, q->car[0].load), suffers(b, d, &r->car[1], q->car[1].out, q->car[1].hurt, q->car[1].load);
        shop(c, b, d, 0), v->won = place[0] < place[1], c->duels++, me->hurt = clamp(me->hurt, 0, 10000);
        bet = clamp(r->bet, 0, stake(v->won ? d : me, r->for_cash)), v->bet = v->won ? bet : -bet;       /* ours: nobody pays more than there is */
        *mine = clamp(*mine + v->bet, 0, CASH_MOST), *its = clamp(*its - v->bet, 0, CASH_MOST);
        if (v->won && !r->for_cash) pieces(c, bet, v);
        return;
    }
    if (n != N1C_CARS || c->at >= c->n) return;
    for (i = 0; i < n; i++) if (r->car[i].car != i) return;
    for (i = 0; i < n; i++) {
        n1driver *d = &c->car[i]; const int cash = place[i] <= 3 ? b->prize[c->league][place[i] - 1] : i || !q->left ? g_fee[c->league] : 0, points = place[i] <= 6 ? g_points[place[i] - 1] : 0;
        lost = suffers(b, d, &r->car[i], q->car[i].out, q->car[i].hurt, q->car[i].load);
        d->place = place[i], d->wins += place[i] == 1, d->points += points, pay(d, cash);
        if (!i) v->lost = lost, v->points = points, *(place[i] <= 3 ? &v->prize : &v->fee) = cash;
    }
    pieces(c, v->points, v);
    if (!q->left && !q->car[0].out) {                    /* the pilot by the place */
        static const signed char from[8] = {1, 8, 13, 17, 17, 17, 17, 21}, to[8] = {7, 12, 16, 20, 20, 20, 20, 27};
        pilot(c, from[place[0] - 1], to[place[0] - 1]);
    }
    if (!best) v->fast = 1000, me->points++, v->points++, pay(me, v->fast), pieces(c, 1, v);           /* only the player gets something for it */
    c->race[c->at].place = place[0], c->race[c->at].cash = v->prize + v->fee + v->fast, c->race[c->at].points = v->points, c->race[c->at].fast = !best;
    for (i = 1; i < n; i++) shop(c, b, &c->car[i], 0);
    c->ready = 0;
    if (++c->at < c->n) return;
    c->state = N1C_OVER, v->over = 1, v->season_place = rank(c, 0);
    if (v->season_place <= 3) pay(me, v->season_prize = g_season[c->league][v->season_place - 1]);
    season_film(c, v->season_place);
}

/* ---- the shop */
const char *n1career_good(int good)
{
    static const char *const name[N1C_GOODS] = {"Engine", "Brakes", "Tyres", "Stronger body", "Suspension", "Full tuning", "Nitro", "Oil", "Ball bearings", "Nails", "Mines", "Machine gun", "EMP rockets", "Rockets", "Barrier deflector", "Ground suction", "Tyre slasher", "Repair kit"};
    return in(good, 0, N1C_GOODS - 1) ? name[good] : "";
}
int n1career_arm(int good)
{
    static const signed char arm[N1C_FITTED] = {N1C_NO_ARM, ARM_OIL, ARM_BALLS, ARM_NAILS, ARM_MINE, ARM_GATLING, ARM_EMP, ARM_MISSILE, ARM_DEFLECTOR, ARM_GROUND, ARM_SLICER, ARM_REPAIR};
    return in(good, N1C_NITRO, N1C_GOODS - 1) ? arm[FIT(good)] : N1C_NO_ARM;
}
static int fits(const n1career *c, int good) { return c->state == N1C_SEASON && in(good, N1C_NITRO, N1C_GOODS - 1) && c->car[0].load[FIT(good)] >= 0; }
int n1career_sold(const n1career *c, int good) { return in(good, 0, N1C_GOODS - 1) && (good < N1C_NITRO || allowed(c, good)); }
int n1career_price(const n1career *c, const n1book *b, int good)
{
    int i, sum = 0; const n1driver *d = &c->car[0];
    if (c->state != N1C_SEASON || !n1career_sold(c, good)) return 0;
    if (good >= N1C_NITRO) return d->load[FIT(good)] >= 0 ? 0 : fitted(c, b, good);
    for (i = 0; i < N1C_PARTS; i++) if ((good == N1C_SET || good == i) && d->part[i] < N1C_LEVELS) sum += b->good[i].price[c->league];
    return sum;
}
static int spend(n1career *c, int cash) { if (cash < 0 || cash > c->car[0].cash) return 0; pay(&c->car[0], -cash); return 1; }
int n1career_buy(n1career *c, const n1book *b, int good)
{
    const int price = n1career_price(c, b, good); int i; n1driver *d = &c->car[0];
    if (price <= 0 || !spend(c, price)) return 0;
    if (good >= N1C_NITRO) d->load[FIT(good)] = full(b, good);
    else for (i = 0; i < N1C_PARTS; i++) if ((good == N1C_SET || good == i) && d->part[i] < N1C_LEVELS) d->part[i]++;
    film(c, N1C_FILM_SHOP + good);
    return 1;
}
static int has(const n1career *c, int good) { return c->state == N1C_SEASON && in(good, 0, N1C_GOODS - 1) && good != N1C_SET && (good < N1C_PARTS ? c->car[0].part[good] > 0 : c->car[0].load[FIT(good)] >= 0); }
int n1career_worth(const n1career *c, const n1book *b, int good) { return has(c, good) ? worth(c, b, &c->car[0], good) : 0; }
int n1career_sell(n1career *c, const n1book *b, int good)
{
    if (!has(c, good)) return 0;
    pay(&c->car[0], n1career_worth(c, b, good)), *(good < N1C_PARTS ? &c->car[0].part[good] : &c->car[0].load[FIT(good)]) = good < N1C_PARTS ? 0 : -1;
    return 1;
}
int n1career_room(const n1career *c, const n1book *b, int good)
{
    int most;
    if (!fits(c, good)) return 0;
    most = 5 - c->car[0].hurt / 2000;
    if (most > full(b, good)) most = full(b, good);
    return clamp(most - c->car[0].load[FIT(good)], 0, 5);
}
int n1career_load(n1career *c, const n1book *b, int good) { if (!n1career_room(c, b, good) || !spend(c, b->good[good].round)) return 0; c->car[0].load[FIT(good)]++; return 1; }
int n1career_load_cost(const n1career *c, const n1book *b) { int i, sum = 0; for (i = N1C_NITRO; i < N1C_GOODS; i++) sum += n1career_room(c, b, i) * b->good[i].round; return sum; }
int n1career_load_all(n1career *c, const n1book *b)
{
    int i;
    if (c->state != N1C_SEASON || !spend(c, n1career_load_cost(c, b))) return 0;
    for (i = N1C_NITRO; i < N1C_GOODS; i++) c->car[0].load[FIT(i)] += n1career_room(c, b, i);
    return 1;
}
int n1career_mend_cost(const n1career *c, const n1book *b, int percent) { return c->state == N1C_SEASON ? mend(c, b, &c->car[0], clamp(percent, 0, (c->car[0].hurt + 99) / 100)) : 0; }
int n1career_mend(n1career *c, const n1book *b, int percent)
{
    if (c->state != N1C_SEASON || percent < 1 || !spend(c, n1career_mend_cost(c, b, percent))) return 0;
    if (c->car[0].hurt > 0) film(c, N1C_FILM_REPAIR);
    c->car[0].hurt = clamp(c->car[0].hurt - clamp(percent, 0, 100) * 100, 0, 10000);
    return 1;
}
static n1career sound(const n1career *c) { n1career q = *c; q.car[0].hurt = 0; return q; }
int n1career_overhaul_cost(const n1career *c, const n1book *b) { const n1career q = sound(c); return n1career_mend_cost(c, b, 100) + n1career_load_cost(&q, b); }
int n1career_overhaul(n1career *c, const n1book *b)
{
    int i;
    if (c->state != N1C_SEASON || !spend(c, n1career_overhaul_cost(c, b))) return 0;
    if (c->car[0].hurt > 0) film(c, N1C_FILM_REPAIR);
    for (c->car[0].hurt = 0, i = N1C_NITRO; i < N1C_GOODS; i++) c->car[0].load[FIT(i)] += n1career_room(c, b, i);
    return 1;
}

/* ---- the file */
static int row(char *to, int size, int n, const char *word_, const int *v, int k)
{
    int i;
    if (n < size) n += snprintf(to + n, (size_t)(size - n), "%s", word_);
    for (i = 0; i < k && n < size; i++) n += snprintf(to + n, (size_t)(size - n), " %d", v[i]);
    if (n < size) n += snprintf(to + n, (size_t)(size - n), "\n");
    return n;
}
const n1record *n1record_of(const n1book *b, const n1records *own, int league, int track, int test)
{
    const int l = clamp(league, 0, N1C_LEAGUES - 1), t = clamp(track, 0, N1C_TRACKS - 1), k = test ? 0 : 1;
    const n1record *a = &own->r[l][t][k], *g = &b->record.r[l][t][k];
    return a->ms > 0 && (!g->ms || a->ms < g->ms) ? a : g;
}
int n1record_beat(const n1book *b, n1records *own, int league, int track, int test, float seconds, const char *name)
{
    const int ms = seconds > 0 && seconds < 6000 ? (int)(seconds * 1000 + .5f) : 0, was = n1record_of(b, own, league, track, test)->ms;
    n1record *r;
    if (!ms || (was && ms >= was) || !in(league, 0, N1C_LEAGUES - 1) || !in(track, 0, N1C_TRACKS - 1)) return 0;
    r = &own->r[league][track][test ? 0 : 1], r->ms = ms, snprintf(r->name, sizeof r->name, "%s", name);
    return 1;
}
int n1records_save(const n1records *own, char *to, int size)
{
    int l, t, k, n = snprintf(to, (size_t)size, "openwr2ce n1records 1\n");
    for (l = 0; l < N1C_LEAGUES; l++) for (t = 0; t < N1C_TRACKS; t++) for (k = 0; k < 2; k++) {
        const n1record *r = &own->r[l][t][k];
        if (r->ms > 0 && n < size) n += snprintf(to + n, (size_t)(size - n), "lap %d %d %d %d %s\n", l, t, k, r->ms, r->name);
    }
    return n < size ? n : 0;
}
int n1records_load(n1records *own, const char *t)
{
    n1records q; char line[128]; int first = 1;
    if (!t) return 0;
    for (memset(&q, 0, sizeof q); *t;) {
        const int n = (int)strcspn(t, "\r\n"), l = n < (int)sizeof line - 1 ? n : (int)sizeof line - 1;
        int v[4], i; const char *p; char *end; n1record *r;
        memcpy(line, t, (size_t)l), line[l] = 0, t += n, t += strspn(t, "\r\n");
        if (first) { if (strcmp(line, "openwr2ce n1records 1")) return 0; first = 0; continue; }
        if (strncmp(line, "lap ", 4)) return 0;
        for (p = line + 4, i = 0; i < 4; i++, p = end + 1) { const long x = strtol(p, &end, 10); if (end == p || *end != ' ' || x < 0 || x > 6000000) return 0; v[i] = (int)x; }
        if (v[0] >= N1C_LEAGUES || v[1] >= N1C_TRACKS || v[2] > 1 || !v[3] || strlen(p) >= sizeof r->name) return 0;
        r = &q.r[v[0]][v[1]][v[2]], r->ms = v[3], snprintf(r->name, sizeof r->name, "%s", p);
    }
    if (first) return 0;
    *own = q;
    return 1;
}
int n1career_save(const n1career *c, char *to, int size)
{
    const int wish[8] = {c->league, c->plan, clamp(c->strength, 0, 2), clamp(c->laps, 1, 20), c->arms & 3, c->fierce != 0, clamp(c->paint, 0, g_paints[clamp(c->league, 0, 2)] - 1), clamp(c->pace, 50, 200)}, state[11] = {c->state, c->at, c->n, c->seed, c->season, c->ready, c->pieces, c->solved, c->score, c->duels, c->titles}; int i, n = row(to, size, 0, "openwr2ce n1career 1", NULL, 0);
    n = row(to, size, n, "wish", wish, 8), n = row(to, size, n, "state", state, 11);
    for (i = 0; i < c->n; i++) { const n1event *e = &c->race[i]; const int v[6] = {e->track, e->light, e->place, e->cash, e->points, e->fast}; n = row(to, size, n, "race", v, 6); }
    for (i = 0; i < N1C_CARS; i++) {
        const n1driver *d = &c->car[i]; int v[7 + N1C_PARTS + N1C_FITTED] = {d->who, d->paint, d->points, d->cash, d->hurt, d->place, d->wins};
        memcpy(v + 7, d->part, sizeof d->part), memcpy(v + 7 + N1C_PARTS, d->load, sizeof d->load), n = row(to, size, n, "car", v, 7 + N1C_PARTS + N1C_FITTED);
    }
    for (i = 0; i < c->nclip && i < N1C_CLIPS; i++) n = row(to, size, n, "clip", &c->clip[i], 1);
    return n < size ? n : 0;
}
static int numbers(const char *t, int *v, int k)         /* just so many, and nothing behind them */
{
    int i; char *end;
    for (i = 0; i < k; i++) { long x; if (*t != ' ') return 0; x = strtol(t + 1, &end, 10); if (end == t + 1 || x < -100000000 || x > 100000000) return 0; v[i] = (int)x, t = end; }
    return !*t;
}
int n1career_load_file(n1career *c, const char *t)
{
    n1career q; char line[240]; int first = 1, cars = 0, races = 0, v[24], i, k, places = 0, faces = 0, wish = 0, state = 0;
    if (!t) return 0;
    for (n1career_new(&q); *t;) {
        const int n = (int)strcspn(t, "\r\n"), l = n < (int)sizeof line - 1 ? n : (int)sizeof line - 1;
        memcpy(line, t, (size_t)l), line[l] = 0, t += n, t += strspn(t, "\r\n");
        if (first) { if (strcmp(line, "openwr2ce n1career 1")) return 0; first = 0; continue; }
        if (!strncmp(line, "wish ", 5) && !wish) {
            if (!numbers(line + 4, v, 8) || !in(v[0], 0, N1C_LEAGUES - 1) || !in(v[1], 0, N1C_PLANS - 1) || !in(v[2], 0, 2) || !in(v[3], 1, 20) || !in(v[4], 0, 3) || !in(v[5], 0, 1) || !in(v[6], 0, g_paints[v[0]] - 1) || !in(v[7], 50, 200)) return 0;
            q.league = v[0], q.plan = v[1], q.strength = v[2], q.laps = v[3], q.arms = v[4], q.fierce = v[5], q.paint = v[6], q.pace = v[7], wish = 1;
        } else if (!strncmp(line, "state ", 6) && !state) {
            if (!numbers(line + 5, v, 11) || !in(v[0], 0, N1C_DONE) || !in(v[1], 0, N1C_RACES) || !in(v[2], 0, N1C_RACES) || !in(v[3], 0, 0xffffff) || !in(v[4], 0, 1000000) || !in(v[5], 0, 1) || !in(v[6], 0, N1C_PIECES) || !in(v[7], 0, 1) || !in(v[8], 0, CASH_MOST) || !in(v[9], 0, 1000000) || !in(v[10], 0, 1000000)) return 0;
            q.state = v[0], q.at = v[1], q.n = v[2], q.seed = v[3], q.season = v[4], q.ready = v[5], q.pieces = v[6], q.solved = v[7], q.score = v[8], q.duels = v[9], q.titles = v[10], state = 1;
        } else if (!strncmp(line, "race ", 5)) {
            if (races >= N1C_RACES || !numbers(line + 4, v, 6) || !in(v[0], 0, N1C_TRACKS - 1) || !in(v[1], 0, N1C_NIGHT) || !in(v[2], 0, N1C_CARS) || !in(v[3], 0, CASH_MOST) || !in(v[4], 0, 11) || !in(v[5], 0, 1)) return 0;
            q.race[races].track = v[0], q.race[races].light = v[1], q.race[races].place = v[2], q.race[races].cash = v[3], q.race[races].points = v[4], q.race[races++].fast = v[5];
        } else if (!strncmp(line, "car ", 4)) {
            n1driver *d = &q.car[cars < N1C_CARS ? cars : 0];
            if (cars >= N1C_CARS || !numbers(line + 3, v, 7 + N1C_PARTS + N1C_FITTED) || !in(v[0], -1, N1C_PEOPLE - 1) || !in(v[1], 0, 22) || !in(v[2], 0, CASH_MOST) || !in(v[3], 0, CASH_MOST) || !in(v[4], 0, 10000) || !in(v[5], 0, N1C_CARS) || !in(v[6], 0, N1C_RACES)) return 0;
            d->who = v[0], d->paint = v[1], d->points = v[2], d->cash = v[3], d->hurt = v[4], d->place = v[5], d->wins = v[6];
            for (i = 0; i < N1C_PARTS; i++) if (!in(d->part[i] = v[7 + i], 0, N1C_LEVELS)) return 0;
            for (i = 0; i < N1C_FITTED; i++) if (!in(d->load[i] = v[7 + N1C_PARTS + i], -1, 5)) return 0;
            cars++;
        } else if (!strncmp(line, "clip ", 5)) {
            if (q.nclip >= N1C_CLIPS || !numbers(line + 4, v, 1) || !film_known(v[0])) return 0;
            q.clip[q.nclip++] = v[0];
        } else return 0;
    }
    if (!wish || !state || races != q.n || cars != N1C_CARS || q.at > q.n) return 0;
    if (q.state != N1C_PLAN) {                           /* each has a place of its own on the grid and is somebody else */
        if (!q.n || q.season < 1 || (q.state == N1C_SEASON) != (q.at < q.n) || (q.state == N1C_QUALIFY && q.league == N1C_HELLCAT)) return 0;
        for (i = 0; i < N1C_CARS; i++) {
            const int who = q.car[i].who;
            if (!i != (who < 0) || q.car[i].paint >= g_paints[q.league] || (q.league == N1C_HELLCAT && q.car[i].load[FIT(N1C_NITRO)] >= 0) || !q.car[i].place || places >> q.car[i].place & 1 || (i && faces >> (who / 2) & 1)) return 0;
            places |= 1 << q.car[i].place; if (i) faces |= 1 << (who / 2);
        }
        for (k = 0; k < q.n; k++) if ((k < q.at) != (q.race[k].place > 0)) return 0;
    }
    *c = q;
    return 1;
}
int  n1career_paints(int league) { return g_paints[clamp(league, 0, N1C_LEAGUES - 1)]; }
void n1career_scenery(int track, char *to, int size) { track = clamp(track, 0, N1C_TRACKS - 1), snprintf(to, (size_t)size, "n2_N1%s%d", g_place[track / 12 * 6 + track % 6], 1 + track % 12 / 6); }
