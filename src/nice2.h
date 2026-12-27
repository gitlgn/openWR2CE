/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the cars of N.I.C.E. 2. The formats are described in opennice, docs/formats.md. */
#ifndef NICE2_H
#define NICE2_H
#include <stddef.h>
#include "car.h"
typedef struct { int vert; float u, v; } n2_corner;
typedef struct { uint16_t flags, color; int tex, n; n2_corner c[12]; } n2_poly;
typedef struct { char name[33]; } n2_name;
typedef struct { int nverts, npolys, ntex; float (*pos)[3], (*normal)[3]; n2_poly *poly; n2_name *tex; } n2_mesh;
void n2_mesh_free(n2_mesh *m);

/* finer.c: new meshes, NULL if it does not work; every edge is cut into k parts */
n2_mesh *finer_wheel(const n2_mesh *m, int k);           /* NULL also for wheels that are no even polygons */
n2_mesh *finer_body(const n2_mesh *m, int k);

extern uint8_t *(*nice2_read)(const char *dir, const char *name, size_t *size);          /* asked first for each file, dir like "Autos/phant"; unpacked, to be freed. NULL = the folder alone (nice1.c sets it) */
/* cars that lie elsewhere (guests.c sets it): each is asked first, -1 (text: NULL) = none of theirs */
typedef struct { int (*name)(const char *code, char *title, int size), (*load)(const char *game, const char *code, car *c, char *why, int nwhy); char *(*text)(const char *game, const char *code, float lo[3], float hi[3]); } nice2_more;
extern const nice2_more *nice2_guests;
void nice2_lamps(car *c, const float lamp[2][3] /* tail, head: x to the side, y above the middle of the wheel, z */, float radius);
uint8_t *nice2_file(const char *game, const char *dir, const char *name, size_t *size);     /* unpacked, to be freed */
int nice2_tga(const uint8_t *b, size_t n, int keyed, wr2_picture *p);                     /* a .TGA as the games have them; keyed: black is a hole, of 32 bits its own alpha */
n2_mesh *nice2_mesh(const char *game, const char *dir, const char *name);
/* pictures, wheel_pictures: a folder, or the code of a car; y of the body from the wheels' middle; z of the axles */
int nice2_make_car(const char *game, const char *pictures, const n2_mesh *body, const char *wheel_pictures, const n2_mesh *wheel, float radius, const float half[2], const float z[2], car *c);
int nice2_is_game(const char *folder);                   /* all paths UTF-8 */
int nice2_name(const char *game, const char *code, char *title, int size);
int nice2_load_car(const char *game, const char *code, int paint, car *c, char *why, int nwhy);
char *nice2_drive_text(const char *game, const char *code, float lo[3], float hi[3]);       /* <car>.txt, to be freed, and the body's box; NULL = no */
#endif
