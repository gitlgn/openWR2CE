/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - keys, gamepad and steering wheel: what does what, how a stick or a key becomes steering, what shakes in the hands. Knows SDL, no driving. */
#ifndef CONTROLS_H
#define CONTROLS_H
#include <SDL3/SDL.h>
enum { DO_LEFT, DO_RIGHT, DO_GAS, DO_BRAKE, DO_HAND, DO_NITRO, DO_UP /* gears */, DO_DOWN, DO_VIEW, DO_BEHIND /* look back */, DO_RESET, DO_PAUSE, DO_HORN, DO_FLASH /* the headlights */, DO_LEFTWARD /* indicators */, DO_RIGHTWARD, DO_WARN, DO_FIRE, DO_NEXT /* weapon */, DO_BEFORE, DO_COUNT };
enum { BY_KEY, BY_KEY2, BY_PAD, BY_WHEEL, BY_COUNT };    /* each has its own bindings */
enum { KEYS_ORIGINAL, KEYS_MEDIUM, KEYS_GENTLE, KEYS_KINDS };
typedef struct {
    int bind[BY_COUNT][DO_COUNT];                        /* 0 = nothing; a key: its scancode; else see controls.c */
    int keys /* KEYS_: how fast keys turn the wheel */, stick /* 0 as it is .. 2 fine around the middle */, helped /* a steering wheel: 0 as in the original, 1 only as far as the tyres hold, and the car helps when it slides */, turn /* degrees of a steering wheel to each side for a full lock */, rumble /* % */, force /* %, of a wheel; < 0 = the other way round */;
} controls;
extern controls g_controls; extern int g_armed;          /* 0 = the keys of the weapons do nothing */
void controls_standard(void);
void controls_write(char *t, int size);                  /* as lines for the ini, and back */
void controls_read(const char *ini);
int  controls_event(const SDL_Event *e);                 /* devices that come and go; 1 = it was for controls_listen */
void controls_listen(int what, int by);                  /* the next key, button or axis is bound; what < 0 = no more */
int  controls_listening(void);                           /* what + 1, 0 = no */
const char *controls_name(int what, int by);             /* "-" = nothing. Stays until the third next call */
int  controls_has(int by);                               /* is one connected? */
/* once a frame; speed in m/s */
void controls_poll(const bool *key, float speed, float dt);
void controls_forget(void);                              /* what was pressed until now is not for the driving */
int  controls_hit(int what);                             /* since the last poll it was pressed */
float controls_value(int what);                          /* 0 .. 1 */
float controls_steer(int *hand);                         /* -1 left .. 1, and HAND_ of drive.h */
void controls_look(float *aside, float *up);             /* right stick, -1 .. 1 */
void controls_walk(float go[3]);                         /* left stick and triggers: ahead, aside, up, -1 .. 1 */
int  controls_used(const SDL_Event *e);                  /* does this key do something while driving? */
int  controls_as_key(SDL_Event *e);                      /* for the menu: a button of the wheel becomes an arrow, Return or Backspace. 1 = it is one now */
void controls_shake(float low, float high, float left, float right);     /* gamepad: heavy and light motor, those in the triggers; 0 .. 1 */
void controls_pull(float force);                         /* steering wheel: -1 to the left .. 1 to the right */
void controls_rest(void);                                /* nothing shakes or pulls */
#endif
