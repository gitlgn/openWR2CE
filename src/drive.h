/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - driving a car. Behind this stand two physics: opennice's for the cars of N.I.C.E. 2 (nice2drive/), World Racing 2's own for its cars (wr2drive/).
 * Steps of the same length; the program draws in between. Each car can be of either game. Axes as in car.h: columns right, up, forward. */
#ifndef DRIVE_H
#define DRIVE_H
#include "car.h"
#include "fell.h"
#include "loose.h"
#include "setup.h"
#include "water.h"
#include "wr2.h"
#include "wr2drive/damage.h"
#include "wr2drive/rival.h"
#define DRIVE_CARS 8
#define DRIVE_RATE 60                                    /* steps a second */
typedef struct { float steer /* -1 left .. 1 right */, pedal /* -1 brakes, at a stand reverse .. 1 full throttle */; int horn, flash, signs /* 1 left, 2 right, 3 both */, aid /* brakes for you: 0 no, 1 takes the gas away, 2 brakes too */, loose /* no traction control */, plus /* all wheels driven from the second gear on */; int handbrake, nitro, by_hand /* gears: 0 change by themselves, 1 by hand, but the brake becomes reverse, 2 all by hand */, shift /* 1 up, -1 down: in this step */, reset /* back onto the road first */, fire /* held */, arm /* 1 the next weapon, -1 the one before */, hand /* HAND_: what steers */; float gas /* while the brake is pressed too, 0 .. 1 */; } drive_input;
enum { HAND_KEYS /* and pads: World Racing 2 squares it */, HAND_EVEN /* the front wheels are to follow it evenly */, HAND_WHEEL /* that game's rule for steering wheels */ };
/* what weapons do to a car's driving (arms.h) */
typedef struct { float gas, brake, steer, grip /* so many times what it would be */, down /* m/s2, pressed onto the road */, limit /* m/s, no gas above it; 0 = none */; int forced /* nitro burns, all of the gas */, holds /* never slides aside */, dead /* no engine, the wheel stays as it is, brakes */; } drive_hex;
extern const drive_hex *drive_hexed;                     /* set before the drive_step it counts for; NULL = nothing */
void drive_struck(const float at[3] /* world, dm */, const float dv[3] /* m/s */, float keeps /* so much of its speed */, float spin /* rad/s about up */, float hurt /* % */, int flat /* 1 left tyres, 2 right */, int mends /* the tyres */);       /* a weapon has hit the car of drive_who */
typedef struct {
    float nitro /* left, 0 .. 1; with a turbine: how far it has spooled up */; int turbine /* the car has one of N.I.C.E. 1 */; int boost /* it burns */, hot /* the engine is too hot for it, a car of N.I.C.E. 2 */, loop /* it is in a loop of N.I.C.E. 1 */, brakes, held /* traction control is at work */, up /* the next gear would pull harder */;
    float pos[3] /* origin of the car: on the ground */, axis[3][3] /* right, up, forward */;
    float steer /* of the front wheels, rad */, spring[4] /* a wheel's middle above the origin */, turn[4] /* rad, grows without end */;
    float speed /* m/s, backwards < 0 */, pace /* in any direction */, rpm; int gear /* -1 reverse */, touching /* a bit for each wheel */, scraping /* the body touches something: */, object, mat /* see ground.h */, resets, kind[4] /* GROUND_, under each wheel */; float safe /* s left in which it touches neither cars nor things, after it was put back */, met /* another car, so fast, m/s; since its last own step */;
} drive_pose;

void drive_who(int car);                                                 /* all below is about this one, 0 .. DRIVE_CARS - 1. Each step of the race: first car 0, then the others in their order */
void drive_leave(void);                                                  /* it is no longer there */
int  drive_start(const ground *g, const char *game, const char *code, char *why, int nwhy);     /* game: the folder the car comes from; code: with a @ before it = of World Racing 2. 0 = failed */
void drive_tune(const setup *s);                                         /* right after drive_start, once: how the car is set up. Without it as built */
int  drive_tyres(int car);                                               /* TYRES_ it stands on, as far as they count; 0 = they do not */
int  drive_wants(int car);                                               /* TYRES_ of its set-up */
void drive_place(const float at[3], const float forward[3]);             /* onto the ground there, standing */
void drive_back(void);                                                   /* to where it last stood well on its wheels */
void drive_step(const drive_input *in, drive_pose *p);                   /* 1 / DRIVE_RATE s; p: afterwards */
void drive_look(drive_pose *p);                                          /* as it is now */

void drive_zones(const wr2_zone *z, int n);                              /* the scenery's, they stay the caller's; NULL = none. Only cars of World Racing 2 feel them */
void drive_trees(fell *f, ground *g);                                    /* trees that can break, while drive_lively is on; only cars of World Racing 2 fell them. NULL = none */
int  drive_trunk(int object, const float at[3], const float vel[3], float mass, float slows[3]);       /* only for the physics: a car has run into it. 1 = it gives way */
void drive_water(const water *w);                                        /* NULL = none. As in the original a car floats and sinks; while drive_lively is on it sinks sooner and is fetched out */
const water_swim *drive_swims(int car, water_splash *s, int *touches /* 0 no, 1 the surface cuts it, 2 it has just struck */);
void drive_hurt(float motor);                                           /* for pictures: the engine of the car of drive_who is that broken, percent */
int  drive_washed(int car);                                              /* a zone washes it just now */
void drive_loose(loose *l);                                              /* what the car can knock over; NULL = nothing. Moves on with each step */
/* a race on a track */
int  drive_track(const wr2_node *node, int n);                           /* as from wr2_load_track, copied; NULL = none. 0 = failed */
enum { HELP_JUMP = 1, HELP_LOOP, HELP_BANK };            /* a gap, a loop, a road that leans so much that a car at rest slides off */
extern int drive_rides; extern float drive_road_up[3];    /* set for the car whose step comes: it is held on the road of a loop, whose flat pieces its body is not to meet; which way is up there */
void drive_line(wr2_node *node, int n);                                  /* the ideal line as the computer drives it, around what is heavy: into the same points, after drive_track */
/* the pit lane of a track of N.I.C.E. 1 (docs/formats.md, "N.I.C.E. 1's races"), after drive_track, which takes it away: side +1 right of the road, -1 left, 0 none;
 * back = it lies behind the line, not before it. Gives at how many of its 25 points there is ground 24 m out (0 = no track). laps of the race, 0 = no race: nobody stops in the last one */
int drive_n1pits(int side, int back);
void drive_n1laps(int laps);
/* where computer drivers of a Hellcat of N.I.C.E. 1 switch its turbine on, for the points of the track (n without its last; copied; after drive_track) */
void drive_n1turbo(const unsigned char *mask, int n);
void drive_n1kit(int has);                                /* the car (drive_who) has repair sets left: a computer driver of N.I.C.E. 1 takes those, not the pit lane (0x41246f) */
void drive_heal(float percent);                          /* off every part of the damage of the car (drive_who): N.I.C.E. 1's repair set */
extern int drive_n1old;                                  /* a replay from before N.I.C.E. 1's rules: without pit lane and turbine */
int  drive_help(const signed char *zone, const int *land, int n);        /* for the points of the track given before, n without its last; copied. After drive_track, which takes them away */
void drive_nice2_breaks(int on);                         /* N.I.C.E. 2's cars can break, too (if drive_breaks says so); 1 at the start. Counts from the next drive_repair on */
int  drive_spared(void);                                  /* this car just fell out of a loop or into a gap: a wreck there loses no race, it is mended and put back */
void drive_grid(int place, float further /* m */);                       /* onto the grid, 0 = in front */
void drive_band(int how, int laps /* of the race, 0 = no end known */);                                /* rubber band of the opponents, for all: 0 none, 1 World Racing 2's (without its grip), 2 N.I.C.E. 2's: they wait for a player far behind, 3 World Racing 2's whole: with its grip, and what all are measured by moves with them */
float drive_level(void);                                 /* with 3: the strength at which the opponents drove so far, root mean square; 0 = none */
void drive_done(int car);                                /* it is over the line: nothing it does counts any more, until drive_self */
void drive_self(float strength /* .4 .. 1; 0 = no more */, int favoured /* as in the original: 1.2 times the grip and a rubber band to car 0 */);
void drive_nice2_parts(const int part[5]);               /* right after drive_start of a car of N.I.C.E. 2, before drive_tune: levels 0 .. 5 of engine, tyres, brakes, suspension, body, as bought in its career */
void drive_nice2_times(const float by[5]);              /* or so many times what it is as built: engine, tyres, brakes, springs, body (parts of N.I.C.E. 1) */
/* N.I.C.E. 2's rule for its pits (opennice engine/race_ai.c n2_pit_stop), once a step while a car stands (slower than .3 m/s) in them. part: engine, tyres, brakes, body, springs,
 * gearbox, %; never better than 30. stood: s since it stopped there. 1 = burst tyres are whole again */
static inline int n2pits_mend(float part[6], float stood, float dt)
{
    static const float rate[6] = {.1f, .1f, .1f, .08f, .1f, .1f}; int i;
    for (i = 0; i < 6; i++) if (part[i] > 30) part[i] -= (part[i] - 30) * rate[i] * dt;
    return stood > 2;
}
void drive_spare(int back);                              /* the car of drive_who: 0 = what is broken now is kept, 1 = it is again as it was then (a barrier deflector) */
void drive_worn(const float part[6]);                   /* after drive_repair: what is broken from the start, % (engine, tyres, brakes, springs, body, gearbox); nothing if the car cannot break */
void drive_nitro(float full /* 0 .. 1 */, int slowly /* within two seconds */);         /* so much in the tank */
/* a car that another computer drives (lan.h). It goes on with its driver's pedals by the same physics and is drawn to where that computer says it is; what
 * breaks and when it is put back is that computer's word, too */
typedef struct {
    float pos[3] /* as in drive_pose */, axis[3][3], vel[3], spin[3] /* world, rad/s */, along /* m of this lap */, safe; int laps, resets, dead, burst; float part[6] /* % engine, gearbox, springs, body, brakes; the last one free */, tyre[4];
    struct { float steer /* rad */, gas, brake, nitro /* what is in the tank */; int hand, boost, gear; } wants;
} drive_state;
void drive_foreign(int on);                              /* the car of drive_who is such a one from now on; after drive_start */
void drive_tell(drive_state *s);                         /* how the car of drive_who is */
void drive_told(const drive_state *s, float age /* s ago */);
void drive_hold(int on);                                                 /* the car of drive_who stays in its place, whatever the slope */
void drive_go(int go);                                                   /* 0 = this one waits for the start */
typedef struct { int laps; float ahead[3] /* which way it goes there */, along /* m of this lap */, offset /* m, to the right of the middle */, lap /* its length, m */, strength; } drive_spot;
int  drive_where(int car, drive_spot *s);                                /* 0 = no track */
/* ours: a wet road holds less. wet: < 0 = as in the original, always as dry, whatever the tyres; 0 dry .. 1; pool: how much of a puddle stands there, 0 .. 1 (weather_puddle_in). Before each step */
/* snow: 0 .. 1, that share of the wet is snow; what were puddles is ice then */
void drive_wet(float wet, float snow, float (*pool)(float x, float z, float wet));
float drive_holds(const float at[3], int hard, int level, float pace /* m/s */);      /* for the physics: so many times the grip here, 1 = dry. at NULL = what a driver reckons with */
void drive_breaks(int on);                                               /* from the next drive_start or drive_repair on; only cars of World Racing 2 can break */
void drive_lively(int on);                                               /* our own: blows throw a car back and lift it, for the fun of it. The original's cars stop dead at a wall */
void drive_shove(const float vel[3] /* m/s, world */);                   /* for tests */
void drive_repair(void);                                                 /* as new */
const wr2_damage *drive_damage(int car);                                 /* NULL = it has none */
typedef struct {                                         /* for the ear */
    float pos[3] /* dm */, vel[3] /* m/s */, pace, revs, top, sample_revs /* half of those of the first samples */, gas /* 0 .. 1 */, load /* of the most the engine can */, loud, slide[4] /* 0 .. 1 */, weight[4] /* the wheel's share of the car's */;
    float grip /* of car and ground, 1 = 1 g */;
    float brake /* 0 .. 1, cars of N.I.C.E. 2 and 1 only */;
    int turbine /* its turbine drives */; int gear, runs, burst, boost /* nitro burns */, sound[4] /* numbers of engine, exhaust, intake, load */, ground[4] /* as wr2_surface.sounds, -1 = in the air */;
    const char *folder /* an engine of its own, out of this game's folder; NULL = none */, *engine, *horn; float tuned /* revs at which the sample is played with 22050 Hz */, drags /* 0 .. 1, the engine holds the car back */;
} drive_noise;
int  drive_sounds(int car, drive_noise *q);                               /* 0 = there is no such car */
typedef struct {                                         /* a tyre, for the eye */
    int touches, spins, burst, surface, tex /* see ground_hit */, hard, soft, stones, snow /* the ground there is painted white with it */; float at[3] /* where it touches, world */, normal[3], side[3], ahead[3] /* its axes on the ground */, slip[2] /* m/s over the ground, to its side and ahead */, slide /* 0 .. 1 */, width /* dm */, dust, colour[3] /* of the ground */, dirty /* ours: how much of it sticks to the car, 0 = a clean road */;
} drive_wheel;
typedef struct { float at[3], hard[3] /* how much it changed its speed, m/s */, normal[3], along[3] /* m/s */; } drive_scrape;
int  drive_wheels(int car, drive_wheel w[4], drive_scrape s[4]);         /* of the last step; how many scrapes, -1 = there is no such car */
float drive_clear(int car, int what /* BANG_WALL, BANG_CAR */);           /* s since it hit one of these */
float drive_calm(int car);                                                /* s since it hit a wall or a car */
enum { BANG_WALL, BANG_CAR, BANG_KICK /* a thing by a car */, BANG_FALL /* a thing onto something */, BANG_PART /* one of a car's parts onto the road */, BANG_GLASS, BANG_TREE /* it snaps or strikes the ground */, BANG_WATER };
typedef struct { int what, kind /* wall: wr2_surface.made_of or 3 = wood; a thing: its kind of object */; float at[3], hard /* m/s */; } drive_bang;
int  drive_bangs(drive_bang *b, int most);                                /* since the last call */
int  drive_fresh(drive_bang *b, int most);                                /* the same, but they stay there for drive_bangs: for the eye */
void drive_banged(int what, int kind, const float at[3], float hard);    /* only for the physics; kind for BANG_CAR: the other car + 1, 0 = one of the traffic */
typedef struct { int what /* BANG_WALL, BANG_CAR */, car, other /* -1 = one of the traffic */; float hard /* m/s */; } drive_blow;
int  drive_blows(drive_blow *b, int most);                                /* each touch of a car since the last call, for the judge (judge.h) */
float drive_beyond(int car);                                               /* m outside of the border of the road, < 0 on it */
float drive_due(float from, float to /* m of the lap */, float most /* m/s */);       /* s the way along the road takes, slower in bends */
void drive_ease(float ease);                                             /* World Racing 2's slider: 0 simulation .. 1 arcade; only its cars know it, at once */

typedef struct { int doubled /* falls twice as fast in the air */, banked, mends; float gravity; } drive_spell;       /* what the zones a car is in do to it */
/* what a physics has to know; the rest is the same for all (drive.c) */
typedef struct {
    int  (*start)(const ground *g, const char *game, const char *code, char *why, int nwhy);
    void (*place)(const float at[3], float m[3][3] /* right, up, forward */);                   /* standing, its origin there */
    int  (*step)(const drive_input *in);                 /* 0 = its numbers have run away */
    void (*look)(drive_pose *p);                         /* all but resets */
    void (*body)(loose_car *c);                          /* as something that others hit */
    void (*push)(const float move[3] /* dm */, const float vel[3], const float spin[3], const float at[3], const float hard[3]);       /* so much more of each, axes as in loose_car; where it was struck and how hard, as there */
    void (*who)(int car);                                /* NULL = knows only one car, 0 */
    void (*leave)(void);
    int  (*ghost)(int on);                               /* touches no other cars; is it inside one just now? */
    void (*favour)(float grip);                          /* so many times the grip */
    void (*think)(wr2_rival *r, const wr2_track *t, const wr2_other *other, int n, int me, int go);        /* instead of a drive_input */
    const wr2_damage *(*damage)(int set);                /* -1 = just look, else as new and 0 = nothing breaks. NULL = knows none */
    void (*noise)(drive_noise *q);
    float *(*nitro)(void);                               /* its tank, 0 .. 1. NULL = has none */
    int  (*wheels)(drive_wheel w[4], drive_scrape s[4]); /* all but what the surface says */
    void (*aid)(wr2_rival *r, const wr2_track *t, const wr2_spot *at, int full);        /* before a step: brakes in time, as the computer would. NULL = knows none */
    void (*spell)(const drive_spell *s);                 /* after each step. NULL = feels none */
    void (*tune)(const setup *s);
    void (*wants)(drive_state *s, int set);              /* what its driver does. set: from now on it does as s says, until the next word; s = NULL: it is driven here again */
    void (*turn)(const float axis[3][3]);                /* so it stands, around its origin */
} drive_physics;
extern const drive_physics drive_nice2, drive_wr2;
float drive_nice2_to_100(const char *game, const char *code);            /* s from a stand on the level, tried out; 0 = no such car */

/* others on the road who take no part (traffic.h). The one who drives is pushed and pushes them */
typedef struct { float pos[3], vel[3], half[2] /* width, length, dm */; int resets; } drive_stranger;
typedef struct {
    int (*meet)(wr2_phys *c, const wr2_car_data *d, float at[3], float *hard /* m/s */);       /* 1 = they touched */
    int (*bump)(loose_car *c, float at[3], float *hard);                                      /* the same for any other physics */
    int (*list)(drive_stranger *o, int most);
} drive_strangers;
void drive_with(const drive_strangers *s);               /* NULL = nobody */
extern const drive_strangers *drive_others;              /* for the physics */

void drive_between(const drive_pose *a, const drive_pose *b, float t, drive_pose *o);
void drive_things(const drive_pose *p, const car *c, float at[5][3][4]); /* body, then the wheels: place -> world, for drawing */
typedef struct { const wr2_node *node; int n, at; float wheel; int stands, backs /* steps so far, left */, hits; } drive_pilot;    /* drives along a track by itself */
void drive_pilot_start(drive_pilot *d, const wr2_node *node, int n, const drive_pose *p);
void drive_pilot_think(drive_pilot *d, const drive_pose *p, drive_input *in);
#endif
