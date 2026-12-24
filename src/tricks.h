/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - tricks: overtaking, drifts, two wheels, jumps and their combinations, after the original's rules. Knows no car, no graphics, no sound. */
#ifndef TRICKS_H
#define TRICKS_H
#define TRICKS_MAX 8
enum { TRICK_OVERTAKE = 1, TRICK_DRIFT, TRICK_TWO, TRICK_JUMP };                  /* the original's numbers */
enum { TRICK_RUNNING = 2, TRICK_PENDING /* ended, can still be lost */, TRICK_LOST, TRICK_BANKED };
/* the original's text numbers */
#define TRICK_TEXT_OVERTAKE 0x213
#define TRICK_TEXT_OVERTAKEN 0x232                       /* the message with number and record */
#define TRICK_TEXT_TWO 0x214
#define TRICK_TEXT_SECONDS 0x432
#define TRICK_TEXT_JUMP 0x445
#define TRICK_TEXT_METRES 0x42d
#define TRICK_TEXT_COMBO 0x20d                           /* "kx ...", the combo line */
#define TRICK_TEXT_COMBO_K 0x20e                         /* + k (2 .. 5): the message while it grows */
#define TRICK_SOUND_TWO 0x1b
enum { TRICK_PRAISE_DRIFT = 2, TRICK_PRAISE_TWO = 5, TRICK_PRAISE_JUMP = 7 };

typedef struct {
    float pos[3] /* dm */, up[3] /* of the world: jumps are measured across it */, speed /* m/s, either sign */;
    int touching /* bits of wheels 0 .. 3 on the ground */, wall, car /* it touches one in this step */, body /* the body touches something */, resets /* counter */;
    float safe /* s of protection left after a reset */;
    int place /* 0 = none */, race /* a race runs and this car is still in it: else nothing but jumps, without events */;
    int route /* 0 = no route, then every jump is on course */; float off /* dm, level, from the nearest node */, angle /* rad between the car and the route there */;
    int drift_state /* DRIFT_ of drift.h */, drift_count; float drift_points /* running */; int drift_last /* drift.count, .points, .last */;
} tricks_in;

typedef struct {
    int kind, state, points; float value /* places, points, seconds, metres; < 0 = lost */, left /* s it still stays, <= 0 while running; fades in its last second */, age /* s */;
    float window /* overtaking */, from[3]; int second /* it began */, combo /* counts for one */;
} trick;                                                 /* shown while running or left > 0, and value != 0 */

typedef struct {
    int drop_drift;                                      /* the caller must reset its drift: state, points and time to 0 */
    int lost                                             /* something shown turned red */, sound_two /* TRICK_SOUND_TWO */, praise /* TRICK_PRAISE_, 0 = none */;
    int closed                                           /* a combination of so many has been counted, 0 = none */;
    int nbanked; struct { int kind, points; float value; } banked[TRICKS_MAX];
} tricks_events;

typedef struct {
    int gentle;                                          /* ours: a void trick loses only itself and closes the combo. 0 = the original: all that waits is lost, and the combo total */
    trick e[TRICKS_MAX]; int n;                          /* the oldest first */
    int combo /* shown counter, < 0 = red */, combo_done /* it reads "kx" */, high /* the counter to beat */; float combo_time /* s it is still shown, if |combo| > 1 */, clock /* s since something ran */;
    int combo_total /* sum of the k of all closed ones */, combos, twos, two_sum /* tenths */, jumps, jump_sum /* m */;
    float time, since_wall, since_car; int place, resets, drifts, started;
    tricks_events ev;                                    /* of the last step */
} tricks;

void tricks_clear(tricks *t);                            /* sets gentle = 1 */
void tricks_step(tricks *t, const tricks_in *in, float dt);/* t->ev: what happened */
#endif
