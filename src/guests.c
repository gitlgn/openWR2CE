/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see guests.h. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "guests.h"
#include "nice2.h"
#include "wr2streets.h"

/* the names are ours. grip, brakes: where N.I.C.E. 2's table of cars (AutoDB) has the car, its numbers: Haftung, BremsenGrip, BremsenWert; bus and lorry: those of
 * its own with the same engine and weight. All others: theirs times 40, and brakes as most of its cars have them */
typedef struct { const char *code, *title; int lost; float grip, brake[2]; } street;
static const street g_streets[] = {
    {"van", "Delivery Van", 1, 35, {15, 100}}, {"ambu", "Ambulance", 1, 35, {13, 100}}, {"bulle", "Highway Police", 1, 39, {19, 80}}, {"abvan_usa", "Phantom Off-Road Van", 1, 45, {18, 50}},
    {"schoolbus", "School Bus", 0, 33, {12, 60}}, {"bus1", "Coach", 0, 33, {12, 60}}, {"lkw2", "Lorry with Trailer", 0, 32, {20, 80}}, {"taxi", "Taxi", 0}, {"abvan_euro", "Van, yellow", 0}, {"travan", "Van, white", 0},
    {"bulli", "Camper Bus", 0}, {"bulli2", "Old Camper Bus", 0}, {"egypt_ambu", "Ambulance, Egypt", 0}, {"egypt_police", "Police, Egypt", 0}, {"italy_ambu", "Ambulance, Italy", 0}, {"italy_police", "Police, Italy", 0},
    {"kl_wag1", "Small Car, yellow", 0}, {"kl_wag2", "Small Car, blue", 0}, {"kl_wag3", "Small Car, red", 0}, {"mk_wag1", "Saloon, silver", 0}, {"mk_wag2", "Saloon, grey", 0}, {"mk_wag3", "Saloon, beige", 0}, {"mk_wag4", "Saloon, white", 0},
    {"mk_wag5", "Coupe, black", 0}, {"mk_wag6", "Saloon, champagne", 0}, {"mk_wag7", "Saloon, blue", 0}, {"mk_wag8", "Estate, blue", 0}, {"mk_wag9", "Compact, red", 0}, {"Van_wag1", "Off-Roader, silver", 0}, {"van_wag2", "People Carrier", 0}, {"van_wag3", "Off-Roader, white", 0}};
/* a model in a level of N.I.C.E. 2, fused with the ground there. at: the middle between its wheels on the ... see place(); ahead: x and z of where it looks */
typedef struct { const char *code, *title, *folder, *level, *picture; int faces; float at[3], ahead[2], axle[2], ground /* under at */, radius, half /* 0 = as wide as the body lets it */; const char *like /* drives with this one's figures */; float weight, lamp[2][2] /* tail and head: x, y above the ground, measured in its picture */; } model;
static const model g_models[] = {
    {"camper", "Leisure Camper", "Kanada", "kanada1", "bus", 75, {2683.47f, -38.388f, 4406.56f}, {.99834f, -.06103f}, {5.6f, -28}, 12.3f, 3.5625f, 0, "van", 0, {{8.2f, 4.6f}, {7.6f, 6.6f}}},
    {"wagon", "Family Wagon", "Hawaii", "hawaii1", "kombi", 77, {-3907.797f, 49.987f, -2289.199f}, {.80624f, -.59169f}, {17.1f, -14.95f}, 8.62f, 3.52f, 7.7f, "mk_wag7", 1900, {{8.4f, 8}, {7, 7}}}};
enum { STREETS = sizeof g_streets / sizeof *g_streets, MODELS = sizeof g_models / sizeof *g_models };
static char g_game[600]; static const char *g_there[STREETS + MODELS]; static char g_code[STREETS + MODELS][24]; static int g_n;

static const street *street_of(const char *code) { int i; for (i = 0; code[0] == '~' && i < STREETS; i++) if (!strcmp(g_streets[i].code, code + 1)) return &g_streets[i]; return NULL; }
static const model *model_of(const char *code) { int i; for (i = 0; code[0] == '~' && i < MODELS; i++) if (!strcmp(g_models[i].code, code + 1)) return &g_models[i]; return NULL; }

/* ---- a model out of a level */
static unsigned le16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static int named(const char *a, const char *b) { for (; *a && (*a | 32) == (*b | 32); a++, b++) ; return !*a && !*b; }
typedef struct { const uint8_t *b, *names; unsigned nv, nf, nn; } level;
static const char *tex_of(const level *l, const uint8_t *f, char to[33]) { const unsigned t = le16(f + 2); to[0] = 0; if ((le16(f) & 0x20) && t < l->nn) memcpy(to, l->names + 32 * (size_t)t, 32), to[32] = 0; return to; }
/* a corner as the car sees it: x right, y up from the ground, z forward */
static void place(const model *q, const level *l, unsigned v, float to[3])
{
    float p[3]; int k;
    memcpy(p, l->b + 12 + 16 * (size_t)v + 4, 12);
    for (k = 0; k < 3; k++) p[k] -= q->at[k];
    to[0] = p[0] * q->ahead[1] - p[2] * q->ahead[0], to[1] = p[1] + q->ground, to[2] = p[0] * q->ahead[0] + p[2] * q->ahead[1];
}
static void normals(n2_mesh *m)
{
    int i, k;
    for (i = 0; i < m->npolys; i++) {
        const n2_poly *p = &m->poly[i]; const float *a = m->pos[p->c[0].vert], *b = m->pos[p->c[1].vert], *c = m->pos[p->c[2].vert]; float u[3], v[3], n[3];
        for (k = 0; k < 3; k++) u[k] = b[k] - a[k], v[k] = c[k] - a[k];
        n[0] = u[1] * v[2] - u[2] * v[1], n[1] = u[2] * v[0] - u[0] * v[2], n[2] = u[0] * v[1] - u[1] * v[0];
        for (k = 0; k < 3 * p->n; k++) m->normal[p->c[k / 3].vert][k % 3] += n[k % 3];
    }
    for (i = 0; i < m->nverts; i++) { float *n = m->normal[i], s = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); for (k = 0; s > 0 && k < 3; k++) n[k] /= s; }
}
/* what of the level belongs to the car: wheel = the right rear one alone, around its own middle; else all but the wheels, y from the wheels' middle */
static n2_mesh *cut_out(const model *q, const level *l, int wheel)
{
    n2_mesh *m = calloc(1, sizeof *m); int *new_ = malloc(l->nv * sizeof *new_ + 1), own = 0, k; unsigned i, j;
    if (m) m->pos = calloc(l->nv + 1, sizeof *m->pos), m->normal = calloc(l->nv + 1, sizeof *m->normal), m->poly = calloc(l->nf + 1, sizeof *m->poly), m->tex = calloc(2, sizeof *m->tex);
    if (!m || !new_ || !m->pos || !m->normal || !m->poly || !m->tex) { n2_mesh_free(m), free(new_); return NULL; }
    m->ntex = 2, snprintf(m->tex[0].name, 33, "%s", q->picture), snprintf(m->tex[1].name, 33, "reifen");
    for (i = 0; i < l->nv; i++) new_[i] = -1;
    for (i = 0; i < l->nf; i++) {
        const uint8_t *f = l->b + 12 + 16 * (size_t)l->nv + 48 * (size_t)i; const unsigned n = le16(f + 20); char name[33]; const int body = named(tex_of(l, f, name), q->picture), tyre = !body && q->half > 0 && named(name, "reifen");
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, p[3]; n2_poly *to = &m->poly[m->npolys]; int at = 0;
        if ((!body && !tyre) || n < 3 || n > 4) continue;
        for (j = 0; j < n && le16(f + 24 + 6 * j) < l->nv; j++) for (place(q, l, le16(f + 24 + 6 * j), p), k = 0; k < 3; k++) lo[k] = fminf(lo[k], p[k]), hi[k] = fmaxf(hi[k], p[k]);
        if (j < n || !(lo[0] > -14 && hi[0] < 14 && lo[2] > -50 && hi[2] < 50 && lo[1] > -2 && hi[1] < 40)) continue;
        own += body;
        if (body && q->half == 0 && hi[1] < 2.7f && hi[1] - lo[1] < 2.7f && lo[1] < 1 && hi[2] - lo[2] < 7) continue;       /* half wheels under the camper */
        for (k = 0; tyre && k < 2; k++) if (lo[2] > q->axle[k] - 4.3f && hi[2] < q->axle[k] + 4.3f && (lo[0] > 5 || hi[0] < -5)) at = 1 + k + 2 * (lo[0] > 0);
        if (wheel ? at != 4 : at) continue;
        for (to->flags = (uint16_t)((le16(f) & 0x100) | (body && q->half > 0 && (le16(f) & 1) ? 0x2000 : 0)), to->n = (int)n, to->tex = tyre, j = 0; j < n; j++) {
            const unsigned v = le16(f + 24 + 6 * j);
            if (new_[v] < 0) place(q, l, v, m->pos[new_[v] = m->nverts++]);
            to->c[j].vert = new_[v], to->c[j].u = ((int16_t)le16(f + 26 + 6 * j) + 8) / 4096.f, to->c[j].v = ((int16_t)le16(f + 28 + 6 * j) + 8) / 4096.f;
        }
        m->npolys++;
    }
    free(new_);
    if (own != q->faces || m->npolys < (wheel ? 18 : 40)) { n2_mesh_free(m); return NULL; }        /* another edition of the game: rather no car than half a one */
    if (wheel) {
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (k = 0; k < 3 * m->nverts; k++) lo[k % 3] = fminf(lo[k % 3], m->pos[k / 3][k % 3]), hi[k % 3] = fmaxf(hi[k % 3], m->pos[k / 3][k % 3]);
        for (k = 0; k < 3 * m->nverts; k++) m->pos[k / 3][k % 3] -= (lo[k % 3] + hi[k % 3]) / 2;
    } else for (k = 0; k < m->nverts; k++) m->pos[k][1] -= q->radius;
    normals(m);
    return m;
}
static int open_level(const char *game, const model *q, level *l)
{
    char name[40]; size_t n = 0, m = 0;
    memset(l, 0, sizeof *l), snprintf(name, sizeof name, "%s.LVL", q->level), l->b = game[0] ? nice2_file(game, q->folder, name, &n) : NULL;
    if (!l->b) return 0;
    snprintf(name, sizeof name, "%s.TXI", q->level), l->names = nice2_file(game, q->folder, name, &m), l->nn = (unsigned)(m / 32);
    if (l->names && n >= 12 && (l->nv = le16(l->b), l->nf = le16(l->b + 2), 12 + 16 * (size_t)l->nv + 48 * (size_t)l->nf <= n)) return 1;
    free((void *)l->b), free((void *)l->names);
    return 0;
}
static void close_level(level *l) { free((void *)l->b), free((void *)l->names); }
/* the camper's wheels are painted on its sides: there it gets arches, and turning ones of a car of N.I.C.E. 2 as large as the van's */
static void arches(wr2_picture *p)
{
    static const float u[2] = {.107f, .549f}; const float r = .053f, mid = .7756f; int x, y, i;
    if (p->kind != 4 || p->w < 32 || p->h < 32) return;
    for (y = 0; y < p->h; y++) for (x = 0; x < p->w; x++) for (i = 0; i < 2; i++) {
        const float a = (x + .5f) / p->w - u[i], b = (y + .5f) / p->h - mid;
        if (a * a + b * b < r * r && b < .022f) p->data[0][4 * ((size_t)y * p->w + x)] = p->data[0][4 * ((size_t)y * p->w + x) + 1] = p->data[0][4 * ((size_t)y * p->w + x) + 2] = 10;
    }
    for (i = 1; i < p->levels; i++) free(p->data[i]), p->data[i] = NULL;
    p->levels = 1, wr2_smaller(p);
}
static int load_model(const char *game, const model *q, car *c, char *why, int nwhy)
{
    level l; n2_mesh *body = NULL, *wheel = NULL; char at[60]; float half[2], wide = 0; int ok = 0, i;
    if (open_level(game, q, &l)) body = cut_out(q, &l, 0), wheel = q->half > 0 ? cut_out(q, &l, 1) : nice2_mesh(game, "Autos/panth/Objects/norm", "R_PANTH.OIF"), close_level(&l);
    if (body && wheel) {
        for (i = 0; i < wheel->nverts; i++) wide = fmaxf(wide, fabsf(wheel->pos[i][0]));
        half[0] = half[1] = q->half > 0 ? q->half : 10.4f - wide, snprintf(at, sizeof at, "%s/Textures", q->folder);
        ok = nice2_make_car(game, at, body, q->half > 0 ? at : "panth", wheel, q->radius, half, q->axle, c);
        if (ok && !(q->half > 0)) for (i = 0; i < c->mesh[0].nparts; i++) if (c->mesh[0].part[i].picture >= 0) { arches(&c->picture[c->mesh[0].part[i].picture]); break; }
        for (i = 0; ok && i < c->mesh[0].nparts; i++) if (c->mesh[0].part[i].surface == SURFACE_DULL && c->mesh[0].part[i].picture >= 0) c->mesh[0].part[i].surface = SURFACE_GLOSS;
    }
    if (ok) {                                            /* its lamps, ours: the level has it standing dark */
        float lamp[2][3], end[2] = {0, 0}; const car_mesh *o = &c->mesh[0];
        for (i = 0; i < o->nverts; i++) if (fabsf(fabsf(o->vert[i].pos[0]) - q->lamp[0][0]) < 4 && fabsf(o->vert[i].pos[1] - 6) < 4) end[0] = fminf(end[0], o->vert[i].pos[2]), end[1] = fmaxf(end[1], o->vert[i].pos[2]);
        for (i = 0; i < 2; i++) lamp[i][0] = q->lamp[i][0], lamp[i][1] = q->lamp[i][1] - q->radius, lamp[i][2] = end[i];
        nice2_lamps(c, lamp, q->radius);
    }
    if (!ok) snprintf(why, nwhy, "%s/%s.LVL of N.I.C.E. 2 does not have the %s where it should be", q->folder, q->level, q->title);
    n2_mesh_free(body), n2_mesh_free(wheel);
    return ok;
}

/* ---- behind the readers of N.I.C.E. 2: -1 = not one of these */
static int name(const char *code, char *title, int size)
{
    const street *s = street_of(code); const model *m = model_of(code);
    if (!s && !m) return code[0] == '~' ? 0 : -1;
    snprintf(title, (size_t)size, "%s", s ? s->title : m->title);
    return 1;
}
static int load(const char *game, const char *code, car *c, char *why, int nwhy)
{
    static wr2_traffic_data d; const street *s = street_of(code); const model *m = model_of(code); int i;
    if (!s && !m) { if (code[0] == '~') snprintf(why, nwhy, "no car %s", code); return code[0] == '~' ? 0 : -1; }
    if (m) { if (!load_model(game, m, c, why, nwhy)) return 0; }
    else {
        if (!wr2_traffic_facts(g_game, s->code, &d, why, nwhy)) return 0;
        if (!wr2_load_street_car(g_game, s->code, d.wheel, &d.body, c)) { snprintf(why, nwhy, "Traffic/%s is damaged", s->code); return 0; }
        for (i = 0; i < c->nspots && c->spot[i].kind != 1; i++) ;
        for (i = i < c->nspots ? 2 : 0; i < 2 && c->nspots < CAR_SPOTS; i++) {      /* its exhausts, ours as nice2.c does it: two under the rear edge */
            wr2_point *o = &c->spot[c->nspots++];
            memset(o, 0, sizeof *o), o->kind = 1, o->size[0] = 1.5f, o->size[1] = 2, o->part = -1, o->at[0] = (i ? .4f : -.4f) * d.body.hi[0], o->at[1] = fmaxf(d.body.lo[1] + d.body.radius[0], 2), o->at[2] = d.body.lo[2] + 1, o->m[0][0] = -1, o->m[1][1] = 1, o->m[2][2] = -1;
        }
        nice2_lamps(c, d.lamp, d.body.radius[0]);
    }
    snprintf(c->code, sizeof c->code, "%s", code), snprintf(c->title, sizeof c->title, "%s", s ? s->title : m->title);
    return 1;
}
/* the line under a mark, without quotes */
static const char *under(const char *t, const char *mark, char *to, int size)
{
    const char *a = strstr(t, mark); int n = 0;
    to[0] = 0;
    if (!a || !(a = strchr(a, '\n'))) return NULL;
    for (a++; *a && *a != '\r' && *a != '\n' && n < size - 1; a++) if (*a != '"') to[n++] = *a;
    to[n] = 0;
    return n ? to : NULL;
}
/* the six numbers of #GRIP out of the three there: grip, drag, weight. Slip as most cars of N.I.C.E. 2 have it; what the driven wheels can carry is .24 x grip x weight there, more or less */
static char *text(const char *game, const char *code, float lo[3], float hi[3])
{
    static wr2_traffic_data d; const street *s = street_of(code); const model *m = model_of(code); const char *from = s ? s->code : m ? m->like : ""; const street *like = s; char path[700], why[300], reif[160], torque[200], gears[200], grip[80], sound[40], view[160], klass[20], *t, *o = NULL; float g[3], brake[2]; int n, i, k;
    if (!s && !m) return NULL;
    for (i = 0; !like && i < STREETS; i++) if (!strcmp(g_streets[i].code, from)) like = &g_streets[i];
    if (!wr2_traffic_facts(g_game, from, &d, why, sizeof why)) return NULL;
    snprintf(path, sizeof path, "%s/Traffic/%s/_%s.txt", g_game, from, from);
    if (!(t = (char *)wr2_load_file(path, &n))) return NULL;
    if (under(t, "#REIF", reif, sizeof reif) && under(t, "#NMKU", torque, sizeof torque) && under(t, "#GETR", gears, sizeof gears) && under(t, "#GRIP", grip, sizeof grip) && sscanf(grip, "%f,%f,%f", g, g + 1, g + 2) == 3 && under(t, "#SOUN", sound, sizeof sound) && under(t, "#VCAM", view, sizeof view)) {
        if (!under(t, "#KLAS", klass, sizeof klass)) snprintf(klass, sizeof klass, "9");
        for (k = 0; k < 3; k++) lo[k] = d.body.lo[k], hi[k] = d.body.hi[k];
        sound[strcspn(sound, ",")] = 0, brake[0] = like && like->grip > 0 ? like->brake[0] : 20, brake[1] = like && like->grip > 0 ? like->brake[1] : 90, g[0] = like && like->grip > 0 ? like->grip : g[0] * 40;
        if (m) {                                         /* its own body and wheels under the other's engine */
            level l; n2_mesh *b = open_level(game, m, &l) ? cut_out(m, &l, 0) : NULL; float side = m->half > 0 ? m->half : 8.9f;
            if (l.b) close_level(&l);
            if (!b) { free(t); return NULL; }
            for (k = 0; k < 3; k++) lo[k] = 1e9f, hi[k] = -1e9f;
            for (i = 0; i < 3 * b->nverts; i++) lo[i % 3] = fminf(lo[i % 3], b->pos[i / 3][i % 3]), hi[i % 3] = fmaxf(hi[i % 3], b->pos[i / 3][i % 3]);
            n2_mesh_free(b), snprintf(reif, sizeof reif, "%.3f,%.3f,%.3f,%.3f,%.4f,R,-1,.35,3,23", side, side, m->axle[0], m->axle[1], m->radius);
            if (m->weight > 0) g[2] = m->weight;
        }
        if ((o = malloc(1600))) snprintf(o, 1600, "!GUEST,GUEST\n#REIF\n%s\n#NMKU\n%s\n#GETR\n%s\n#GRIP\n%.2f,%.1f,%.1f,0,%.4f,%.0f\n#BREM\n%.0f,%.0f\n#SOUN\n%s\n#VCAM\n%s\n#KLAS\n%s\n", reif, torque, gears, g[0], g[2] > 5000 ? 1.f : 2.2f, .24f * g[0] * g[2], g[1], g[2], brake[0], brake[1], sound, view, klass);
    }
    free(t);
    return o;
}
void guests_use(const char *wr2)
{
    static const nice2_more more = {name, load, text};
    snprintf(g_game, sizeof g_game, "%s", wr2), nice2_guests = &more, g_n = 0;
}
int guests(const char *nice2)
{
    int i, n; char path[700]; uint8_t *b; level l;
    for (g_n = i = 0; i < STREETS; i++) { snprintf(path, sizeof path, "%s/Traffic/%s/_%s.txt", g_game, g_streets[i].code, g_streets[i].code); if ((b = wr2_load_file(path, &n))) free(b), snprintf(g_code[g_n], sizeof *g_code, "~%s", g_streets[i].code), g_there[g_n] = g_code[g_n], g_n++; }
    for (i = 0; i < MODELS; i++) if (nice2 && open_level(nice2, &g_models[i], &l)) { n2_mesh *m = cut_out(&g_models[i], &l, 0); close_level(&l); if (m) n2_mesh_free(m), snprintf(g_code[g_n], sizeof *g_code, "~%s", g_models[i].code), g_there[g_n] = g_code[g_n], g_n++; }
    return g_n;
}
const char *guest(int i) { return i >= 0 && i < g_n ? g_there[i] : ""; }
int guest_lost(const char *code) { const street *s = street_of(code); return s ? s->lost : model_of(code) != NULL; }
const char *guest_sound(const char *code, char engine[80], char horn[80])
{
    static wr2_traffic_data d; const street *s = street_of(code); const model *m = model_of(code); char why[300]; const char *from = s ? s->code : m ? m->like : NULL;
    if (!from || !wr2_traffic_facts(g_game, from, &d, why, sizeof why) || !d.sound[0]) return NULL;
    snprintf(engine, 80, "Traffic/TRmotoren/%.40s", d.sound), snprintf(horn, 80, "Traffic/TRmotoren/%s", d.body.mass > 5000 ? "Truck-Hupe" : "Car-Hupe");
    return g_game;
}
