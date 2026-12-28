/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - drawing interface. draw_vulkan.c is the only file that knows the graphics API. */
#ifndef DRAW_H
#define DRAW_H
#include "car.h"
#include "effects.h"
#include "lamps.h"
#include "weather.h"
enum { LOOK_ORIGINAL = 0, LOOK_SHADOWS = 1, LOOK_OCCLUSION = 2, LOOK_HAZE = 4, LOOK_REFLECTIONS = 8, LOOK_GRASS = 16, LOOK_SURFACE = 32, LOOK_BLOOM = 64, LOOK_BEACH = 256, LOOK_MIRROR = 512 /* cars mirror what is around them, else only the sky */, LOOK_RAIN = 1024 /* what falls and what it makes wet */, LOOK_DROPS = 2048 /* on the glass before the eye */, LOOK_WAVES = 4096 /* water, else as it was at first */, LOOK_WIND = 8192 /* one wind for trees, grass and waves */, LOOK_LAMPS = 16384 /* what the cars' lamps light up */, LOOK_STEADY = 32768 /* each frame adds to those before it: quiet edges, no glitter */, LOOK_BLUR = 65536 /* what moves fast is drawn out */, LOOK_RAY_SHADOWS = 131072 /* rays to the sun: shadows soft as their maker is far */, LOOK_RAY_LIGHT = 262144 /* light that comes from other things, and from the open sky */, LOOK_RAY_MIRROR = 524288 /* paint, glass and water mirror what is there, seen or not */, LOOK_RAYS = 917504 /* these need a card that can follow rays: draw_can_trace */, LOOK_NIGHT = 1048576 /* draw_view.night counts: moon, stars, lit windows */, LOOK_DIRT = 2097152 /* cars get dirty */, LOOK_CRASH = 4194304 /* dense smoke, fire, showers of sparks, splashes, and the light of the first three */, LOOK_NATURAL = 8388608 /* leaves and grass as green as in the world, not greener; calmer colours */, LOOK_FINE = 16777216 /* the scenery's pictures made finer (fine.hlsl), grain close up */, LOOK_RELIEF = 33554432 /* stones and furrows stand out */, LOOK_EYES = 67108864 /* the eye gets used to a tunnel, and is dazzled for a moment behind it */, LOOK_SURF = 134217728 /* a shore of sand with waves that run up it, in place of the painted ones */, LOOK_TREES = 268435456 /* trees of N.I.C.E. 2 with a trunk and bunches of leaves, in place of flat pictures */, LOOK_CITY = 536870912 /* the houses of N.I.C.E. 1's Sci-Fi city shine brighter by night and light up the road */, LOOK_ALIVE = 1073741824 /* N.I.C.E. 1: sand blows in the deserts, boats rise and fall */, LOOK_MODERN = 2147483647 /* 128 = HDR light alone */ };
enum { DAY_TUNNELS = 1 /* what shines in them; N.I.C.E. 2: by night, too */, DAY_ROCK = 2 /* light on steep dark ground in the shade */, DAY_LAND = 4 /* the land far away, and a mood of its own for each place */, DAY_ALL = 7 };       /* N.I.C.E. 1 by day, the modern look only */
typedef struct { float eye[3], right[3], up[3], fwd[3], tan_y, reach /* dm of clear sight */, time; int look, day /* DAY_... */, filter /* the colours of N.I.C.E. 1's places by day: 0 as they are, 1 a little, 2 more; the modern look only */, scenic /* 1 = N.I.C.E. 2's coasts have a sea round them (n2sea.h), cows a body and bystanders flags (n2folk.h); the modern look only */; const weather *air /* NULL = calm and dry */; float moves[3] /* dm/s */; const weather_drop *drop; int ndrops;  int heaven /* the sky of N.I.C.E. 1 by night: 0 = ours with stars, 1 = its own, 2 = the grey one it never shows */; float night /* 0 day, 1 night */, stars[3][3] /* world = stars[0] x + stars[1] y + stars[2] z of the sky's own axes, y = pole */; float shutter; /* for so many seconds the camera's is open: LOOK_BLUR */ float passed /* s since the last frame, for LOOK_EYES */; float focus, wide /* a lens so wide, dm, sharp at this distance, dm; 0 = all is sharp. For a view that stands still: it gets smoother with each frame. The modern look only */, gain /* so many times brighter; 0 = as it is */; } draw_view;
typedef struct { int triangles, objects, calls; double gpu_ms /* of an earlier frame; 0 = not known yet */; } draw_count;

#define DRAW_IDS 1024
int  draw_init(void *window, int w, int h, char *why, int nwhy);         /* an SDL_Window, or NULL = pictures only */
const char *draw_card(void);
int  draw_can_trace(void);                                                /* 1 = LOOK_RAYS works, else it is ignored */
void draw_resize(int w, int h);
int  draw_model(const car_mesh *m, const int *pictures);                  /* takes it over; its number, -1 = failed. All models before the scenery */
void draw_shape(int model, const wr2_mesh_vertex *v);                     /* its corners have moved: as many as before, in the same order; v must stay until it is drawn */
int  draw_texture(const wr2_picture *p);                                  /* 0 = white, also if it fails */
typedef struct { int model; float at[3][4]; int only /* this joint of a car + 1, 0 = all */; uint64_t without /* a bit for each joint */; float shade /* 0 in the sun .. 1 in the scenery's shade: dims World Racing 2's paint in the original look */; int id /* the same thing has the same one in every frame, 1 .. DRAW_IDS - 1; 0 = stands still */, sign /* 1 = not of this world: no shadow, no mirror image, for rays; 2 = also see-through, a ghost, in the modern look only */; float dirt /* 0 .. 1 */, snowed /* 0 .. 1, snow stuck to the back and the sides; the modern look only */; int tread /* TYRES_ of setup.h: that is how its tyres look, 0 = as in its picture; the modern look only */; } draw_thing;                 /* place -> world, one row each for x, y, z */
typedef struct { float x0, y0, x1, y1 /* pixels of the window, from the top left */, u0, v0, u1, v1, top[4], bottom[4] /* colours; 1 = as the picture */; int picture; float turn, about[2]; /* rad, clockwise, around this pixel */ } draw_quad;
int  draw_menu_picture(const wr2_picture *p);                             /* at any time, for quads only; 0 = white, also if it fails */
int  draw_menu_film(int slot /* 0 the film, 1 .. 3 pictures of a page */, const void *bgra, int w, int h);                        /* the next picture of a film, for quads until the next call; 0 = failed. NULL = no more films, gives its memory back */
enum { DRAW_STAGE = 1, DRAW_MIRROR = 34 };                                                 /* a quad's picture: the car on its own, as big as the largest quad that shows it */
int  draw_stage(const car *c);                                            /* this car now, at any time; copies what it needs. 0 = failed or c = NULL: none */
void draw_stage_from(float turn, float down);                             /* degrees: from its nose to the right, from above */
void draw_mirror(const draw_view *v, int w, int h);        /* one more view for the next frame, w x h pixels, for quads with DRAW_MIRROR; always drawn in the simple way. NULL = none */
void draw_over(const draw_quad *q, int n);                                /* flat, over the next frame; must stay there until then */
void draw_plain(void);                                                    /* a black frame with the quads alone, without any scenery; followed like draw_frame */
void draw_effects(const effect_corner *v, const int first[EFFECT_KINDS + 1], const int picture[EFFECT_KINDS]);        /* over the next frame, from effects_show; pictures from draw_texture */
void draw_lamps(const lamp *l, int n, const lamp_view *v, int nviews);     /* for the next frame; must stay until then */
void draw_things(const draw_thing *t, int n);                             /* stay until the next call; the first is what the mirrored surroundings are taken around */
/* World Racing 2's paint, glass and chrome in the original look: what they mirror (Env_Cube, a cross of six sides, from draw_texture; 0 = the simple look), and whether the weather is without sun */
void draw_coats(int picture, int no_sun);
/* shadows under cars, the original look only. A blob is a picture laid under a car: corners front left, front right, rear right, rear left.
 * A cast is the car's own shape thrown onto the ground along the sun's rays: its five things (body, wheels) from this one on. Both until the next draw_things */
typedef struct { float at[4][3], alpha; } draw_blob;
typedef struct { int thing; float strength /* 1 in the sun, 0 in the shade */; } draw_cast;
#define DRAW_CASTS 8
void draw_shadows(const draw_blob *b, int n, int picture, const draw_cast *c, int ncasts);
void draw_box(int model, float lo[3], float hi[3]);       /* round a model of draw_model */
int  draw_scenery(const char *game, const wr2_scenery *s, const wr2_grass *grass, int *missing);  /* takes over all it needs; 0 = failed */
void draw_told(void (*f)(float part));                    /* called now and then during draw_scenery, how much of it is done; may draw_plain. NULL = not */
void draw_hang(int id, const float at[3][4]);             /* the thing with this number of the last draw_things hangs before the eye: another place for it; not to be seen in the driving mirror */
void draw_eyes(float now[2]);                             /* for tests: how bright the last frames were (log2), what the eye makes of it */
void draw_inner(float part);                              /* the modern look is reckoned in this part of the width and height (with LOOK_STEADY), .4 .. 1 */
void draw_frame(const draw_view *v, int sky, draw_count *n);              /* must be followed by one of the next two */
int  draw_show(void);                                                     /* into the window; 0 = the card is lost */
int  draw_picture(const char *path);                                      /* as .bmp; NULL = only wait until it is drawn */
#endif
