/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the menu, after that of World Racing 2, with its pictures, letters and texts read from the installed game.
 * Knows nothing of the graphics API and nothing of driving: it changes a menu_choice and says what was chosen. */
#ifndef MENU_H
#define MENU_H
#include <SDL3/SDL.h>
#include "career.h"
#include "pages.h"
#include "profile.h"
#include "series.h"
#include "setup.h"
#include "guide.h"
#include "weather.h"
enum { MENU_CLOSED = -1, MENU_MAIN, MENU_TRACK, MENU_CAR, MENU_RACE, MENU_OPTIONS, MENU_CAREER, MENU_MISSION, MENU_GRAPHICS /* these four of the options */, MENU_DISPLAY, MENU_CONTROLS, MENU_STEERING, MENU_PLAYER, MENU_STATS, MENU_FILMS /* replays that were kept */, MENU_RECORDS /* the best lap on each track */, MENU_SETUP /* the car's */, MENU_SERIES /* a championship of one's own: its plan */, MENU_TABLE /* how it stands */, MENU_SHEET /* the top one of pages.h */, MENU_PAUSE /* from here on something is behind it */, MENU_RESULT, MENU_VERDICT };
enum { MENU_STAY, MENU_CHANGED /* one of the settings */, MENU_GO /* load and drive */, MENU_ON /* close, drive on */, MENU_AGAIN /* from the start */, MENU_RETIRE, MENU_SETTLE /* the career takes the result */, MENU_WATCH /* the replay */, MENU_KEEP /* it goes into a file */, MENU_PHOTO, MENU_QUIT, MENU_NICE2 /* ask for the folder of that game */, MENU_NICE1 };
enum { EXTRA_STYLE /* SKIN_... of skin.h, 0 = World Racing 2 */, EXTRA_LANG /* as rest_language.code, 0 = the one installed */, EXTRA_INTRO /* 0 off, 1 once, 2 always */, EXTRA_WATCH, EXTRA_TIPS, EXTRA_TOLD /* how many tips */, EXTRA_CROWNED /* the champion's film was shown */, EXTRA_SHOWN /* the first film too */, EXTRA_NO_GUESTS /* cars of guests.h are not offered */, EXTRA_RINGS /* street traffic on Hockenheim and the test centre too */, EXTRA_GREY /* N.I.C.E. 1's unused night skies */, EXTRA_CAMERA /* camera_ours */, EXTRA_QUIET /* %, how much less of the surroundings is heard */, EXTRA_NO_LINE /* the messages at the foot are off */, EXTRA_NO_MOMENT /* no replay of great moments */, EXTRA_CARS /* the car page's filter: 0 all, 1 bought, 2 what the money does for */, EXTRA_TRACKS /* the track page's */, EXTRA_BAND /* the opponents have the original's rubber band: 0 no, 1 in the race, 2 and its strength goes on from race to race */, EXTRA_OWN_ARMS /* weapons look as openWR2CE's own shapes, not as in the originals (armlook.c) */, EXTRA_CAREER_SKY /* races of World Racing 2's career: 0 dry, 1 the player's own weather */, EXTRA_NO_OFF /* nothing says how far off the track one is */, EXTRA_NO_DAY /* DAY_... of draw.h that are switched off */, EXTRA_FILTER /* N.I.C.E. 1's places in the colours of a film: 0 a little, 1 more, 2 off */, EXTRA_NO_SCENIC /* N.I.C.E. 2 without the sea round its coasts, and with its flat cows and bystanders */, EXTRAS = 24 };
typedef struct {
    char scenery[32], car[32] /* @ before one of World Racing 2 */; int paint, track, way /* a way of gates: that of this race in the career's table */, weather /* 1..3 */, rivals, laps /* 0 = no race, just drive */;
    int full /* the whole screen */, ease, strength, modern, sound /* % */, dials /* 0 off, 1 as in the original, 2 one big dial and big figures */, damage /* 0 off, 1 as in the original, 2 strong */, nitro /* % */, traffic /* % */, arrows /* GUIDE_ */, map, ideal, music /* % */, tunes /* MUSIC_ */, rain /* WEATHER_ */, glass /* drops on it */, rays /* ray tracing: 0 off, 1 shadows and light, 2 mirrors too, -1 = the card cannot */, blur /* what moves fast is drawn out: 0 off, 1 a little, 2 much */, inner /* %, of the width and height the modern look is reckoned in */, off /* LOOK_ bits that are switched off */, view /* VIEW_ of camera.h */, gears /* 0 by themselves, 1 by hand, 2 reverse too */;                         /* settings: 0 simulation .. 100 arcade; %, 0 = as in the original; the look */
    int frail /* N.I.C.E. 2's cars break as well */, arms /* weapons */, slick /* a wet road holds less */, alike /* opponents of the same class */, engines /* N.I.C.E. cars have their own */, flames /* how those of the exhaust look: effects_jet */; int delta /* how far one is behind the best lap, and a third of the lap's time */; int aid /* brake assist: 0, 1 = takes the gas away, 2 = brakes */, loose /* no traction control */, plus /* Arcade Plus */, knock /* RACE_...: which kind of race */, others /* the opponents: 0 of World Racing 2, 1 of N.I.C.E. 2, 2 both */, things /* of the track: banners, beacons */, mirror /* the driving mirror */, names /* the opponents' instead of their cars' */, retro /* a start light as in N.I.C.E. 1 instead of numbers */, miles /* mph */, tricks /* 0 off, 1 forgiving, 2 as in the original */; int ghost /* the best lap drives along: 0 off, 1 when alone, 2 always */; char film[12][48]; struct { char scenery[32], car[32]; int track; float time; } record[96]; int nrecords; int nfilms, watch /* the one chosen + 1 */, kept /* this drive's is */, films /* there is one of this drive */;
    profile *who /* NULL = none, then all is free */; setup_book *book; career *career; series *cup /* NULL = none */; int in_cup /* what is chosen is its next race */, camp /* it is a race of campaign.c */; int task /* what is chosen is the next race of its mission under way */, changed /* it has to be written */;
    int lan /* it is a race between computers (lan.h): no way back to its start, no replay */; int extra[EXTRAS] /* EXTRA_... */, attract /* the race is only to be watched */, trial /* a test drive in a car that is not the player's: its track and rules are not their choice */;
} menu_choice;
typedef struct { const char *name; float time, best; /* s, 0 = none */ } menu_line;
/* what the display shows while driving; lines = the result, first place first */
typedef struct { int cars /* 0 = no race */, light /* the start light: 1 red, 2 green */, hot /* no nitro until the engine has cooled */, place, lap, laps, count /* > 0: the countdown's number (count_left: what is left of its second, 1 .. 0), 0 = go, < 0 = neither */, there, dials, gear; float count_left, time, last, best, kmh, revs, max_revs; int dial /* 1 .. 7, 0 = the one that holds max_revs */, kmh_dial /* 1 .. 9*/, mph_dial, view /* VIEW_ of camera.h; -1 = none of the driver's */, nlines, mine, task /* of the career */, gate, gates /* 0 = none */; float nitro /* < 0 = has none */; int boost; float left /* s; 0 = no such clock */, limit /* s, 0 = none */, gold /* likewise */; menu_line line[8];
    int nrows /* the list of drivers: 0 = none */, own /* the player's row */; float list /* s: 10 = the list begins to come in, 0 = only the player and who is beside them */; struct { char name[8] /* three letters */; int there /* 1 = over the line, 2 = out */, laps /* behind (> 0) or ahead */, timed; float gap /* s behind (> 0) or ahead */; } row[8];
    float lap_time /* s, of the lap under way */, average /* km/h */; int average_asked, fast_done, fast_asked /* 0 = none */; int burst /* a tyre just burst */; const char *ticker /* the messages at the foot, NULL = none (judge.h) */; float ticker_x, ticker_solid;
   
    int drift /* points */, drifted /* of the last one, 0 = long ago */, drifts /* altogether */, drifts_asked /* 0 = none */;
    int held /* traction control is at work */, up /* time for the next gear */;
    float beyond /* m off the track, 0 = nothing to say */, back /* where the track is, rad, clockwise from ahead */; int elsewhere /* on another part of it than the one that counts */;
    int hurts /* the car can break */, wreck, damage /* % */, most /* %, what the career allows; < 0 = no matter */; float part[6] /* %: engine, gearbox, springs, body, brakes, worst tyre */, felt[6] /* 0 .. 1 */, heat /* 0 .. 1 */, clock /* s, for what blinks */; guide_arrow turn; float mirror /* how bright, 0 = none */; int miles; int still /* so many are in a knock-out race, 0 = it is none */; int arm /* a weapon + 1, 0 = there are none */, arm_count, arm_full, arm_busy, deflector /* hits it can still turn aside */, arm_wait /* s */, chased, aim /* 1 a sight, 2 with somebody in it */; const char *arm_name; float aim_at[2] /* from the middle, half a picture's height = 1 */; int kind /* RACE_ */, won, score; float target /* s, a lap to beat; 0 = none */, fled /* s left for the fox; 0 = it is the first */, limit_left /* s */, hunters /* s until they start */; const char *news /* who dropped out, NULL = nobody just now */, *said /* any other word to the driver, NULL = none */; int ntricks, combo /* so many at once, < 0 = lost, 0 = none */; struct { int kind /* TRICK_ */; float value /* < 0 = lost */, solid /* 0 .. 1 */; } trick[8]; int gap /* to the ghost: 1 = there is one */; float behind /* s */; int third /* 1 .. 3: this third of a lap was just driven, 0 = none */, rated; float part_time, part_behind /* with rated: against the best lap, s */; const char *film /* a replay runs: a line about it, else NULL */, *help; float done /* 0 .. 1 of it, < 0 = no bar */; const guide_map *map /* NULL = none */; } menu_show;
int  menu_load(const char *game, const char *nice2, menu_choice *c);      /* after draw_init; c stays the caller's; 0 = the game's tables are missing */
int  menu_named(const char *name);                                        /* -1 = no such page */
void menu_open(int page);
int  menu_page(void);
void menu_cars_again(void);                              /* after a switch for some of them */
int menu_pick(int row, int by);                          /* for tests: as if a row of a list page were chosen and OK (by 0), left or right pressed */
int  menu_style(int which);                               /* SKIN_...; 0 = that game is not there, all stays */
void menu_leads(int page);                               /* where the last page of pages.h goes back to, until the next menu_open */
void menu_visit(int page);                               /* from a page of pages.h to choose something: track, car, race, options or player. OK and back lead to it again */
void menu_paint(int by);                                 /* the chosen car's next colour */
const char *menu_text(int number);                       /* the game's own words */
int  menu_has_track(const char *scenery, int track);
menu_choice *menu_now(void);                                              /* what is chosen, for who fills a page of pages.h */
void menu_take(int on);                                                   /* 1 = a campaign takes the choice over, what was there comes back with 0 */
const char *menu_car_title(const char *code);
const char *menu_track_title(const char *scenery, int track, char *t, int size);
int  menu_event(const SDL_Event *e);                                      /* one of the above */
void menu_verdict(const career_verdict *v, const career_task *t, int mission);
int  menu_season(series *s, int races);                                   /* some tracks by lot, of those one may drive; 0 = none */
void menu_career(void);                                                   /* another one was read */
const wr2_front *menu_front(void);                                        /* after menu_load */
int  menu_draw(int w, int h, int scene /* one is behind it */);           /* hands its quads to draw_over */
int  menu_mirror(int w, int h, int *mw, int *mh);         /* the driving mirror's size in a window of that size, pixels */
void menu_drive(int w, int h, const menu_show *s);                        /* the display, instead of menu_draw; hands its quads to draw_over */
const char *menu_small(const char *text);                /* as the small letters can show it, for the line of messages */
float menu_letter(char c);                               /* how wide one of them is */
#define MENU_LINE 306.f                                  /* how much of it is seen */
void menu_result(const menu_show *s);                                     /* for MENU_RESULT; copied but for the names */
void menu_loads(const char *scenery, int lot);           /* which game's picture menu_loading shows; NULL = the menu's own */
void menu_loading(int w, int h, int tip /* text number, 0 = none */, float part /* 0 .. 1 of it is done; below 0: the picture alone */);                                          /* likewise */
#endif
