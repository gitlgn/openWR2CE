/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2ambient.h. The rules and numbers are opennice's (engine/sound_load.c, engine/sound.c); ours: the road point of the ear is the nearest one
 * (there: that of the car the camera follows), the waves are brought to one rate, and the dice are its own. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "n2ambient.h"
#define LONGEST (N2AMBIENT_RATE * 30)

static unsigned le16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }
static float roll(n2ambient *a) { a->dice ^= a->dice << 13, a->dice ^= a->dice >> 17, a->dice ^= a->dice << 5; return (float)(a->dice >> 8) / 16777216.f; }

/* PCM of 8 or 16 bits, one or two channels (the first is taken) */
static int wave(const uint8_t *b, size_t size, n2ambient_wave *w)
{
    size_t o = 12, bytes = 0; const uint8_t *d = NULL; int ch = 0, rate = 0, bits = 0, n, i, m;
    if (size < 44 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) return 0;
    while (o + 8 <= size && !d) {
        const size_t len = le32(b + o + 4);
        if (!memcmp(b + o, "fmt ", 4) && len >= 16 && o + 24 <= size) { if (le16(b + o + 8) != 1) return 0; ch = (int)le16(b + o + 10), rate = (int)le32(b + o + 12), bits = (int)le16(b + o + 22); }
        else if (!memcmp(b + o, "data", 4)) d = b + o + 8, bytes = len < size - o - 8 ? len : size - o - 8;
        if (len > size) break;
        o += 8 + len + (len & 1);
    }
    if (!d || (ch != 1 && ch != 2) || rate < 1000 || rate > 192000 || (bits != 8 && bits != 16)) return 0;
    n = (int)(bytes / (size_t)(ch * bits / 8));
    if (n < 2) return 0;
    {   const double much = (double)n * N2AMBIENT_RATE / rate; m = much > LONGEST ? LONGEST : (int)much; }
    if (m < 2 || !(w->data = malloc((size_t)m * sizeof *w->data))) return 0;
    for (i = 0; i < m; i++) {
        const double at = (double)i * rate / N2AMBIENT_RATE; const int k = (int)at, j[2] = {k < n ? k : n - 1, k + 1 < n ? k + 1 : 0}; float v[2]; int q;
        for (q = 0; q < 2; q++) v[q] = bits == 8 ? (d[j[q] * ch] - 128) / 128.f : (int16_t)le16(d + 2 * (size_t)j[q] * ch) / 32768.f;
        w->data[i] = v[0] + (v[1] - v[0]) * (float)(at - k);
    }
    w->n = m, w->rate = rate;
    return 1;
}
static int wave_of(n2ambient *a, const char *game, const char *file)         /* -1 = not there; each file once */
{
    char path[96]; uint8_t *b; size_t size = 0; int i, ok; n2ambient_wave *w;
    if (!n2road_plain(file) || strlen(a->road.folder) + strlen(file) + 9 > sizeof a->wave->file) return -1;
    snprintf(path, sizeof path, "%s/Sounds/%s", a->road.folder, file);
    for (i = 0; i < a->nwaves; i++) if (n2road_same(a->wave[i].file, path)) return i;
    if (a->nwaves == N2AMBIENT_MOST) return -1;
    w = &a->wave[a->nwaves], memcpy(w->file, path, strlen(path) + 1), strcat(path, ".wav");
    if (!(b = n2track_read(game, path, &size))) return -1;
    ok = wave(b, size, w), free(b);
    return ok ? a->nwaves++ : -1;
}
/* a line of Sounds.txt: file, ?, goes on?, loudness %, ?, first pause from, to, further pauses from, to (tenths of a second) */
typedef struct { char file[32]; int v[8]; } entry;
static int table(const n2ambient *a, const char *game, entry *t)
{
    char path[64], *b, *at, *l, *c; size_t size = 0; int n = 0, k;
    snprintf(path, sizeof path, "%s/Sounds.txt", a->road.folder);
    if (!(b = (char *)n2track_read(game, path, &size))) return 0;
    for (at = b; n < N2AMBIENT_MOST && (l = n2road_line(&at)); n++) {
        memset(&t[n], 0, sizeof *t), t[n].v[4] = t[n].v[6] = 50, t[n].v[5] = t[n].v[7] = 60;        /* a line without pauses: 5 to 6 s, as that game */
        if ((c = strchr(l, ','))) *c++ = 0;
        l += strspn(l, " \t"), l[strcspn(l, " \t")] = 0;
        if (strlen(l) > 4 && n2road_same(l + strlen(l) - 4, ".wav")) l[strlen(l) - 4] = 0;
        snprintf(t[n].file, sizeof t[n].file, "%.31s", l);
        for (k = 0; k < 8 && c; k++) { long v = strtol(c, NULL, 10); t[n].v[k] = v > 30000 ? 30000 : v < -30000 ? -30000 : (int)v; c = strchr(c, ','); if (c) c++; }
    }
    free(b);
    return n;
}
/* the road points from which a spot is heard: from the nearest one both ways as long as they are within loudness x reach x 100 dm (the first one outside too) */
static void range(const n2road *r, n2ambient_sound *s)
{
    int i, k, best = 0, way, far_; float d, least = 0, most = s->loud * s->reach * 100;
    for (i = 0; i < r->n; i++) { for (d = 0, k = 0; k < 3; k++) d += (r->p[i].pos[k] - s->pos[k]) * (r->p[i].pos[k] - s->pos[k]); if (!i || d < least) least = d, best = i; }
    for (way = -1; way <= 1; way += 2) {
        for (i = best, far_ = 0; !far_; ) {
            i = (i + way + r->n) % r->n;
            for (d = 0, k = 0; k < 3; k++) d += (r->p[i].pos[k] - s->pos[k]) * (r->p[i].pos[k] - s->pos[k]);
            far_ = d > most * most || i == best;
        }
        if (i == best) { s->from = 0, s->to = r->n - 1; return; }          /* all the way round (ours; there only the nearest) */
        if (way < 0) s->from = i; else s->to = i;
    }
}
n2ambient *n2ambient_load(const char *game, const char *level, int track)
{
    n2ambient *a = calloc(1, sizeof *a); entry t[N2AMBIENT_MOST]; char path[96]; uint8_t *b = NULL; size_t size = 0; int n, npoint, nzone, i, k, heard = 0;
    if (!a) return NULL;
    a->dice = 2463534242u;
    if (!n2road_load(game, level, track, &a->road) || !(n = table(a, game, t))) goto none;
    snprintf(path, sizeof path, "%s/%s.snd", a->road.folder, a->road.name);
    if (!(b = n2track_read(game, path, &size)) || size < 8) goto none;
    npoint = (int)le16(b), nzone = (int)le16(b + 2);
    if (npoint > N2AMBIENT_MOST || nzone > N2AMBIENT_MOST || size < 8 + 20 * (size_t)npoint + 8 * (size_t)nzone) goto none;
    for (i = 0; i < npoint + nzone; i++) {
        const uint8_t *p = i < npoint ? b + 8 + 20 * (size_t)i : b + 8 + 20 * (size_t)npoint + 8 * (size_t)(i - npoint);
        const int which = (int16_t)le16(p + (i < npoint ? 18 : 4)); const entry *e = which >= 0 && which < n ? &t[which] : NULL;
        n2ambient_sound *s = &a->sound[a->nsounds];
        memset(s, 0, sizeof *s), s->wave = -1;
        if (i < npoint) {
            if (!e) continue;
            s->kind = N2A_PLACE;
            for (k = 0; k < 3; k++) s->pos[k] = n2road_num(p + 4 * k);
            if (a->road.mirrored) s->pos[0] = -s->pos[0];          /* the original forgets it and hears them in the wrong places (opennice) */
            s->loud = fminf(1, fmaxf(0, (int16_t)le16(p + 12) * .01f)), s->reach = fminf(3000, fmaxf(0, (int16_t)le16(p + 14) * .1f));
            range(&a->road, s);
        } else {
            s->from = (int16_t)le16(p), s->to = (int16_t)le16(p + 2);
            if (!e) { if (which == -1) s->kind = N2A_ECHO, a->nsounds++; continue; }
            s->kind = e->v[1] ? N2A_BED : N2A_NOW_AND_THEN, s->loud = fminf(1, fmaxf(0, e->v[2] * .01f));
            for (k = 0; k < 2; k++) s->first[k] = fmaxf(0, e->v[4 + k] * .1f), s->again[k] = fmaxf(0, e->v[6 + k] * .1f);
        }
        if ((s->wave = wave_of(a, game, e->file)) >= 0) a->nsounds++, heard++;
    }
    if (!heard) goto none;
    free(b);
    return a;
none:
    free(b), n2ambient_free(a);
    return NULL;
}
void n2ambient_free(n2ambient *a)
{
    int i;
    if (!a) return;
    for (i = 0; i < a->nwaves; i++) free(a->wave[i].data);
    free(a->road.p), free(a);
}
static float pause_(n2ambient *a, const float *p) { return p[0] + (p[1] > p[0] ? (p[1] - p[0]) * roll(a) : 0); }
static n2ambient_heard *next(n2ambient_heard *o, int most, int *got, int channel, int sound, int wave_)
{
    n2ambient_heard *h;
    if (*got >= most) return NULL;
    h = &o[(*got)++], memset(h, 0, sizeof *h), h->channel = channel, h->sound = sound, h->wave = wave_, h->pitch = 1;
    return h;
}
int n2ambient_step(n2ambient *a, const float ear[3], const float right[3], float dt, n2ambient_heard *o, int most, int *echo)
{
    int i, k, at = 0, got = 0; float d, least = 0; n2ambient_heard *h;
    if (echo) *echo = 0;
    if (!a || !(dt >= 0)) return 0;
    for (i = 0; i < a->road.n; i++) { for (d = 0, k = 0; k < 3; k++) d += (a->road.p[i].pos[k] - ear[k]) * (a->road.p[i].pos[k] - ear[k]); if (!i || d < least) least = d, at = i; }
    for (i = 0; i < a->nsounds; i++) {
        const n2ambient_sound *s = &a->sound[i];
        if (s->kind == N2A_PLACE) {
            const int in = s->from <= s->to ? at >= s->from && at <= s->to : at >= s->from || at <= s->to; float v[3], l = 0;
            if (!(h = next(o, most, &got, i, i, s->wave))) continue;
            h->placed = 1, memcpy(h->at, s->pos, 12);
            for (k = 0; k < 3; k++) v[k] = (s->pos[k] - ear[k]) * .1f, l += v[k] * v[k];
            l = sqrtf(l);
            if (l > 1e-3f) h->pan = (v[0] * right[0] + v[1] * right[1] + v[2] * right[2]) / l;
            if (in) h->loud = s->loud * (l > s->reach ? s->reach / l : 1);
            continue;
        }
        const int in = at >= s->from && at <= s->to;     /* there it does not go over the start line */
        if (s->kind == N2A_ECHO) { if (in && echo) *echo = 1; continue; }
        if (s->kind == N2A_BED) {                        /* twice, a little apart in pitch and to either side; comes and goes within a second */
            a->fade[i] = in ? fminf(1, a->fade[i] + dt) : fmaxf(0, a->fade[i] - dt);
            for (k = 0; k < 2; k++) if ((h = next(o, most, &got, k ? 2 * N2AMBIENT_MOST + (i % N2AMBIENT_MOST) : i, i, s->wave)))
                h->loud = s->loud * a->fade[i] * .25f, h->pan = k ? -.7f : .7f, h->pitch = (k ? 1.05f : .95f) * 22050.f / (float)a->wave[s->wave].rate;
            continue;
        }
        if (!in) continue;                               /* what is left of the pause stays for the next time */
        if (!a->armed[i]) a->armed[i] = 1, a->wait[i] = s->first[1] > 0 ? pause_(a, s->first) : 0;
        if ((a->wait[i] -= dt) > 0) continue;
        a->wait[i] = fmaxf(.1f, pause_(a, s->again));
        if ((h = next(o, most, &got, i, i, s->wave))) h->once = 1, h->loud = s->loud;
    }
    return got;
}
