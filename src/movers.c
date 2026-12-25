/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see movers.h. How they fly is the original's but for the lean, whose formula is not known exactly. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "movers.h"
#include "wr2extra.h"
typedef struct { float pos[3], m[9]; } stand;
typedef struct { float t, turned; stand was, now; int object, sound; } state;
static wr2_scenery *g_s; static wr2_mover *g_m; static state *g_at; static int g_n;

static void unit(float *v) { const float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); int k; for (k = 0; k < 3; k++) v[k] = l > 1e-6f ? v[k] / l : k == 2; }
static void place(const wr2_mover *m, const state *a, stand *o)
{
    float x[3], f[3], g[3], up[3] = {0, 1, 0}, r[3], lean, s, c; int k;
    wr2_mover_at(m, a->t, o->pos, NULL, NULL);
    if (m->how == WR2_SPINS || m->npoints < 2) f[0] = sinf(a->turned), f[1] = 0, f[2] = cosf(a->turned);
    else { wr2_mover_at(m, a->t + .02f, x, NULL, NULL); for (k = 0; k < 3; k++) f[k] = x[k] - o->pos[k]; if (m->how == WR2_LEVEL) f[1] = 0; unit(f); }
    r[0] = f[2], r[1] = 0, r[2] = -f[0], unit(r);        /* level, to its right */
    if (m->how == WR2_FLIES || m->how == WR2_HOVERS) {   /* into the bend that comes */
        wr2_mover_at(m, a->t + .2f, x, NULL, NULL), wr2_mover_at(m, a->t + .22f, g, NULL, NULL);
        for (k = 0; k < 3; k++) g[k] -= x[k];
        unit(g), lean = fmaxf(-.8f, fminf(.8f, atanf((g[0] * r[0] + g[2] * r[2]) * (m->how == WR2_FLIES ? 5.f : 2.5f)))), s = sinf(lean), c = cosf(lean);
    } else s = 0, c = 1;
    up[0] = f[1] * r[2] - f[2] * r[1], up[1] = f[2] * r[0] - f[0] * r[2], up[2] = f[0] * r[1] - f[1] * r[0];
    for (k = 0; k < 3; k++) o->m[k] = c * r[k] - s * up[k], o->m[3 + k] = c * up[k] + s * r[k], o->m[6 + k] = f[k];
}
int movers_add(wr2_scenery *s, int weather, int track, int moving)
{
    int nt = 0, nm = 0, i; wr2_track_object *t = track > 0 ? wr2_load_track_objects(s, weather, track, &nt) : NULL; wr2_mover *m = moving ? wr2_load_movers(s, weather, &nm) : NULL;
    wr2_object *o = nt + nm ? realloc(s->obj, (size_t)(s->nobjs + nt + nm) * sizeof *o) : NULL; wr2_sound *q = nm ? realloc(s->sound, (size_t)(s->nsounds + nm + 1) * sizeof *q) : NULL;
    if (o) s->obj = o;
    if (q) s->sound = q;
    if (!o) nt = 0;
    if (!o || !q || !(g_at = calloc((size_t)nm, sizeof *g_at))) wr2_free_movers(m, m ? nm : 0), m = NULL, nm = 0;
    for (i = 0; i < nt; i++) s->obj[s->nobjs++] = t[i].o;
    for (g_s = s, g_m = m, g_n = nm, i = 0; i < nm; i++) {
        memset(&s->obj[s->nobjs], 0, sizeof *s->obj), memcpy(s->obj[s->nobjs].name, m[i].model, 31), s->obj[s->nobjs].kind = m[i].kind, s->obj[s->nobjs].size = 1, g_at[i].object = s->nobjs++, g_at[i].sound = -1;
        if (!m[i].sound[0]) continue;
        memset(&s->sound[s->nsounds], 0, sizeof *q), memcpy(s->sound[s->nsounds].name, m[i].sound, 31), s->sound[s->nsounds].loud = m[i].loud, s->sound[s->nsounds].pitch = m[i].pitch, s->sound[s->nsounds].radius = m[i].radius, g_at[i].sound = s->nsounds++;
    }
    free(t), movers_start(NULL);
    return nt + nm;
}
void movers_start(ground *g)
{
    int i;
    for (i = 0; i < g_n; i++) { g_at[i].t = g_at[i].turned = 0, place(&g_m[i], &g_at[i], &g_at[i].now), g_at[i].was = g_at[i].now; if (g) ground_drop(g, g_at[i].object); }
    movers_show(1);
}
void movers_step(float dt)
{
    int i, j, k;
    for (i = 0; i < g_n; i++) {
        const wr2_mover *m = &g_m[i]; state *a = &g_at[i]; float speed, turn, way, x[3], by = .01f;
        a->was = a->now;
        wr2_mover_at(m, a->t, x, &speed, &turn), a->turned = fmodf(a->turned + turn * .0628318f * dt, 6.2831853f);
        if (m->npoints > 1 && (way = speed * 2.77777f * dt) > 1e-5f) {
            for (j = 0; j < 5; j++) {                    /* so far along that it is that far away */
                float y[3], d = 0;
                wr2_mover_at(m, a->t + by, y, NULL, NULL);
                for (k = 0; k < 3; k++) d += (y[k] - x[k]) * (y[k] - x[k]);
                by *= d > 1e-12f ? way / sqrtf(d) : 2, by = fminf(by, .5f);
            }
            if ((a->t += by) >= m->npoints) a->t -= m->npoints;
        }
        place(m, a, &a->now);
    }
}
void movers_show(float t)
{
    int i, k;
    for (i = 0; i < g_n; i++) {
        const state *a = &g_at[i]; wr2_object *o = &g_s->obj[a->object];
        for (k = 0; k < 3; k++) o->pos[k] = a->was.pos[k] + (a->now.pos[k] - a->was.pos[k]) * t;
        for (k = 0; k < 9; k++) o->m[k] = a->was.m[k] + (a->now.m[k] - a->was.m[k]) * t;
        if (a->sound >= 0) memcpy(g_s->sound[a->sound].pos, o->pos, 12);
    }
}
