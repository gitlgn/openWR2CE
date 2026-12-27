/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see world.h */
#define _CRT_SECURE_NO_WARNINGS
#include "world.h"
#include "n2track.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static wr2_node *g_way; static int g_nway, g_track;      /* that of the one track loaded */

int world_nice2(const char *scenery) { return !strncmp(scenery, "n2_", 3); }
int world_load(const char *game, const char *nice2, const char *scenery, int weather, int track, wr2_scenery *s, char *why, int nwhy)
{
    static const char *const cloud[3] = {"CloudsV1_02", "CloudsV2_03", "CloudsV3_03"};
    if (!world_nice2(scenery)) return wr2_load_scenery(game, scenery, weather, s, why, nwhy);
    if (track < 1 || track > WORLD_WAYS) { snprintf(why, nwhy, "%s has no track %d", scenery, track); return 0; }
    free(g_way), g_way = NULL, g_track = track;
    if (!n2track_load(nice2, scenery + 3, (track - 1) & 1, track > 2, s, &g_way, &g_nway, NULL, why, nwhy)) return 0;
    s->game = 2, snprintf(s->name, sizeof s->name, "%s", scenery);
    /* ours: its clouds are a ball around everything, here the other game's stand in for them */
    if (weather == 1) s->sky[0].sun[2] *= .86f, s->sky[0].sun[1] *= .94f;
    if (weather == 3) s->sky[0].sun[2] *= .62f, s->sky[0].sun[1] *= .80f, s->sky[0].fog[2] *= .9f;
    snprintf(s->sky[0].sky, sizeof s->sky[0].sky, "%s", cloud[weather < 1 ? 0 : weather > 3 ? 2 : weather - 1]);
    return 1;
}
wr2_node *world_track(const wr2_scenery *s, int weather, int track, int *n)
{
    wr2_node *w;
    if (s->game != 2) return wr2_load_track(s, weather, track, n);
    if (track != g_track || !g_way || g_nway < 2 || !(w = malloc((size_t)g_nway * sizeof *w))) return NULL;
    memcpy(w, g_way, (size_t)g_nway * sizeof *w), *n = g_nway;
    return w;
}
int world_help(const wr2_scenery *s, int n, signed char *zone, int *land)
{
    char level[32], folder[32];
    if (s->game != 2 || !n2track_zones || strlen(s->name) < 6) return 0;
    snprintf(level, sizeof level, "%s", s->name + 3), snprintf(folder, sizeof folder, "%s", level), folder[strlen(folder) - 1] = 0;
    if ((g_track - 1) & 1) level[0] = 'R';
    return n2track_zones(folder, level, n, zone, land);
}
int world_turbo(const wr2_scenery *s, int n, unsigned char *mask)
{
    char level[32], folder[32];
    if (s->game != 2 || strlen(s->name) < 6) return 0;
    snprintf(level, sizeof level, "%s", s->name + 3), snprintf(folder, sizeof folder, "%s", level), folder[strlen(folder) - 1] = 0;
    if ((g_track - 1) & 1) level[0] = 'R';
    return n2track_turbo ? n2track_turbo(folder, level, n, mask) : 0;
}
int world_line(const char *nice2, const char *scenery, int track, float (*xz)[2], int most, int *metres)
{
    float (*p)[3], way = 0; int n, i, got = 0, by;
    if (!world_nice2(scenery) || (n = n2track_line(nice2, scenery + 3, (track - 1) & 1, track > 2, &p)) < 2) return 0;
    for (by = (n + 1) / most + 1, i = 0; i < n && got < most; i += by) xz[got][0] = p[i][0], xz[got++][1] = p[i][2];
    for (i = 0; i < n; i++) { const float *a = p[i], *b = p[(i + 1) % n]; way += sqrtf((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2])); }
    if (metres) *metres = (int)(way / 10);
    free(p);
    return got;
}
int world_picture(const wr2_scenery *s, int tex, wr2_picture *p)
{
    char path[600];
    if (tex < 0 || tex >= s->ntex) return 0;
    if (s->game == 2) return n2track_picture(s, tex, p);
    snprintf(path, sizeof path, "%s/All/Textures/%s.ptx", s->folder, s->tex[tex]);
    return wr2_load_picture(path, p);
}
int world_object(const wr2_scenery *s, int kind, wr2_mesh *m) { return s->game == 2 ? n2track_object(s, kind, m) : wr2_load_object(s, kind, m); }
int world_trunk(const wr2_scenery *s, int kind, float (*corner)[3], int most, float *radius) { return s->game == 2 ? n2track_trunk(s, kind, corner, most, radius) : 0; }
int world_object_picture(const wr2_scenery *s, const wr2_mesh_part *part, wr2_picture *p)
{
    char path[600], base[64], *dot;
    if (s->game == 2) return n2track_object_picture(s, part->tex, part->cut, p);
    snprintf(base, sizeof base, "%s", part->tex);
    if ((dot = strrchr(base, '.'))) *dot = 0;
    snprintf(path, sizeof path, "%s/All/Objects/Textures/%s.ptx", s->folder, base);
    return wr2_load_picture(path, p);
}
