/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the traffic of World Racing 2, see wr2streets.h. */
#define _CRT_SECURE_NO_WARNINGS
#include "wr2streets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int u16(const uint8_t *p) { return p[0] | p[1] << 8; }
static float f32(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
static int fine(float f, float most) { return f >= -most && f <= most; }        /* also not NaN */
static int none(int v) { return v == 0xffff ? -1 : v; }

static int net(const uint8_t *b, int size, wr2_streets *s)
{
    int i, k, n[5], ok = 1; const uint8_t *p; int64_t need = 18; static const int each[5] = {12, 24, 36, 8, 6};
    if (size < 18 || memcmp(b, "NRTS", 4) || u16(b + 4) != 0x102) return 0;
    for (i = 0; i < 5; i++) n[i] = u16(b + 8 + 2 * i), need += (int64_t)n[i] * each[i];
    if (need != size || !n[0] || !n[1] || !n[2] || !n[3]) return 0;
    s->lane = calloc(n[0], sizeof *s->lane), s->node = calloc(n[1], sizeof *s->node), s->street = calloc(n[2], sizeof *s->street), s->part = calloc(n[3], sizeof *s->part), s->yield = calloc(n[4] + 1, sizeof *s->yield);
    if (!s->lane || !s->node || !s->street || !s->part || !s->yield) return 0;
    s->nlanes = n[0], s->nnodes = n[1], s->nstreets = n[2], s->nparts = n[3], s->nyields = n[4], p = b + 18;
    for (i = 0; i < n[0]; i++, p += 12) s->lane[i].side[0] = f32(p), s->lane[i].side[1] = f32(p + 4), s->lane[i].marked = u16(p + 8) >> 13 & 1, s->lane[i].lanes = u16(p + 10), ok &= fine(f32(p), 1000) && fine(f32(p + 4), 1000) && u16(p + 10) >= 1 && u16(p + 10) <= 2;
    for (i = 0; i < n[1]; i++, p += 24) for (k = 0; k < 3; k++) s->node[i].pos[k] = f32(p + 4 * k), s->node[i].ahead[k] = f32(p + 12 + 4 * k), ok &= fine(f32(p + 4 * k), 1e6f) && fine(f32(p + 12 + 4 * k), 1.01f);
    for (i = 0; i < n[2]; i++, p += 36) {
        wr2_street *o = &s->street[i];
        o->from = u16(p), o->to = u16(p + 2), o->part = u16(p + 4), o->nparts = u16(p + 6), o->out = f32(p + 8), o->in = f32(p + 12), o->length = f32(p + 16), o->weight = u16(p + 20), o->flags = u16(p + 22) & 0xf;
        o->other = none(u16(p + 24)), o->before = none(u16(p + 26)), o->next = u16(p + 28), o->nnext = u16(p + 30), o->yield = u16(p + 32), o->nyields = u16(p + 34);
        if (o->next == 0xffff) o->next = o->nnext = 0;
        if (o->flags & STREET_JUNCTION && o->from < n[1] && o->to < n[1]) { const float *u = s->node[o->from].ahead, *v = s->node[o->to].ahead, x = u[2] * v[0] - u[0] * v[2]; o->flags |= x > .35f ? STREET_RIGHT : x < -.35f ? STREET_LEFT : 0; }
        if (o->yield == 0xffff) o->yield = o->nyields = 0;
        ok &= o->from < n[1] && o->to < n[1] && o->nparts > 0 && o->part + o->nparts <= n[3] && fine(o->out, 1e6f) && fine(o->in, 1e6f) && o->length > 1 && o->length < 1e6f && o->other < n[2] && o->before < n[2] && o->next + o->nnext <= n[2] && o->yield + o->nyields <= n[4];
    }
    for (i = 0; i < n[3]; i++, p += 8) s->part[i].lanes = u16(p), s->part[i].speed = u16(p + 2) * .001f, s->part[i].from = f32(p + 4), ok &= u16(p) < n[0] && fine(f32(p + 4), 1.01f);
    for (i = 0; i < n[4]; i++, p += 6) s->yield[i].street = u16(p), s->yield[i].tracks = (unsigned)u16(p + 2) | (unsigned)u16(p + 4) << 16, ok &= u16(p) < n[2];
    return ok;
}
static int word(const char **p, char *o, int size)       /* the next one in this line; 0 = none */
{
    int n = 0;
    while (**p == ' ' || **p == '\t') ++*p;
    if (!**p || **p == '\r' || **p == '\n' || **p == ';') return 0;
    for (; (unsigned char)**p > ' '; ++*p) if (n < size - 1) o[n++] = **p;
    return o[n] = 0, 1;
}
static int number(const char **p, float *f) { char t[32]; return word(p, t, sizeof t) && sscanf(t, "%f", f) == 1 && fine(*f, 1e6f); }
static const char *next_line(const char *p) { return (p = strchr(p, '\n')) ? p + 1 : NULL; }
static int plain(const char *t) { return t[0] && !strpbrk(t, "/\\:.\"%"); }

static int list(const char *t, wr2_streets *s)
{
    const char *p = t, *q; float v[6]; int i, n;
    for (i = 0; i < 6; i++) if (!number(&p, &v[i])) return 0;
    s->cars = (int)v[0], s->seen = v[1] * 10, n = (int)v[2], s->beam = v[3] * 10, s->solid = v[4] * 10, s->city = v[5] > 0;
    if (s->beam <= 0) s->beam = 2 * s->seen;
    if (s->solid <= 0) s->solid = 1.25f * s->seen;
    if (s->cars < 1 || n < 1 || n > 1000 || !(s->seen > 100) || !(s->beam > s->solid) || s->beam > 1e5f) return 0;
    while (s->nmodels < 24 && s->nmodels < n && (t = next_line(t))) {
        wr2_street_car *m = &s->model[s->nmodels]; float extra, aside;
        memset(m, 0, sizeof *m), q = t;
        if (!word(&q, m->name, sizeof m->name)) continue;
        if (!plain(m->name) || !number(&q, &m->pace) || !(m->pace > .05f) || m->pace > 5) return 0;
        if (number(&q, &extra) && number(&q, &aside) && word(&q, m->horn, sizeof m->horn) && word(&q, m->siren, sizeof m->siren) && !number(&q, &m->siren_for)) m->siren_for = 0;
        if (!plain(m->horn)) m->horn[0] = 0;
        if (!plain(m->siren)) m->siren[0] = 0;
        s->nmodels++;
    }
    return s->nmodels > 0;
}
static int g_rings;
void wr2_streets_rings(int on) { g_rings = on; }
int wr2_load_streets(const char *game, const char *scenery, wr2_streets *s, char *why, int nwhy)
{
    char path[600]; uint8_t *b; int n, ok;
    memset(s, 0, sizeof *s), snprintf(path, sizeof path, "%s/Traffic/Streets/%s.slt", game, scenery);
    if (!(b = wr2_load_file(path, &n)) && g_rings) { char other[600]; snprintf(other, sizeof other, "%s/Traffic/Streets/Italien.slt", game), b = wr2_load_file(other, &n); }      /* a net without cars: those of Italy */
    if (!b) { snprintf(why, nwhy, "%s is missing", path); return 0; }
    ok = list((const char *)b, s), free(b);
    if (ok) {
        snprintf(path, sizeof path, "%s/Traffic/Streets/%s.str", game, scenery), b = wr2_load_file(path, &n);
        ok = b && net(b, n, s), free(b);
    }
    if (!ok) snprintf(why, nwhy, "%s is missing or damaged", path), wr2_free_streets(s);
    return ok;
}
void wr2_free_streets(wr2_streets *s) { free(s->lane), free(s->node), free(s->street), free(s->part), free(s->yield), memset(s, 0, sizeof *s); }

void wr2_street_at(const wr2_streets *s, int street, float t, float pos[3], float along[3], float bend[3])
{
    const wr2_street *o = &s->street[street]; const wr2_street_node *a = &s->node[o->from], *b = &s->node[o->to]; int k;
    for (k = 0; k < 3; k++) {
        const float u = o->out * a->ahead[k], v = o->in * b->ahead[k], w = b->pos[k] - a->pos[k], q = u + v - 2 * w, r = 3 * w - 2 * u - v;
        pos[k] = ((q * t + r) * t + u) * t + a->pos[k], along[k] = (3 * q * t + 2 * r) * t + u;
        if (bend) bend[k] = 6 * q * t + 2 * r;
    }
}
const wr2_street_part *wr2_street_part_at(const wr2_streets *s, int street, float t)
{
    const wr2_street *o = &s->street[street]; int i = 0;
    while (i + 1 < o->nparts && s->part[o->part + i + 1].from <= t) i++;
    return &s->part[o->part + i];
}

/* ---- the cars: a text of keys in one line, their values in the next, all in quotes; a value may hold several numbers */
static int values(const char *t, const char *key, float *v, int most, char *name, int size)            /* how many numbers; the first thing that is none is the name */
{
    char find[16]; const char *p, *e; int n = 0;
    if (name) name[0] = 0;
    snprintf(find, sizeof find, "\"#%s\"", key);
    if (!(p = strstr(t, find)) || !(p = next_line(p))) return 0;
    if (!(e = strchr(p, '\n'))) e = p + strlen(p);
    while (p < e && n < most) {
        char *end; float f;
        while (p < e && (*p == '"' || *p == ',' || *p == ' ' || *p == '\t' || *p == '\r')) p++;
        if (p >= e) break;
        f = strtof(p, &end);
        if (end > p && (end >= e || *end == '"' || *end == ',' || *end == ' ' || *end == '\r')) { if (!fine(f, 1e6f)) return 0; v[n++] = f, p = end; continue; }
        if (name && !name[0]) { int k = 0; while (p + k < e && k < size - 1 && p[k] != '"' && p[k] != ',') name[k] = p[k], k++; name[k] = 0; }
        while (p < e && *p != '"' && *p != ',') p++;
    }
    return n;
}
int wr2_traffic_facts(const char *game, const char *name, wr2_traffic_data *d, char *why, int nwhy)
{
    char path[600]; const char *lacks = NULL; char *t; float v[24], most = 0, x, z; int i, n; wr2_car_data *c = &d->body;
    memset(d, 0, sizeof *d), snprintf(path, sizeof path, "%s/Traffic/%s/_%s.txt", game, name, name);
    if (!(t = (char *)wr2_load_file(path, &n))) { snprintf(why, nwhy, "%s is missing", path); return 0; }
    snprintf(c->title, sizeof c->title, "%s", name);
    if (values(t, "REIF", v, 9, d->wheel, sizeof d->wheel) < 9 || !plain(d->wheel)) lacks = "#REIF";
    else {
        c->half[0] = v[0], c->half[1] = v[1], c->z[0] = v[2], c->z[1] = v[3], c->radius[0] = c->radius[1] = v[4], d->low = fminf(v[5], -1), d->high = fmaxf(v[6], .7f), d->front = .55f;
        if (!(v[0] > 1 && v[0] < 30 && v[1] > 1 && v[1] < 30 && v[2] > v[3] + 5 && fabsf(v[2]) < 100 && fabsf(v[3]) < 100 && v[4] > 1 && v[4] < 12 && d->low > -10 && d->high < 10)) lacks = "#REIF";
    }
    if (!lacks && values(t, "NMKU", v, 16, NULL, 0) < 15) lacks = "#NMKU";
    if (!lacks) {
        for (i = 0; i < 15; i++) d->torque[i] = v[i], most = fmaxf(most, v[i]);
        d->clutch_most = most, d->flywheel = most * .5f / 1000, d->drag_of_revs = most * .9f / 1500;
        for (i = 0; i < 15; i++) if (d->torque[i] > 0) d->torque[i] += i * 1000 * d->drag_of_revs / 9.55f;
        if (!(most > 1)) lacks = "#NMKU";
    }
    if (!lacks) {
        n = values(t, "GETR", v, 11, NULL, 0), c->max_revs = v[0], c->gears = n > 1 ? (int)v[1] : 0;
        if (n < 2 || c->gears < 1 || c->gears > 6 || n < c->gears + 4 || !(c->max_revs > 500)) lacks = "#GETR";
        else for (i = 0; i < c->gears + 2; i++) if (d->ratio[i] = v[2 + i], i > 1 && !(v[2 + i] > .1f)) lacks = "#GETR";
    }
    if (!lacks) { if (values(t, "GRIP", v, 3, NULL, 0) < 3 || !(v[0] > .1f) || !(v[2] > 100) || v[0] > 10) lacks = "#GRIP"; else c->grip = v[0] * 1.2f, c->drag = v[1] * 32, c->mass = v[2]; }
    if (!lacks && (n = values(t, "LITS", v, 6, NULL, 0)) == 6) memcpy(d->lamp, v, sizeof d->lamp);
    if (!lacks && values(t, "SOUN", v, 2 /* the name comes behind the number */, d->sound, sizeof d->sound) >= 1 && plain(d->sound)) d->sound_revs = v[0]; else d->sound[0] = 0;
    free(t);
    if (lacks) { snprintf(why, nwhy, "%s: %s is missing or makes no sense", path, lacks); return 0; }
    d->spring = c->mass / (-d->low / (d->high - d->low)) * .25f * 9.81f, d->damper = d->spring * .3f;
    snprintf(path, sizeof path, "%s/Traffic/%s/%s_colli.cob", game, name, name);
    if (!wr2_read_hull(path, c)) { snprintf(why, nwhy, "%s is missing or damaged", path); return 0; }
    x = (c->hi[0] - c->lo[0]) * .1f, z = (c->hi[2] - c->lo[2]) * .1f, c->inertia = (x * x + z * z) / 9 * c->mass;
    return 1;
}
