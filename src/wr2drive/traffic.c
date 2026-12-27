/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see traffic.h. Own code after the original's rules and numbers; what differs is said in docs/formats.md. */
#include "box.h"
#include "../traffic.h"
#include "../setup.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define DT (1.f / DRIVE_RATE)
#define G 9.81f
#define RPM 9.55f
enum { WAYS = 10, RACERS = DRIVE_CARS, SEEN = TRAFFIC_MOST + RACERS };

typedef struct {
    int there, model; wr2_phys c; const wr2_traffic_data *d;
    int way[WAYS] /* the streets it takes, the first is where it is */, lane, wishes /* the lane it changes to */; float t /* 0 .. 1 of that street */, aim, side /* how far beside the line it wants to be now, and is */;
    float allowed, stop /* dm to where it must wait, < 0 = nowhere */, gas, brake, steer, far, busy /* s it was put there ago, backwards */, shock, waits /* s */;
    float still, still_at[3]; int solid, asleep, shot /* by a weapon */, counted /* blows */, held /* it must stop at once */, follows, resets, horn, signs /* 1 left, 2 right */; float horn_for, sign_for, stood /* s */, siren;
    float slip[4], sinks[4], load[4];
} mover;
typedef struct { int next; float t, side, speed, front, rear; } seen;
typedef struct { float pos[3], t; int street; } sample;

static wr2_streets g_net; static wr2_traffic_data g_data[24]; static mover g_car[TRAFFIC_MOST]; static int g_cars, g_track, g_nfree; static float g_since;
static const ground *g_ground; static int *g_first /* of each street: who is on it */; static uint8_t *g_shut; static sample *g_sample, *g_free; static int g_nsamples;
static seen g_seen[SEEN]; static struct { int street; float t; } g_racer[RACERS]; static unsigned g_dice = 1, g_seed = 1; static int g_count;

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float limit(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static void cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static void axis(const wr2_phys *c, int i, float *o) { int k; for (k = 0; k < 3; k++) o[k] = c->m[k][i]; }
static void out(const wr2_phys *c, const float *a, float *o) { int k; for (k = 0; k < 3; k++) o[k] = dot(c->m[k], a); }
static unsigned roll(void) { g_dice ^= g_dice << 13, g_dice ^= g_dice >> 17, g_dice ^= g_dice << 5; return g_dice >> 4; }
static float apart(const float *a, const float *b) { const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }
static const wr2_lanes *lanes_at(int street, float t) { return &g_net.lane[wr2_street_part_at(&g_net, street, t)->lanes]; }
static int two(const wr2_lanes *l) { return l->lanes > 1 && !l->marked; }                /* a second lane one may use */

/* ---- the net */
static int samples(int count, int free_)                 /* count = 0: only how many */
{
    int i, k, n = 0;
    for (i = 0; i < g_net.nstreets; i++) {
        const wr2_street *s = &g_net.street[i]; const int m = free_ ? s->flags & STREET_JUNCTION ? 0 : (int)fmaxf(1, s->length / 400 + .5f) : (int)(s->length / 80) + 1;
        for (k = 0; k < m; k++, n++) if (count) {
            sample *q = &(free_ ? g_free : g_sample)[n]; float d[3], l;
            q->street = i, q->t = (k + .5f) / m, wr2_street_at(&g_net, i, q->t, q->pos, d, NULL);
            if ((l = hypotf(d[0], d[2])) > 0) { const float x = lanes_at(i, q->t)->side[0] / l; q->pos[0] += d[2] * x, q->pos[2] -= d[0] * x; }
        }
    }
    return n;
}
void traffic_close(void) { wr2_free_streets(&g_net), free(g_first), free(g_shut), free(g_sample), free(g_free), g_first = NULL, g_shut = NULL, g_sample = g_free = NULL, g_cars = g_nsamples = g_nfree = 0, g_ground = NULL; }
int traffic_open(const char *game, const char *scenery, int percent, char *why, int nwhy)
{
    int i, k, n, has[24], use[24]; const char *t;
    traffic_close(), why[0] = 0;
    if (percent <= 0 || !wr2_load_streets(game, scenery, &g_net, why, nwhy)) return 0;
    for (g_dice = 2166136261u, t = scenery; *t; t++) g_dice = (g_dice ^ (unsigned char)*t) * 16777619u;
    g_dice |= 1, n = (int)limit((float)(g_net.cars * percent / 100), 1, TRAFFIC_MOST);
    for (k = i = 0; i < g_net.nmodels; i++) { char w[300]; if (wr2_traffic_facts(game, g_net.model[i].name, &g_data[i], w, sizeof w)) has[k++] = i; else snprintf(why, nwhy, "%s", w); }
    if (!k) { traffic_close(); return 0; }
    for (i = 0; i < k; i++) use[i] = has[i];
    for (i = k - 1; i > 0; i--) { const int j = (int)(roll() % (unsigned)(i + 1)), x = use[i]; use[i] = use[j], use[j] = x; }     /* each kind once before one comes twice */
    g_nsamples = samples(0, 0), g_nfree = samples(0, 1);
    g_first = malloc(g_net.nstreets * sizeof *g_first), g_shut = calloc(g_net.nstreets, 1), g_sample = malloc((g_nsamples + 1) * sizeof *g_sample), g_free = malloc((g_nfree + 1) * sizeof *g_free);
    if (!g_first || !g_shut || !g_sample || !g_free) { traffic_close(), snprintf(why, nwhy, "no memory for the streets"); return 0; }
    for (samples(1, 0), samples(1, 1), i = 0; i < g_net.nstreets; i++) g_first[i] = -1;
    for (i = 0; i < n; i++) memset(&g_car[i], 0, sizeof g_car[i]), g_car[i].model = use[i % k], g_car[i].d = &g_data[use[i % k]];
    g_seed = g_dice;
    return g_cars = n;
}
static int g_breaks; void traffic_breaks(int on) { g_breaks = on; }
const wr2_damage *traffic_damage(int car) { return &g_car[car].c.hurt; }
int traffic_cars(void) { return g_cars; }
const wr2_traffic_data *traffic_facts(int car, const wr2_street_car **model) { if (model) *model = &g_net.model[g_car[car].model]; return g_car[car].d; }

static int go_on(int street)                             /* by chance, but not into a closed street if there is another */
{
    const wr2_street *s = &g_net.street[street]; int i, pass, sum;
    for (pass = 0; pass < 2; pass++) {
        for (sum = 0, i = 0; i < s->nnext; i++) if (pass || !g_shut[s->next + i]) sum += g_net.street[s->next + i].weight;
        if (sum > 0) for (sum = (int)(roll() % (unsigned)sum), i = 0; i < s->nnext; i++) if ((pass || !g_shut[s->next + i]) && (sum -= g_net.street[s->next + i].weight) < 0) return s->next + i;
    }
    return s->nnext ? s->next : -1;
}
static void ring(mover *m) { int i; for (i = 1; i < WAYS; i++) if (m->way[i] < 0 && m->way[i - 1] >= 0) m->way[i] = go_on(m->way[i - 1]); }
static float project(int street, float t, const float *pos, float *side, float *off)            /* the nearest place on the line; may lie before or behind it */
{
    float p[3], d[3], x, l = 1; int i;
    for (i = 0; i < 4; i++) wr2_street_at(&g_net, street, t, p, d, NULL), l = fmaxf(1, d[0] * d[0] + d[2] * d[2]), x = ((pos[0] - p[0]) * d[0] + (pos[2] - p[2]) * d[2]) / l, t = limit(t + limit(x, -.2f, .2f), -1, 2);
    if (t > 1 || t < 0) {                                /* over the end it goes straight on */
        const float e = t > 1 ? 1.f : 0.f; wr2_street_at(&g_net, street, e, p, d, NULL), l = fmaxf(1, d[0] * d[0] + d[2] * d[2]), t = e + ((pos[0] - p[0]) * d[0] + (pos[2] - p[2]) * d[2]) / (sqrtf(l) * g_net.street[street].length);
        if (e > .5f ? t < 1 : t > 0) t = e;
    } else wr2_street_at(&g_net, street, t, p, d, NULL), l = fmaxf(1, d[0] * d[0] + d[2] * d[2]);
    if (side) *side = ((pos[0] - p[0]) * d[2] - (pos[2] - p[2]) * d[0]) / sqrtf(l);
    if (off) *off = apart(pos, p);
    return t;
}
static int street_of(const float *pos, const float *ahead, float *t)        /* the nearest lane; ahead: of those as near, the one in this direction. May be NULL */
{
    int i, best = -1; float least = 150 * 150;
    for (i = 0; i < g_nsamples; i++) {
        const float *p = g_sample[i].pos, x = pos[0] - p[0], z = pos[2] - p[2], y = 2 * (pos[1] - p[1]), q = x * x + z * z + y * y;
        if (q >= least) continue;
        if (ahead) { float a[3], d[3]; wr2_street_at(&g_net, g_sample[i].street, g_sample[i].t, a, d, NULL); if (d[0] * ahead[0] + d[2] * ahead[2] <= 0) continue; }
        least = q, best = i;
    }
    if (best < 0) return -1;
    *t = g_sample[best].t;
    return g_sample[best].street;
}

/* ---- where they appear: outside of the sight of all players, but not far from it */
static float nearest(const float *pos, const traffic_racer *r, int n) { float l = 1e9f; int i; for (i = 0; i < n; i++) l = fminf(l, apart(pos, r[i].pos)); return l; }
static int put(mover *m, const traffic_racer *r, int n, float from, float to)
{
    int i, k, got = 0; const sample *at = NULL; float p[3], d[3], a[3], b[3], ax[3][3], l; ground_hit h;
    for (i = 0; i < g_nfree; i++) {
        const sample *s = &g_free[i]; l = nearest(s->pos, r, n);
        if (l < from || l > to || g_shut[s->street]) continue;
        for (k = 0; k < g_cars; k++) if (g_car[k].there && &g_car[k] != m && apart(g_car[k].c.pos, s->pos) < 150) break;
        if (k == g_cars && roll() % (unsigned)++got == 0) at = s;
    }
    m->there = 0, m->busy = 5;
    if (!at) return 0;
    wr2_street_at(&g_net, at->street, at->t, p, d, NULL);
    for (memcpy(p, at->pos, 12), l = sqrtf(dot(d, d)), k = 0; k < 3; k++) d[k] /= fmaxf(l, 1e-3f), a[k] = b[k] = p[k];
    a[1] += 15, b[1] -= 60, ax[1][0] = ax[1][2] = 0, ax[1][1] = 1;
    if (!ground_ray(g_ground, a, b, &h) || h.normal[1] < .5f) return 0;
    p[1] = a[1] + (b[1] - a[1]) * h.t, memcpy(ax[1], h.normal, 12), cross(ax[1], d, ax[0]), l = sqrtf(dot(ax[0], ax[0]));
    if (!(l > .1f)) return 0;
    for (k = 0; k < 3; k++) ax[0][k] /= l;
    cross(ax[0], ax[1], ax[2]);
    { const wr2_traffic_data *q = m->d; wr2_phys *c = &m->c; const float up = q->body.radius[0];
      memset(c, 0, sizeof *c), c->mass = q->body.mass, c->inertia[0] = q->body.inertia * .97f, c->inertia[1] = q->body.inertia, c->inertia[2] = q->body.inertia * .6f, c->centre[2] = q->front * q->body.z[0] + (1 - q->front) * q->body.z[1];
      for (i = 0; i < 2; i++) c->mount[i][0] = q->body.half[i], c->mount[i][2] = q->body.z[i], c->radius[i] = up;
      for (k = 0; k < 3; k++) p[k] += ax[1][k] * up;
      wr2_phys_stand(c, p, ax[0], ax[1], ax[2]);
      m->shot = 0, m->counted = 0, wr2_damage_new(&c->hurt, g_breaks, 0, 7 + (uint32_t)(m - g_car)), c->hurt.high = up;
      for (k = 0; k < 3; k++) c->vel[k] = ax[2][k] * 5;
      for (i = 0; i < 4; i++) c->wheel[i] = 5 / (up * .1f); }
    for (i = 0; i < WAYS; i++) m->way[i] = -1;
    m->way[0] = at->street, m->t = at->t, ring(m), m->lane = m->wishes = 0, m->aim = m->side = lanes_at(at->street, at->t)->side[0], memset(m->slip, 0, sizeof m->slip), memset(m->sinks, 0, sizeof m->sinks), memset(m->load, 0, sizeof m->load);
    m->there = 1, m->busy = 3, m->still = m->shock = m->waits = m->horn_for = m->steer = m->gas = m->brake = 0, m->signs = 0, m->sign_for = m->stood = m->siren = 0, m->asleep = m->held = m->horn = 0, memcpy(m->still_at, p, 12), m->resets++, m->far = nearest(p, r, n);
    return 1;
}
void traffic_start(const ground *g, int track, const traffic_racer *r, int n)
{
    int i, k;
    if (!g_cars) return;
    g_ground = g, g_track = track & 31, g_since = 0, g_dice = g_seed, g_count = 0;        /* the same start each time: replays reckon it again */
    memset(g_seen, 0, sizeof g_seen);
    for (i = 0; i < RACERS; i++) g_racer[i].street = -1, g_racer[i].t = 0;
    for (memset(g_shut, 0, g_net.nstreets), i = 0; i < g_nsamples; i++) if (nearest(g_sample[i].pos, r, n) < 1000) {        /* for the first 10 s nobody drives into the starting grid */
        const wr2_street *s = &g_net.street[g_sample[i].street]; g_shut[g_sample[i].street] = 1;
        if (s->other >= 0) g_shut[s->other] = 1;
    }
    for (i = 0; i < g_cars; i++) { const mover m = g_car[i]; memset(&g_car[i], 0, sizeof g_car[i]), g_car[i].model = m.model, g_car[i].d = m.d; }
    for (i = 0; i < g_cars; i++) for (k = 0; k < 3 && !put(&g_car[i], r, n, 1000, g_net.beam); k++) {}
}

/* ---- what it sees */
static float g_holds = 1;
void traffic_wet(float wet, float snow) { g_holds = wet < 0 ? 1 : tyres_hold(snow > .5f ? TYRES_SNOW : TYRES_ROAD, 1, wet, snow); }
static float reach(const mover *m) { return m->d->body.grip * g_holds * G * .65f; }     /* m/s2: what it brakes and turns with */
static float speed_ahead(const mover *m)                 /* the slowest it may drive in twice its way to stop */
{
    const float a = reach(m), v = m->c.power, far = fmaxf(200, v * v / a * 10), pace = g_net.model[m->model].pace; float gone = 0, t = m->t, least = 1000; int i;
    for (i = 0; i < WAYS && m->way[i] >= 0 && gone <= far; ) {
        const wr2_street *s = &g_net.street[m->way[i]]; const wr2_street_part *q = wr2_street_part_at(&g_net, m->way[i], t); const wr2_lanes *l = &g_net.lane[q->lanes]; float p[3], d[3], b[3], k, x;
        wr2_street_at(&g_net, m->way[i], t, p, d, b), x = d[0] * d[0] + d[2] * d[2], k = fabsf(d[0] * b[2] - d[2] * b[0]) / fmaxf(1e-3f, x * sqrtf(x));
        x = q->speed * pace * (m->lane && two(l) && !g_net.city ? 1.2f : 1);
        if (k > 1e-5f) x = fminf(x, sqrtf(a * fmaxf(.5f, .1f / k - 1)) * .8f);
        least = fminf(least, fmaxf(1.5f, x)), gone += 100, t += 100 / s->length;
        while (t > 1 && i < WAYS && m->way[i] >= 0) { t = (t - 1) * g_net.street[m->way[i]].length; if (++i < WAYS && m->way[i] >= 0) t /= g_net.street[m->way[i]].length; }
    }
    return least;
}
/* does somebody cross who has the right of way? arrives: s until this car is there; 4 s must lie between them */
static int crossed(int watch, float arrives, int me)
{
    const wr2_street *w = &g_net.street[watch]; int i, k, turn, p = watch; float back = 0;
    for (turn = 0; turn < 2; turn++) if (turn == 0 || w->other >= 0) for (i = g_first[turn ? w->other : watch]; i >= 0; i = g_seen[i].next) {        /* already there */
        const seen *o = &g_seen[i]; const float v = turn ? -o->speed : o->speed;
        if (i == me || (turn && (i < TRAFFIC_MOST || v < 1))) continue;
        if (arrives - (1 - o->t) * w->length * .1f / fmaxf(1, v) < 4) return 1;
    }
    for (k = 1; k < WAYS; k++) {                         /* on the way there */
        if ((p = g_net.street[p].before) < 0) break;
        for (back += g_net.street[p].length, i = g_first[p]; i >= 0; i = g_seen[i].next) {
            const seen *o = &g_seen[i]; const float v = fmaxf(1, o->speed), there = (back - o->t * g_net.street[p].length) * .1f / v;
            if (i == me || (i < TRAFFIC_MOST && (g_car[i].way[k] != watch || g_car[i].asleep)) || o->speed < -1) continue;
            if (there - arrives < 4 && arrives - (there + w->length * .1f / v) < 4) return 1;
        }
        if (back * .1f / 50 > arrives + 8) break;
    }
    return 0;
}
typedef struct { int who; float gap /* dm between the bodies */, speed; } other;
static void look(int me, other ahead[2], other behind[2])
{
    const mover *m = &g_car[me]; const float front = m->d->body.hi[2], rear = -m->d->body.lo[2]; float gone; int i, k, l, p;
    for (l = 0; l < 2; l++) ahead[l].who = behind[l].who = -1, ahead[l].gap = 3000, behind[l].gap = 1000, ahead[l].speed = behind[l].speed = 0;
    for (gone = -m->t * g_net.street[m->way[0]].length, k = 0; k < WAYS && m->way[k] >= 0 && gone < 3000; gone += g_net.street[m->way[k++]].length) {
        const wr2_street *s = &g_net.street[m->way[k]]; int from = m->way[k], to = from, q;
        if (s->flags & STREET_JUNCTION && s->before >= 0) from = g_net.street[s->before].next, to = from + g_net.street[s->before].nnext - 1;        /* and on the other ways across, as long as they lie side by side */
        for (q = from; q <= to; q++) for (i = g_first[q]; i >= 0; i = g_seen[i].next) {
            const seen *o = &g_seen[i]; const wr2_lanes *w = lanes_at(q, limit(o->t, 0, 1)); const float at = gone + o->t * g_net.street[q].length;
            if (i == me || (q != m->way[k] && o->t * g_net.street[q].length > 80)) continue;
            l = two(w) && fabsf(o->side - w->side[1]) < fabsf(o->side - w->side[0]);
            if (fabsf(o->side - w->side[l]) > 27 && fabsf(o->side - m->side) > 22) continue;
            if (at > 0 && at - front - o->rear < ahead[l].gap) ahead[l].who = i, ahead[l].gap = at - front - o->rear, ahead[l].speed = o->speed;
            else if (at <= 0 && -at - rear - o->front < behind[l].gap) behind[l].who = i, behind[l].gap = -at - rear - o->front, behind[l].speed = o->speed;
        }
    }
    for (p = m->way[0], gone = m->t * g_net.street[p].length, k = 0; k < 4 && (p = g_net.street[p].before) >= 0 && gone < 1000; k++) for (gone += g_net.street[p].length, i = g_first[p]; i >= 0; i = g_seen[i].next) {
        const seen *o = &g_seen[i]; const wr2_lanes *w = lanes_at(p, limit(o->t, 0, 1)); const float at = gone - o->t * g_net.street[p].length - rear - o->front;
        l = two(w) && fabsf(o->side - w->side[1]) < fabsf(o->side - w->side[0]);
        if (at < behind[l].gap) behind[l].who = i, behind[l].gap = at, behind[l].speed = o->speed;
    }
}
static int room(const other *b, float v) { return b->who < 0 || (b->gap > 10 && (v > b->speed - .1f || b->gap * .1f / (b->speed - v) > 5)); }
static void plan(int me)
{
    mover *m = &g_car[me]; const float v = m->c.power, a = reach(m), halt = 5 * v * v / a; const wr2_lanes *here = lanes_at(m->way[0], m->t); other ahead[2], behind[2]; float gone, ends = 1e9f, x; int i, k, oncoming = 0;
    m->allowed = speed_ahead(m), m->stop = -1, m->held = 0, look(me, ahead, behind);
    /* right of way */
    for (gone = -m->t * g_net.street[m->way[0]].length, i = 0; i < WAYS && m->way[i] >= 0 && gone <= 2 * halt + 100 && m->stop < 0; gone += g_net.street[m->way[i++]].length) {
        const wr2_street *s = &g_net.street[m->way[i]];
        if (!i && m->t >= .3f) continue;
        for (k = 0; k < s->nyields; k++) if (g_net.yield[s->yield + k].tracks >> g_track & 1 && crossed(g_net.yield[s->yield + k].street, i ? fmaxf(0, gone) * .1f / fmaxf(1, v) : 0, me)) { m->stop = fmaxf(0, gone - 10); break; }
    }
    if (m->stop >= 0 && v < 1) m->waits += DT; else if (v > 3) m->waits = 0;
    if (m->waits > 12) m->stop = -1;                     /* ours: if all wait for each other, one must go */
    /* lanes */
    for (gone = -m->t * g_net.street[m->way[0]].length, i = 0; i < WAYS && m->way[i] >= 0 && ends > 1e8f; gone += g_net.street[m->way[i++]].length) {
        const wr2_street *s = &g_net.street[m->way[i]];
        if (s->flags & STREET_JUNCTION) { ends = fmaxf(0, gone); break; }
        for (k = 0; k < s->nparts; k++) { const wr2_street_part *q = &g_net.part[s->part + k]; if (!two(&g_net.lane[q->lanes]) && (i || k + 1 >= s->nparts || g_net.part[s->part + k + 1].from > m->t)) { ends = fmaxf(0, gone + (k ? q->from : 0) * s->length); break; } }
    }
    x = ends / (v * 10 + 100);                           /* s, about */
    if (m->lane && (x < 3 || !two(here))) m->wishes = 0;
    else if (!m->lane && two(here) && x > 8 && v > 10 && m->busy <= 0 && ahead[0].who >= 0 && m->allowed - ahead[0].speed > 2 && (ahead[0].speed < 1 || m->allowed / ahead[0].speed > 1.2f) && ahead[0].gap * .1f / (m->allowed - ahead[0].speed) < 5
             && room(&behind[1], v) && (ahead[1].who < 0 || ahead[1].gap > 3 * v * 10 || ahead[1].speed > m->allowed)) m->wishes = 1;
    else if (m->lane && room(&behind[0], v) && (ahead[0].who < 0 || (ahead[0].gap > 10 && (ahead[0].speed >= m->allowed || ahead[0].gap * .1f / (m->allowed - ahead[0].speed) > 10)))) m->wishes = 0;
    m->lane = m->wishes && two(here);
    /* the one in front, in its own lane and in that it changes to */
    m->follows = 0;
    for (k = 0; k < 2; k++) if (ahead[k].who >= 0 && (k == m->lane || (!two(here) || fabsf(m->side - here->side[k]) < 25))) {
        const float u = ahead[k].speed, need = .648f * v * v + 20;
        if (k != m->lane && m->lane && ahead[k].gap > 30) continue;                       /* it is about to pass that one */
        m->follows = 1;
        if (u < -2 && ahead[k].who >= TRAFFIC_MOST && ahead[k].gap < 1000) oncoming = 1;
        if (ahead[k].who >= TRAFFIC_MOST && u < 1 && ahead[k].gap < 150) oncoming = 1;
        if (ahead[k].gap < 20) m->held = 1, m->allowed = 0;
        else if (2 * need > ahead[k].gap && m->allowed > u) m->allowed = fmaxf(0, fminf(m->allowed, ahead[k].gap / need * u));
    }
    /* indicators: for the other lane, for bends that say so, all of them after standing about for 5 s */
    for (k = 0, x = fmaxf(200, 30 * v), gone = -m->t * g_net.street[m->way[0]].length, i = 0; i < WAYS && m->way[i] >= 0 && gone < x; gone += g_net.street[m->way[i++]].length) { const int q = g_net.street[m->way[i]].flags; k |= (q & STREET_LEFT ? 1 : 0) | (q & STREET_RIGHT ? 2 : 0); if (k) break; }
    if (two(here) && fabsf(m->aim - m->side) > 4) k = m->aim < m->side ? 1 : 2;
    if (k != 3 && m->stood > 5 && m->stop < 0 && !m->follows) k = 3;
    if (k != m->signs) m->signs = k, m->sign_for = 0; else m->sign_for = fmodf(m->sign_for + DT, 1);
    /* the horn, in short blasts of different length */
    if (!oncoming || m->asleep) m->horn = 0, m->horn_for = 0;
    else if ((m->horn_for -= DT) <= 0) m->horn = !m->horn, m->horn_for = ((roll() & 63) + 32) / 255.f * (m->horn ? 2 : 1);
}

/* ---- the driver */
static float side_wanted(const mover *m)                 /* ours: where the road gets narrow it moves over before, not after that */
{
    const wr2_lanes *l = lanes_at(m->way[0], m->t); const float now = l->side[m->lane && l->lanes > 1]; float gone = -m->t * g_net.street[m->way[0]].length; int i, k;
    for (i = 0; i < 4 && m->way[i] >= 0 && gone < 1200; gone += g_net.street[m->way[i++]].length) for (k = 0; k < g_net.street[m->way[i]].nparts; k++) {
        const wr2_street_part *q = &g_net.part[g_net.street[m->way[i]].part + k]; const wr2_lanes *n = &g_net.lane[q->lanes]; const float x = n->side[m->lane && n->lanes > 1], at = gone + (k ? q->from : 0) * g_net.street[m->way[i]].length;
        if (at > 0 && x > 0 && now > x && at < m->c.power * 10 * (fabsf(m->aim - x) / 30 + .5f)) return x;
    }
    return now;
}
static void steering(mover *m)
{
    const wr2_phys *c = &m->c; float p[3], d[3], b[3], f[3], r[3], s, x, v, w, want, off, bend, len, turn = 0, yaw, e, y; const float *z = m->d->body.z, hold = m->d->body.grip * g_holds * G;
    wr2_street_at(&g_net, m->way[0], limit(m->t, 0, 1), p, d, b), len = fmaxf(1e-3f, sqrtf(dot(d, d)));
    want = side_wanted(m), x = 30 * DT, m->aim += limit(want - m->aim, -x, x);
    axis(c, 2, f), axis(c, 0, r), s = dot(d, r) / len, x = dot(d, f) / len;
    if (x < 1e-3f) { m->steer = s >= 0 ? .6f : -.6f; return; }
    bend = (d[2] * b[0] - d[0] * b[2]) / (len * len * len);                               /* 1 / dm, to the right */
    v = dot(c->vel, d) / len, w = (c->vel[0] * d[2] - c->vel[2] * d[0]) / fmaxf(1e-3f, hypotf(d[0], d[2]));
    turn = atanf(s / x), yaw = 0;
    if (fabsf(bend) > 1e-5f) { float q = .1f / bend - m->aim * .1f; q = q * bend < 0 || fabsf(q) < 3 ? bend > 0 ? 3.f : -3.f : q, yaw = v / q, turn += 2 * asinf(limit(z[0] * .05f / q, -1, 1)); }
    off = (m->aim - m->side) * .1f, off = off < -1 ? -sqrtf(-off) : off > 1 ? sqrtf(off) : off;
    e = limit(atanf((off - w * .33f) / (v * v / 50 + 1)), -.3f, .3f), turn += e, yaw += v * e / ((z[0] - z[1]) * .1f);
    y = yaw - c->spin[1], turn += limit(y * fabsf(y), -1, 1) * 40 / (c->power + 40) * fminf(1, c->power / 15) * .5f;
    if (fabsf(yaw) > 1e-3f) { const float q = v / yaw; x = asinf(fminf(1, powf(fminf(1.5f, v * v / fmaxf(1e-3f, fabsf(q)) / hold) * 1.07f, 3.33f) * .22f)), turn += q < 0 ? -x : x; }      /* tyres slip in a bend */
    m->steer = limit(turn, -.6f, .6f);
}
static void pedals(mover *m)
{
    const float v = m->c.power, over = m->allowed - v, halt = 10 * v * v / reach(m); float stop = m->held ? 1.f : -1.f;
    if (m->stop >= 0 && m->stop < halt + 2) stop = fmaxf(stop, halt > 1 ? 1 - (m->stop - 50) / halt : 1);
    if (stop > 0) m->gas = 0, m->brake = fminf(1, 1.136f * powf(stop, .25f));
    else m->gas = over > 0 ? 1.f : 0.f, m->brake = over > 0 ? 0 : fminf(1, .6515f * over * over);
    if (m->allowed <= 0) m->gas = 0, m->brake = 1;
    if (m->shock > 0) m->gas = fminf(m->gas, 1 - m->shock * m->shock), m->shock = fmaxf(0, m->shock - DT);
}

/* ---- the car: simpler than those of the players */
static float torque(const wr2_traffic_data *d, float revs, float gas)
{
    const float x = revs / 1000; const int i = (int)x; float t;
    if (revs < 0 || i >= 15) return -revs / RPM * d->drag_of_revs;
    t = d->torque[i] + (d->torque[i + 1] - d->torque[i]) * (x - i);
    return t * gas - revs / RPM * d->drag_of_revs;
}
static float ratio(const wr2_traffic_data *d, int gear) { return d->ratio[gear + 1]; }
static int under(const float *from, const float *to, float *at, float *normal)
{
    float a[3], l = 0; ground_hit h; int k, tries;
    for (memcpy(a, from, 12), tries = 0; tries < 6; tries++) {
        if (!ground_ray(g_ground, a, to, &h)) return 0;
        for (k = 0; k < 3; k++) at[k] = a[k] + (to[k] - a[k]) * h.t;
        if (h.object < 0 && h.normal[1] > .25f) { memcpy(normal, h.normal, 12); return 1; }
        for (l = apart(at, to), k = 0; k < 3; k++) a[k] = at[k] + (to[k] - at[k]) * fminf(1, .05f / fmaxf(l, .05f));
    }
    return 0;
}
static void speed_at(const wr2_phys *c, const float *r /* m, from the middle */, float *v)
{
    float a[3], w[3]; int k;
    for (k = 0; k < 3; k++) w[k] = c->m[k][0] * c->spin[0] + c->m[k][1] * c->spin[1] - c->m[k][2] * c->spin[2];
    for (cross(w, r, a), k = 0; k < 3; k++) v[k] = c->vel[k] + a[k];
}
static void drive(int me)
{
    static ground_piece near[4000]; static float tri[4000][3][3];
    mover *m = &g_car[me]; wr2_phys *c = &m->c; const wr2_traffic_data *d = m->d; const wr2_car_data *b = &d->body; const float up = b->radius[0], grip = b->grip * g_holds;
    float hub[4][3], push[4][3], fore[4][3], side[4][3], lever[4][3], normal[4][3], was[4], mid[3], u[3], f[3], v, x, over = 0, sum = 0, rear, now, all; int i, k, n, part, touch = 0;
    memset(push, 0, sizeof push);
    if ((v = sqrtf(dot(c->vel, c->vel))) > .001f) for (x = fminf(v, DT / c->mass * v * b->drag * v * .6f) / v, k = 0; k < 3; k++) c->vel[k] -= c->vel[k] * x;
    memcpy(c->old_pos, c->pos, 12), memcpy(c->old_m, c->m, sizeof c->m), c->nscrapes = 0, wr2_phys_move(c, DT);
    if (m->solid) {
        float lo[3], hi[3], a[3], q[3];
        for (i = 0; i < 8; i++) {
            for (k = 0; k < 3; k++) a[k] = i >> k & 1 ? b->hi[k] : b->lo[k];
            for (out(c, a, q), k = 0; k < 3; k++) { if (!i || q[k] < lo[k]) lo[k] = q[k]; if (!i || q[k] > hi[k]) hi[k] = q[k]; }
        }
        for (k = 0; k < 3; k++) x = c->pos[k] - c->old_pos[k], lo[k] += c->pos[k] - fmaxf(0, x) - 2, hi[k] += c->pos[k] - fminf(0, x) + 2;
        if ((n = ground_near(g_ground, lo, hi, near, sizeof near / sizeof *near)) < 0) n = sizeof near / sizeof *near;
        for (i = 0; i < n; i++) memcpy(tri[i], near[i].p, sizeof *tri);
        wr2_phys_collide(c, b, (const float (*)[3][3])tri, n, DT, NULL);
        for (i = 0; i < me; i++) if (g_car[i].there && g_car[i].solid && wr2_phys_crash(c, b, &g_car[i].c, &g_car[i].d->body) > 1) m->shock = g_car[i].shock = 1;
    }
    /* springs */
    for (axis(c, 1, u), axis(c, 2, f), i = 0; i < 4; i++) {
        float at[3] = {i & 1 ? b->half[i / 2] : -b->half[i / 2], -up, b->z[i / 2]}, o[3], from[3], to[3], hit[3];
        out(c, at, o), was[i] = c->travel[i];
        for (k = 0; k < 3; k++) o[k] += c->pos[k], from[k] = o[k] + u[k] * (d->high + 5), to[k] = o[k] + u[k] * (d->low - .5f);
        if (under(from, to, hit, normal[i])) { for (x = 0, k = 0; k < 3; k++) x += (hit[k] - o[k]) * u[k]; if (x > d->low) touch |= 1 << i, over = fmaxf(over, x - d->high), c->travel[i] = fminf(x, d->high); }
        if (!(touch >> i & 1)) c->travel[i] = d->low, m->sinks[i] = 0, memcpy(normal[i], u, 12);
    }
    if (over > 0) for (k = 0; k < 3; k++) c->pos[k] += u[k] * over;
    for (c->touching = touch, out(c, c->centre, mid), i = 0; i < 4; i++) {
        const float share = i < 2 ? d->front : 1 - d->front, range = d->high - d->low; float at[3] = {i & 1 ? b->half[i / 2] : -b->half[i / 2], c->travel[i] - up, b->z[i / 2]}, rate, mean, his;
        for (out(c, at, hub[i]), k = 0; k < 3; k++) lever[i][k] = (hub[i][k] - mid[k]) * .1f;
        m->load[i] = 0;
        if (!(touch >> i & 1)) continue;
        rate = (c->travel[i] - was[i]) / DT, mean = (c->travel[i] + was[i]) * .5f, his = (c->travel[i ^ 1] + was[i ^ 1]) * .5f;
        x = (2 * share * (mean - d->low) / range + .25f * (mean - his) / range) * d->spring / fmaxf(.2f, dot(normal[i], u)) + 2 * share * (m->sinks[i] + rate) * .5f / range * d->damper, m->sinks[i] = rate, m->load[i] = fmaxf(0, x);
        for (k = 0; k < 3; k++) push[i][k] = normal[i][k] * m->load[i];
    }
    wr2_phys_push(c, 4, (const float (*)[3])hub, (const float (*)[3])push, DT);
    /* engine and gears */
    m->gas = fmaxf(m->gas, limit((750 - c->revs) / 800, 0, 1)), rear = m->load[2] + m->load[3], all = rear + m->load[0] + m->load[1];
    { const float pull = fmaxf(0, torque(d, c->revs, 1) * ratio(d, c->gear)); int gear = c->gear;
      if (gear < b->gears && c->revs * ratio(d, gear + 1) / ratio(d, gear) > 1001 && fmaxf(0, torque(d, c->revs * ratio(d, gear + 1) / ratio(d, gear), 1) * ratio(d, gear + 1)) * .98f > pull) c->gear++;
      else if (gear > 1 && (c->revs < 1000 || fmaxf(0, torque(d, c->revs * ratio(d, gear - 1) / ratio(d, gear), 1) * ratio(d, gear - 1)) * .98f > pull)) c->gear--; }
    c->clutch = fmaxf(c->clutch, limit((c->revs - 1500) / 1500, 0, 1));
    now = torque(d, c->revs, m->gas) * DT / d->flywheel + c->revs / RPM, x = limit((now - (c->wheel[2] + c->wheel[3]) * .5f * ratio(d, c->gear)) * d->flywheel / DT, -2 * d->clutch_most * c->clutch, 2 * d->clutch_most * c->clutch), c->revs = (now - x * DT / d->flywheel) * RPM;
    if (c->revs < 400) c->revs = 400, c->clutch = 0;
    if (c->revs > b->max_revs * 1.2f) c->revs = b->max_revs * 1.2f;
    x = limit(x * ratio(d, c->gear) / (up * .1f), -rear * grip, rear * grip);
    { float dir[3], one[3], force[3], o[2]; const float l = b->z[0] - b->z[1], s = m->steer;       /* the inner wheel turns further */
      for (i = 0; i < 2; i++) o[i] = fabsf(s) < 1e-4f ? s : atanf(l / (l / tanf(s) + (i ? -b->half[0] : b->half[0])));
      if (o[0] * s < 0) o[0] = s;
      if (o[1] * s < 0) o[1] = s;
      for (i = 0; i < 4; i++) {                          /* how the wheels stand on the ground; they give way a little when the car turns */
        const float y = limit(c->spin[1], -.05f, .05f), a = i < 2 ? o[i] - y : y, sn = sinf(a), cs = cosf(a); float r[3], g[3], q;
        for (cross(normal[i], f, r), q = fmaxf(1e-3f, sqrtf(dot(r, r))), k = 0; k < 3; k++) r[k] /= q;
        for (cross(r, normal[i], g), k = 0; k < 3; k++) fore[i][k] = g[k] * cs + r[k] * sn, side[i][k] = r[k] * cs - g[k] * sn;
      }
      for (now = 0, k = 0; k < 3; k++) dir[k] = fore[2][k] + fore[3][k];
      for (now = fmaxf(1e-3f, sqrtf(dot(dir, dir))), k = 0; k < 3; k++) dir[k] /= now, one[k] = mid[k], force[k] = dir[k] * x;
      wr2_phys_push(c, 1, (const float (*)[3])&one, (const float (*)[3])&force, DT);
      for (x = limit(dot(c->vel, dir) * c->mass / DT, -all * grip * m->brake, all * grip * m->brake), k = 0; k < 3; k++) force[k] = -dir[k] * x;
      wr2_phys_push(c, 1, (const float (*)[3])&one, (const float (*)[3])&force, DT); }
    /* the tyres hold the car against sliding aside */
    for (x = fmaxf(0, 1 - v * .3f), part = 0; part < 2; part++) {
        for (i = 0; i < 4; i++) {
            float p[3], along, across, slip, hold;
            speed_at(c, lever[i], p), along = dot(p, fore[i]), across = dot(p, side[i]), slip = fabsf(across) / (hypotf(along, across) + 1e-4f + x), slip = across > 0 ? -slip : slip;
            hold = powf(fminf(1, (i < 2 ? 4.5f : 5) * fabsf(slip + m->slip[i]) * .5f), .3f) * grip * m->load[i], m->slip[i] = slip;
            for (k = 0; k < 3; k++) push[i][k] = side[i][k] * (across > 0 ? -hold : hold);
            if (touch >> i & 1) c->wheel[i] = along / (up * .1f);
        }
        wr2_phys_push(c, 4, (const float (*)[3])hub, (const float (*)[3])push, DT / 2);
    }
    c->vel[1] -= DT * G;
    for (i = 0; i < 4; i++) c->turn[i] = fmodf(c->turn[i] + c->wheel[i] * DT, 6.2831853f);
    for (k = 0; k < 3; k++) sum += fabsf(c->pos[k]) + fabsf(c->vel[k]) * 100 + fabsf(c->spin[k]) * 100;
    if (!(sum < 1e6f) || c->pos[1] < -4000) m->there = 0, m->busy = 0;
    c->steer = m->steer, c->power = sqrtf(dot(c->vel, c->vel));                           /* power: here its speed */
    if (c->hurt.on && c->hurt.blows) { 
        if (m->counted < c->hurt.blows - WR2_BLOWS) m->counted = c->hurt.blows - WR2_BLOWS;
        for (; m->counted < c->hurt.blows; m->counted++) { const float hard = c->hurt.blow[m->counted % WR2_BLOWS].hard; if (hard > 120) c->hurt.motor += (hard - 120) * .22f; if (hard > 220) m->asleep = 1; }      /* a hard one and it stays where it is, two and it burns */
        wr2_damage_sum(&c->hurt);
        if (c->hurt.dead) m->asleep = 1;
    }
}

/* ---- each step */
static void enter(int i, int street, float t, float side, float speed, float front, float rear) { seen *o = &g_seen[i]; o->t = t, o->side = side, o->speed = speed, o->front = front, o->rear = rear, o->next = g_first[street], g_first[street] = i; }
void traffic_step(const traffic_racer *r, int n)
{
    int i, k, used[SEEN], nused = 0;
    if (!g_cars || !g_ground) return;
    if (n > RACERS) n = RACERS;
    if (g_since < 10 && (g_since += DT) >= 10) memset(g_shut, 0, g_net.nstreets);
    for (i = 0; i < g_cars; i++) {
        mover *m = &g_car[i]; float off;
        m->busy = fmaxf(0, m->busy - DT);
        if (m->there) {
            m->far = nearest(m->c.pos, r, n), m->solid = m->far < g_net.solid;
            m->t = project(m->way[0], m->t, m->c.pos, &m->side, &off);
            while (m->t >= 1 && m->way[1] >= 0) { m->t = (m->t - 1) * g_net.street[m->way[0]].length / g_net.street[m->way[1]].length; for (k = 0; k + 1 < WAYS; k++) m->way[k] = m->way[k + 1]; m->way[WAYS - 1] = -1, ring(m), m->t = project(m->way[0], m->t, m->c.pos, &m->side, &off); }
            m->t = limit(m->t, 0, 1);
            if (off > 250 && !m->asleep) { float t, f[3]; const int s = (axis(&m->c, 2, f), street_of(m->c.pos, f, &t)); if (s >= 0) { for (k = 0; k < WAYS; k++) m->way[k] = -1; m->way[0] = s, m->t = t, ring(m), m->lane = m->wishes = 0; } else m->asleep = 1; }
            if ((m->still += DT) >= 5) { if (apart(m->c.pos, m->still_at) < 50 && m->stop < 0 && (!m->follows || m->c.m[1][1] < .5f)) m->asleep = 1; m->still = 0, memcpy(m->still_at, m->c.pos, 12); }        /* it cannot get on */
            if (m->way[1] < 0 && m->t >= 1) m->asleep = 1;
        }
        if ((!m->there || m->far > g_net.beam) && m->busy <= 0) put(m, r, n, g_net.solid, g_net.beam);
    }
    for (i = 0; i < g_cars; i++) if (g_car[i].there) { const mover *m = &g_car[i]; float p[3], d[3], v; wr2_street_at(&g_net, m->way[0], m->t, p, d, NULL), v = dot(m->c.vel, d) / fmaxf(1e-3f, sqrtf(dot(d, d))); enter(i, m->way[0], m->t, m->side, v, m->d->body.hi[2], -m->d->body.lo[2]), used[nused++] = m->way[0]; }
    for (i = 0; i < n; i++) {                            /* the players, wherever they drive */
        float p[3], d[3], side = 0, off = 0, t = g_racer[i].t; int s = g_racer[i].street;
        if (s >= 0) { t = project(s, t, r[i].pos, &side, &off); if (t >= 1 || t <= 0) s = -1; }
        if (s < 0 || (g_count + i) % 8 == 0) { s = street_of(r[i].pos, NULL, &t); if (s >= 0) t = project(s, t, r[i].pos, &side, &off); }
        if (!i) g_count++;
        g_racer[i].street = s, g_racer[i].t = t;
        if (s < 0) continue;
        wr2_street_at(&g_net, s, limit(t, 0, 1), p, d, NULL), enter(TRAFFIC_MOST + i, s, limit(t, 0, 1), side, dot(r[i].vel, d) / fmaxf(1e-3f, sqrtf(dot(d, d))), r[i].front, r[i].rear), used[nused++] = s;
    }
    for (i = 0; i < g_cars; i++) if (g_car[i].there) {
        mover *m = &g_car[i];
        plan(i);
        m->siren = fmaxf(0, m->siren - DT), m->stood = m->c.power < 1 ? m->stood + DT : 0;
        if (m->asleep) { if (m->signs != 3) m->signs = 3, m->sign_for = 0; else m->sign_for = fmodf(m->sign_for + DT, 1); }
        if (m->asleep) m->steer = 0, m->gas = 0, m->brake = 1, m->horn = 0; else steering(m), pedals(m);
    }
    while (nused) g_first[used[--nused]] = -1;
    for (i = 0; i < g_cars; i++) if (g_car[i].there) drive(i);
}
static int meet(wr2_phys *c, const wr2_car_data *d, float at[3], float *hard)
{
    int i, met = 0; float h; mover *m;
    for (*hard = 0, i = 0; i < g_cars; i++) if (m = &g_car[i], m->there && m->solid && apart(c->pos, m->c.pos) < 200 && (h = wr2_phys_crash(c, d, &m->c, &m->d->body)) > 0) { met = 1, m->shock = 1; if (m->siren <= 0 && h > 1) m->siren = g_net.model[m->model].siren_for; if (h > *hard) *hard = h, memcpy(at, c->pos, 12); }
    return met;
}
static int bump(loose_car *b, float at[3], float *hard)  /* N.I.C.E. 2's cars are a box */
{
    static wr2_car_data d; wr2_phys c;
    wr2_box_from(&c, &d, b);
    if (!meet(&c, &d, at, hard)) return 0;
    wr2_box_to(b, &c);
    return 1;
}
static int list(drive_stranger *o, int most)
{
    int i, n = 0;
    for (i = 0; i < g_cars && n < most; i++) if (g_car[i].there) { const mover *m = &g_car[i]; memcpy(o[n].pos, m->c.pos, 12), memcpy(o[n].vel, m->c.vel, 12), o[n].half[0] = m->d->body.hi[0], o[n].half[1] = (m->d->body.hi[2] - m->d->body.lo[2]) / 2, o[n++].resets = m->resets * 32 + i; }
    return n;
}
const drive_strangers traffic_strangers = {meet, bump, list};
void traffic_struck(int car, const float at[3], const float dv[3], float keeps, float hurt, int stops)
{
    mover *m = &g_car[car]; wr2_phys *c = &m->c; float r[3], a[3], b[3], t[3], l = 0; int i, k; static const float along[3];
    if (car >= g_cars || !m->there) return;
    for (k = 0; k < 3; k++) r[k] = at[k] - c->pos[k], c->vel[k] = c->vel[k] * keeps + dv[k], l += r[k] * r[k];
    cross(r, dv, t);
    for (i = 0; i < 3; i++) for (a[i] = b[i] = 0, k = 0; k < 3; k++) a[i] += c->m[k][i] * r[k], b[i] += c->m[k][i] * dv[k] * 10;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) c->spin[i] += limit((i == 2 ? -1 : 1) * c->m[k][i] * t[k] * 5 / fmaxf(l, 100), -2, 2);
    if (c->hurt.on) { if (dot(b, b) > 0) wr2_damage_hit(&c->hurt, a, b, along); c->hurt.motor += hurt, c->hurt.body += hurt, wr2_damage_sum(&c->hurt); }
    m->shock = 1, m->shot = 1;
    if (stops || c->hurt.dead) m->asleep = 1;
}
int traffic_stopped(int car) { const mover *m = &g_car[car]; return car < g_cars && m->there && m->asleep && (m->shot || m->c.hurt.blows); }
void traffic_look(int car, traffic_view *v)
{
    const mover *m = &g_car[car]; const wr2_phys *c = &m->c; drive_pose *p = &v->pose; int i, k; const float up = m->d ? m->d->body.radius[0] : 0;
    memset(v, 0, sizeof *v), v->model = m->model;
    if (car >= g_cars || !m->there) return;
    v->there = 1, v->brakes = m->brake > .05f, v->horn = (float)m->horn, v->siren = m->siren, v->signs = m->sign_for < .5f ? m->signs : 0, v->revs = c->revs, v->gas = m->gas, memcpy(v->vel, c->vel, 12);
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) p->axis[i][k] = c->m[k][i];
    for (k = 0; k < 3; k++) p->pos[k] = c->pos[k] - p->axis[1][k] * up;
    for (i = 0; i < 4; i++) p->spring[i] = c->travel[i] + up, p->turn[i] = c->turn[i];
    p->steer = c->steer, p->speed = dot(c->vel, p->axis[2]), p->pace = c->power, p->brakes = v->brakes, p->gear = c->gear, p->rpm = c->revs, p->resets = m->resets;
}
void traffic_check(int car, traffic_state *s)
{
    const mover *m = &g_car[car];
    memset(s, 0, sizeof *s);
    if (car >= g_cars || !m->there) return;
    s->there = 1, s->solid = m->solid, s->asleep = m->asleep, s->waits = m->stop >= 0, s->street = m->way[0], s->lane = m->lane, s->resets = m->resets, s->far = m->far, s->speed = m->c.power, s->allowed = m->allowed, s->up = m->c.m[1][1], s->aside = m->side - m->aim;
}
