/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - which films the installed games have (World Racing 2, N.I.C.E. 2, N.I.C.E. 1), for a player of them; video.h reads one.
 * The groups and the sorting of N.I.C.E.'s clips by file name after opennice (game/films.c). Titles here are own labels or the file's
 * name; what the game itself calls a clip is filled in from outside (films_name). No graphics. */
#ifndef FILMS_H
#define FILMS_H

enum { FILM_GAME_WR2, FILM_GAME_NICE2, FILM_GAME_NICE1 };
enum {                                                   /* groups, in the order of the list */
    FILM_WR2,
    FILM_MENUS, FILM_REMARKS, FILM_AFTER, FILM_CHAMPION, FILM_TRACKS, FILM_OPENINGS, FILM_TUNING, FILM_SPONSORS,       /* N.I.C.E. 2 */
    FILM_N1, FILM_N1_PILOT, FILM_N1_SHOP,
    FILM_GROUPS
};
typedef struct {
    char path[500];                                      /* to open */
    char name[32];                                       /* the file's name without ending, as it is written there */
    char title[64], text[200];                           /* text: more about it, "" here */
    int game, group;
    int said;                                            /* N.I.C.E. 2: number in its table GERMAN of what is said in it (opennice), 0 = none or unsure */
} film;
typedef struct { film *f; int n; } films;

/* folders of the three games, "" or NULL = not there; names inside are found in any upper or lower case */
/* one file below a game's folder, rel with "/", found in any upper or lower case; 0 = not there */
int   films_file(const char *root, const char *rel, char *out, int size);
films films_find(const char *wr2, const char *nice2, const char *nice1);
void  films_free(films *l);
const char *films_group_name(int group);
/* every film once through namer, which may write a better title and text (from the game's tables) */
typedef void films_namer(film *f, void *arg);
void  films_name(films *l, films_namer *namer, void *arg);
/* one of the clips of a moment, by seed; NULL = there is none. moment = how the file's name begins, only a number may follow
 * ("_" before it or not), several with "|". N.I.C.E. 2: pl1 pl2 pl3 pl45 pl67 pl8 (place), sieger (1 .. 3), looser, autoweg, gameover,
 * spstar, anfang, auffor, beend, tipdtg, allgem, willis, geld, fehler, go, spg, wk, m1 m23 m456 m78, szenen, fahrer, n2_intro */
const film *films_pick(const films *l, const char *moment, unsigned seed);

#endif
