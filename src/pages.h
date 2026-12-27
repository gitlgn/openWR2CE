/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - pages of the menu that are nothing but a list: what they say comes from elsewhere (media.c, campaign.c), how they look from menu.c.
 * They lie on each other; back takes the top one away. Knows no graphics and no driving. */
#ifndef PAGES_H
#define PAGES_H
enum { SHEET_ROWS = 96, SHEET_FACTS = 10 };
enum { ROW_TEXT /* cannot be chosen */, ROW_OK, ROW_TURN /* left and right change it as well */ };
typedef struct { char left[72], right[56]; int can /* ROW_ */, dim /* can be chosen, but does nothing now */, mark /* stands out */; } sheet_row;
enum { SHEET_PICS = 3, SHEET_FILES = 8 };
enum { PIC_FIT /* file 0, and 1 ... below it, as one */, PIC_COLUMN /* each file a cell of its own, SHEET_FILES of them */, PIC_PUZZLE /* N.I.C.E. 1's: files the back and the strip, n pieces found */, PIC_CUT /* as PIC_FIT, white is see-through (the figures of N.I.C.E. 2's standings) */ };
/* a picture of N.I.C.E. 1 or 2 on a page (art.h), in a box of the page (640 x 480), its shape kept. A page with a file missing looks as without it */
typedef struct {
    int how /* PIC_ */, game /* 1, 2; 0 = none */, n; unsigned seed; float x, y, w, h; char file[SHEET_FILES][64] /* below the game's folder */;
    int instead /* 1: stands where the car, the map or the sign of the page would */, rows /* PIC_COLUMN: beside the list's rows from this one on, one a cell; they move to the right */; float below /* > 0: facts and note begin here */;
} sheet_pic;
typedef struct {
    char head[48], ok[32] /* "" = as usual */; int n; sheet_row r[SHEET_ROWS];
    int wide;                                            /* the list takes the whole page, there is no left side */
    char fact[SHEET_FACTS][2][48]; int nfacts;           /* on the left: label and value */
    char note[600];                                      /* and below them, broken into lines */
    char car[32]; int paint;                             /* a car turns on its stage above; "" = none */
    char scenery[32]; int track;                         /* or a track is drawn there; "" = none */
    int film; float shape;                               /* > 0: nothing but this picture (draw_menu_film), so many times as wide as high; -1 = there is none yet */
    int over;                                            /* the film is at its end: as if OK were pressed */
    sheet_pic pic[SHEET_PICS]; char side[400] /* text beside picture 0, only with it */; float side_at[3] /* x, y, width */;
} menu_sheet;
typedef struct {
    const char *name;                                    /* for --menu */
    void (*fill)(menu_sheet *s, int row);                /* row: the one chosen */
    int  (*act)(int row, int by);                        /* by: 0 = OK, else left or right. What the menu returns: MENU_STAY, _CHANGED, _GO ... */
    void (*close)(void);                                 /* NULL = nothing to tidy up */
    int  (*key)(int key);                                /* SDL's key; 1 = used up. NULL = none */
} menu_leaf;
void pages_add(const menu_leaf *p);                      /* one that --menu knows; it opens nothing */
int  pages_open(const menu_leaf *p);                     /* on top of the others */
int  pages_named(const char *name);                      /* the same by its name; 0 = no such page */
void pages_say(char *to, int size, const char *format, ...);
/* for menu.c */
const menu_leaf *pages_top(void);                        /* NULL = none */
int *pages_row(void);
int  pages_back(void);                                   /* 0 = that was the last one */
void pages_clear(void);
#endif
