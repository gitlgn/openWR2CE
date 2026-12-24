/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a car as the program knows it, whichever game it comes from. 1 unit = 1 dm, x right, y up, z forward;
 * the origin lies on the ground in the middle of the car. */
#ifndef CAR_H
#define CAR_H
#include "wr2.h"
enum { SURFACE_DULL, SURFACE_GLOSS, SURFACE_PAINT, SURFACE_GLASS, SURFACE_LAMP, SURFACE_TYRE };
typedef struct { int first, count, picture /* -1 = none */, surface, cut, scratch /* the picture of its scratches + 1, laid out like its own; 0 = none */; float colour[3], clear /* glass: how much of what is behind it shows */; } car_part;        /* corners in vert, three a triangle */
typedef struct { int nverts, nparts; wr2_mesh_vertex *vert; car_part *part; } car_mesh;
typedef struct { int mesh, mirrored; float at[3], radius; } car_wheel;       /* at: its middle, the springs hanging down; mirrored: seen from the other side */
typedef struct {
    char code[32], title[48]; int npaints, npictures, nmeshes;
    float radius;                                        /* of the wheels */
    wr2_picture picture[32];
    car_mesh mesh[5];                                    /* the body first, then the wheels there are */
    car_wheel wheel[4];                                  /* front left, front right, rear left, rear right */
    float paint[3], max_revs;
    wr2_point spot[48]; int nspots;                       /* its lamps and exhausts */
} car;
void car_free(car *c);
#endif
