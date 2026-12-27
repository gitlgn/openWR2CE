/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a car as the program knows it, whichever game it comes from. 1 unit = 1 dm, x right, y up, z forward;
 * the origin lies on the ground in the middle of the car. */
#ifndef CAR_H
#define CAR_H
#include "wr2.h"
enum { SURFACE_DULL, SURFACE_GLOSS, SURFACE_PAINT, SURFACE_GLASS, SURFACE_LAMP, SURFACE_TYRE };
typedef struct { int first, count, picture /* -1 = none */, surface, cut, scratch /* the picture of its scratches + 1, laid out like its own; 0 = none */, dirt /* the same of its dirt */, glazed /* where the paint's alpha is 0 a window is painted on (N.I.C.E. 1) */; float colour[3], clear /* glass: how much of what is behind it shows */; int joint /* the one it hangs on + 1, 0 = fixed */;
    /* World Racing 2's materials as they are, for the original look; shader: its class + 1 (notx, bdy, bdy2, ovl, ovl1, ovl2), 0 = none (other games) */
    int shader, skin /* its picture + 1, 0 = none */; float premix[3] /* the paint already in that picture where it is clear; -1 = none */, diffuse[3], ambient[3], specular[3], specular2[3], fresnel /* < 0 = by the angle */; int special /* the colours of a special paint by angle, its picture + 1; 0 = none */; } car_part;        /* corners in vert, three a triangle */
typedef struct { int nverts, nparts; wr2_mesh_vertex *vert; car_part *part; } car_mesh;
#define CAR_JOINTS 48
#define CAR_SPOTS 160                                     /* up to 128 in World Racing 2's; the exhausts are often the last */
enum { CAR_DRIVER = 5, CAR_HEAD, CAR_MESHES };
typedef struct { int up /* the one it hangs on, -1 = the car itself */, lid /* turns about its first axis alone */, stiff /* never bent */, keeps /* never falls off */; float axis[3][3], at[3] /* where it turns */, arm[3] /* from there to its middle */, radius, lo[3], hi[3] /* rad about each axis, shut = 0 */, box[2][3] /* round it */; } car_joint;       /* doors, bonnets, mirrors, bumpers; all in the car's axes */
typedef struct { int mesh, mirrored; float at[3], radius; } car_wheel;       /* at: its middle, the springs hanging down; mirrored: seen from the other side */
typedef struct {
    char code[32], title[48]; int npaints, npictures, nmeshes;
    float radius;                                        /* of the wheels */
    wr2_picture picture[32];
    car_mesh mesh[CAR_MESHES];                           /* the body first, then the wheels there are; CAR_DRIVER and CAR_HEAD may be empty */
    wr2_mesh_vertex *hold[2];                            /* the driver's corners with the wheel turned left and right */
    car_wheel wheel[4];                                  /* front left, front right, rear left, rear right */
    float paint[3], max_revs;
    float eye[8]; int eyes;                              /* where its game looks from: driver x y z, bonnet y z, bumper y, behind it z and y; eyes 0 = says nothing */
    wr2_point spot[CAR_SPOTS]; int nspots;                       /* its lamps and exhausts; part = joint or -1 */
    car_joint joint[CAR_JOINTS]; int njoints;
} car;
void car_free(car *c);
#endif
