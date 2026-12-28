/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks the player's profile: score and money, buying and refusing, the switch, the file there and back, damaged files.
 *   profile [scratch file]          build: gcc -Isrc tools/profile.c src/profile.c -lm */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/profile.h"

static int failed, checked;
#define CHECK(x) (checked++, (x) ? 0 : (failed++, printf("line %d: %s\n", __LINE__, #x)))
static profile p, q; static char a[PROFILE_TEXT], b[PROFILE_TEXT], cut[PROFILE_TEXT];
/* whatever was read must still be sound */
static int sound(const profile *x)
{
    int i, ok = x->plate >= 1 && x->plate <= 12 && x->colour >= 0 && x->colour <= 18 && x->body >= 0 && x->body <= 11 && (x->unlocked == 0 || x->unlocked == 1);
    ok &= x->ncars >= 0 && x->ncars <= PROFILE_CARS && x->ntracks >= 0 && x->ntracks <= PROFILE_TRACKS && x->nparts >= 0 && x->nparts <= PROFILE_PARTS && x->nunknown < PROFILE_UNKNOWN;
    ok &= memchr(x->name, 0, sizeof x->name) && memchr(x->plate_text, 0, sizeof x->plate_text) && (int)strlen(x->unknown) <= x->nunknown;
    for (i = 0; i < STATS; i++) ok &= x->stat[i] >= 0 && x->stat[i] <= 1e12;
    for (i = 0; i < x->ncars && ok; i++) ok &= x->car[i].drives >= 0 && x->car[i].km >= 0 && x->car[i].km <= 1e12 && *x->car[i].name && memchr(x->car[i].rim, 0, PROFILE_NAME) != NULL;
    return ok;
}
int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "profile-check.txt";
    profile_race r = {0}; int row[SCORE_ROWS], i, k, n, m, money, read = 0; FILE *f;

    profile_new(&p), CHECK(p.unlocked && p.plate == 1 && p.body == 2 && !profile_money(&p, 0));
    r.car = "CarA", r.track = "Somewhere/1", r.finished = 1, r.place = 1, r.seconds = 90, r.km = 2.5f, r.lead = 40, r.best_lap = 4, r.drift_points = 700, r.drifts = 3, r.overtaking = 20;
    r.two_count = 2, r.two_tenths = 31, r.jump_count = 1, r.jump_metres = 12.9f, r.combo_count = 1, r.combo_sum = 2, r.misfortune = 5, r.extra[0] = 7;
    n = profile_score(&r, row);
    CHECK(row[SCORE_RANKING] == 30 && row[SCORE_TWO_WHEELS] == 310 && row[SCORE_JUMPS] == 12 && row[SCORE_MISFORTUNE] == -5 && row[SCORE_LAPS] == 7);
    CHECK(n == 30 + 40 + 4 + 700 + 20 + 310 + 12 + 2 - 5 + 7);
    r.career = 1, r.drift_goal = 1, m = profile_score(&r, row), CHECK(m == n - 30 - 7 - 700 && !row[SCORE_RANKING] && !row[SCORE_DRIFT]);
    r.career = r.drift_goal = 0;
    r.alone = 1, CHECK(profile_score(&r, row) == n - 30 && !row[SCORE_RANKING]), r.alone = 0;
    profile_drove(&p, &r), money = profile_money(&p, 0);
    CHECK(money == n && profile_money(&p, 1000) == n + 1000);
    CHECK(profile_experience(&p, 0) == 1 + 1 + 2 && profile_experience(&p, 3) == 7 && profile_total_score(&p, 0, 0) == n + 4);
    CHECK(p.stat[STAT_RACES] == 1 && p.stat[STAT_WINS] == 1 && profile_car_of(&p, "CarA")->drives == 1 && profile_track_of(&p, "Somewhere/1")->seconds == 90);

    /* prices and buying */
    CHECK(profile_price(PROFILE_CAR, 4999) == 499 && profile_price(PROFILE_RENT, 4999) == 49 && profile_price(PROFILE_TRACK, 3456) == 345);
    CHECK(profile_price(PROFILE_RIM, 0) == 100 && profile_price(PROFILE_VINYL, -1) == 100 && profile_price(PROFILE_CAR, -1000) == -1);
    profile_new(&p), p.unlocked = 0;
    CHECK(!profile_may(&p, PROFILE_CAR, "CarA", NULL) && !profile_may(&p, PROFILE_TRACK, "T", NULL) && !profile_may(&p, PROFILE_RIM, "CarA", "star") && profile_may(&p, PROFILE_RIM, "CarA", ""));
    CHECK(profile_buy(&p, PROFILE_CAR, "CarA", NULL, 5000, 499) == PROFILE_NO_MONEY && !p.ncars && profile_money(&p, 499) == 499);
    CHECK(profile_buy(&p, PROFILE_CAR, "CarA", NULL, 5000, 500) == PROFILE_OK && profile_money(&p, 500) == 0 && profile_may(&p, PROFILE_CAR, "CarA", NULL));
    CHECK(profile_buy(&p, PROFILE_CAR, "CarA", NULL, 5000, 5000) == PROFILE_OWNED && profile_money(&p, 5000) == 4500);
    CHECK(profile_buy(&p, PROFILE_CAR, "", NULL, 10, 5000) == PROFILE_BAD && profile_buy(&p, PROFILE_CAR, "Spare", NULL, -1000, 5000) == PROFILE_BAD);
    CHECK(!profile_choose(&p, PROFILE_RIM, "CarA", "star"));
    CHECK(profile_buy(&p, PROFILE_RIM, "CarA", "star", 0, 5000) == PROFILE_OK && profile_choose(&p, PROFILE_RIM, "CarA", "star") && !profile_may(&p, PROFILE_RIM, "CarB", "star"));
    CHECK(profile_buy(&p, PROFILE_RIM, "CarA", "star", 0, 5000) == PROFILE_OWNED && profile_buy(&p, PROFILE_VINYL, "CarA", NULL, 0, 5000) == PROFILE_BAD);
    CHECK(profile_buy(&p, PROFILE_VINYL, "CarA", "two words", 0, 5000) == PROFILE_OK && profile_choose(&p, PROFILE_VINYL, "CarA", "two words"));
    CHECK(profile_buy(&p, PROFILE_TRACK, "T", NULL, 2000, 5000) == PROFILE_OK && profile_may(&p, PROFILE_TRACK, "T", NULL));
    CHECK(profile_buy(&p, PROFILE_RENT, "CarB", NULL, 5000, 5000) == PROFILE_OK && !profile_owns(&p, PROFILE_CAR, "CarB", NULL));
    CHECK(profile_money(&p, 5000) == 5000 - 500 - 100 - 100 - 200 - 50);
    /* the switch: all may be used, money and statistics count as before */
    p.unlocked = 1;
    CHECK(profile_may(&p, PROFILE_CAR, "CarZ", NULL) && profile_may(&p, PROFILE_TRACK, "Z", NULL) && !profile_owns(&p, PROFILE_CAR, "CarZ", NULL) && profile_choose(&p, PROFILE_VINYL, "CarZ", "flames"));
    CHECK(profile_buy(&p, PROFILE_CAR, "CarZ", NULL, 100000, 0) == PROFILE_NO_MONEY);

    /* there and back */
    profile_set_name(&p, "Zo\xc3\xab\tTest\n", "ab 12"), p.colour = 7, p.plate = 9, p.body = 1;
    CHECK(!strcmp(p.name, "Zo\xc3\xabTest") && !strcmp(p.plate_text, "AB 12"));
    profile_set_name(&q, "1234567890123456789012\xc3\xab", NULL), CHECK(strlen(q.name) == 22);
    profile_drove(&p, &r);
    n = profile_write(&p, a, sizeof a), CHECK(n > 0 && profile_read(&q, a, n));
    m = profile_write(&q, b, sizeof b), CHECK(m == n && !memcmp(a, b, n));
    CHECK(profile_money(&q, 5000) == profile_money(&p, 5000) && q.colour == 7 && profile_owns(&q, PROFILE_RIM, "CarA", "star") && !strcmp(profile_car_of(&q, "CarA")->vinyl, "two words"));
    CHECK(!profile_write(&p, b, 40));
    /* lines of a later version are kept; nonsense in numbers is clamped or left alone */
    strcpy(b, "openwr2ce profile 1\r\nfuture\tthing\t1\r\nplate\t99\r\ncolour\tpink\r\nbody\t-4\r\nscore\t1e99\t5\r\nstat\tkm\tnan\r\ncar\tX\t1\t-3\t1e999\t\t\r\n");
    CHECK(profile_read(&q, b, (int)strlen(b)) && sound(&q) && q.plate == 12 && !q.colour && !q.body && q.stat[STAT_KM] == 0 && profile_car_of(&q, "X")->drives == 0);
    m = profile_write(&q, cut, sizeof cut), CHECK(m > 0 && strstr(cut, "future\tthing\t1\n"));
    CHECK(!profile_read(&q, "openwr2ce career 1\n", 19) && !profile_read(&q, "openwr2ce profile 12\n", 21) && !profile_read(&q, "", 0));

    /* on the disk */
    remove(path);
    CHECK(profile_load(&q, path) == 0 && q.unlocked);
    CHECK(profile_save(&p, path) && profile_save(&p, path) && profile_load(&q, path) == 1);
    m = profile_write(&q, b, sizeof b), CHECK(m == n && !memcmp(a, b, n));
    if ((f = fopen(path, "wb"))) fputs("rubbish", f), fclose(f);
    CHECK(profile_load(&q, path) == -1 && !q.ncars);
    remove(path);

    /* damaged: cut off anywhere, then a thousand times torn and scribbled on */
    for (i = 0; i <= n; i++) if (profile_read(&q, a, i)) CHECK(sound(&q));
    for (srand(7), i = 0; i < 1000; i++) {
        int len = n; memcpy(cut, a, n);
        for (k = rand() % 30; k >= 0; k--) {
            const int at = 20 + rand() % (len - 20), what = rand() % 6;
            if (what == 0) cut[at] = (char)rand();
            else if (what == 1) cut[at] = "\t\n\r-.e9"[rand() % 7];
            else if (what == 2 && len < 20000) { const int l = 1 + rand() % 200, from = rand() % len, c = from + l > len ? len - from : l; char piece[200]; memcpy(piece, cut + from, c), memmove(cut + at + c, cut + at, len - at), memcpy(cut + at, piece, c), len += c; }
            else if (what == 3 && len > 60) { const int l = 1 + rand() % 40, c = at + l > len ? len - at : l; memmove(cut + at, cut + at + c, len - at - c), len -= c; }
            else if (what == 4 && len < 20000) memmove(cut + at + 30, cut + at, len - at), memset(cut + at, rand() % 2 ? '9' : 'A', 30), len += 30;
            else cut[at] = 0;
        }
        if (rand() % 8 == 0) len = rand() % len;
        {   char *exact = malloc(len ? len : 1); memcpy(exact, cut, len);      /* its own block: reading past it shows */
            if (profile_read(&q, exact, len)) {
                read++, CHECK(sound(&q));
                profile_money(&q, 0), profile_experience(&q, 0), profile_drove(&q, &r), profile_buy(&q, PROFILE_CAR, "New", NULL, 10, 1000), CHECK(sound(&q));
                m = profile_write(&q, b, sizeof b), CHECK(m > 0 && profile_read(&q, b, m) && sound(&q));
            }
            free(exact);
        }
    }
    printf("%d checks, %d failed; 1000 damaged files, %d of them still read\n", checked, failed, read);
    return failed != 0;
}
