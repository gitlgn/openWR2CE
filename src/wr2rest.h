/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what is left of World Racing 2's own game around the races: the ranking, rented cars and test drives, the credits,
 * the languages, the films, the tips of the loading screen, the demo race. Read from the installed game; knows no graphics and no driving.
 * Times in s, the credits' places in units of the menu's sheet (848 x 480). Not here, because profile.c has it: experience and prices. */
#ifndef WR2REST_H
#define WR2REST_H
#include "career.h"
#define REST_DRIVERS 10                  /* the fixed drivers of the ranking */
#define REST_TIPS 64
#define REST_LINES 1024
#define REST_PIECES 2048
#define REST_POOL (1 << 16)
#define REST_LANGUAGES 5
/* ---- the tables (FrontEnd/WR2.ds, the menu's script runtime.fxp) */
typedef struct { int scenery /* 1 .. 6, front_scenery; 0 = none */, number; } rest_place;
enum { REST_FILM_FIRST /* the maker's mark, at the start */, REST_FILM_INTRO /* after it and the logo */, REST_FILM_CREDITS /* a text, not a film */, REST_FILM_CHAMPION, REST_FILMS };
typedef struct {
    int score[REST_DRIVERS];             /* the ranking: the k-th of wr2_load_drivers has score[k]; best first */
    int tip[REST_TIPS], ntips;           /* text numbers, in the order shown */
    rest_place test[3]; int test_name[3];/* the three tracks of a test drive and their names' text numbers */
    rest_place demo; char demo_car[32];  /* the start menu's "demo race": its track and car ("" = not found) */
    char film[REST_FILMS][64];           /* below the game folder, with '/'; "" = none */
} rest_game;
int rest_load(const char *game, rest_game *g);                       /* 0 = no tables */
/* ---- the ranking: place 1 .. REST_DRIVERS + 1 of a total score (profile_total_score); *next = the score that goes one place up, 0 = first.
 * The player is ahead of a driver with the same score. */
int rest_rank(const rest_game *g, int score, int *next);
#define REST_TEXT_NO1 43                 /* the only title the game's texts still have: for place 1; else show "place." */
int rest_champion(const career_mission *mission, int n);             /* n = front.nmissions: 1 = every mission has a medal. Once only: the caller remembers */
/* ---- rented cars (price: profile_price(PROFILE_RENT, score)). A test drive is alone, no result, no score, ends when the player leaves */
int rest_rent_offered(int car_score, int money, int owned);          /* listed in the shop's rent page */
#define REST_TEXT_TEST_DRIVE 173
#define REST_TEXT_RENT 174
/* ---- tips on the loading screen: one after the other. shown = how many so far; gives the text number, 0 = none */
int rest_tip(const rest_game *g, int shown);
/* ---- the demo race of the start menu: knock-out on g->demo with g->demo_car, laps = opponents. */
#define REST_DEMO_MODE 7
/* ---- ours: a race to watch while nobody touches anything (the original plays two recorded replays, which are no part of the data read here) */
#define REST_ATTRACT_IDLE 60.f           /* s without input in the start menu, as the original */
typedef struct { int track /* in front.track, closed */, car[6] /* in front.car, [0] is followed */, cars, laps; } rest_attract;
int rest_attract_race(const wr2_front *f, unsigned seed, rest_attract *a);   /* 0 = nothing to drive */
/* ---- the light of the next race: the original takes V1, V2, V3 in turn */
int rest_next_light(int last /* 0 = first race */);
/* ---- the credits (Videos/credits.txt): lines of pieces, each line centred; piece tops are relative to the whole text's top */
typedef struct { const char *text; float y, size; unsigned color /* 0xAARRGGBB */; int underline; } rest_piece;
typedef struct { int first, n /* pieces */; float y, height; } rest_line;
typedef struct {
    int nlines, npieces, used; float height;
    rest_line line[REST_LINES]; rest_piece piece[REST_PIECES]; char pool[REST_POOL];
} rest_credits;                          /* some 140 KB: not for the stack */
int  rest_credits_parse(rest_credits *c, const char *text, int length);              /* UTF-8; 0 = nothing in it */
int  rest_credits_read(const char *game, const rest_game *g, rest_credits *c);       /* 0 = no file */
float rest_credits_shift(float t, float view /* height of the sheet */);             /* a piece is drawn at y - shift */
int  rest_credits_done(const rest_credits *c, float t, float view);                  /* all has left at the top */
#define REST_TEXT_CREDITS 494
#define REST_TEXT_DEMO 975
/* ---- languages */
typedef struct { int code /* as in Language.wr2: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian */, name /* text number */, texts /* translated */; } rest_language;
#define REST_TEXT_LANGUAGE 847
int rest_languages(const char *game, rest_language out[REST_LANGUAGES], int *installed /* the code in use, may be NULL */);      /* how many */
/* the texts of one language into an array as wr2_front.text (what is there is freed and replaced; untranslated ones are English); 0 = failed, nothing changed */
int rest_load_texts(const char *game, int code, char *text[FRONT_TEXTS]);
#endif
