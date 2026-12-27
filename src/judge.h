/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - points taken off for driving errors, short cuts and unfair driving, after the original's rules (docs/formats.md, "Penalties"), and the line of
 * messages that tells of them and of what went well. Knows no car, no track, no graphics, no words. */
#ifndef JUDGE_H
#define JUDGE_H
#define JUDGE_CARS 8
#define JUDGE_LINE 256
enum { JUDGE_NONE, JUDGE_ERROR, JUDGE_CUT, JUDGE_UNFAIR, JUDGE_KINDS };
typedef struct { float pos[3] /* any length */, ahead[3], vel[3] /* m/s */, speed /* m/s, backwards < 0 */, side /* m, to the right of the middle of the road */, with /* > 0: it drives the way the track goes */; } judge_car;
typedef struct {
    int track /* 0 = none: no short cuts */, resets; float speed, pace /* m/s */, beyond /* m, outside of the border; < 0 on the road */, along /* m of the lap */, lap /* its length, m */;
    float (*due)(float from, float to, float most /* m/s */);        /* s the road would have taken between two places of the lap */
} judge_in;
typedef struct {
    float error, error_since;                            /* m/s of the blows so far; s since the last one */
    struct { float at, way, time; int on, resets; } off;
    struct { float sum, since, hit /* s since that car did so to this one */; } of[JUDGE_CARS];
    int points[JUDGE_KINDS];
} judge;
void judge_clear(judge *j);
void judge_wall(judge *j, float hard, float speed);      /* the car hit something solid or a car of the traffic, so hard (m/s) */
void judge_met(judge *j, int other, float hard, const judge_car *me, const judge_car *it);        /* it touched one of the race */
int  judge_step(judge *j, const judge_in *q, float dt, int points[JUDGE_KINDS]);        /* 1 = there are new points */
int  judge_blame(const judge_car *a, const judge_car *b);        /* who of the two is to blame: 1, 2, 0 = nobody */
int  judge_grade(int drift);                             /* 0 = not worth a word, 1 .. 10 */

/* the line of messages: they come in one behind the other and move to the left */
typedef struct { char text[JUDGE_LINE]; float x /* where it begins */, solid /* 0 .. 1 */; } judge_line;
void judge_say(judge_line *l, const char *text);
void judge_moves(judge_line *l, float dt, float (*wide)(char c), float room);     /* wide: of one letter, in the units of x; room: from where they come in */
#endif
