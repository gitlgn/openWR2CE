/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the menu, after that of World Racing 2, with its pictures, letters and texts read from the installed game.
 * Knows nothing of the graphics API and nothing of driving: it changes a menu_choice and says what was chosen. */
#ifndef MENU_H
#define MENU_H
#include <SDL3/SDL.h>
enum { MENU_CLOSED = -1, MENU_MAIN, MENU_TRACK, MENU_CAR, MENU_RACE, MENU_OPTIONS, MENU_PAUSE };
enum { MENU_STAY, MENU_CHANGED /* one of the settings */, MENU_GO /* load and drive */, MENU_ON /* close, drive on */, MENU_AGAIN /* from the start */, MENU_RETIRE, MENU_QUIT };
typedef struct {
    char scenery[32], car[32] /* @ before one of World Racing 2 */; int paint, track, weather /* 1..3 */, rivals;
    int ease, strength, modern, sound /* % */;                          /* settings: 0 simulation .. 100 arcade; %, 0 = as in the original; the look */
} menu_choice;
int  menu_load(const char *game, const char *nice2, menu_choice *c);      /* after draw_init; c stays the caller's; 0 = the game's tables are missing */
int  menu_named(const char *name);                                        /* -1 = no such page */
void menu_open(int page);
int  menu_page(void);
int  menu_event(const SDL_Event *e);                                      /* one of the above */
int  menu_draw(int w, int h, int scene /* one is behind it */);           /* hands its quads to draw_over */
void menu_loading(int w, int h);                                          /* likewise */
#endif
