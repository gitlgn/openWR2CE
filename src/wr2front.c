/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see wr2front.h. Formats: docs/formats.md, "The menu". */
#define _CRT_SECURE_NO_WARNINGS
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include "wr2.h"
#include "wr2front.h"
#include "wr2table.h"
const char *const front_scenery[7] = {"", "Italien", "Egypten", "Hawaii", "Miami", "Testcenter", "HHeimRing"};
#define ROWS 1300

static int by_number(const void *a, const void *b) { const front_track *x = a, *y = b; return x->scenery != y->scenery ? x->scenery - y->scenery : !x->way != !y->way ? !x->way ? -1 : 1 : x->number - y->number; }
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

/* a text's number: "[944]" */
static int text_no(span s) { int i, n = 0; if (s.n < 3 || s.n > 6 || s.b[0] != '[') return 0; for (i = 1; i < s.n && s.b[i] >= '0' && s.b[i] <= '9'; i++) n = 10 * n + s.b[i] - '0'; return n < FRONT_TEXTS ? n : 0; }
typedef struct { const char *name; size_t at; int text; } column;
static int rows(span table, const column *c, int n, void *to, size_t size, int room, span *a, float *v)
{
    int i, k, m, all = 0;
    for (; n--; c++) for (m = cells(table, c->name, c->text ? a : NULL, c->text ? NULL : v, room), all = m > all ? m : all, i = 0; i < m; i++) k = c->text ? text_no(a[i]) : (int)v[i], memcpy((char *)to + i * size + c->at, &k, sizeof k);
    return all;
}
/* the car of a row in CarsDB, by the folder's name; "" = none */
static void car_code(span cars, span shapes, int id, char *to, int size)
{
    float shape; span s; int k;
    to[0] = 0;
    if (id > 0 && (k = row_of(cars, "Index", (float)id)) >= 0 && cell(cars, "_3DCarID", k, &shape, NULL) && (k = row_of(shapes, "Index", shape)) >= 0 && cell(shapes, "EngineName", k, NULL, &s) && s.n > 0 && s.n < size) {
        int i, n; float other;
        for (utf8(to, size, s), n = (int)strlen(to), k = row_of(cars, "Index", (float)id), i = 1; i < k && n < size - 1; i++) if (cell(cars, "_3DCarID", i, &other, NULL) && other == shape) to[n++] = '+', to[n] = 0;     /* not the first car with that body: wr2_car_folder */
    }
}
static void career_tables(span all, span cars, span shapes, wr2_front *f, span *a, float *v)
{
#define M(name, field, text) {name, offsetof(front_mission, field), text}
#define R(name, field, text) {name, offsetof(front_race, field), text}
    static const column of_mission[] = {M("MissionName", name, 1), M("Score", points, 0), M("NumRaces", races, 0), M("ReleaseMission", after, 0), M("EventCode", event, 0), M("DefCash", cash, 0), M("InitCShip", series, 0), M("RefTextFailed", failed, 1), M("RefTextGold", gold, 1), M("RefTextSilber", silver, 1), M("RefTextBronze", bronze, 1), M("ResultType", result, 0)};
    static const column of_race[] = {R("HeadlineTextID", headline, 1), R("MissionTextID", text, 1), R("RefTextSuccess", success, 1), R("RefTextFailed", failed, 1), R("MissionIndex", mission, 0), R("MissionRaceOrder", order, 0), R("NumLaps", laps, 0), R("NumDrivers", cars, 0), R("StartPosPlayer", start, 0), R("LeadTime", lead, 0), R("LeadMetre", lead_metres, 0), R("LeadPositions", lead_from, 0), R("RaceMode", mode, 0),
        R("MinPlacement", place, 0), R("AverageSpeed", average, 0), R("Drifts", drifts, 0), R("Nitro", nitro, 0), R("Traffic", traffic, 0), R("FinishLeadTime", ahead, 0), R("MaxCarDamage", damage, 0), R("RaceTimeTotal", total, 0), R("MaxLapTime", lap, 0), R("TopSpeed", fast, 0), R("TopSpeedNum", fast_times, 0), R("OppStrength", strength, 0), R("EventCode", event, 0), R("InitCode", init, 0), R("BonusIndex", bonus_row, 0), R("InitOppCars", same, 0)};
    static const char *const other[] = {"OppCar1", "OppCar2", "OppCar3", "OppCar4", "OppCar5"};
    span x, tracks; int i, k, n; float w[4]; int bad;
    if (!piece(all, "NDTBVAEn", "MissionsDB", &x)) return;
    f->nmissions = rows(x, of_mission, (int)(sizeof of_mission / sizeof *of_mission), f->mission, sizeof *f->mission, FRONT_MISSIONS, a, v);
    if (!piece(all, "NDTBVAEn", "MissionRacesDB", &x) || !piece(all, "NDTBVAEn", "TracksDB", &tracks)) { f->nmissions = 0; return; }
    f->nraces = rows(x, of_race, (int)(sizeof of_race / sizeof *of_race), f->race, sizeof *f->race, FRONT_RACES, a, v);
    for (n = cells(x, "PlayerCarID", NULL, v, FRONT_RACES), i = 1; i < n; i++) car_code(cars, shapes, (int)v[i], f->race[i].car, sizeof f->race[i].car);
    for (k = 0; k < 5; k++) for (n = cells(x, other[k], NULL, v, FRONT_RACES), i = 1; i < n; i++) if (v[i] > 0) car_code(cars, shapes, (int)v[i], f->race[i].other[k], sizeof f->race[i].other[k]);
    for (n = cells(x, "TrackID", NULL, v, FRONT_RACES), i = 1; i < f->nraces; i++) {
        front_race *r = &f->race[i]; static const char *const want[] = {"SceneryID", "TrackNo", "mDistance", "FlagWaypoint"}; float gold;
        for (bad = i >= n, k = 0; k < 4 && !bad; k++) bad = !cell(tracks, want[k], (int)v[i], &w[k], NULL);
        if (bad || w[0] < 1 || w[0] > 6 || w[1] < 1 || w[1] > 32 || !r->car[0] || r->laps < 1 || r->laps > 99) { r->laps = r->mission = 0; continue; }
        r->scenery = (int)w[0], r->number = (int)w[1], r->metres = (int)w[2], r->open = w[3] != 0;
        if (r->mode >= 3 && r->mode <= 5 && cell(tracks, "TimeTotal", (int)v[i], &gold, NULL) && gold > 0 && gold < 36000) f->gold[i] = (int)gold;
    }
}

int wr2_load_front(const char *game, wr2_front *f)
{
    static const char *const names[] = {"", "English", "", "Deutsch", "French", "Spanish", "Italian"};
    char path[600]; uint8_t *b, *script = NULL, *t; int n, i, k, m, lang = 1, ok = 0; span all, x, cars, shapes, motors, *a, *e; float *v;
    memset(f, 0, sizeof *f);
    for (i = 0; i < FRONT_TEXTS; i++) f->text[i] = (char *)"";
    snprintf(path, sizeof path, "%s/WR2-Configs/Language/Language.wr2", game);
    if ((t = wr2_load_file(path, &n))) { all.b = t, all.n = n; float w[2]; if (piece(all, "NDTBVAEn", "Language", &x) && cells(x, "Language", NULL, w, 2) == 2 && w[1] >= 1 && w[1] <= 6 && w[1] != 2) lang = (int)w[1]; free(t); }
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
    n = cells(x, "SceneryID", NULL, V(0), ROWS), cells(x, "TrackNo", NULL, V(1), ROWS), cells(x, "mDistance", NULL, V(2), ROWS), cells(x, "FlagWaypoint", NULL, V(3), ROWS), cells(x, "Direction", NULL, V(4), ROWS), cells(x, "TrackType", NULL, V(5), ROWS), memset(a, 0, ROWS * sizeof *a), cells(x, "TrackMaps", a, NULL, ROWS);
    for (i = 1; i < n && f->ntracks < 256 /* the rest is for the other game */; i++) if (V(0)[i] >= 1 && V(0)[i] <= 6 && V(1)[i] >= 1 && V(1)[i] <= 32 && !V(3)[i]) {
        front_track *r = &f->track[f->ntracks++];
        r->scenery = (int)V(0)[i], r->number = (int)V(1)[i], r->metres = (int)V(2)[i], r->direction = (int)V(4)[i], r->kind = (int)V(5)[i], picture_of((char *)script, a[i], r->map, sizeof r->map);
    }
    qsort(f->track, f->ntracks, sizeof *f->track, by_number);                 /* 17 .. 32 = 1 .. 16 the other way round, far behind in the table */
    if (!piece(all, "NDTBVAEn", "CarsDB", &cars) || !piece(all, "NDTBVAEn", "_3DCarsDB", &shapes) || !piece(all, "NDTBVAEn", "MotorenDB", &motors)) goto out;
    career_tables(all, cars, shapes, f, a, v);
    for (i = 1; i < f->nraces && f->ntracks < 256 /* the rest is for the other game */; i++) if (f->race[i].open && f->race[i].laps > 0) {      /* ours: the career's ways of gates can be driven alone too */
        const front_race *q = &f->race[i]; front_track *r = &f->track[f->ntracks];
        for (k = 0; k < f->ntracks && !(f->track[k].way && f->track[k].scenery == q->scenery && f->track[k].number == q->number); k++) ;
        if (k == f->ntracks) memset(r, 0, sizeof *r), r->scenery = q->scenery, r->number = q->number, r->metres = q->metres, r->way = i, f->ntracks++;
    }
    qsort(f->track, f->ntracks, sizeof *f->track, by_number);
    {
        static const char *const want[] = {"LeistungKW", "LeistungPS", "Hubraum", "LeistungbeiUmin", "max_Drehmoment", "max_Drehmoment_beiUmin"}; span code; float shape[ROWS]; int nmotors = cells(motors, "Index", NULL, V(5), ROWS), nshapes = cells(shapes, "Index", NULL, shape, ROWS), j; span *maker = a;
        n = cells(cars, "_3DCarID", NULL, V(0), ROWS), cells(cars, "MotorID", NULL, V(1), ROWS), cells(cars, "kmhTopSpeed", NULL, V(2), ROWS), cells(cars, "Leergewicht_KG", NULL, V(3), ROWS), cells(cars, "Beschleunigung0100", NULL, V(4), ROWS);
        memset(a, 0, ROWS * sizeof *a), memset(e, 0, ROWS * sizeof *e), cells(cars, "HerstellerName", maker, NULL, ROWS), cells(cars, "CarName", e, NULL, ROWS);
        for (i = 1; i < n && f->ncars < 160; i++) {
            front_car *c = &f->car[f->ncars]; const int s = row(shape, nshapes, V(0)[i]), g = row(V(5), nmotors, V(1)[i]);
            if (!V(0)[i] || s < 0 || !cell(shapes, "EngineName", s, NULL, &code) || code.n < 1 || code.n > 30) continue;
            memset(c, 0, sizeof *c), utf8(c->code, sizeof c->code, code), snprintf(path, sizeof path, "%s/Autos/%s/%s_colli.cob", game, c->code, c->code);
            if (!(t = wr2_load_file(path, &k))) continue;
            for (free(t), k = (int)strlen(c->code), j = 0; j < i && k < 31; j++) if (V(0)[j] == V(0)[i]) c->code[k++] = '+', c->code[k] = 0;
            utf8(c->maker, sizeof c->maker, maker[i]), utf8(c->title, sizeof c->title, e[i]), c->top = (int)V(2)[i], c->kg = (int)V(3)[i], c->to_100 = V(4)[i];
            for (j = 0; j < 6; j++) { int *const to[] = {&c->kw, &c->hp, &c->ccm, &c->power_at, &c->torque, &c->torque_at}; float w; char num[24]; if (g < 0) break; if (cell(motors, want[j], g, &w, NULL)) *to[j] = (int)w; else if (cell(motors, want[j], g, NULL, &code)) utf8(num, sizeof num, code), *to[j] = whole(num); }
            { float w; if (cell(cars, "Score", i, &w, NULL) && w > 0 && w < 1e7f) c->score = (int)w; }
            f->ncars++;
        }
    }
    qsort(f->car, f->ncars, sizeof *f->car, by_name), ok = f->ncars && f->ntracks;
out:
    free(b), free(script), free(a), free(e), free(v);
    return ok;
}
int wr2_load_drivers(const char *game, front_driver *d, int room)
{
    char path[600]; uint8_t *b; int n, i, got = 0; span all, x, *a, *e; float *v;
    snprintf(path, sizeof path, "%s/FrontEnd/WR2.ds", game);
    if (!(b = wr2_load_file(path, &n))) return 0;
    all.b = b, all.n = n, a = calloc(ROWS, sizeof *a), e = calloc(ROWS, sizeof *e), v = calloc(2 * ROWS, sizeof *v);
    if (a && e && v && piece(all, "NDTBVAEn", "DriversDB", &x)) {
        n = cells(x, "Name", a, NULL, ROWS), cells(x, "PlateText", e, NULL, ROWS), cells(x, "ColorID", NULL, v, ROWS), cells(x, "PlateID", NULL, v + ROWS, ROWS);
        for (i = 1; i < n && got < room; i++) {
            front_driver *w = &d[got]; const float id = v[ROWS + i];
            if (a[i].n < 1 || a[i].n > 20 || !(id >= 1 && id <= 12)) continue;
            memset(w, 0, sizeof *w), utf8(w->name, sizeof w->name, a[i]), w->plate = (int)id, w->colour = v[i] >= 0 && v[i] < 99 ? (int)v[i] : 0, got++;
            if (e[i].n > 0 && e[i].n < (int)sizeof w->plate_text) utf8(w->plate_text, sizeof w->plate_text, e[i]);
        }
    }
    free(b), free(a), free(e), free(v);
    return got;
}
