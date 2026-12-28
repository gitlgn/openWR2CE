/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see film.h */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "film.h"
#include "weather.h"
#define FILM_VERSION 6                                   /* 3: see film_rolls, before 5: see film_old, before 6: film_loose */
#define FILM_OLDEST 3                                    /* older ones cannot be played: the cars had no traction control then and went another way */
static struct { film_start from; film_step *step; int n, room, stopped, rolls, old, loose; } g;
enum { HAND = 1, NITRO = 2, BY_HAND = 4 /* two bits */, UP = 16, DOWN = 32, RESET = 64 };
enum { AID = 1 /* two bits */, LOOSE = 4, PLUS = 8, HORN = 16, FLASH = 32, SIGNS = 64 /* two bits */ };

static campaign_race g_race;
void film_race_is(const campaign_race *r) { g_race = *r; }
const campaign_race *film_race(void) { return &g_race; }
void film_begin(const film_start *s) { g.from = *s, g.n = g.stopped = g.rolls = g.old = g.loose = 0; }
void film_stop(void) { g.stopped = 1; }
int  film_length(void) { return g.n; }
int  film_rolls(void) { return g.rolls; }
int  film_old(void) { return g.old; }
int  film_loose(void) { return g.loose; }
int  film_whole(void) { return !g.stopped; }
const film_start *film_from(void) { return &g.from; }
static int16_t rounded(float x) { x = x < -1 ? -1 : x > 1 ? 1 : x; return (int16_t)lrintf(x * 32767); }
static int sevenths(const drive_input *in) { return in->pedal < 0 && in->gas > 0 ? in->gas >= 1 ? 7 : (int)(in->gas * 7 + .5f) : 0; }
void film_round(drive_input *in) { in->steer = rounded(in->steer) / 32767.f, in->pedal = rounded(in->pedal) / 32767.f, in->gas = sevenths(in) / 7.f; }
void film_add(const drive_input *in, int ease, int strength, int damage, uint8_t check)
{
    film_step *s;
    if (g.stopped || g.n >= FILM_MOST) { g.stopped = 1; return; }
    if (g.n >= g.room) { film_step *q = realloc(g.step, (size_t)(g.room + 7200) * sizeof *q); if (!q) { g.stopped = 1; return; } g.step = q, g.room += 7200; }
    s = &g.step[g.n++], s->steer = rounded(in->steer), s->pedal = rounded(in->pedal), s->check = check;
    s->flags = (uint8_t)((in->handbrake ? HAND : 0) | (in->nitro ? NITRO : 0) | (in->by_hand & 3) * BY_HAND | (in->shift > 0 ? UP : in->shift < 0 ? DOWN : 0) | (in->reset ? RESET : 0));
    s->aids = (uint8_t)((in->aid & 3) * AID | (in->loose ? LOOSE : 0) | (in->plus ? PLUS : 0) | (in->horn ? HORN : 0) | (in->flash ? FLASH : 0) | (in->signs & 3) * SIGNS), s->arms = (uint8_t)((in->fire ? 1 : 0) | (in->arm > 0 ? 2 : in->arm < 0 ? 4 : 0) | (in->hand & 3) << 3 | sevenths(in) << 5);
    s->ease = (uint8_t)((ease & 127) | (damage & 1) << 7), s->strength = (uint8_t)((strength & 127) | (damage & 2) << 6);
}
int film_get(int step, drive_input *in, int *ease, int *strength, int *damage, uint8_t *check)
{
    const film_step *s = g.step + step;
    if (step < 0 || step >= g.n) return 0;
    memset(in, 0, sizeof *in), in->steer = s->steer / 32767.f, in->pedal = s->pedal / 32767.f, in->handbrake = (s->flags & HAND) != 0, in->nitro = (s->flags & NITRO) != 0, in->by_hand = s->flags / BY_HAND & 3, in->by_hand = in->by_hand > 2 ? 2 : in->by_hand;
    in->shift = s->flags & UP ? 1 : s->flags & DOWN ? -1 : 0, in->reset = (s->flags & RESET) != 0;
    in->aid = (s->aids & 3) > 2 ? 2 : s->aids & 3, in->loose = (s->aids & LOOSE) != 0, in->plus = (s->aids & PLUS) != 0, in->horn = (s->aids & HORN) != 0, in->flash = (s->aids & FLASH) != 0, in->signs = s->aids / SIGNS & 3, in->fire = s->arms & 1, in->arm = s->arms & 2 ? 1 : s->arms & 4 ? -1 : 0, in->hand = s->arms >> 3 & 3, in->gas = (s->arms >> 5) / 7.f;
    *ease = s->ease & 127, *strength = s->strength & 127, *damage = s->ease >> 7 | (s->strength >> 7) << 1, *check = s->check;
    if (*ease > 100) *ease = 100;
    if (*strength > 100) *strength = 100;
    if (*damage > 2) *damage = 2;
    return 1;
}
uint8_t film_check(uint8_t c, const drive_pose *p) { uint32_t b[4], h = c; int i; memcpy(b, p->pos, 12), memcpy(b + 3, &p->speed, 4); for (i = 0; i < 4; i++) h = (h ^ b[i]) * 16777619u; return (uint8_t)(h ^ h >> 8 ^ h >> 16 ^ h >> 24); }

/* "WR2F", version, how long the start is, the start, how many steps, the steps */
int film_save(const char *path)
{
    const int32_t head[3] = {0x46325257, g.rolls ? 3 : g.old ? 4 : g.loose ? 5 : FILM_VERSION, (int32_t)sizeof g.from}, n = g.n; FILE *f = g.n ? fopen(path, "wb") : NULL; int ok;
    if (!f) return 0;
    ok = fwrite(head, sizeof head, 1, f) == 1 && fwrite(&g.from, sizeof g.from, 1, f) == 1 && fwrite(&n, 4, 1, f) == 1 && fwrite(g.step, sizeof *g.step, (size_t)n, f) == (size_t)n;
    if (g.from.on == 3) { const int32_t size = sizeof g_race; ok = ok && fwrite(&size, 4, 1, f) == 1 && fwrite(&g_race, sizeof g_race, 1, f) == 1; }
    if (fclose(f) || !ok) { remove(path); return 0; }
    return 1;
}
static int in(int32_t x, int32_t a, int32_t b) { return x >= a && x <= b; }
static int plain(char *s, int size) { s[size - 1] = 0; return !strpbrk(s, "/\\:."); }
static int race_fits(front_race *r)
{
    const int all[] = {r->place, r->average, r->drifts, r->ahead, r->damage, r->total, r->lap, r->fast, r->fast_times, r->event, r->init, r->bonus_row, r->carry, r->metres, r->mission, r->order}; int i, ok = 1;
    for (i = 0; i < (int)(sizeof all / sizeof *all); i++) ok &= in(all[i], -10000000, 10000000);
    for (i = 0; i < 5; i++) ok &= plain(r->other[i], sizeof r->other[i]);
    return ok && plain(r->car, sizeof r->car) && in(r->scenery, 1, 6) && in(r->number, 1, 32) && in(r->open, 0, 1) && in(r->laps, 1, 99) && in(r->cars, 1, DRIVE_CARS) && in(r->start, 1, r->cars) && in(r->lead, 0, 36000) && in(r->lead_metres, 0, 10000)
        && in(r->lead_from, 0, 99) && in(r->mode, 0, 99) && in(r->nitro, 0, 100) && in(r->traffic, 0, 100) && in(r->strength, -1, 200) && in(r->same, 0, 2);
}
int film_load(const char *path, char *why, int nwhy)
{
    FILE *f = fopen(path, "rb"); int32_t head[3], n; film_start s; static campaign_race r; film_step *q = NULL; setup q_; int i, ok = 0;
    if (!f) { snprintf(why, nwhy, "%s is missing", path); return 0; }
    if (fread(head, sizeof head, 1, f) == 1 && head[0] == 0x46325257 && in(head[1], FILM_OLDEST, FILM_VERSION) && head[2] == (int32_t)sizeof s && fread(&s, sizeof s, 1, f) == 1 && fread(&n, 4, 1, f) == 1 && in(n, 1, FILM_MOST) && (q = malloc((size_t)n * sizeof *q)))
        ok = fread(q, sizeof *q, (size_t)n, f) == (size_t)n;
    if (ok && s.on == 3) { int32_t size = 0; ok = fread(&size, 4, 1, f) == 1 && size == (int32_t)sizeof r && fread(&r, sizeof r, 1, f) == 1 && campaign_fits(&r); }
    fclose(f);
    if (ok) {
        s.scenery[31] = s.car[31] = 0;
        ok = s.scenery[0] && s.car[0] && !strpbrk(s.scenery, "/\\:.") && !strpbrk(s.car, "/\\:.") && in(s.paint, 0, 99) && in(s.track, 1, 32) && in(s.weather & 15, 1, 4) && in(s.weather, 0, 0x1ffffff) && in((s.weather >> 4 & 7) | (s.weather >> 24) << 3, 0, WEATHER_RAINS) && in(s.laps, 0, 99) && in(s.rivals, 0, DRIVE_CARS - 1) && in(s.nitro, 0, 100) && in(s.traffic, 0, 100) && in(s.there, 0, 0xfffffff) && setup_from(&q_, s.there >> 1) && in(s.ease, 0, 100) && in(s.strength, 0, 100) && in(s.damage, 0, 2);
        ok = ok && in(s.on, 0, 3) && in(s.things, 0, 0x3fffffff) && in(s.things & 7, 0, 5) && in(s.knock, 0, 31) && in(s.knock & 7, 0, 5) && (!s.on || s.on == 3 || race_fits(&s.race));
        for (i = 0; i < 3; i++) ok &= fabsf(s.at[i]) < 1e5f && fabsf(s.ahead[i]) < 1.1f;
    }
    if (!ok) { free(q), snprintf(why, nwhy, "%s is damaged or of another version", path); return 0; }
    free(g.step), g.step = q, g.n = g.room = n, g.from = s, g.stopped = 1, g.rolls = head[1] < 4, g.old = head[1] < 5, g.loose = head[1] < 6; if (s.on == 3) g_race = r;
    return 1;
}

/* ---- the ghost */
#define RATE 20
#define GHOST_MOST (15 * 60 * RATE)
typedef struct { float pos[3]; int16_t right[3], ahead[3], steer; uint16_t turn; } place;       /* 28 bytes */
static struct { char path[600]; place *best, *now; int n, nnow, at, lost; float time; } h;
void ghost_open(const char *path)
{
    FILE *f; int32_t head[2], n; float t; int i;
    free(h.best), h.best = NULL, h.n = 0, h.time = 0, snprintf(h.path, sizeof h.path, "%s", path), ghost_lap();
    if (!(f = fopen(path, "rb"))) return;
    if (fread(head, 8, 1, f) == 1 && head[0] == 0x47325257 && head[1] == 1 && fread(&t, 4, 1, f) == 1 && t > 1 && t < 3600 && fread(&n, 4, 1, f) == 1 && in(n, 2, GHOST_MOST) && (h.best = malloc((size_t)n * sizeof(place)))) {
        if (fread(h.best, sizeof(place), (size_t)n, f) == (size_t)n) h.n = n, h.time = t;
        for (i = 0; i < h.n; i++) if (!(fabsf(h.best[i].pos[0]) < 1e5f && fabsf(h.best[i].pos[1]) < 1e5f && fabsf(h.best[i].pos[2]) < 1e5f)) h.n = 0, h.time = 0;
    }
    fclose(f);
}
float ghost_time(const char *path)
{
    FILE *f = fopen(path, "rb"); int32_t head[2]; float t = 0;
    if (!f) return 0;
    if (fread(head, 8, 1, f) != 1 || head[0] != 0x47325257 || head[1] != 1 || fread(&t, 4, 1, f) != 1 || !(t > 1 && t < 3600)) t = 0;
    fclose(f);
    return t;
}
void ghost_lap(void) { h.nnow = h.at = h.lost = 0; }
void ghost_add(const drive_pose *p, float time)
{
    place *q; int k;
    if (time * RATE < h.nnow || h.lost) return;
    if (h.nnow >= GHOST_MOST || (!h.now && !(h.now = malloc(GHOST_MOST * sizeof *h.now)))) { h.lost = 1; return; }
    for (q = &h.now[h.nnow++], memcpy(q->pos, p->pos, 12), k = 0; k < 3; k++) q->right[k] = (int16_t)lrintf(fmaxf(-1, fminf(1, p->axis[0][k])) * 32767), q->ahead[k] = (int16_t)lrintf(fmaxf(-1, fminf(1, p->axis[2][k])) * 32767);
    q->steer = (int16_t)lrintf(fmaxf(-3, fminf(3, p->steer)) * 10000), q->turn = (uint16_t)(int32_t)lrintf((p->turn[2] - 6.2831853f * floorf(p->turn[2] / 6.2831853f)) * 10430.f);
}
int ghost_done(float time)
{
    const int better = !h.lost && h.nnow > 1 && time > 1 && (!h.n || time < h.time); FILE *f;
    if (better) {
        const int32_t head[2] = {0x47325257, 1}, n = h.nnow; place *q = malloc((size_t)n * sizeof *q);
        if (q) memcpy(q, h.now, (size_t)n * sizeof *q), free(h.best), h.best = q, h.n = n, h.time = time;
        if (q && (f = fopen(h.path, "wb"))) { const int ok = fwrite(head, 8, 1, f) == 1 && fwrite(&time, 4, 1, f) == 1 && fwrite(&n, 4, 1, f) == 1 && fwrite(q, sizeof *q, (size_t)n, f) == (size_t)n; if (fclose(f) || !ok) remove(h.path); }
    }
    ghost_lap();
    return better;
}
float ghost_best(void) { return h.n ? h.time : 0; }
static void unit(float *a) { const float l = fmaxf(sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]), 1e-6f); a[0] /= l, a[1] /= l, a[2] /= l; }
int ghost_at(float time, drive_pose *p)
{
    const float x = time * RATE; const int i = (int)x; const place *a, *b; const float t = x - i; float turn, l; int k;
    if (time < 0 || i + 1 >= h.n) return 0;
    a = &h.best[i], b = a + 1, memset(p, 0, sizeof *p);
    for (k = 0; k < 3; k++) p->pos[k] = a->pos[k] + (b->pos[k] - a->pos[k]) * t, p->axis[0][k] = a->right[k] + (b->right[k] - a->right[k]) * t, p->axis[2][k] = a->ahead[k] + (b->ahead[k] - a->ahead[k]) * t;
    unit(p->axis[2]);
    for (l = 0, k = 0; k < 3; k++) l += p->axis[0][k] * p->axis[2][k];
    for (k = 0; k < 3; k++) p->axis[0][k] -= l * p->axis[2][k];
    unit(p->axis[0]);
    for (k = 0; k < 3; k++) p->axis[1][k] = p->axis[2][(k + 1) % 3] * p->axis[0][(k + 2) % 3] - p->axis[2][(k + 2) % 3] * p->axis[0][(k + 1) % 3];
    turn = (a->turn + (int16_t)(uint16_t)(b->turn - a->turn) * t) / 10430.f, p->steer = a->steer / 10000.f, p->gear = 1;
    for (k = 0; k < 4; k++) p->turn[k] = turn;
    return 1;
}
int ghost_gap(const float pos[3], float time, float *behind)
{
    float best = 80.f * 80; int i, at = -1, tries = 0;               /* not more than 4 s away from where it was found last, and at the start near the start */
again:
    for (i = h.at > 40 ? h.at - 40 : 0; i < h.at + 80 && i < h.n; i++) { const float x = pos[0] - h.best[i].pos[0], z = pos[2] - h.best[i].pos[2], d = x * x + z * z; if (d < best * (i > h.at + 40 ? .5f : 1)) best = d, at = i; }
    if (at < 0) { const int now = (int)(time * RATE); if (h.n && now < h.n && !tries++) { h.at = now; goto again; } return 0; }
    h.at = at;
    {   /* between two of them */
        float t = (float)at; const int o = at + 1 < h.n ? at + 1 : at - 1; const float *a = h.best[at].pos, *b = h.best[o].pos, x = b[0] - a[0], z = b[2] - a[2], l = x * x + z * z;
        if (l > .01f) t += fmaxf(-1, fminf(1, ((pos[0] - a[0]) * x + (pos[2] - a[2]) * z) / l)) * (o - at);
        *behind = time - t / RATE;
    }
    return 1;
}
