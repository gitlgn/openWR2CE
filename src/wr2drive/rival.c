/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see rival.h. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "rival.h"
#define G 9.81f

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void  cross(const float *a, const float *b, float *o) { o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0]; }
static void  unit(float *a) { float l = sqrtf(dot(a, a)); int k; if (l > 1e-6f) for (k = 0; k < 3; k++) a[k] /= l; }
static float clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static int   wrap(const wr2_track *t, int i) { i %= t->n; return i < 0 ? i + t->n : i; }
static float loop(float x, float all) { return x - all * floorf(x / all + .5f); }       /* -all / 2 .. all / 2 */

/* ---- the track */
int wr2_track_make(wr2_track *t, const wr2_node *node, int n)
{
    int i, same = 0;
    memset(t, 0, sizeof *t);
    if (n < 8 || !(node[n - 1].along > 100) || !(node[n - 1].along_ideal > 100) || !(t->node = malloc((size_t)n * sizeof *node)) || !(t->radius = malloc((size_t)n * sizeof(float)))) { wr2_track_free(t); return 0; }
    memcpy(t->node, node, (size_t)n * sizeof *node), t->n = n - 1, t->length = node[n - 1].along, t->length_ideal = node[n - 1].along_ideal;
    for (i = 0; i < n; i++) {
        float k[3], x; int j;
        for (j = 0; j < 3; j++) x = node[wrap(t, i + j - 1)].radius, k[j] = x ? 1 / x : 0;
        x = (2 * k[1] + k[0] + k[2]) / 4, t->radius[i] = fabsf(x) > 1e-4f ? 1 / x : 0;
        same = i && !memcmp(node[i].speed, node[i - 1].speed, 2) ? same + 1 : 0;
        if (same >= 16) t->node[i].speed[0] = t->node[i].speed[1] = 0;
    }
    return 1;
}
void wr2_track_free(wr2_track *t) { free(t->node), free(t->radius), memset(t, 0, sizeof *t); }

static void column(const wr2_node *a, int c, float *o) { int k; for (k = 0; k < 3; k++) o[k] = a->m[3 * k + c]; }
static void on_line(const wr2_node *a, float *o) { int k; for (k = 0; k < 3; k++) o[k] = a->pos[k] + a->m[3 * k] * a->ideal; }
static float before(const wr2_node *a, const float *p) { float f[3], d[3]; int k; for (column(a, 2, f), k = 0; k < 3; k++) d[k] = p[k] - a->pos[k]; return dot(d, f); }
void wr2_track_find(const wr2_track *t, const float pos[3], wr2_spot *s)
{
    int i, k, j, was = s->at, laps = s->laps; const wr2_node *a, *b; float p[2][3], d[3], r[3], x, f, best = 1e30f, q[4][3];
    i = was;
    if (was < 0 || was >= t->n || fabsf(s->offset) > 100) for (j = 0; j < (was < 0 || t->n <= 64 ? t->n : 64); j++) {
        k = was < 0 || t->n <= 64 ? j : wrap(t, was - 32 + j);
        for (int c = 0; c < 3; c++) d[c] = pos[c] - t->node[k].pos[c];
        if (dot(d, d) < best) best = dot(d, d), i = k;
    }
    for (j = 0; j < t->n && before(&t->node[i], pos) < 0; j++) i = wrap(t, i - 1);
    for (; j < t->n && before(&t->node[wrap(t, i + 1)], pos) >= 0; j++) i = wrap(t, i + 1);
    a = &t->node[i], b = &t->node[i + 1];                /* the one after the last is the first again, with the whole length */
    for (j = 0; j < 2; j++) { const wr2_node *c = j ? b : a; for (column(c, 0, r), k = 0; k < 3; k++) d[k] = pos[k] - c->pos[k]; for (x = dot(d, r), k = 0; k < 3; k++) p[j][k] = c->pos[k] + r[k] * x; }
    for (k = 0; k < 3; k++) d[k] = p[1][k] - p[0][k], r[k] = pos[k] - p[0][k];
    f = dot(d, d) > 1e-4f ? clamp(dot(r, d) / dot(d, d), -1, 2) : 0;
    s->at = i, s->part = f, s->laps = laps + (was < 0 ? 0 : was > t->n * 3 / 4 && i < t->n / 4 ? 1 : was < t->n / 4 && i > t->n * 3 / 4 ? -1 : 0);
#define MIX(x, y) ((1 - f) * (x) + f * (y))
    s->along = MIX(a->along, b->along), s->along_ideal = MIX(a->along_ideal, b->along_ideal), s->ideal = MIX(a->ideal, b->ideal), s->left = MIX(a->left, b->left) * .1f, s->right = MIX(a->right, b->right) * .1f, s->island = MIX(a->island, b->island) * .1f;
    for (k = 0; k < 3; k++) for (s->pos[k] = MIX(a->pos[k], b->pos[k]), j = 0; j < 3; j++) s->m[j][k] = MIX(a->m[3 * k + j], b->m[3 * k + j]);
    unit(s->m[2]), cross(s->m[1], s->m[2], s->m[0]), unit(s->m[0]), cross(s->m[2], s->m[0], s->m[1]);
    for (k = 0; k < 3; k++) d[k] = pos[k] - s->pos[k];
    s->offset = dot(d, s->m[0]);
    for (j = 0; j < 4; j++) on_line(&t->node[wrap(t, i - 1 + j)], q[j]);
    for (k = 0; k < 3; k++) p[0][k] = q[2][k] - q[0][k], p[1][k] = q[3][k] - q[1][k];
    for (unit(p[0]), unit(p[1]), k = 0; k < 3; k++) d[k] = MIX(p[0][k], p[1][k]);
    for (x = dot(d, s->m[1]), k = 0; k < 3; k++) s->line[2][k] = d[k] - x * s->m[1][k], s->line[1][k] = s->m[1][k];
    unit(s->line[2]), cross(s->line[1], s->line[2], s->line[0]);
#undef MIX
}
void wr2_track_put(const wr2_track *t, float along, float offset, float pos[3], float forward[3])
{
    int i = 0, k; const wr2_node *a, *b; float f;
    for (along -= t->length * floorf(along / t->length); i < t->n - 1 && t->node[i + 1].along <= along; i++) ;
    a = &t->node[i], b = &t->node[i + 1], f = (along - a->along) / fmaxf(1, b->along - a->along);
    for (k = 0; k < 3; k++) {
        float p = a->pos[k] + a->m[3 * k] * (offset > 1e6f ? a->ideal : offset), q = b->pos[k] + b->m[3 * k] * (offset > 1e6f ? b->ideal : offset);
        pos[k] = p + (q - p) * f, forward[k] = a->m[3 * k + 2];
    }
}
float wr2_track_gap(const wr2_track *t, const wr2_spot *from, const wr2_spot *to) { return loop(to->along - from->along, t->length); }

/* ---- the driver */
void wr2_rival_start(wr2_rival *r, float strength, int favoured) { memset(r, 0, sizeof *r), r->base = r->strength = clamp(strength, .4f, 1), r->favoured = favoured, r->tyre = 1, r->side_of = -1; }
void wr2_rival_band(wr2_rival *r, float ahead, int between, int last, float dt)
{
    float d = fmaxf(0, fabsf(ahead) - 25 * between), want = r->base + (ahead < 0 ? d * d / 15000 : -fminf(.2f, d * d / 15000));
    r->strength += clamp(clamp(want, .4f, last ? r->base : 1) - r->strength, -.05f * dt, .05f * dt);
}

/* point by point ahead, for as long as it would take to stop: how fast may each be passed, and how hard must it brake for that? */
static void look_ahead(wr2_rival *r, const wr2_phys *c, const wr2_track *t, const wr2_spot *s, float strength, float *island, float *side)
{
    float v = sqrtf(dot(c->vel, c->vel)), u = v, vy = c->vel[1], last = s->along_ideal, gone = 0; int j, crest = 0;
    r->limit = 1000, r->demand = r->haste = 0, r->looked = 0, *island = *side = 0, r->may_boost = 1;
    if (v <= 0) return;
    for (j = 1; j < t->n && u > 0; j++) {
        const int i = wrap(t, s->at + j); const wr2_node *a = &t->node[i]; const float radius = t->radius[i], slope = a->m[5], bank = a->m[3], A0 = r->tyre * G * strength; float seg, grip, stop, corner = 1000, turn = 0, spare;
        seg = (a->along_ideal - last) * .1f, last = a->along_ideal;
        if (seg < 0) seg = i < s->at || i == 0 ? seg + t->length_ideal * .1f : 0;
        gone += seg, stop = grip = .98f * A0 * sqrtf(fmaxf(0, 1 - slope * slope)) / sqrtf(fmaxf(.1f, 1 - fabsf(bank)));
        if (u > 1 && seg > 0) {                          /* over a crest it gets light, in a dip heavy */
            float T = seg / u, fall = vy - G * T, up = fmaxf(0, (slope * u - fall) / T), k = clamp(up / G, .2f, 2);
            vy = up * T + fall;
            if (crest || k > 1) grip *= k, stop = fminf(grip, stop);
            crest |= gone > 5;
        }
        if (radius) { const float s_ = radius > 0 ? 1.f : -1.f, R = fabsf(radius); corner = sqrtf(R * fmaxf(0, grip - s_ * bank * u * u / R * r->tyre)), turn = (u * u / R + s_ * bank * G) * sqrtf(fmaxf(0, 1 - bank * bank)); }
        else if (grip <= 0) corner = 1;
        if (a->speed[0] && a->speed[0] < 255) corner = fminf(corner, a->speed[0]);
        if (a->speed[1] && a->speed[1] < 255) corner = fmaxf(corner, a->speed[1]), r->tired = 0;
        if (gone < 10) r->limit = fminf(r->limit, corner);
        if (a->island > 0 && gone < 3 * v + 20 && a->island * .1f > *island) { if (!*island) *side = a->ideal; *island = a->island * .1f; }
        spare = fmaxf(0, stop - turn);
        if (gone <= 50 && spare < .1f * c->grip * G) r->may_boost = 0;      /* a bend that needs all the grip */
        r->haste = fmaxf(r->haste, u / (corner + .001f)), r->looked = j;
        if (seg > 0 && gone >= r->late * v) {
            u = sqrtf(fmaxf(0, u * u - 2 * G * slope * seg)), u = sqrtf(fmaxf(0, u * u - 2 * spare * seg));
            u = sqrtf(fmaxf(0, u * u - 2 * (.5f * 1.2f * c->drag * u * u / c->mass) * seg));
        }
        if (u < v - .01f && v > corner) { const float q = (v - corner) / (v - u); if (q * q > r->demand) r->demand = q * q, r->limit = fminf(r->limit, corner); }
    }
}

float wr2_track_haste(const wr2_track *t, const wr2_spot *s, const float vel[3], float grip, float late, int *nodes)
{
    static wr2_phys c; static wr2_rival r; float island, side;
    memcpy(c.vel, vel, 12), c.grip = grip, c.mass = 1000, r.tyre = grip, r.late = late;
    look_ahead(&r, &c, t, s, 1, &island, &side), *nodes = sqrtf(dot(vel, vel)) > 0 ? r.looked : 0;
    return r.haste;
}

/* Past the others: each takes a strip of the road; it keeps to the nearest free place, or behind them. Our own, simpler than the original's; the distance kept behind is its */
static float make_way(wr2_rival *r, const wr2_track *t, const wr2_other *o, int n, int me, float v, float strength, float *cap)
{
    const wr2_spot *s = o[me].spot; const float reach = fmaxf(1000, v * v / (2 * G * r->tyre) * 10 + 100), room = 5; float lo[32], hi[32], best = 1e9f, to = 1e9f, want = clamp(r->swerve ? r->target : s->ideal, s->left + o[me].half[0], s->right - o[me].half[0]), brake = 0; int i, j, m = 0, first = -1; float near = 1e9f;
    for (i = 0; i < n && m < 32; i++) {
        float gap, wide, len, closing; const wr2_other *a = &o[i];
        if (i == me || a->ghost) continue;
        gap = wr2_track_gap(t, s, a->spot), len = o[me].half[1] + a->half[1], wide = o[me].half[0] + a->half[0], closing = v - a->speed;
        if (gap < -len - 5 || gap > reach) continue;
        if (gap > len + 20 && gap - len > fmaxf(0, closing) * 10 * 3) continue;          /* not within three seconds */
        lo[m] = a->stranger && a->speed < -1 ? -1e6f : a->spot->offset - wide - room, hi[m++] = a->spot->offset + wide + room;        /* the traffic that comes towards it stays on its left */
        if (gap < near) near = gap, first = i;
    }
    if (!m) { r->side_of = -1; return 0; }
    if (r->side_of != first) r->side_of = first, r->side = 0;
    for (i = -1; i < 2 * m; i++) {                       /* the nearest place in nobody's strip: where it wants to be, or a strip's edge */
        const float x = i < 0 ? want : i & 1 ? hi[i / 2] : lo[i / 2]; float cost; int taken = x < s->left + o[me].half[0] || x > s->right - o[me].half[0];
        for (j = 0; j < m; j++) taken |= x > lo[j] + .01f && x < hi[j] - .01f;
        if (taken) continue;
        cost = .5f * fabsf(x - want) + fabsf(x - s->offset) + (r->side && r->side != (x > o[first].spot->offset ? 1 : -1) ? 20 : 0);
        if (cost < best) best = cost, to = x;
    }
    for (i = 0; i < n; i++) {                            /* right in front, or no way past: keep the distance */
        const wr2_other *a = &o[i]; const float gap = i == me ? -1 : wr2_track_gap(t, s, a->spot), len = o[me].half[1] + a->half[1], wide = o[me].half[0] + a->half[0] + 2, closing = v - a->speed, free_ = (gap - len) * .1f, keep = fmaxf(a->stranger ? 4.f : 0.f, fminf(7, v / 6 + .5f)); float q;
        if (i == me || a->ghost || gap < len * .7f || gap > reach || (fabsf(a->spot->offset - s->offset) > wide && (to < 1e8f || fabsf(a->spot->offset - want) > wide))) continue;
        if (closing > 0 && (q = closing * closing / (2 * fmaxf(.1f, free_ - keep)) / (strength * r->tyre * G)) >= .7f) brake = fmaxf(brake, q);
        if (free_ < 1.5f) { q = (free_ - keep) / keep, *cap = fminf(*cap, fmaxf(2, a->speed + (q >= 0 ? 5 * q : fmaxf(-1, 2 * q)))); if (q < -.66f) brake = fmaxf(brake, fminf(1, -q - .5f)); }
    }
    r->demand = fmaxf(r->demand, brake);
    if (to > 1e8f) return brake;
    r->side = to > o[first].spot->offset ? 1 : -1;
    if (fabsf(to - s->ideal) > .5f) r->target = to, r->swerve = 1;
    return brake;
}

static float steering(wr2_rival *r, const wr2_phys *c, const wr2_track *t, const wr2_spot *s, float dt)
{
    const float *side = s->line[0], *up = s->line[1], *on = s->line[2]; float f[3], front[3], flat[3], x, e, tgt, slant, straight, vs, vd, K, want = 0, bend, turn = 0, v = sqrtf(dot(c->vel, c->vel)), weight, l; int k;
    for (k = 0; k < 3; k++) f[k] = c->m[k][2], front[k] = (c->wheel_vel[0][k] + c->wheel_vel[1][k]) * .5f;
    if (r->swerve) r->blend = fminf(1, r->blend + 2 * dt);
    else if (r->blend > 0) r->target = s->ideal, r->blend = fmaxf(0, r->blend - dt * (fabsf(s->offset - s->ideal) <= 8 ? 2 : .5f));
    tgt = clamp(r->swerve || r->blend > 0 ? r->target : s->ideal, s->left, s->right);
    if (s->island > 0) tgt = s->offset >= 0 ? fmaxf(tgt, s->island) : fminf(tgt, -s->island);
    x = ((1 - r->blend) * s->ideal + r->blend * tgt - s->offset) * .1f, e = (x < 0 ? -1 : 1) * (fabsf(x) <= 1 ? x * x : sqrtf(fabsf(x)));
    for (l = dot(up, f), k = 0; k < 3; k++) flat[k] = f[k] - up[k] * l;
    slant = dot(flat, side), straight = dot(flat, on), vs = dot(front, side), vd = dot(front, on), K = clamp(.25f * 16 / (fabsf(vd) + 16), .025f, .5f);
    if (dot(flat, flat) > 1e-8f) want = straight > .1f ? -atanf((slant - K * (e - .15f * vs)) / straight) : slant >= 0 ? -.6f : .6f;
    bend = (1 - s->part) * (t->radius[s->at] ? 1 / t->radius[s->at] : 0) + s->part * (t->radius[s->at + 1] ? 1 / t->radius[s->at + 1] : 0), bend = fabsf(bend) > 1e-4f ? 1 / bend : 0;
    if (bend) x = (tgt - s->ideal) * r->blend * .1f, bend = bend > 0 ? fmaxf(5, bend - x) : fminf(-5, bend - x), turn = vd / bend;
    if (turn && vd) {                                    /* what the tyres slip aside in the bend is steered in beforehand */
        const float sign = bend > 0 ? 1.f : -1.f, side_pull = vd * vd / fabsf(bend) + sign * side[1] * 2.8f * G; float q, p;
        weight = (c->load[0] + c->load[1] + c->load[2] + c->load[3]) / c->mass;
        q = fmaxf(0, side_pull) / (fmaxf(3.33f, weight) * r->tyre * 1.2f), p = powf(fminf(1.5f, q) * 1.15f, 3.3333f);
        x = p / (fmaxf(0, (c->wheel[0] + c->wheel[1]) * .05f * c->radius[0] - 10) / c->slip_less[0] + 1) * c->slip[0], want += sign * asinf(fminf(1, x));
    }
    l = clamp((turn + r->turn) / 2 - c->spin[1], -1, 1), r->turn = turn, x = l * fabsf(l) * 40 / (v + 40) * fminf(1, v / 15);
    if (turn * x >= 0) x *= .2f; else r->slide = fmaxf(r->slide, fminf(1, 3 * fabsf(x)));
    return clamp(want + .5f * x, -.6f, .6f);
}

void wr2_rival_think(wr2_rival *r, wr2_phys *c, const wr2_track *t, const wr2_other *other, int n, int me, int go, float dt)
{
    const wr2_spot *s = other[me].spot; const float v = sqrtf(dot(c->vel, c->vel)), power = r->blend > 0 && r->side_of >= 0 ? fminf(1, 1.15f * r->strength) : r->strength; float cap = 1000, island, side, need, over, lim = 1000, brake = 0, gas = 0, T, d;
    c->reversing = 0, c->handbrake = 0, c->want_steer = 0, c->boost = 0;
    if (!go) { c->gas = 0, c->brake = 1; return; }
    /* no wheel on the ground for five seconds, or not ten metres further: it needs help */
    if (r->pit && r->pit_speed <= 0) r->mark = s->along, r->marked = 1, r->still = 0;     /* ours: it stands there to be mended */
    r->lost = c->touching & 15 ? 0 : r->lost + dt, d = r->marked ? loop(s->along - r->mark, t->length) : 1e9f;
    if (d > 100) r->mark = s->along, r->marked = 1, r->still = 0; else r->still += dt;
    if (r->lost > 5 || r->still > 5) r->reset = 1, r->lost = r->still = 0, r->marked = 0;
    if (!(c->touching & 15)) { c->gas = c->brake = 0; return; }

    r->swerve = 0, look_ahead(r, c, t, s, power, &island, &side);
    if (island > 0 && fabsf(side) >= island * .9f) {     /* ours: on the side where the line passes it, unless it is beside it already. By where the car is now, as below, it would turn back to the line right in front of it */
        const float way = (s->island > 0 ? s->offset : side) < 0 ? -1.f : 1.f, clear = island + 2 + other[me].half[0];
        if (way * s->ideal < clear || way * s->offset < clear) r->swerve = 1, r->target = way * fmaxf(clear, way * s->ideal);
    } else if (island > 0 && fabsf(s->ideal) < island) r->swerve = 1, r->target = (fabsf(s->offset) > 2 ? s->offset : side) >= 0 ? island + 2 + other[me].half[0] : -island - 2 - other[me].half[0];
    if (r->pit == 2) r->swerve = 1, r->target = r->pit_at;
    need = make_way(r, t, other, n, me, v, power, &cap), c->want_steer = steering(r, c, t, s, dt);

    if (r->demand > (r->brake > .25f ? .25f : .98f)) brake = r->demand;
    if (r->demand > .1f) lim = fminf(r->limit, lim);
    lim = fminf(lim, cap); if (r->wait > 0) lim = fminf(lim, r->wait);
    if (r->pit) { lim = fminf(lim, r->pit_speed); if (v > r->pit_speed + 1.5f) brake = fmaxf(brake, fminf(1, (v - r->pit_speed) / 8)); }
    if (brake < .25f) over = (v - lim) * 3.6f, brake = 0, gas = over < -5 ? 1 : over <= 1 ? 1 - fminf(1, (over + 5) / 6) : 0;
    r->brake = clamp(brake, 0, 1);
    if (r->pit && r->pit_speed <= 0) r->brake = 1, gas = 0;
    T = (1 - r->strength) / .6f * 15;                    /* a weak one lifts now and then */
    r->tired = clamp(r->tired + (gas >= 1 ? -dt : 4 * dt), 0, T), gas *= 1 - r->tired / (T + .001f) * (1 - r->strength);
    if (!r->swerve) { if (r->slide > 0) gas = fminf(gas, 1 - r->slide * r->slide); r->slide = fmaxf(0, r->slide - dt); } else r->slide = 0;
    c->brake = fminf(1, fmaxf(need, r->brake)) * .95f, c->gas = gas;
}

void wr2_rival_aid(wr2_rival *r, wr2_phys *c, const wr2_track *t, const wr2_spot *s, int full)
{
    float island, side, over, brake = 0, gas = 0;
    if (!(c->touching & 15) || c->gear < 0 || c->reversing == 1) { r->brake = 0; return; }
    look_ahead(r, c, t, s, 1, &island, &side);
    if (r->demand > (r->brake > .25f ? .25f : .98f)) brake = r->demand;
    if (brake < .25f) over = (sqrtf(dot(c->vel, c->vel)) - r->limit) * 3.6f, brake = 0, gas = over < -5 ? 1 : over <= 1 ? 1 - fminf(1, (over + 5) / 6) : 0;
    r->brake = clamp(brake, 0, 1), c->gas = fminf(c->gas, gas);
    if (full) c->brake = fmaxf(c->brake, r->brake * .95f);
}

/* nitro as in the original: 2 to 10 s at a time where the next 50 m leave grip to spare, 15 times with a filling; who is in front waits longer until the next time */
static float roll(wr2_rival *r) { r->dice = r->dice * 1664525u + 1013904223u; return (r->dice >> 8) / 16777216.f; }
void wr2_rival_boost(wr2_rival *r, wr2_phys *c, int behind, float dt)
{
    const int want = r->may_boost && c->gas >= 1 && fabsf(c->want_steer) <= .2f && c->touching & 15; int late = 0;
    c->boost = 0;
    if (c->nitro <= 0) { r->boost = r->boost_least = r->boost_wait = 0; return; }
    if (r->boost == 0) {
        if (want && c->gear > 1 && c->hurt.heat < .5f && r->boost_wait <= 0 && r->boosts < 15) {
            if (r->boost_late > 0) r->boost_late -= dt, late = 1;
            else c->boost = 1, r->boosts++, r->boost = 2 + 8 * roll(r), r->boost_least = 1.5f - .5f * r->strength, late = 1;
        }
    } else if ((want && c->hurt.heat < .9f) || r->boost_least > 0) c->boost = 1;
    else r->boost_wait = 1 + 2 * roll(r) + behind, r->boost = 0;
    if (!late) r->boost_late = .3f;
    r->boost = fmaxf(0, r->boost - dt), r->boost_least = fmaxf(0, r->boost_least - dt), r->boost_wait = fmaxf(0, r->boost_wait - dt);
}
