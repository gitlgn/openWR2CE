/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - reads the cars of World Racing 2. */
#define _CRT_SECURE_NO_WARNINGS
#include "wr2car.h"
#include "plate.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif
#include "wr2table.h"

static float number(span table, const char *column, int row, const char **lacks) { float f = 0; if (!cell(table, column, row, &f, NULL) && !*lacks) *lacks = column; return f; }


/* the simple body: numbers of corners and triangles, three pointers, the box as low, high for x, y, z; corners, triangles, their normals */
int wr2_read_hull(const char *path, wr2_car_data *d)
{
    int n, i, k = 0; uint8_t *b = wr2_load_file(path, &n);
    if (b && n >= 44 && (d->nhull = i32(b)) > 3 && d->nhull <= 128 && (d->nfaces = i32(b + 4)) > 3 && d->nfaces <= 128 && 44 + 12 * d->nhull + 18 * d->nfaces <= n) {
        for (k = 1, i = 0; i < 3; i++) memcpy(&d->lo[i], b + 20 + 8 * i, 4), memcpy(&d->hi[i], b + 24 + 8 * i, 4), k &= d->lo[i] > -100 && d->hi[i] < 100 && d->hi[i] - d->lo[i] > 3;
        memcpy(d->hull, b + 44, 12 * (size_t)d->nhull);
        for (i = 0; i < 3 * d->nhull; i++) k &= fabsf(d->hull[i / 3][i % 3]) < 200;
        for (i = 0; i < 3 * d->nfaces; i++) k &= (d->face[i / 3][i % 3] = u16(b + 44 + 12 * d->nhull + 2 * i)) < d->nhull;
        for (memcpy(d->side, b + 44 + 12 * d->nhull + 6 * d->nfaces, 12 * (size_t)d->nfaces), i = 0; i < d->nfaces; i++) { const float *q = d->side[i]; k &= fabsf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] - 1) < .01f; }
    }
    if (!k) d->nhull = d->nfaces = 0;
    free(b);
    return k;
}
const char *wr2_car_folder(const char *code, char to[32]) { int n = 0; while (n < 31 && code[n] && code[n] != '+') to[n] = code[n], n++; to[n] = 0; return to; }
int wr2_car_twins(const char *game, char (*code)[32], int most)
{
    char path[600]; int n, got = 0, i, k, s; uint8_t *b; span all, cars, shapes, t; float id, other;
    snprintf(path, sizeof path, "%s/FrontEnd/WR2.ds", game);
    if (!(b = wr2_load_file(path, &n))) return 0;
    all.b = b, all.n = n;
    if (piece(all, "NDTBVAEn", "CarsDB", &cars) && piece(all, "NDTBVAEn", "_3DCarsDB", &shapes)) for (i = 1; got < most && cell(cars, "_3DCarID", i, &id, NULL); i++) {
        int before = 0; char name[32];
        if (!(id > 0)) continue;
        for (k = 1; k < i; k++) before += cell(cars, "_3DCarID", k, &other, NULL) && other == id;
        if (!before || (s = row_of(shapes, "Index", id)) < 0 || !cell(shapes, "EngineName", s, NULL, &t) || t.n < 1 || t.n + before > 28) continue;
        for (utf8(name, 29, t), k = (int)strlen(name); before--; ) name[k++] = '+', name[k] = 0;
        snprintf(code[got++], 32, "%s", name);
    }
    free(b);
    return got;
}
int wr2_car_facts(const char *game, const char *code, wr2_car_data *d, char *why, int nwhy)
{
    char path[600]; int k, n, i, row, shape, motor, gears, tyre; uint8_t *b; span all, cars, shapes, motors, boxes, tyres, t = {0}; const char *lacks = NULL; float f, id = 0; char folder[32]; const int later = (int)strlen(code) - (int)strlen(wr2_car_folder(code, folder));
    memset(d, 0, sizeof *d), snprintf(path, sizeof path, "%s/FrontEnd/WR2.ds", game);
    if (!(b = wr2_load_file(path, &n))) { snprintf(why, nwhy, "%s is missing", path); return 0; }
    all.b = b, all.n = n;
    if (!piece(all, "NDTBVAEn", "CarsDB", &cars) || !piece(all, "NDTBVAEn", "_3DCarsDB", &shapes) || !piece(all, "NDTBVAEn", "MotorenDB", &motors) || !piece(all, "NDTBVAEn", "GetriebeDB", &boxes) || !piece(all, "NDTBVAEn", "ReifenFelgenDB", &tyres)) { lacks = "tables"; goto out; }
    for (shape = 0, row = -1; row < 0; shape++) {        /* a name may be there twice, and only one of them in use */
        char name[64];
        if (!cell(shapes, "EngineName", shape, NULL, &t)) { lacks = code; goto out; }
        utf8(name, sizeof name, t);
        if (!_stricmp(name, folder)) id = number(shapes, "Index", shape, &lacks), row = row_of(cars, "_3DCarID", id);
    }
    for (i = 0; i < later; i++) { do row++; while (cell(cars, "_3DCarID", row, &f, NULL) && f != id); if (!cell(cars, "_3DCarID", row, &f, NULL)) { lacks = code; goto out; } }
    shape--;
    if (cell(cars, "HerstellerName", row, NULL, &t)) utf8(d->title, 32, t);
    if (cell(cars, "CarName", row, NULL, &t)) { char name[48]; utf8(name, sizeof name, t); if (!strncmp(name, d->title, strlen(d->title))) d->title[0] = 0;       /* some names begin with the maker */
        snprintf(d->title + strlen(d->title), sizeof d->title - strlen(d->title), "%s%s", d->title[0] ? " " : "", name); }
    {   /* a car may lack them */
        static const char *const from[8] = {"CockpitKameraXpos", "CockpitKameraHoehe", "CockpitKameraEntfernung", "MhaubenKameraHoehe", "MhaubenKameraEntfernung", "InnenKameraHoehe", "VerfolgerKameraEntfernung", "VerfolgerKameraHoehe"}; const char *none = NULL;
        for (i = 0; i < 8; i++) if (!(fabsf(d->eye[i] = number(shapes, from[i], shape, &none)) < 100)) d->eye[i] = 0;
        { static const char *const at[3] = {"KopfXpos", "KopfYpos", "KopfZpos"}; const char *no = NULL; for (i = 0; i < 3; i++) if (!(fabsf(d->head[i] = number(shapes, at[i], shape, &no)) < 50)) d->head[i] = 0; }
        d->eyes = !none && d->eye[1] > 0 && d->eye[3] > 0 && d->eye[5] > 0;
    }
    d->half[0] = number(shapes, "Pos-Vorderreifen-Spur", shape, &lacks), d->half[1] = number(shapes, "Pos-Hinterreifen-Spur", shape, &lacks);
    d->z[0] = number(shapes, "Pos-Vorderreifen-Z-Achse", shape, &lacks), d->z[1] = number(shapes, "Pos-Hinterrreifen-Z-Achse", shape, &lacks);
    for (i = 0; i < 2; i++) {
        id = number(cars, i ? "StandardreifenhintenID" : "StandardreifenID", row, &lacks), tyre = row_of(tyres, "Index", id);
        d->radius[i] = number(tyres, "reifenradius", tyre, &lacks), d->width[i] = number(tyres, "ENGINE_ReifenBreite", tyre, &lacks), d->rim[i] = number(tyres, "ENGINE_FELGENHOEHE", tyre, &lacks);
    }
    d->wheel_y = number(cars, "ReifenYPOS", row, &lacks);
    d->spring = number(cars, "Federh\xe4rte", row, &lacks), d->damper = number(cars, "D\xe4mpferh\xe4rte", row, &lacks), d->out = number(cars, "AusfedernMaximal", row, &lacks), d->in = number(cars, "EinfedernMaximal", row, &lacks), d->stabilizer = number(cars, "Stabilisatoren", row, &lacks);
    d->mass = number(cars, "Leergewicht_KG", row, &lacks), d->inertia = number(cars, "Drehimpuls", row, &lacks), d->front_weight = number(cars, "GewichtvorneinProzent", row, &lacks), d->centre_y = number(cars, "Schwerpunkt\xfc" "berRRadiusinDM", row, &lacks), d->drag = number(cars, "LuftwiderstandEngine", row, &lacks);
    d->grip = number(cars, "Grip", row, &lacks), d->grip_rear = number(cars, "GripHintenzuVorneinProzent", row, &lacks), d->slip[0] = number(cars, "Reifenschlupfvorne", row, &lacks), d->slip[1] = number(cars, "Reifenschlupfhinten", row, &lacks);
    d->slip_less[0] = number(cars, "SchlupfredVorne", row, &lacks), d->slip_less[1] = number(cars, "SchlupfredHinten", row, &lacks), d->back_force = number(cars, "R\xfc" "ckstellkr\xe4" "fte_der_Reifen", row, &lacks);
    d->drive = (int)number(cars, "Antrieb", row, &lacks), d->lock = (int)number(cars, "Sperrdiff", row, &lacks), d->torque_percent = (int)number(cars, "Drehmomentfalkor", row, &lacks), d->ratio = number(cars, "Gesamt\xfc" "bersetzungSchaltung", row, &lacks);
    d->top_speed = number(cars, "kmhTopSpeed", row, &lacks), d->to_100 = number(cars, "Beschleunigung0100", row, &lacks), d->klass = (int)number(cars, "RaceClass", row, &lacks), d->offroad = d->klass > 2;
    id = number(cars, "GetriebeTypSchaltungID", row, &lacks), gears = row_of(boxes, "Index", id);
    d->gears = (int)number(boxes, "AnzahlGaenge", gears, &lacks), d->reverse = number(boxes, "RWGang", gears, &lacks);
    for (i = 0; i < 7; i++) { snprintf(path, sizeof path, "%cang%d", i == 2 ? 'g' : 'G', i + 1); if (cell(boxes, path, gears, &f, NULL)) d->gear[i] = f; else if (!lacks) lacks = "Gang"; }
    if (d->gears < 1 || d->gears > 7) lacks = lacks ? lacks : "AnzahlGaenge";
    id = number(cars, "MotorID", row, &lacks), motor = row_of(motors, "Index", id);
    { const char *no = NULL; const float x = number(motors, "Drehzahlmesser", motor, &no); d->dial = no || !(x >= 1) ? 1 : x > 7 ? 7 : (int)x; }
    { const char *no = NULL; float x = number(cars, "TachoKmh", row, &no); d->kmh_dial = no || !(x >= 1) ? 5 : x > 9 ? 9 : (int)x, no = NULL, x = number(cars, "TachoMPH", row, &no), d->mph_dial = no || !(x >= 1) ? 1 : x > 7 ? 7 : (int)x; }      /* the original takes 1 to 7 as well */
    d->max_revs = number(motors, "MAXDREHZAHL", motor, &lacks), d->torque_step = number(motors, "NMStep", motor, &lacks);
    for (i = 0; i < 21; i++) { snprintf(path, sizeof path, "DRM%dRevs", i * 500); if (cell(motors, path, motor, &f, NULL)) d->torque[i] = f; else if (!lacks) lacks = "DRM..Revs"; }
    { static const char *const own[4] = {"MotorID", "AuspuffID", "SauggeraeuschID", "LastgeraeuschID"}; for (i = 0; i < 4; i++) d->sound[i] = (int)number(motors, own[i], motor, &lacks); }
    d->loud = (int)number(motors, "Lautstaerke", motor, &lacks), d->sound_revs = number(motors, "SampleRate", motor, &lacks);
    for (i = 0; i < 2 && !lacks; i++) if (!(d->radius[i] > 1 && d->radius[i] < 10 && d->width[i] > .3f && d->width[i] < 10 && d->rim[i] > .5f && d->rim[i] < d->radius[i] && fabsf(d->half[i]) < 30 && fabsf(d->z[i]) < 60)) lacks = "a wheel that fits";
    free(b), b = NULL, snprintf(path, sizeof path, "%s/Autos/%s/%s_colli.cob", game, folder, folder), k = wr2_read_hull(path, d);
    if (!k) { if (!lacks) snprintf(why, nwhy, "%s is missing or damaged", path); free(b); return 0; }
out:
    if (lacks) snprintf(why, nwhy, "FrontEnd/WR2.ds has no %s for car %s", !strcmp(lacks, code) ? "entry" : lacks, code);
    free(b);
    return !lacks;
}

/* ---- colours: every material has one value for each paint */
typedef struct { int textured, holes, shine, columns, folds /* bit 0: the picture is mirrored from one copy to the next across, 1: down */; float diffuse[3], second[3], ambient[3], specular[3], reflect[3], mirror, through, scale[2], offset[2], angle; char tex[64]; } matter;
static int column(const char *l, const char *e, int which, float c[3])          /* the colour of a paint; the last one there is if there are fewer */
{
    int n = 0; unsigned v = 0;
    while ((l = strstr(l, "0x")) && l < e) { if (n <= which) v = (unsigned)strtoul(l, NULL, 16); n++, l += 2; }
    c[0] = (v >> 16 & 255) / 255.f, c[1] = (v >> 8 & 255) / 255.f, c[2] = (v & 255) / 255.f;
    return n;
}
static int matter_of(const char *t, int id, int paint, matter *m)
{
    char key[16]; const char *a, *e, *l; unsigned k[4] = {0};
    memset(m, 0, sizeof *m), m->scale[0] = m->scale[1] = 1, m->diffuse[0] = m->diffuse[1] = m->diffuse[2] = .3f, snprintf(key, sizeof key, "# 0x%04x", id);
    for (a = t; a && _strnicmp(a, key, strlen(key)); ) if ((a = strchr(a, '\n'))) a++;
    if (!a) return 0;
    if (!(e = strstr(a + 1, "\n# "))) e = a + strlen(a);
    for (; a && a < e; a = (l = strchr(a, '\n')) ? l + 1 : NULL) {
        const char *end = strchr(a, '\n'); if (!end) end = e;
        if (!strncmp(a, "MatClass", 8)) { if (sscanf(a + 8, "%x %x %x %x", k, k + 1, k + 2, k + 3) == 4) m->textured = (int)k[1], m->holes = (int)k[2], m->shine = (int)k[3]; }
        else if (!strncmp(a, "Diffuse ", 8)) m->columns = column(a, end, paint, m->diffuse);
        else if (!strncmp(a, "Reflect ", 8)) { float c[3]; column(a, end, paint, c), m->mirror = (c[0] + c[1] + c[2]) / 3, memcpy(m->reflect, c, 12); }
        else if (!strncmp(a, "Specular2 ", 10)) column(a, end, paint, m->second);
        else if (!strncmp(a, "Specular ", 9)) column(a, end, paint, m->specular);
        else if (!strncmp(a, "Ambient ", 8)) column(a, end, paint, m->ambient);
        else if (!strncmp(a, "Transparency", 12)) sscanf(a + 12, "%f", &m->through);
        else if (!strncmp(a, "Tex1Name \"", 10) && a[10] != '"') sscanf(a + 10, "%63[^\"]", m->tex);
        else if (!strncmp(a, "TexOffset", 9)) sscanf(a + 9, "%f %f", m->offset, m->offset + 1);
        else if (!strncmp(a, "TexFlags", 8)) { unsigned f = 0; sscanf(a + 8, "%x", &f), m->folds = ((f & 15) == 2) | ((f >> 4 & 15) == 2) << 1; }
        else if (!strncmp(a, "TexScale", 8)) sscanf(a + 8, "%f %f", m->scale, m->scale + 1);
        else if (!strncmp(a, "TexAngle", 8)) sscanf(a + 8, "%f", &m->angle);
    }
    return 1;
}
static int paints(const char *t)                         /* "ColSetInf" names them; the last may stand for the windows */
{
    int n = 0; const char *e = strchr(t, '\n'), *a = t, *z;
    if (strncmp(t, "ColSetInf", 9) || !e) return 1;
    while ((a = memchr(a, '"', e - a)) && (z = memchr(a + 1, '"', e - a - 1))) { if (_strnicmp(a + 1, "Fenster", 7)) n++; a = z + 1; }
    return n < 1 ? 1 : n > 16 ? 16 : n;
}

/* ---- pictures. The car's own is painted here: where it is transparent the colour of the car shows */
static void block(const uint8_t *b, int kind, uint8_t out[16][4])               /* BC1 or BC3 -> b g r a */
{
    const uint8_t *c = kind == 3 ? b + 8 : b; int a = c[0] | c[1] << 8, d = c[2] | c[3] << 8, i, k, q[4][4]; uint8_t al[8]; unsigned bits; unsigned long long ab = 0;
    q[0][2] = (a >> 11) * 255 / 31, q[0][1] = (a >> 5 & 63) * 255 / 63, q[0][0] = (a & 31) * 255 / 31, q[1][2] = (d >> 11) * 255 / 31, q[1][1] = (d >> 5 & 63) * 255 / 63, q[1][0] = (d & 31) * 255 / 31;
    q[0][3] = q[1][3] = q[2][3] = q[3][3] = 255;
    for (k = 0; k < 3; k++) if (kind == 3 || a > d) q[2][k] = (2 * q[0][k] + q[1][k]) / 3, q[3][k] = (q[0][k] + 2 * q[1][k]) / 3; else q[2][k] = (q[0][k] + q[1][k]) / 2, q[3][k] = 0, q[3][3] = 0;
    bits = c[4] | c[5] << 8 | c[6] << 16 | (unsigned)c[7] << 24;
    for (i = 0; i < 16; i++) for (k = 0; k < 4; k++) out[i][k] = (uint8_t)q[bits >> 2 * i & 3][k];
    if (kind != 3) return;
    al[0] = b[0], al[1] = b[1];
    for (i = 2; i < 8; i++) al[i] = (uint8_t)(b[0] > b[1] ? ((8 - i) * b[0] + (i - 1) * b[1]) / 7 : i < 6 ? ((6 - i) * b[0] + (i - 1) * b[1]) / 5 : i == 6 ? 0 : 255);
    for (i = 0; i < 6; i++) ab |= (unsigned long long)b[2 + i] << 8 * i;
    for (i = 0; i < 16; i++) out[i][3] = al[ab >> 3 * i & 7];
}
static int painted(wr2_picture *p, const float c[3])     /* p becomes a plain picture without transparency, with new smaller steps */
{
    wr2_picture o = {0}; int x, y, i, k, w = p->w, h = p->h; uint8_t *d, px[16][4];
    if (w < 1 || h < 1 || !(d = malloc((size_t)w * h * 4))) return 0;
    if (p->kind == 4) memcpy(d, p->data[0], (size_t)w * h * 4);
    else for (y = 0; y < h; y += 4) for (x = 0; x < w; x += 4) {
        block(p->data[0] + (size_t)(y / 4 * ((w + 3) / 4) + x / 4) * (p->kind == 3 ? 16 : 8), p->kind, px);
        for (i = 0; i < 16; i++) if (x + i % 4 < w && y + i / 4 < h) memcpy(d + 4 * ((size_t)(y + i / 4) * w + x + i % 4), px[i], 4);
    }
    for (i = 0; i < w * h; i++) { uint8_t *q = d + 4 * (size_t)i; for (k = 0; k < 3; k++) q[k] = (uint8_t)((q[k] * q[3] + c[2 - k] * 255 * (255 - q[3])) / 255 + .5f); }          /* q[3] stays: how much is the picture's own, for the original look */
    for (o.w = w, o.h = h, o.kind = 4; ; ) {
        uint8_t *s = d; int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
        o.data[o.levels] = d, o.size[o.levels++] = w * h * 4;
        if ((w == 1 && h == 1) || o.levels == 14 || !(d = malloc((size_t)nw * nh * 4))) break;
        for (y = 0; y < nh; y++) for (x = 0; x < nw; x++) for (k = 0; k < 4; k++) {
            int x1 = 2 * x + 1 < w ? 2 * x + 1 : w - 1, y1 = 2 * y + 1 < h ? 2 * y + 1 : h - 1, x0 = 2 * x < w ? 2 * x : w - 1, y0 = 2 * y < h ? 2 * y : h - 1;
            d[4 * ((size_t)y * nw + x) + k] = (uint8_t)((s[4 * ((size_t)y0 * w + x0) + k] + s[4 * ((size_t)y0 * w + x1) + k] + s[4 * ((size_t)y1 * w + x0) + k] + s[4 * ((size_t)y1 * w + x1) + k] + 2) / 4);
        }
        w = nw, h = nh;
    }
    wr2_free_picture(p), *p = o;
    return 1;
}
typedef struct { char name[72]; int at; } known;
static int g_special;                                    /* the table of the special paint of the car being loaded, picture + 1 */
static char g_rims[64], g_vinyl[64]; static int g_driver;                /* wr2_dress */
static int picture(const char *dir, const char *tex, const float *coat, car *c, known *k, int *nk)
{
    char base[64], key[72], path[600], *dot; int i;
    snprintf(base, sizeof base, "%s", tex);
    if ((dot = strrchr(base, '.'))) *dot = 0;
    snprintf(key, sizeof key, "%s%s", coat ? "*" : "", base);
    for (i = 0; i < *nk; i++) if (!_stricmp(k[i].name, key)) return k[i].at;
    if (*nk == 32 || c->npictures == 32) return -1;
    i = -1;
    if (coat && g_vinyl[0]) snprintf(path, sizeof path, "%s/textures_PC/Vinyls/%s.ptx", dir, g_vinyl), i = wr2_load_picture(path, &c->picture[c->npictures]) ? c->npictures : -1;      /* laid out like the car's own */
    if (i < 0) snprintf(path, sizeof path, "%s/textures_PC/%s.ptx", dir, base), i = wr2_load_picture(path, &c->picture[c->npictures]) ? c->npictures : -1;
    if (i < 0) snprintf(path, sizeof path, "%s/Textures/%s.ptx", dir, base), i = wr2_load_picture(path, &c->picture[c->npictures]) ? c->npictures : -1;       /* of things that are no cars */
    if (i >= 0 && coat && !painted(&c->picture[i], coat)) wr2_free_picture(&c->picture[i]), i = -1;
    if (i >= 0) c->npictures++;
    snprintf(k[*nk].name, sizeof k->name, "%s", key), k[(*nk)++].at = i;
    return i;
}

/* ---- the number plate: what is drawn instead of the empty one */
static int g_plate; static char g_plate_text[4 * PLATE_CHARS + 8]; static const char *g_plate_game;
void wr2_plate(int id, const char *text) { g_plate = id, snprintf(g_plate_text, sizeof g_plate_text, "%s", text ? text : ""); }
static int plate(car *c, known *k, int *nk)
{
    int i;
    for (i = 0; i < *nk; i++) if (!strcmp(k[i].name, "*plate")) return k[i].at;
    if (*nk == 32 || c->npictures == 32) return -1;
    i = plate_make(g_plate_game, g_plate, g_plate_text, &c->picture[c->npictures]) ? c->npictures++ : -1;
    snprintf(k[*nk].name, sizeof k->name, "*plate"), k[(*nk)++].at = i;
    return i;
}

/* ---- what else the player chose, and who sits in it */
void wr2_dress(const char *rims, const char *vinyl, int driver)
{
    snprintf(g_rims, sizeof g_rims, "%s", rims && !strpbrk(rims, "/\\:") && strcmp(rims, "..") ? rims : ""), snprintf(g_vinyl, sizeof g_vinyl, "%s", vinyl && !strpbrk(vinyl, "/\\:") ? vinyl : ""), g_driver = driver;
}
void wr2_driver_turns(const car *c, float steer, wr2_mesh_vertex *v)
{
    const car_mesh *m = &c->mesh[CAR_DRIVER]; const float s = fmaxf(-1.5f, fminf(1.5f, steer / .3f)), k = fabsf(s); const wr2_mesh_vertex *to = c->hold[s > 0]; int i, j;
    for (i = 0; i < m->nverts; i++) for (v[i] = m->vert[i], j = 0; to && j < 3; j++) v[i].pos[j] += k * (to[i].pos[j] - v[i].pos[j]), v[i].normal[j] += k * (to[i].normal[j] - v[i].normal[j]);
}

/* ---- meshes */
static int tyre_part(const char *tex) { return !_strnicmp(tex, "reifen", 6) || !_strnicmp(tex, "profi", 5); }
/* The wheels come in a few sizes; the tables say how large tyre and rim of this car are. */
static void fit_wheel(wr2_mesh *m, const matter *a, float radius, float width, float rim)
{
    float inner = 1e9f, outer = 0, lo = 1e9f, hi = -1e9f, mid; int i, k;
    for (i = 0; i < m->nparts; i++) if (tyre_part(a[i].tex)) for (k = m->part[i].first; k < m->part[i].first + m->part[i].count; k++) {
        const float *p = m->vert[m->index[k]].pos; float r = hypotf(p[1], p[2]);
        if (r < inner) inner = r;
        if (r > outer) outer = r;
        if (p[0] < lo) lo = p[0];
        if (p[0] > hi) hi = p[0];
    }
    if (!(outer > .5f)) for (inner = 0, i = 0; i < m->nverts; i++) { const float *p = m->vert[i].pos; float r = hypotf(p[1], p[2]); if (r > outer) outer = r; if (p[0] < lo) lo = p[0]; if (p[0] > hi) hi = p[0]; }
    if (!(outer > .5f) || !(hi - lo > .1f)) return;
    if (inner < outer * .3f || inner > outer * .95f) inner = outer * rim / radius;                /* no ring: as a whole */
    mid = (lo + hi) / 2;
    for (i = 0; i < m->nverts; i++) {
        float *p = m->vert[i].pos, r = hypotf(p[1], p[2]), to = r < inner ? r * rim / inner : rim + (r - inner) * (radius - rim) / (outer - inner);
        if (r > 1e-4f) p[1] *= to / r, p[2] *= to / r;
        p[0] = mid + (p[0] - mid) * width / (hi - lo);
    }
}
static int build(const char *dir, wr2_mesh *m, matter *a, int body, const float coat[3], car *c, known *k, int *nk, const int *joint /* of each part, + 1; NULL = all fixed */, car_mesh *o)
{
    int i, j, q;
    memset(o, 0, sizeof *o);
    if (!(o->vert = malloc(((size_t)m->nindex + 1) * sizeof *o->vert)) || !(o->part = calloc(m->nparts + 1, sizeof *o->part))) { free(o->vert), o->vert = NULL; return 0; }
    for (i = 0; i < m->nparts; i++) {
        const wr2_mesh_part *p = &m->part[i]; const matter *t = &a[i]; car_part *d = &o->part[o->nparts]; int paint = body && t->textured >= 3 && t->tex[0]; float ca = cosf(t->angle), sa = sinf(t->angle);
        if (!p->count || !_strnicmp(p->node, plate_american(g_plate) ? "nplate_eu" : "nplate_us", 9)) continue;              /* both lie in the same place */
        memset(d, 0, sizeof *d), d->joint = joint && p->joint < m->njoints ? joint[p->joint] : 0, d->picture = t->tex[0] ? picture(dir, t->tex, paint ? coat : NULL, c, k, nk) : -1;
        for (j = 0; j < 3; j++) { float v = 2 * t->diffuse[j] + .7f * t->second[j]; d->colour[j] = paint ? 1 : v > 1 ? 1 : v; }       /* the game lights with 2 x */
        if (!body && tyre_part(t->tex)) d->surface = SURFACE_TYRE;
        else if (t->holes && (!t->tex[0] || (t->shine && t->diffuse[0] + t->diffuse[1] + t->diffuse[2] < .3f))) d->surface = SURFACE_GLASS, d->picture = -1, d->clear = t->through < .9f ? t->through : .9f;
        else if (t->holes && !t->shine) d->cut = 1, d->surface = SURFACE_GLOSS;
        else if (!paint && t->mirror > .24f && (!t->tex[0] || t->mirror > .35f)) { d->surface = SURFACE_LAMP, d->picture = -1; for (j = 0; j < 3; j++) d->colour[j] = .45f + .4f * d->colour[j]; }      /* chrome, mirrors */
        else d->surface = paint ? SURFACE_PAINT : t->shine & 5 ? t->tex[0] ? SURFACE_LAMP : SURFACE_PAINT : t->shine ? SURFACE_PAINT : body ? SURFACE_DULL : SURFACE_GLOSS;
        if (paint && d->surface == SURFACE_PAINT) d->scratch = picture(dir, "scratch", NULL, c, k, nk) + 1;
        if (body && t->textured >= 3) d->dirt = picture(dir, "dirt", NULL, c, k, nk) + 1;
        if (body && g_plate && t->textured && !_strnicmp(t->tex, "noplate", 7) && (q = plate(c, k, nk)) >= 0) d->picture = q, d->surface = SURFACE_GLOSS, d->colour[0] = d->colour[1] = d->colour[2] = 1;
        d->shader = t->textured >= 0 && t->textured <= 5 ? t->textured + 1 : 0;
        d->fresnel = t->reflect[0] + t->reflect[1] + t->reflect[2] == 0 ? 0 : t->shine & 8 ? t->reflect[0] : -1;
        memcpy(d->diffuse, t->diffuse, 12), memcpy(d->ambient, t->ambient, 12), memcpy(d->specular, t->specular, 12), memcpy(d->specular2, t->second, 12);
        for (j = 0; j < 3; j++) d->premix[j] = paint ? coat[j] : -1;
        d->special = body && t->textured != 1 && t->textured != 2 && t->shine & 1 && t->reflect[2] >= 8 / 255.f ? g_special : 0;      /* the original's choice of materials */
        d->skin = d->picture + 1;
        if (!d->skin && t->tex[0]) d->skin = picture(dir, t->tex, paint ? coat : NULL, c, k, nk) + 1;       /* glass and chrome: the simple look does without */
        d->first = o->nverts;
        for (j = 0; j < p->count; j++) {
            wr2_mesh_vertex *v = &o->vert[o->nverts++]; float x, y, l;
            *v = m->vert[m->index[p->first + j]], x = v->uv[0], y = v->uv[1];
            v->uv[0] = (x * ca + y * sa) * (t->scale[0] != 0 ? t->scale[0] : 1) + t->offset[0], v->uv[1] = (y * ca - x * sa) * (t->scale[1] != 0 ? t->scale[1] : 1) + t->offset[1];      /* 0x42e2a0: about the picture's corner */
            for (q = 0; j % 3 == 2 && q < 2; q++) if (t->folds >> q & 1 && (int)floorf((v->uv[q] + v[-1].uv[q] + v[-2].uv[q]) / 3) & 1) v->uv[q] *= -1, v[-1].uv[q] *= -1, v[-2].uv[q] *= -1;
            if ((l = sqrtf(v->normal[0] * v->normal[0] + v->normal[1] * v->normal[1] + v->normal[2] * v->normal[2])) > 1e-6f) for (q = 0; q < 3; q++) v->normal[q] /= l; else v->normal[1] = 1;
        }
        d->count = o->nverts - d->first, o->nparts++;
    }
    return 1;
}

int wr2_load_thing(const char *game, const char *name, car *c)
{
    static const float none[3]; char dir[400], path[600], *t; known k[32]; int nk = 0, j, n, ok = 0; wr2_mesh m; matter *a;
    memset(c, 0, sizeof *c), snprintf(dir, sizeof dir, "%s/stdstuff", game);
    if (strchr(name, '/')) j = (int)(strchr(name, '/') - name), snprintf(dir, sizeof dir, "%s/stdstuff/%.*s", game, j, name), name += j + 1;
    snprintf(path, sizeof path, "%s/%s.MTL", dir, name), t = (char *)wr2_load_file(path, &n);
    snprintf(path, sizeof path, "%s/%s.MOX", dir, name);
    if (!t || !wr2_load_model(path, &m)) { free(t); return 0; }
    if ((a = calloc(m.nparts + 1, sizeof *a))) {
        for (j = 0; j < m.nparts; j++) matter_of(t, m.part[j].mat, 0, &a[j]);
        ok = build(dir, &m, a, 0, none, c, k, &nk, NULL, &c->mesh[0]), c->nmeshes = 1;
            for (j = 0; ok && j < c->mesh[0].nparts; j++) c->mesh[0].part[j].shader = 0;       /* signs and such keep the simple look */
    }
    free(a), free(t), wr2_free_mesh(&m);
    if (!ok) car_free(c);
    return ok;
}
/* a car of the traffic: body and one wheel, which serves for all four; paint nothing of it is changed */
int wr2_load_street_car(const char *game, const char *name, const char *wheel, const wr2_car_data *d, car *c)
{
    static const float none[3]; char dir[400], path[600]; known k[32]; int nk = 0, i, j, n, ok = 1; const float lift = d->radius[0];
    memset(c, 0, sizeof *c), snprintf(dir, sizeof dir, "%s/Traffic/%s", game, name), snprintf(c->code, sizeof c->code, "%s", name), snprintf(c->title, sizeof c->title, "%.47s", d->title);
    for (i = 0; i < 2 && ok; i++) {
        wr2_mesh m; matter *a = NULL; char *t;
        snprintf(path, sizeof path, "%s/%s.MTL", dir, i ? wheel : name), t = (char *)wr2_load_file(path, &n);
        snprintf(path, sizeof path, "%s/%s.MOX", dir, i ? wheel : name);
        if (!t || !wr2_load_model(path, &m)) { free(t), ok = 0; break; }
        if ((ok = (a = calloc(m.nparts + 1, sizeof *a)) != NULL)) {
            for (j = 0; j < m.nparts; j++) matter_of(t, m.part[j].mat, 0, &a[j]);
            ok = build(dir, &m, a, !i, none, c, k, &nk, NULL, &c->mesh[i]), c->nmeshes = i + 1;
        }
        for (j = 0; ok && !i && j < c->mesh[0].nverts; j++) c->mesh[0].vert[j].pos[1] += lift;
        if (ok && !i) for (c->nspots = wr2_load_spots(path, c->spot, 40), j = 0; j < c->nspots; j++) c->spot[j].at[1] += lift, c->spot[j].part = -1;
        free(a), free(t), wr2_free_mesh(&m);
    }
    for (i = 0; i < 4; i++) c->wheel[i].mesh = 1, c->wheel[i].mirrored = i & 1, c->wheel[i].radius = lift, c->wheel[i].at[0] = (i & 1 ? 1 : -1) * d->half[i / 2], c->wheel[i].at[1] = lift, c->wheel[i].at[2] = d->z[i / 2];
    c->radius = lift, c->npaints = 1;
    if (!ok) car_free(c);
    return ok;
}
static void joints(const wr2_mesh *m, car *c, int *of)   /* what can swing; what is fixed to such a part goes with it */
{
    int i, k, n;
    for (i = 0; i < m->njoints; i++) {                   /* parents come first */
        const wr2_joint *q = &m->joint[i]; car_joint *j = &c->joint[c->njoints]; const int up = q->up >= 0 ? of[q->up] : 0;
        of[i] = up;
        if ((q->type != 1 && q->type != 3) || c->njoints == CAR_JOINTS) continue;
        memset(j, 0, sizeof *j), j->up = up - 1, j->lid = q->type == 1, j->stiff = q->flags & 1, j->keeps = (q->flags & 2) != 0, j->radius = q->radius, memcpy(j->axis, q->axis, sizeof j->axis), memcpy(j->at, q->at, 12);
        for (k = 0; k < 3; k++) for (j->lo[k] = fminf(q->turn[k][0], q->turn[k][1]), j->hi[k] = fmaxf(q->turn[k][0], q->turn[k][1]), n = 0; n < 3; n++) j->arm[k] += q->axis[n][k] * q->centre[n];
        { const float lo = j->lo[2]; j->lo[2] = -j->hi[2], j->hi[2] = -lo; }
        of[i] = ++c->njoints;
    }
}
static void boxes(car *c, float lift)
{
    int i, j, k; const car_mesh *m = &c->mesh[0];
    for (j = 0; j < c->njoints; j++) for (c->joint[j].at[1] += lift, k = 0; k < 3; k++) c->joint[j].box[0][k] = 1e9f, c->joint[j].box[1][k] = -1e9f;
    for (i = 0; i < m->nparts; i++) if (m->part[i].joint) for (j = m->part[i].first; j < m->part[i].first + m->part[i].count; j++) for (k = 0; k < 3; k++) {
        float (*b)[3] = c->joint[m->part[i].joint - 1].box; const float x = m->vert[j].pos[k]; b[0][k] = fminf(b[0][k], x), b[1][k] = fmaxf(b[1][k], x);
    }
}
/* The driver: the body in three poses of the same corners, the head on its own. Nothing of it has to be there */
static void people(const char *game, const wr2_car_data *f, float lift, car *c)
{
    char dir[400], path[600]; known k[32]; int nk = 0, i, j, n; wr2_mesh m; matter *a; char *t; car_mesh other;
    { char folder[32]; snprintf(dir, sizeof dir, "%s/Autos/%s/Driver", game, wr2_car_folder(c->code, folder)); }
    for (i = 0; i < 4; i++) {
        const char *const what = i == 3 ? "hd01" : "dr01"; car_mesh *to = i == 3 ? &c->mesh[CAR_HEAD] : i ? &other : &c->mesh[CAR_DRIVER];
        if (i == 3 && f->head[0] == 0 && f->head[1] == 0) break;                     /* nobody knows where */
        snprintf(path, sizeof path, i == 3 ? "%s/%s_%s.mtl" : "%s/%s_%s_1.mtl", dir, c->code, what);
        if (!(t = (char *)wr2_load_file(path, &n))) break;
        if (i == 3) snprintf(path, sizeof path, "%s/%s_%s.mox", dir, c->code, what); else snprintf(path, sizeof path, "%s/%s_%s_%d.mox", dir, c->code, what, i + 1);
        if (!wr2_load_model(path, &m)) { free(t); break; }
        if ((a = calloc(m.nparts + 1, sizeof *a))) {
            for (j = 0; j < m.nparts; j++) matter_of(t, m.part[j].mat, 0, &a[j]);
            if (build(dir, &m, a, 1, NULL, c, k, &nk, NULL, to)) {
                for (j = 0; j < to->nparts; j++) if (to->part[j].surface != SURFACE_GLASS) to->part[j].surface = i == 3 && !a[j].tex[0] ? SURFACE_GLOSS : SURFACE_DULL;
                for (j = 0; j < to->nverts; j++) { float *p = to->vert[j].pos; if (i == 3) p[0] += f->head[0], p[1] += f->head[1], p[2] += f->head[2]; p[1] += lift; }
                if (i == 1 || i == 2) { if (other.nverts == c->mesh[CAR_DRIVER].nverts) c->hold[i - 1] = other.vert; else free(other.vert); free(other.part); }
            }
        }
        free(a), free(t), wr2_free_mesh(&m);
    }
    if (!c->hold[0] || !c->hold[1]) for (i = 0; i < 2; i++) free(c->hold[i]), c->hold[i] = NULL;
}
int wr2_load_car(const char *game, const char *code, int paint, car *c, char *why, int nwhy)
{
    static const char *const side[] = {"", "_r_vl", "_r_vr", "_r_hl", "_r_hr"}; wr2_car_data f; char dir[400], path[600]; known k[32]; int nk = 0, i, j, n, ok = 1, special = 0; uint8_t shade[3] = {0}; float coat[3] = {.5f, .5f, .5f}, lift; int *of = NULL; char folder[32];
    memset(c, 0, sizeof *c), g_plate_game = game;
    if (!code[0] || strlen(code) >= sizeof c->code || strpbrk(code, "/\\:.")) { snprintf(why, nwhy, "no car %s", code); return 0; }
    if (!wr2_car_facts(game, code, &f, why, nwhy)) return 0;
    snprintf(dir, sizeof dir, "%s/Autos/%s", game, wr2_car_folder(code, folder)), snprintf(c->code, sizeof c->code, "%s", code), snprintf(c->title, sizeof c->title, "%.47s", f.title);
    memcpy(c->eye, f.eye, sizeof c->eye), c->eyes = f.eyes;
    if (c->eye[0] == 0 && c->eye[2] == 0 && f.head[1] != 0) c->eye[0] = f.head[0], c->eye[1] = f.head[1] + 1, c->eye[2] = f.head[2] + 1.5f;      /* ours: no camera of its own, but its driver has a head */
    c->radius = f.radius[0], lift = (f.radius[0] + f.radius[1]) / 2 - f.wheel_y;
    for (i = 0; i < 5 && ok; i++) {
        wr2_mesh m; matter *a; char *t = NULL, wheel[600]; int there = 0;
        if (i && g_rims[0]) {                            /* others than its own: with their own tyres */
            snprintf(wheel, sizeof wheel, "%s/3DFelgen/%s", game, g_rims), snprintf(path, sizeof path, "%s/%s%s.mtl", wheel, g_rims, side[i]), t = (char *)wr2_load_file(path, &n);
            snprintf(path, sizeof path, "%s/%s%s.mox", wheel, g_rims, side[i]), there = t && wr2_load_model(path, &m);
            if (i == 1) nk = 0;                          /* the same names for other pictures */
            if (!there) free(t), t = NULL;
        }
        if (!there) snprintf(wheel, sizeof wheel, "%s", dir), snprintf(path, sizeof path, "%s/%s%s.mtl", dir, folder, side[i]), t = (char *)wr2_load_file(path, &n), snprintf(path, sizeof path, "%s/%s%s.mox", dir, folder, side[i]), there = t && wr2_load_model(path, &m);
        if (!there) { snprintf(why, nwhy, "%s or its .mtl is missing or damaged", path), free(t), ok = 0; break; }
        if (!i) {      /* the menu's strip has 18: the 15 columns of the .mtl, then three special paints, which take column 6 */
            static const char *const table[3] = {"LiquidSilver", "DaytonaP", "AvusGalaxy"};
            c->npaints = paints(t) > 1 ? 18 : 1, paint = (paint % c->npaints + c->npaints) % c->npaints, g_special = 0;
            if (paint >= 15) {
                char at[600]; uint8_t mean[3] = {128, 128, 128}; snprintf(at, sizeof at, "%s/stdstuff/%s.ptx", game, table[paint - 15]), paint = 6;
                if (wr2_load_picture(at, &c->picture[c->npictures])) wr2_mean_colour(&c->picture[c->npictures], mean), g_special = ++c->npictures, memcpy(shade, mean, 3), special = 1;
            }
        }
        if (!(a = calloc(m.nparts + 1, sizeof *a))) ok = 0;
        for (j = 0; ok && j < m.nparts; j++) {
            matter_of(t, m.part[j].mat, i ? 0 : paint, &a[j]);
            if (!i && a[j].textured >= 3 && a[j].tex[0] && nk == 0 && coat[0] == .5f) { int q; for (q = 0; q < 3; q++) { float v = 2 * a[j].diffuse[q] + .7f * a[j].second[q]; coat[q] = v > .95f ? .95f : v; } }
        }
        if (ok && i) fit_wheel(&m, a, f.radius[i > 2], f.width[i > 2], f.rim[i > 2]);
        if (ok && !i && (of = calloc(m.njoints + 1, sizeof *of))) joints(&m, c, of);
        if (ok) ok = build(wheel, &m, a, !i, coat, c, k, &nk, i ? NULL : of, &c->mesh[i]), c->nmeshes = i + 1;
        if (!ok) snprintf(why, nwhy, "no memory for the car");
        for (j = 0; ok && !i && j < c->mesh[0].nverts; j++) c->mesh[0].vert[j].pos[1] += lift;
        if (ok && !i) boxes(c, lift);
        if (ok && !i) for (memcpy(c->paint, coat, 12), special ? c->paint[0] = shade[0] / 255.f, c->paint[1] = shade[1] / 255.f, c->paint[2] = shade[2] / 255.f : 0, c->max_revs = f.max_revs, c->nspots = wr2_load_spots(path, c->spot, CAR_SPOTS), j = 0; j < c->nspots; j++) c->spot[j].at[1] += lift, c->spot[j].part = of && c->spot[j].part >= 0 && c->spot[j].part < m.njoints ? of[c->spot[j].part] - 1 : -1;
        free(a), free(t), free(of), of = NULL, wr2_free_mesh(&m);
    }
    g_special = 0;      /* for this car alone: what is built next is no paint of its own */
    if (ok && g_driver) people(game, &f, lift, c);
    c->eye[1] += lift, c->eye[3] += lift, c->eye[5] += lift, c->eye[7] += lift;
    for (i = 0; i < 4; i++) c->wheel[i].mesh = i + 1, c->wheel[i].radius = f.radius[i / 2], c->wheel[i].at[0] = (i & 1 ? 1 : -1) * f.half[i / 2], c->wheel[i].at[1] = f.radius[i / 2] - f.out, c->wheel[i].at[2] = f.z[i / 2];
    if (!ok) car_free(c);
    return ok;
}
