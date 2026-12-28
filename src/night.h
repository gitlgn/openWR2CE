/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what shines at night in a scenery, and where sun, moon and stars stand. The game has no night. Of its own light data only the amber
 * flashing lamps of the traffic lights are taken; the other lamps are found in the scenery's models by the picture they wear (src/night.c).
 * Knows neither graphics nor driving. Units as in wr2.h: dm, Y up, left-handed; here +z is north and +x east. */
#ifndef NIGHT_H
#define NIGHT_H
#include "wr2.h"
#define NIGHT_ALL 2048                                   /* lamps of a scenery, at most */
#define NIGHT_MOST 128                                   /* chosen at once, at most */
#define NIGHT_OURS -2
#define NIGHT_HEAD_UP 82.f                               /* dm: where a post of ours has its light over its foot, */
#define NIGHT_HEAD_OUT 27.f                              /* and how far out on its arm */
#define NIGHT_FAR 6000.f                                 /* dm; none lights from farther away */

enum { NIGHT_STREET /* head on a pole over the road */, NIGHT_LANTERN, NIGHT_FLOOD /* bank on a mast */, NIGHT_SIGNAL /* traffic light */,
       NIGHT_SIGN /* small lamp at a sign or board */, NIGHT_CITY /* lights painted on the houses of N.I.C.E. 1's cities */,
       NIGHT_POST /* street lamp there, theirs or ours */, NIGHT_TUNNEL /* lamp in a tunnel of N.I.C.E. 2, burns by day, too */, NIGHT_KINDS };
typedef struct {
    float pos[3], dir[3] /* unit; where it shines */, cone /* cosine of half its opening, -1 = all round */, colour[3] /* linear, most = 1 */;
    float reach /* dm */, size /* of what glows, dm */, foot /* height of the ground under it; = pos[1] if none was found */;
    float phase /* s */, lit /* share of each second it is on; 0 = always */;
    int kind, object /* of the scenery, -1 = part of its mesh, NIGHT_OURS = not there: a post of ours is to be shown */;
    float home[3], upright[3] /* of the object as it was loaded; of a post of ours its foot, and the level way its arm points */;
} night_lamp;
typedef struct { int n; night_lamp *lamp; int without /* a bit for each kind that is not to be picked */; } night_lamps;
typedef struct { int lamp; float weight /* 0 .. 1, fades in and out */; } night_choice;

int   night_load(const wr2_scenery *s, int weather, night_lamps *o);    /* needs vertices and triangles of s; 0 = out of memory. Before anything is knocked over */
extern int night_by_day;                                 /* day, and the scenery is one of N.I.C.E. 1 (1) or 2 (2): night_load finds only what shines in its tunnels. Set before night_load and draw_scenery */
#define NIGHT_LENSES 8
int   night_lens(const wr2_scenery *s, int mat, const uint32_t *corner /* of a triangle */);        /* N.I.C.E. 2: which kind of lamp's glass it is, 1 .. NIGHT_LENSES; 0 = none */
const float *night_lens_colour(int lens, int *street /* it burns only by night */);
int   night_nice1(const wr2_scenery *s);                 /* 1 = it is one of N.I.C.E. 1 */
int   night_day_page(const char *tex);                   /* of tunnels: 2 = with lamps that burn by day, 3 = with panes, 0 = another picture */
int   night_day(const char *tex, const wr2_picture *p, wr2_picture *o);       /* those alone, the rest black */
int   night_horizon(const wr2_picture *p, wr2_picture *o);                     /* the picture of its sky by day: the land in it, alpha 0 where the sky is. 0 = shows none */
void  night_free(night_lamps *o);
int   night_windows(const wr2_picture *p, wr2_picture *o);              /* a house's picture, its alpha = glass: BGRA, alpha = in a window, red and green = where the middle of that window is. 0 = has none */
int   night_city(const char *tex);                       /* 1 = the picture of such houses, 2 = of the tunnels there, which has none for the night: */
int   night_tunnel(const char *tex, const wr2_picture *p, wr2_picture *o);              /* made from the one by day: its yellow lamps alone. 0 = failed */
int   night_down(const wr2_scenery *s, const night_lamp *l);           /* its object has been moved: dark */
float night_shine(const night_lamp *l, float t /* s */);                /* 0 or 1 */
/* The most important lamps around the eye, at most `most`, in the order of the list. Weights change steadily as the eye moves. fwd may be NULL. */
int   night_pick(const night_lamps *a, const wr2_scenery *s, const float eye[3], const float fwd[3], night_choice *o, int most);

typedef struct {
    float sun[3], moon[3];                               /* unit, towards them; below the horizon if y < 0 */
    float stars[3][3];                                   /* world = stars[0] * x + stars[1] * y + stars[2] * z of a catalogue: y = pole, x = right ascension 0, z = 6 h */
    float dark /* 0 day .. 1 night */, moonlight /* 0 .. 1: phase and height */;
} night_heaven;
void  night_sky(float hour /* 0 .. 24, sun time */, float latitude /* degrees */, float phase /* of the moon: 0 new, .5 full, 1 new */, night_heaven *o);
#endif
