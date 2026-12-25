/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks what src/wr2rest.c reads and reckons, over the installed game and over damaged input.
 *   wr2rest <game folder> [scratch folder]
 *   build: gcc -Isrc tools/wr2rest.c src/wr2rest.c src/wr2front.c src/wr2.c -lm
 * With a scratch folder, copies of the game's tables are damaged there and read again. Prints no words of the game. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/wr2.h"
#include "../src/wr2rest.h"
static int faults;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok   " : "FAULT", what); faults += !ok; }
static wr2_front f;
static rest_game g;
static rest_credits c;
static int sound(const rest_credits *r)                  /* nothing points out of itself */
{
    int i, ok = r->nlines >= 0 && r->nlines <= REST_LINES && r->npieces >= 0 && r->npieces <= REST_PIECES && r->used >= 0 && r->used <= REST_POOL;
    for (i = 0; ok && i < r->nlines; i++) ok = r->line[i].first >= 0 && r->line[i].n >= 0 && r->line[i].first + r->line[i].n <= r->npieces && r->line[i].height > 0;
    for (i = 0; ok && i < r->npieces; i++) ok = r->piece[i].text >= r->pool && r->piece[i].text + strlen(r->piece[i].text) < r->pool + r->used;
    return ok;
}
static const char sample[] = "\xef\xbb\xbf[size=30][color=ff8000]Title[color]\r\n\r\n[u]under[/u] plain[size]\r\nlast";
static void credits_checks(void)
{
    static char big[200000]; int i, k, round, ok;
    ok = rest_credits_parse(&c, sample, (int)sizeof sample - 1);
    check(ok && c.nlines == 4 && c.npieces == 4 && sound(&c), "a sample of the credits: four lines, four pieces");
    check(ok && !strcmp(c.piece[0].text, "Title") && c.piece[0].size == 30 && c.piece[0].color == 0xffff8000u && c.line[1].n == 0 && c.line[1].height == 30, "size, colour, an empty line as high as the letters in use");
    check(ok && c.piece[1].underline && !c.piece[2].underline && c.piece[1].color == 0xffffffffu && c.line[2].height == 30 && c.line[3].height == 20 && c.height == 110, "underline, [size] and [color] alone, the height of all");
    check(rest_credits_shift(0, 480) == -480 && !rest_credits_done(&c, 10, 480) && rest_credits_done(&c, 11, 480), "scrolling: from below the edge until the last line is gone");
    check(!rest_credits_parse(&c, "", 0) && sound(&c), "no text, nothing");
    for (i = 0; i < (int)sizeof big; i++) big[i] = "x\n[]=u"[rand() % 7];
    rest_credits_parse(&c, big, (int)sizeof big), ok = sound(&c);
    memset(big, 'x', sizeof big), rest_credits_parse(&c, big, (int)sizeof big), ok &= sound(&c) && c.npieces == 1;
    check(ok, "200 000 bytes of nonsense stay within bounds");
    for (ok = 1, round = 0; round < 50000; round++) {
        const int n = rand() % (int)sizeof sample; char *p = malloc(n ? n : 1);
        memcpy(p, sample, n);
        for (k = rand() % 6; k && n; k--) p[rand() % n] = (char)(rand() % 2 ? "[]\n\r=/"[rand() % 6] : rand());
        rest_credits_parse(&c, p, n), ok &= sound(&c);
        free(p);
    }
    check(ok, "50 000 damaged and cut samples");
}
static void damaged(const char *game, const char *scratch)
{
    static const char *const name[] = {"FrontEnd/WR2.ds", "FrontEnd/runtime.fxp", "WR2-Configs/Language/Language.wr2"};
    static rest_game d; static char *text[FRONT_TEXTS]; rest_language lang[REST_LANGUAGES];
    char from[900], to[900]; uint8_t *b[3]; int n[3], i, k, round, installed, read = 0; FILE *out;
    for (i = 0; i < 3; i++) { snprintf(from, sizeof from, "%s/%s", game, name[i]); if (!(b[i] = wr2_load_file(from, &n[i]))) { check(0, "the files to damage are there"); return; } }
    for (round = 0; round < 120; round++) {
        for (i = 0; i < 3; i++) {
            const int cut = i == round % 3 && round % 2 ? rand() % (n[i] + 1) : n[i]; uint8_t *p = malloc(cut ? cut : 1);
            memcpy(p, b[i], cut);
            for (k = i == round % 3 ? 1 + rand() % 200 : 0; k && cut; k--) p[((unsigned)rand() * 32768u + (unsigned)rand()) % (unsigned)cut] = (uint8_t)rand();
            snprintf(to, sizeof to, "%s/%s", scratch, name[i]);
            if (!(out = fopen(to, "wb"))) { check(0, "the scratch folder has FrontEnd and WR2-Configs/Language"); free(p); return; }
            fwrite(p, 1, cut, out), fclose(out), free(p);
        }
        read += rest_load(scratch, &d);
        rest_languages(scratch, lang, &installed), rest_load_texts(scratch, 3, text), rest_tip(&d, round), rest_rank(&d, round, NULL);
    }
    for (i = 0; i < 3; i++) free(b[i]);
    for (i = 0; i < FRONT_TEXTS; i++) if (text[i] && text[i][0]) free(text[i]);
    printf("ok     120 damaged copies of the tables, %d of them still read\n", read);
}
int main(int argc, char **argv)
{
    static front_driver driver[32]; rest_language lang[REST_LANGUAGES]; rest_attract a, b; int i, k, n, ok, installed, next, place;
    if (argc < 2) return printf("wr2rest <game folder> [scratch folder]\n"), 1;
    if (!wr2_load_front(argv[1], &f) || !rest_load(argv[1], &g)) return printf("no tables\n"), 1;
    for (ok = 1, i = 1; i < REST_DRIVERS; i++) ok &= g.score[i] < g.score[i - 1] && g.score[i] > 0;
    printf("       ranking %d .. %d\n", g.score[0], g.score[REST_DRIVERS - 1]);
    check(ok, "ten scores, best first");
    check(wr2_load_drivers(argv[1], driver, 32) >= REST_DRIVERS, "a driver for every one of them");
    place = rest_rank(&g, 0, &next), ok = place == REST_DRIVERS + 1 && next == g.score[REST_DRIVERS - 1];
    ok &= rest_rank(&g, g.score[0], &next) == 1 && !next && rest_rank(&g, g.score[0] - 1, &next) == 2 && next == g.score[0];
    check(ok, "places: last with nothing, first from the best score on, the next step");
    for (ok = 1, i = 0; i < g.ntips; i++) ok &= g.tip[i] > 0 && f.text[g.tip[i]][0];
    printf("       %d tips, %d .. %d\n", g.ntips, rest_tip(&g, 0), rest_tip(&g, g.ntips - 1));
    check(g.ntips > 0 && ok && rest_tip(&g, g.ntips) == rest_tip(&g, 0), "the tips have texts and come round again");
    for (ok = 1, i = 0; i < 3; i++) printf("       test drive: %s %d, text %d\n", front_scenery[g.test[i].scenery], g.test[i].number, g.test_name[i]), ok &= g.test[i].scenery && g.test_name[i];
    check(ok, "three tracks to test on");
    printf("       demo race: %s %d, %s\n", front_scenery[g.demo.scenery], g.demo.number, g.demo_car);
    for (k = i = 0; i < f.ncars; i++) k |= !strcmp(f.car[i].code, g.demo_car);
    check(g.demo.scenery && k, "the demo race's track and car");
    for (i = 0; i < REST_FILMS; i++) {
        char path[900]; FILE *in; snprintf(path, sizeof path, "%s/%s", argv[1], g.film[i]), in = g.film[i][0] ? fopen(path, "rb") : NULL;
        printf("       film %d: %s%s\n", i, g.film[i], in ? "" : " (not in this folder)");
        if (in) fclose(in);
    }
    check(g.film[REST_FILM_FIRST][0] && g.film[REST_FILM_INTRO][0] && g.film[REST_FILM_CREDITS][0] && g.film[REST_FILM_CHAMPION][0], "four films named");
    if (rest_credits_read(argv[1], &g, &c)) printf("       credits: %d lines, %.0f high\n", c.nlines, c.height), check(sound(&c), "the game's credits");
    else printf("       no credits file in this folder\n");
    n = rest_languages(argv[1], lang, &installed);
    for (ok = 0, i = 0; i < n; i++) printf("       language %d: %d texts, name %d%s\n", lang[i].code, lang[i].texts, lang[i].name, lang[i].code == installed ? ", in use" : ""), ok |= lang[i].code == installed;
    check(n > 0 && ok, "languages found, the one in use among them");
    for (ok = 1, i = 0; i < n; i++) {
        static char *text[FRONT_TEXTS];
        for (k = 0; k < FRONT_TEXTS; k++) if (!text[k]) text[k] = (char *)"";
        ok &= rest_load_texts(argv[1], lang[i].code, text) && text[REST_TEXT_LANGUAGE][0] && text[lang[i].name][0];
    }
    check(ok && !rest_load_texts(argv[1], 2, f.text) && !rest_load_texts("nowhere", 1, f.text), "each can be loaded, a language that is none cannot");
    check(rest_rent_offered(999, 10, 0) && !rest_rent_offered(1000, 10, 0) && !rest_rent_offered(999, 10, 1) && !rest_rent_offered(-1000, 10, 0), "rented cars: what is offered");
    check(rest_next_light(0) == 1 && rest_next_light(1) == 2 && rest_next_light(3) == 1, "the light in turn");
    { static career_mission m[FRONT_MISSIONS]; for (i = 1; i < f.nmissions; i++) m[i].medal = 1 + i % 3; ok = rest_champion(m, &f); for (i = f.nmissions - 1; i > 1 && !f.mission[i].races; i--) ; m[i].medal = 0; check(ok && !rest_champion(m, &f), "champion: a medal in every mission"); }
    for (ok = 1, i = 0; i < 20000; i++) {
        ok &= rest_attract_race(&f, i * 7919u, &a) && rest_attract_race(&f, i * 7919u, &b) && !memcmp(&a, &b, sizeof a) && !f.track[a.track].way && a.cars == 6;
        for (k = 1; ok && k < a.cars; k++) for (n = 0; n < k; n++) ok &= a.car[k] != a.car[n] && a.car[k] >= 0 && a.car[k] < f.ncars;
    }
    check(ok, "20 000 races to watch: the same from the same seed, closed tracks, six different cars");
    srand(7), credits_checks();
    if (argc > 2) damaged(argv[1], argv[2]);
    if (faults) return printf("%d faults\n", faults), 1;
    return printf("all fine\n"), 0;
}
