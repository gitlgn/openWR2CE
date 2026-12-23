/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see wr2front.h. Formats: docs/formats.md, "The menu". */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include "wr2.h"
#include "wr2front.h"
#include "wr2table.h"
const char *const front_scenery[7] = {"", "Italien", "Egypten", "Hawaii", "Miami", "Testcenter", "HHeimRing"};
#define ROWS 1300

static int by_number(const void *a, const void *b) { const front_track *x = a, *y = b; return x->scenery != y->scenery ? x->scenery - y->scenery : x->number - y->number; }
static int by_name(const void *a, const void *b) { const front_car *x = a, *y = b; int k = strcmp(x->maker, y->maker); return k ? k : strcmp(x->title, y->title); }
/* the picture of a name in the menu's script: "Bitmap <name>", then Pfad( ".\\TrackMaps\\Italy01.tga" ) */
static void picture_of(const char *script, span name, char *to, int size)
{
    char find[48]; const char *p, *q; int n = 0;
    to[0] = 0;
    if (!script || name.n < 1 || name.n > 30) return;
    snprintf(find, sizeof find, "Bitmap %.*s", name.n, (const char *)name.b);
    for (p = script; (p = strstr(p, find)); p++) if ((unsigned char)p[strlen(find)] <= ' ') break;
    if (!p || !(p = strstr(p, "Pfad( \"")) || !(q = strchr(p + 7, '"'))) return;
    for (p += 7, p += *p == '.'; p < q && n < size - 1; p++) if (*p != '\\') to[n++] = *p; else if (n && to[n - 1] != '/') to[n++] = '/';
    to[n] = 0;
}
static int whole(const char *t) { int n = 0; for (; *t && n < 1000000; t++) if (*t >= '0' && *t <= '9') n = 10 * n + *t - '0'; else if (*t != '.') break; return n; }      /* "5.461" */
static int row(const float *index, int n, float value) { int i; for (i = 0; i < n; i++) if (index[i] == value) return i; return -1; }

int wr2_load_front(const char *game, wr2_front *f)
{
    static const char *const names[] = {"", "", "Deutsch", "English", "French", "Spanish", "Italian"};
    char path[600]; uint8_t *b, *script = NULL, *t; int n, i, k, m, lang = 3, ok = 0; span all, x, cars, shapes, motors, *a, *e; float *v;
    memset(f, 0, sizeof *f);
    for (i = 0; i < FRONT_TEXTS; i++) f->text[i] = (char *)"";
    snprintf(path, sizeof path, "%s/WR2-Configs/Language/Language.wr2", game);
    if ((t = wr2_load_file(path, &n))) { all.b = t, all.n = n; float w[2]; if (piece(all, "NDTBVAEn", "Language", &x) && cells(x, "Language", NULL, w, 2) == 2 && w[1] >= 2 && w[1] <= 6) lang = (int)w[1]; free(t); }
    snprintf(path, sizeof path, "%s/FrontEnd/WR2.ds", game);
    if (!(b = wr2_load_file(path, &n))) return 0;
    all.b = b, all.n = n, a = calloc(ROWS, sizeof *a), e = calloc(ROWS, sizeof *e), v = calloc(16 * ROWS, sizeof *v);
    if (!a || !e || !v || !piece(all, "NDTBVAEn", "Texte", &x)) goto out;
    n = cells(x, names[lang], a, NULL, ROWS), m = cells(x, "English", e, NULL, ROWS);
    for (i = 0; i < n && i < m; i++) {
        const span *s = a[i].n < 1 || (a[i].n > 2 && !memcmp(a[i].b, "---", 3)) ? &e[i] : &a[i];             /* "---leer---" = not translated */
        if (s->n > 0 && (f->text[i] = malloc((size_t)s->n * 2 + 4))) utf8(f->text[i], s->n * 2 + 4, *s); else f->text[i] = (char *)"";
    }
    snprintf(path, sizeof path, "%s/FrontEnd/runtime.fxp", game), script = wr2_load_file(path, &n);
    if (!piece(all, "NDTBVAEn", "TracksDB", &x)) goto out;
#define V(i) (v + (i) * ROWS)
    n = cells(x, "SceneryID", NULL, V(0), ROWS), cells(x, "TrackNo", NULL, V(1), ROWS), cells(x, "mDistance", NULL, V(2), ROWS), cells(x, "FlagWaypoint", NULL, V(3), ROWS), cells(x, "Direction", NULL, V(4), ROWS), memset(a, 0, ROWS * sizeof *a), cells(x, "TrackMaps", a, NULL, ROWS);
    for (i = 1; i < n && f->ntracks < 256; i++) if (V(0)[i] >= 1 && V(0)[i] <= 6 && V(1)[i] >= 1 && V(1)[i] <= 32 && !V(3)[i]) {
        front_track *r = &f->track[f->ntracks++];
        r->scenery = (int)V(0)[i], r->number = (int)V(1)[i], r->metres = (int)V(2)[i], r->direction = (int)V(4)[i], picture_of((char *)script, a[i], r->map, sizeof r->map);
    }
    qsort(f->track, f->ntracks, sizeof *f->track, by_number);                 /* 17 .. 32 = 1 .. 16 the other way round, far behind in the table */
    if (!piece(all, "NDTBVAEn", "CarsDB", &cars) || !piece(all, "NDTBVAEn", "_3DCarsDB", &shapes) || !piece(all, "NDTBVAEn", "MotorenDB", &motors)) goto out;
    {
        static const char *const want[] = {"LeistungKW", "LeistungPS", "Hubraum", "LeistungbeiUmin", "max_Drehmoment", "max_Drehmoment_beiUmin"}; span code; float shape[ROWS]; int nmotors = cells(motors, "Index", NULL, V(5), ROWS), nshapes = cells(shapes, "Index", NULL, shape, ROWS), j; span *maker = a;
        n = cells(cars, "_3DCarID", NULL, V(0), ROWS), cells(cars, "MotorID", NULL, V(1), ROWS), cells(cars, "kmhTopSpeed", NULL, V(2), ROWS), cells(cars, "Leergewicht_KG", NULL, V(3), ROWS), cells(cars, "Beschleunigung0100", NULL, V(4), ROWS);
        memset(a, 0, ROWS * sizeof *a), memset(e, 0, ROWS * sizeof *e), cells(cars, "HerstellerName", maker, NULL, ROWS), cells(cars, "CarName", e, NULL, ROWS);
        for (i = 1; i < n && f->ncars < 160; i++) {
            front_car *c = &f->car[f->ncars]; const int s = row(shape, nshapes, V(0)[i]), g = row(V(5), nmotors, V(1)[i]);
            if (!V(0)[i] || row(V(0), i, V(0)[i]) >= 0 || s < 0 || !cell(shapes, "EngineName", s, NULL, &code) || code.n < 1 || code.n > 30) continue;
            memset(c, 0, sizeof *c), utf8(c->code, sizeof c->code, code), snprintf(path, sizeof path, "%s/Autos/%s/%s_colli.cob", game, c->code, c->code);
            if (!(t = wr2_load_file(path, &k))) continue;
            free(t), utf8(c->maker, sizeof c->maker, maker[i]), utf8(c->title, sizeof c->title, e[i]), c->top = (int)V(2)[i], c->kg = (int)V(3)[i], c->to_100 = V(4)[i];
            for (j = 0; j < 6; j++) { int *const to[] = {&c->kw, &c->hp, &c->ccm, &c->power_at, &c->torque, &c->torque_at}; float w; char num[24]; if (g < 0) break; if (cell(motors, want[j], g, &w, NULL)) *to[j] = (int)w; else if (cell(motors, want[j], g, NULL, &code)) utf8(num, sizeof num, code), *to[j] = whole(num); }
            f->ncars++;
        }
    }
    qsort(f->car, f->ncars, sizeof *f->car, by_name), ok = f->ncars && f->ntracks;
out:
    free(b), free(script), free(a), free(e), free(v);
    return ok;
}
