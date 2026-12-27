/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the files of World Racing 2 (docs/formats.md). Knows nothing of the graphics API.
 * World as in the game: 1 unit = 1 dm, Y up, left-handed, row vectors. */
#ifndef WR2_H
#define WR2_H
#include <stdint.h>

typedef struct { int w, h, levels, kind /* 1 = BC1, 3 = BC3, 4 = BGRA */; uint8_t *data[14]; int size[14]; } wr2_picture;

#pragma pack(push, 1)
typedef struct { float pos[3]; uint8_t normal[4] /* z y x - */; float uv[2]; uint8_t blend[3], shade, light[4] /* b g r - */; } wr2_vertex;
typedef struct { uint16_t x, z; int poly, npoly, part, nparts; float centre[3], radius; int16_t obj, nobj, light, nlight, page, pad; } wr2_block;
typedef struct { int poly, npoly, mat; } wr2_part;
typedef struct { uint16_t tex[3], mode; float m[3][2][4]; uint32_t crc[3]; } wr2_material;
typedef struct { char name[32]; int kind; float pos[3], angle, size, m[9]; uint16_t x1, shade; float x5; } wr2_object;
typedef struct { float pos[3], along /* the track so far, dm */, radius /* m, > 0 to the right, 0 straight */, m[9] /* columns right, up, forward */, ideal /* line, to the right of pos */, along_ideal; int16_t left, right /* borders, cm */, tunnel, island /* half its width, cm */; uint8_t speed[2] /* at most, at least, m/s; 0 and 255 = none */, v[2]; } wr2_node;
#pragma pack(pop)

typedef struct { char name[64]; float grip, grip_rear /* 1 = asphalt */, roll /* holds the wheels back */; int air /* "NoKoli": nothing meets it */, marks /* 1 = hard: a sliding tyre leaves black marks and gets hot, 2 = soft: each tyre leaves its trace */; float dust /* 1 = all of it flies */; int sounds /* rolling: 0 like asphalt, 1 grass, 2 gravel, else nothing */, made_of /* hitting it: 0 stone, 1 metal, 2 earth */; } wr2_surface;
typedef struct { float pos[3]; char name[32] /* of a file in Sounds/ */; float loud, pitch, radius /* m */; int how /* bit 0 = once and again, with a pause, else without end; bit 1 = its pitch varies a little */; float pause[2] /* s, from .. to */; } wr2_sound;
typedef struct { char sky[64], fogtab[64]; float fog[3], sun[3], ambient[3], shadow[4] /* CarShd: colour and how much, of the shadow a car throws */; float puff[2][3] /* WlkAmb, WlkSun: how smoke and dust are lit */; int puffs /* both are there */; } wr2_sky;

typedef struct {
    char folder[300], name[64];                          /* .../Scenarios/<name> */
    int game;                                            /* 2 = of N.I.C.E. 2, see world.h; else 0 */
    int blocks_x, blocks_z, nblocks, nparts, ntex, nkinds, nmats, nobjs, npolys, nverts, nskies, nsurfaces;
    char (*tex)[32], (*kind)[32];
    uint16_t (*prop)[58];                                /* [0] = how the kind of object behaves: 3 turns to the eye, 16 tree */
    wr2_block *block; wr2_part *part; wr2_material *mat; wr2_object *obj;
    wr2_vertex *vert;
    uint32_t *index;                                     /* npolys * 3, into vert */
    float sun[3];                                        /* towards the sun */
    wr2_sky sky[32];
    wr2_sound *sound; int nsounds;
    wr2_surface *surface; uint16_t surface_of[256]; uint8_t mean[256][3];           /* kinds of ground, and which one each texture is */
} wr2_scenery;

typedef struct { float pos[3], normal[3], uv[2], centre[3], colour[4]; } wr2_mesh_vertex;       /* centre: leaves only */
typedef struct { int first, count; char tex[64]; float diffuse[3]; int cut, leaves, lod, mat /* its number in the .mtl */; char node[32]; int joint; /* the part of a model it belongs to: name, number */ } wr2_mesh_part;    /* triangles of index; lod -1 = always */
typedef struct { int up /* the part it hangs on, -1 = none */, type /* 0 fixed, 1 a lid that turns about x alone, 3 loose about all axes, 4 exhaust, 5 springs */, flags /* 1 never bent, 2 never falls off */; float axis[3][3] /* right, up, forward */, at[3] /* where it turns */, centre[3] /* from there, along the axes */, radius, turn[3][2] /* rad, from .. to about each axis; about the third it counts the other way */; } wr2_joint;
typedef struct { int nverts, nindex, nparts, njoints; wr2_mesh_vertex *vert; uint32_t *index; wr2_mesh_part *part; wr2_joint *joint; } wr2_mesh;

/* small plants: the game has a place, a kind and a colour for each tuft, in cells of 25.6 m */
typedef struct { float pos[3]; uint32_t look; /* bits 0-1 kind (2 has flowers), 2-5 size, 6-17 b g r, 18-24 and 25-31 the ground's normal x, z as 63 + 63 n */ } wr2_tuft;
typedef struct { int first, count; float centre[3], radius; } wr2_cell;
typedef struct { int n, ncells; wr2_tuft *tuft; wr2_cell *cell; char tex[33] /* in All/Textures: the pictures of the four kinds */; float uv[4][4] /* u v from, u v to */, size[4][2] /* width, height, dm */; } wr2_grass;

/* all paths UTF-8; upper and lower case do not matter, on Linux neither */
uint8_t *wr2_load_file(const char *path, int *n);        /* whole, with a 0 behind it; NULL = not there */
int  wr2_is_game(const char *folder);
int  wr2_load_picture(const char *path, wr2_picture *p); /* .ptx; 0 = failed */
int  wr2_load_tga(const char *path, wr2_picture *p);     /* those of the menu */
void wr2_smaller(wr2_picture *p);                        /* makes the smaller sizes of a BGRA picture */
void wr2_free_picture(wr2_picture *p);
int  wr2_load_scenery(const char *game, const char *name, int weather, wr2_scenery *s, char *why, int nwhy);
int  wr2_load_object(const wr2_scenery *s, int kind, wr2_mesh *m);
int  wr2_mean_colour(const wr2_picture *p, uint8_t rgb[3]);              /* of the whole picture; 0 = empty */
typedef struct { int kind /* 1 exhaust, 2 headlight, 3 tail light, 4 reversing light, 5 left and 6 right indicator, 8 flashes, 9 a lamp that turns, 16 engine */; float size[2], lit /* 8: the share of a second it is on */; uint8_t colour[4] /* r g b, how much */; float m[3][3] /* rows right, up, forward */, at[3]; int part /* of the model it sits on */; } wr2_point;
int  wr2_load_spots(const char *path, wr2_point *o, int most);            /* where on a model lamps and exhausts are: how many */
int  wr2_load_model(const char *path, wr2_mesh *m);      /* a .mox alone, without its materials */
void wr2_free_mesh(wr2_mesh *m);
int  wr2_load_grass(const wr2_scenery *s, int weather, int density /* 1..4 */, wr2_grass *g);         /* needs the vertices of s */
int  wr2_ground(const wr2_scenery *s, const float *place, float *y, float normal[3]);    /* the ground above or below a point, the one closest to it; needs the vertices */
/* RaceDat/<scenery>.trl: boxes that do something to a car whose middle is in one. What the kinds do: drive.c */
typedef struct { int kind /* 0 .. 16 */; float at[3] /* a corner, dm */, size[3] /* dm */, m[9] /* columns = its axes */, value[3] /* 4 gravity, 8 nitro %, 13 km/h, 5 and 11 a place */; } wr2_zone;
wr2_zone *wr2_load_zones(const wr2_scenery *s, int *n);   /* NULL = none */
int  wr2_in_zone(const wr2_zone *z, const float pos[3]);
typedef struct { int from, to /* points of the track, over the line if to < from */, first, count /* boards */; } wr2_bend;
typedef struct { float pos[3], m[9] /* columns right (the way it is seen along), up, ahead */, wave /* 0.1 more with each one */; uint32_t look; /* 1, 2 = seen against, along right; 0x10 = 4 m high, 0x20 = 2 m */ } wr2_board;        /* a light arrow beside the track */
int wr2_load_boards(const wr2_scenery *s, int weather, int track, int nodes, wr2_bend **bend, int *nbends, wr2_board **board);          /* how many; 0 = none, and nothing to free. nodes: as wr2_load_track said */
/* V<w>/extra/ShdwMap.smp: how high the sun reaches down, seen along its rays. 0 = not there */
typedef struct { int w, h; float lo[3], step[3], m[9]; float *height; } wr2_shade;
int  wr2_load_shade(const wr2_scenery *s, int weather, wr2_shade *m);
int  wr2_shaded(const wr2_shade *m, const float pos[3]);                 /* 1 = the point lies in the shade */
wr2_node *wr2_load_track(const wr2_scenery *s, int weather, int track, int *n);       /* NULL = not there */
#endif
