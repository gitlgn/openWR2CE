/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see lamps.h */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "lamps.h"

#define ALL 1200
typedef struct { lamp l; float far; int car; } entry;
static entry g_all[ALL]; static int g_n, g_cars; static lamp g_out[LAMPS]; static lamp_view g_view[LAMP_VIEWS]; static float g_eye[3], g_fwd[3];
static float linear(uint8_t c) { return powf(c / 255.f, 2.2f); }
static float away(const float *a, const float *b) { return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); }

float lamps_flash(int kind, float phase, float lit, float siren, float *turn)
{
    *turn = 0;
    if (siren <= 0) return 0;
    if (kind == 9) { *turn = 6.2831853f * (2 * siren + phase / 360); return 1; }
    return siren - phase - floorf(siren - phase) < (lit > 0 ? lit : .5f) ? 1.f : 0.f;
}
void lamps_make(car_lamps *c, const wr2_point *p, int n)
{
    int i, j, k, many[40]; float wide[40];
    memset(c, 0, sizeof *c);
    for (i = 0; i < n; i++) {
        const wr2_point *q = &p[i]; car_lamp *l;
        if (q->kind < 2 || q->kind > 9 || q->kind == 7 || !(q->size[0] > 0 || q->size[1] > 0)) continue;
        for (j = 0; j < c->n; j++) if (c->l[j].kind == q->kind && c->l[j].stop == (q->kind == 3 && !(q->size[0] > 0)) && away(c->l[j].at, q->at) < (q->kind == 9 ? 2.6f : 1.8f) && (c->l[j].at[0] < 0) == (q->at[0] < 0)) break;
        if (j == 40) continue;
        l = &c->l[j];
        if (j == c->n) c->n++, many[j] = 0, wide[j] = 0, l->kind = q->kind, l->joint = q->part, l->phase = q->size[1], l->lit = q->lit, l->stop = q->kind == 3 && !(q->size[0] > 0), memcpy(l->ahead, q->m[2], 12);
        else wide[j] = fmaxf(wide[j], away(l->at, q->at));
        for (k = 0; k < 3; k++) l->at[k] = (l->at[k] * many[j] + q->at[k]) / (many[j] + 1), l->colour[k] = fmaxf(l->colour[k], linear(q->colour[k]));
        many[j]++;
    }
    for (i = 0; i < c->n; i++) {
        car_lamp *l = &c->l[i]; float most = 1e-3f;
        for (k = 0; k < 3; k++) most = fmaxf(most, l->colour[k]);
        for (k = 0; k < 3; k++) l->colour[k] /= most;
        if (l->kind == 2) for (k = 0; k < 3; k++) l->colour[k] = .35f * l->colour[k] + .65f * (k == 0 ? 1.f : k == 1 ? .86f : .68f);      /* some cars have them blue or deep yellow: a lamp, not a disco */
        l->size = fminf(.75f + wide[i], 1.9f);
    }
    for (j = 8; j < 40; j++) {                           /* the outermost of each kind and side; brake lamps that are dark else count for themselves */
        const int kind = j >> 2; car_lamp *best = NULL;
        for (i = 0; i < c->n; i++) if (c->l[i].kind == kind && !c->l[i].stop && (c->l[i].at[0] > 0) == (j & 1) && (kind == 5 || kind == 6 ? c->l[i].at[2] > 0 : 0) == (j >> 1 & 1) && (!best || fabsf(c->l[i].at[0]) + c->l[i].at[1] > fabsf(best->at[0]) + best->at[1])) best = &c->l[i];
        if (best) best->main = 1;
    }
}
int lamps_hit(car_lamps *c, const float at[3], float reach)
{
    int i, n = 0;
    for (i = 0; i < c->n; i++) if (!at) c->l[i].broken = 0; else if (!c->l[i].broken && away(c->l[i].at, at) < reach) c->l[i].broken = 1, n++;
    return n;
}
int lamps_torn(car_lamps *c, uint64_t joints) { int i, n = 0; for (i = 0; i < c->n; i++) if (!c->l[i].broken && c->l[i].joint >= 0 && joints >> c->l[i].joint & 1) c->l[i].broken = 1, n++; return n; }
int lamps_dead(const car_lamps *c, const wr2_point *p)
{
    float near_ = 2.2f; int i, dead = 0;
    for (i = 0; i < c->n; i++) if (c->l[i].kind == p->kind && away(c->l[i].at, p->at) < near_) near_ = away(c->l[i].at, p->at), dead = c->l[i].broken;
    return dead;
}
static float g_bright;
void lamps_begin(const float eye[3], const float fwd[3], float bright) { g_bright = bright; memcpy(g_eye, eye, 12), memcpy(g_fwd, fwd, 12), g_n = g_cars = 0; }
void lamps_car(const car_lamps *c, const float pos[3], const float axis[3][3] /* longer or shorter than 1: so large is the car */, const lamp_state *s)
{
    const float size = sqrtf(axis[0][0] * axis[0][0] + axis[0][1] * axis[0][1] + axis[0][2] * axis[0][2]), one = fabsf(size - 1) < 1e-3f || size < 1e-3f ? 1 : 1 / size;
    int i, k, first = -1; const float d[3] = {pos[0] - g_eye[0], pos[1] - g_eye[1], pos[2] - g_eye[2]}, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), before = d[0] * g_fwd[0] + d[1] * g_fwd[1] + d[2] * g_fwd[2];
    if (l > 6000 || before < -900) return;
    for (i = 0; i < c->n && g_n < ALL; i++) {
        const car_lamp *q = &c->l[i]; entry *e = &g_all[g_n]; float much = 1, turn = 0, ahead[3]; const int beam = q->kind == 2 && q->main;
        if (q->broken || (q->kind == 4 && !s->reverse) || (q->kind == 5 && !s->left) || (q->kind == 6 && !s->right)) continue;
        if (q->kind == 3) much = q->stop ? .55f * s->stop : .10f + .45f * s->stop;
        if (q->kind == 2) much = (beam ? 7.f : .10f) * (s->flash ? 2.5f : 1);
        if (q->kind == 4) much = .5f;
        if (q->kind >= 5) much = .9f;
        if (q->kind >= 8) much = (q->kind == 9 ? 9.f : 1.5f) * lamps_flash(q->kind, q->phase, q->lit, s->siren, &turn);
        if (much < .02f) continue;
        ahead[0] = q->ahead[0] * cosf(turn) + q->ahead[2] * sinf(turn), ahead[1] = q->ahead[1], ahead[2] = q->ahead[2] * cosf(turn) - q->ahead[0] * sinf(turn);
        if (beam && first >= 0) {                        /* the second headlight: one beam from the middle of both, that is cheaper and nobody sees it */
            entry *o = &g_all[first]; float w = 0;
            for (k = 0; k < 3; k++) { const float p = pos[k] + axis[0][k] * q->at[0] + axis[1][k] * q->at[1] + axis[2][k] * q->at[2]; w += (p - o->l.at[k]) * axis[0][k] * .5f, o->l.at[k] = (o->l.at[k] + p) * .5f, o->l.colour[k] += q->colour[k] * much; }
            o->l.apart = fabsf(w);
            continue;
        }
        if (beam) first = g_n;
        e->l.apart = 0;
        for (k = 0; k < 3; k++) {
            e->l.at[k] = pos[k] + axis[0][k] * q->at[0] + axis[1][k] * q->at[1] + axis[2][k] * q->at[2];
            e->l.dir[k] = beam ? axis[2][k] : axis[0][k] * ahead[0] + axis[1][k] * ahead[1] + axis[2][k] * ahead[2], e->l.dir[k] *= one, e->l.right[k] = axis[0][k] * one, e->l.colour[k] = q->colour[k] * much;
        }
        e->l.beam = beam, e->l.view = -1, e->l.glass = q->size, e->l.reach = beam ? 900.f : !q->main || q->kind == 2 ? 1.7f * q->size : q->kind == 9 ? 220.f : q->kind == 4 ? 50.f : 38.f;
        { const float lens = fmaxf(1.7f * q->size, 14); if (beam) e->l.reach *= s->flash ? 1.6f : 1 - .45f * g_bright; else if (q->kind != 9 && e->l.reach > lens) e->l.reach += (lens - e->l.reach) * g_bright; }
        e->far = beam ? l * .4f : l + 1, e->car = g_cars, g_n++;
    }
    g_cars++;
}
static int nearer(const void *a, const void *b) { const entry *x = a, *y = b; return x->far != y->far ? (x->far > y->far) - (x->far < y->far) : (x < y ? -1 : 1); }
int lamps_end(const lamp **l, const lamp_view **v, int *nviews)
{
    int i, k, n, of[LAMP_VIEWS], views = 0, pair[LAMP_VIEWS];
    qsort(g_all, g_n, sizeof *g_all, nearer), n = g_n < LAMPS ? g_n : LAMPS;
    for (i = 0; i < n; i++) {
        entry *e = &g_all[i];
        if (e->l.beam && e->far < 1500 * .4f) {
            lamp_view *w; const float *r = e->l.right, *f = e->l.dir;
            for (k = 0; k < views && of[k] != e->car; k++) ;
            if (k < LAMP_VIEWS) {
                w = &g_view[k];
                if (k == views) views++, of[k] = e->car, pair[k] = 0, memcpy(w->right, r, 12), memcpy(w->fwd, f, 12), memset(w->at, 0, 12), w->up[0] = f[1] * r[2] - f[2] * r[1], w->up[1] = f[2] * r[0] - f[0] * r[2], w->up[2] = f[0] * r[1] - f[1] * r[0];
                { int j; for (j = 0; j < 3; j++) w->at[j] = (w->at[j] * pair[k] + e->l.at[j]) / (pair[k] + 1); }
                pair[k]++, e->l.view = k;
            }
        }
        g_out[i] = e->l;
    }
    *l = g_out, *v = g_view, *nviews = views;
    return n;
}
