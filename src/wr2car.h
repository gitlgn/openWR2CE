/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the cars of World Racing 2: bodies and wheels (Autos/), and what the game knows of their driving
 * (the tables in FrontEnd/WR2.ds). Formats: docs/formats.md. Knows nothing of the graphics API. */
#ifndef WR2CAR_H
#define WR2CAR_H
#include "car.h"

typedef struct {                                         /* front, rear where there are two; lengths in dm */
    char title[64];
    float half[2], z[2];                                 /* the wheels' places beside and before the middle */
    float radius[2], width[2], rim[2], wheel_y;          /* wheel_y: their middle over the body's origin */
    float spring, damper, out, in, stabilizer;
    float mass, inertia, front_weight /* % */, centre_y, drag;
    float grip, grip_rear, slip[2], slip_less[2], back_force;
    int drive /* 1 rear, 2 front, 3 all */, lock /* % */, torque_percent;
    float ratio, gear[7], reverse; int gears;
    int dial /* its rev counter: tachorpm1 .. 7 */, kmh_dial /* its speedometer: tachokmh01 .. 09 */, mph_dial /* tachomph01 .. 07 */; float max_revs, torque[21], torque_step;             /* Nm at 0, 500 .. 10000 a minute */
    float top_speed, to_100;                             /* what the game's list says: km/h, s */
    float lo[3], hi[3];                                  /* box round the simple body for collisions (.cob), then this itself */
    int nhull, nfaces; float hull[128][3]; uint16_t face[128][3]; float side[128][3] /* outwards, length 1 */;
    float head[3];                                       /* where the driver's head belongs; all 0 = not known */
    float eye[8]; int eyes;                              /* where the original looks from, dm from the car: driver x y z, bonnet y z, bumper y, behind the car z and y; 0 = not known */
    int klass;                                           /* the game's RaceClass */
    int offroad;                                         /* made for rough ground: its springs bear more */
    int sound[4] /* numbers of its engine, exhaust, intake and load sounds in Motoren2/ */, loud /* % */; float sound_revs /* half of those at which the first samples were taken */;
} wr2_car_data;

/* code = the name of the folder in Autos; with a + behind it the next car of the game's list that has the same body ("Turbo" beside the plain one) */
const char *wr2_car_folder(const char *code, char to[32]);       /* without the + */
int wr2_car_twins(const char *game, char (*code)[32], int most);  /* the codes with + there are: how many */
int wr2_car_facts(const char *game, const char *code, wr2_car_data *d, char *why, int nwhy);
int wr2_read_hull(const char *path, wr2_car_data *d);     /* its simple body for collisions, from a .cob: lo to side. 0 = missing or damaged */
int wr2_load_street_car(const char *game, const char *name, const char *wheel, const wr2_car_data *d, car *c);         /* one of the traffic, see wr2streets.h; 0 = not there */
int wr2_load_thing(const char *game, const char *name, car *c);           /* from stdstuff: gates, arrows. As a car without wheels; 0 = not there */
void wr2_plate(int id, const char *text);                 /* the number plate of all cars loaded from now on: plate.h; 0 = without one, as at the start */
void wr2_dress(const char *rims, const char *vinyl, int driver);        /* likewise: a folder of 3DFelgen, a picture of the car's textures_PC/Vinyls, both NULL or "" = as delivered; somebody sits in it */
void wr2_driver_turns(const car *c, float steer /* rad, right > 0 */, wr2_mesh_vertex *v /* as many as mesh[CAR_DRIVER] has */);
int wr2_load_car(const char *game, const char *code, int paint, car *c, char *why, int nwhy);
#endif
