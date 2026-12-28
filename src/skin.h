/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - pictures, letters and click sounds of the menus of N.I.C.E. 2 and N.I.C.E. 1 as a skin of our own menu, read from
 * the installed game. Only the looks: pages, keys and mouse stay ours. Knows no graphics API and no driving. */
#ifndef SKIN_MENU_H
#define SKIN_MENU_H
#include "wr2.h"
enum { SKIN_NICE2 = 1, SKIN_NICE1 };
enum { SKIN_MAIN, SKIN_TRACK, SKIN_CAR, SKIN_RACE, SKIN_OPTIONS, SKIN_CAREER, SKIN_GARAGE, SKIN_DEALER, SKIN_REPAIR, SKIN_TUNING, SKIN_SPONSOR, SKIN_STANDINGS, SKIN_RESULT, SKIN_LOADING, SKIN_FILMS, SKIN_PAUSE, SKIN_PAGES };
enum { SKIN_BAR /* behind the chosen row */, SKIN_TITLEBAR, SKIN_CURSOR, SKIN_OK, SKIN_OK_LIT /* under the mouse */, SKIN_BACK, SKIN_BACK_LIT, SKIN_GO, SKIN_GO_LIT, SKIN_LEFT, SKIN_LEFT_LIT, SKIN_RIGHT, SKIN_RIGHT_LIT, SKIN_PIECES };
enum { SKIN_TEXT, SKIN_CHOSEN, SKIN_DIM, SKIN_HEAD, SKIN_COLOURS };
enum { SKIN_SND_STEP /* up and down */, SKIN_SND_OK, SKIN_SND_BACK, SKIN_SND_PAGE, SKIN_SOUNDS };
#define SKIN_W 1920                                      /* of every background */
#define SKIN_H 1080

/* any TGA of a game's folder, also from the .SYN of its folder, as the menus read theirs; BGRA top down, to be freed; NULL = none */
unsigned char *skin_image(const char *game, const char *path, int *w, int *h);
int  skin_load(int which, const char *nice2, const char *nice1);   /* the game's folder of the one asked for (UTF-8); 0 = not there or damaged */
void skin_free(void);
int  skin_loaded(void);                                  /* SKIN_NICE2, SKIN_NICE1 or 0 */
int  skin_background(int page, wr2_picture *p);          /* BGRA, SKIN_W x SKIN_H with smaller sizes, to be freed with wr2_free_picture; 0 = none */
int  skin_loading(int which, const char *game, int lot, wr2_picture *p);              /* the picture that game shows while it loads (N.I.C.E. 1 has three: by lot), whatever skin is worn; its slogan stays. As skin_background */
const char *skin_source(int page);                       /* which file that is, for messages */
float skin_veil(int page);                               /* 0..1: black to lay over it so that text reads */
int  skin_land(const char *land, wr2_picture *p);        /* N.I.C.E. 2 alone: the picture of a track's country ("Austria"); 0 = none */
/* 224 letters from the space on in Windows-1252 order, one below the other, 32*scale x 28*scale each, white with alpha; scale 1 or 2.
 * wide: width in units of 32 (like menu.c letters()); has: 1 = the game's font, 0 = not (then fallback's letter, if given: a sheet of 32 x 28). */
int  skin_font(wr2_picture *p, int wide[256], unsigned char has[256], int scale, const wr2_picture *fallback);
int  skin_piece(int what, wr2_picture *p);               /* BGRA with alpha; 0 = this skin has none */
void skin_colour(int what, unsigned char rgb[3]);
const float *skin_sound(int what, int *n, int *rate);    /* mono, -1..1, stays until skin_free; NULL = none */
#endif
