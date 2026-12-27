/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what shows the way, see guide.h. */
#include "guide.h"
#include "wr2drive/rival.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float head /* waves the light has run */, tail /* it goes out behind this */, lit /* 0 = blue, 1 = the colour of the speed */; int on, here, ends; uint8_t colour[3]; } light;
static wr2_track g_t; static wr2_spot g_at;
static float *g_bow;                                     /* radius of the track as its points lie, m; > 0 to the right, 0 straight */
static int *g_next, *g_tight /* the next bend from each point on; of at most 100 m */, *g_kind;
static wr2_bend *g_bend; static wr2_board *g_board; static light *g_light; static int g_nbends, g_nboards;
static const wr2_streets *g_net;
static float g_m[3][2], g_pos[3];                        /* of the map: right and ahead on the ground */
static guide_arrow g_arrow; static float g_pace /* m/s */, g_grip = 1;

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static int wrap(int i) { return (i % g_t.n + g_t.n) % g_t.n; }
static float bent(float radius) { return radius ? 1 / radius : 0; }
static void column(const wr2_node *a, int c, float *o) { int k; for (k = 0; k < 3; k++) o[k] = a->m[3 * k + c]; }

void guide_clear(void)
{
    wr2_track_free(&g_t), free(g_bow), free(g_next), free(g_tight), free(g_kind), free(g_bend), free(g_board), free(g_light);
    g_bow = NULL, g_next = g_tight = g_kind = NULL, g_bend = NULL, g_board = NULL, g_light = NULL, g_nbends = g_nboards = 0;
    memset(&g_at, 0, sizeof g_at), g_at.at = -1, memset(&g_arrow, 0, sizeof g_arrow);
}
void guide_streets(const wr2_streets *s) { g_net = s; }

/* the circle through a point and those two before and after it, on the ground there */
static float bow(int i)
{
    const wr2_node *p = &g_t.node[i]; float up[3], right[3], a[3], b[3], mid = 0, chord = 0, l, m, side = 0; int k;
    for (column(p, 1, up), column(p, 0, right), k = 0; k < 3; k++) a[k] = g_t.node[wrap(i - 2)].pos[k] - p->pos[k], b[k] = g_t.node[wrap(i + 2)].pos[k] - p->pos[k];
    for (l = dot(a, up), m = dot(b, up), k = 0; k < 3; k++) a[k] -= l * up[k], b[k] -= m * up[k];
    if (!((l = sqrtf(dot(a, a))) > .01f) || !((m = sqrtf(dot(b, b))) > .01f)) return 0;
    for (k = 0; k < 3; k++) { const float x = a[k] * (l + m) / 2 / l, y = b[k] * (l + m) / 2 / m, h = (x + y) / 2; chord += (y - x) * (y - x), mid += h * h, side += h * right[k]; }
    if ((mid = sqrtf(mid)) <= .002f) return 0;
    return (chord / (8 * mid) + mid / 2) * (side < 0 ? -.1f : .1f);
}
/* where a bend is tightest, and from each point on the next such place; -1 = none on the whole track */
static void bends(float most, int *next)
{
    int i, j, d, way, last = -1;
    for (i = 0; i < g_t.n; i++) {
        const float r = g_bow[i], s = r > 0 ? 1.f : -1.f; float f[2][3], p[2]; int end[2], ok = r && fabsf(r) <= most;
        next[i] = -1;
        for (p[0] = p[1] = s * bent(r), d = 1; ok && d < 3; d++) for (j = 0; j < 2; j++) { const float k = s * bent(g_bow[wrap(i + (j ? d : -d))]); ok &= k <= p[j], p[j] = k; }
        if (!ok) continue;
        for (j = 0; j < 2; j++) {                        /* as far as it only opens */
            float was = fabsf(r);
            for (end[j] = i, way = j ? 1 : -1, d = 1; d <= 5 + (int)(fabsf(r) / 3.2f); d++) { const float x = g_bow[wrap(i + way * d)]; if (!x || fabsf(x) > 500 || x * r <= 0 || fabsf(x) < was) break; was = fabsf(x), end[j] = wrap(i + way * d); }
            column(&g_t.node[end[j]], 2, f[j]);
        }
        if (dot(f[0], f[1]) <= .98f) next[i] = i;        /* it turns by 11 degrees at least */
    }
    for (i = 2 * g_t.n - 1; i >= 0; i--) { const int k = i % g_t.n; if (next[k] == k) last = k; else if (last >= 0) next[k] = last; }
}
static int kind_of(int a)                                /* of the bend whose tightest place is a */
{
    const int b = g_next[wrap(a + 1)]; const float r = g_bow[a], q = g_bow[b], d = (g_t.node[b].along - g_t.node[a].along) * .1f; float x = r; int k;
    if (r * q < 0 && fabsf(q) < 100 && fabsf(r) < 100 && d > 0 && d < fminf(40, 1.5f * fabsf(r))) return r > 0 ? GUIDE_DOUBLE : -GUIDE_DOUBLE;
    if (g_t.radius[a] && fabsf(x = (bent(r) + bent(g_t.radius[a])) / 2) > 1e-6f) x = 1 / x;
    k = (int)fminf(2, sqrtf(fabsf(x)) / 6.24f + .25f);
    return (g_t.radius[a] ? g_t.radius[a] : r) > 0 ? 3 - k : k - 3;
}
int guide_track(const wr2_node *node, int n, const wr2_bend *bend, int nbends, const wr2_board *board, int nboards)
{
    int i, j; float *old;
    guide_clear();
    if (!node || !wr2_track_make(&g_t, node, n)) return 0;
    g_bow = malloc(g_t.n * sizeof *g_bow), old = malloc(g_t.n * sizeof *old), g_next = malloc(g_t.n * sizeof *g_next), g_tight = malloc(g_t.n * sizeof *g_tight), g_kind = calloc(g_t.n, sizeof *g_kind);
    if (!g_bow || !old || !g_next || !g_tight || !g_kind) { free(old), guide_clear(); return 0; }
    for (i = 0; i < g_t.n; i++) g_bow[i] = bow(i);
    for (j = 0; j < 2; j++) for (memcpy(old, g_bow, g_t.n * sizeof *old), i = 0; i < g_t.n; i++) { const float x = (bent(old[wrap(i - 1)]) + bent(old[i]) + bent(old[wrap(i + 1)])) / 3; g_bow[i] = fabsf(x) >= 1e-4f ? 1 / x : 0; }
    free(old), bends(350, g_next), bends(100, g_tight);
    for (i = 0; i < g_t.n; i++) if (g_next[i] >= 0) g_kind[i] = kind_of(g_next[i]);
    if (nbends > 0 && nboards > 0 && (g_bend = malloc(nbends * sizeof *bend)) && (g_board = malloc(nboards * sizeof *board)) && (g_light = calloc(nbends, sizeof *g_light)))
        memcpy(g_bend, bend, nbends * sizeof *bend), memcpy(g_board, board, nboards * sizeof *board), g_nbends = nbends, g_nboards = nboards;
    for (i = 0; i < g_nbends; i++) if (g_t.node[wrap(g_bend[i].from)].tunnel) for (j = g_bend[i].first; j < g_bend[i].first + g_bend[i].count; j++) { wr2_board *b = &g_board[j]; int k; for (k = 0; k < 3; k++) b->pos[k] += b->m[3 * k] * (b->look & 1 ? 15.f : -15.f); }      /* off the wall */
    return 1;
}

static void speed_colour(float haste, uint8_t *c)        /* green, yellow = just right, red */
{
    const float x = clamp((haste - 1) * 2.5f, -1, 1);
    c[0] = (uint8_t)(255 * fminf(1, 1 + x)), c[1] = (uint8_t)(255 * fminf(1, 1 - x)), c[2] = 0;
}
static int covers(const wr2_bend *b, int i) { return b->from <= b->to ? b->from <= i + 5 && b->to >= i - 5 : b->from <= i + 5 || b->to >= i - 5; }
static void boards(int on, int near, float haste, float dt)
{
    int i, j = -1; float a[3], b[3];
    for (i = 0; i < g_nbends; i++) g_light[i].here = 0;
    if (on) {                                            /* those of this bend, and of the next one if it goes on from there */
        for (j = 0; j < g_nbends && g_bend[j].to <= g_at.at; j++) ;
        for (j %= g_nbends, i = 0; i < 2 && i < g_nbends; i++) {
            const int k = (j + i) % g_nbends; light *l = &g_light[k];
            if (i) { column(&g_t.node[wrap(g_bend[j].to)], 2, a), column(&g_t.node[wrap(g_bend[k].from)], 2, b); if (dot(a, b) < .5f) break; }
            if (!l->on) l->head = l->lit = 0;
            l->on = l->here = 1, l->ends = 0, l->tail = -1, speed_colour(haste, l->colour);
        }
    }
    for (i = 0; i < g_nbends; i++) {
        light *l = &g_light[i];
        if (!l->on) continue;
        l->head += dt;                                   /* a wave a second */
        if (!l->here) { if (!l->ends) l->ends = 1, l->tail = l->head - .99f - floorf(l->head + .01f); else l->tail += dt; if (l->tail >= 1) { l->on = 0; continue; } }
        l->lit = near && g_tight[g_at.at] >= 0 && covers(&g_bend[i], g_tight[g_at.at]) ? fminf(1, l->lit + 2 * dt) : fmaxf(0, l->lit - .5f * dt);
    }
}
void guide_step(const float pos[3], const float ahead[3], const float vel[3], float grip, int arrows, float dt)
{
    float road[3], haste, way = 0, to = 1e9f, far; int a, kind = 0, nodes = 0, near; uint8_t c[3];
    if (!g_t.n) return;
    g_pace = sqrtf(dot(vel, vel)), g_grip = clamp(grip, .2f, 3);
    wr2_track_find(&g_t, pos, &g_at), memcpy(road, g_at.m[2], 12);
    haste = wr2_track_haste(&g_t, &g_at, vel, grip, .6f, &nodes), speed_colour(haste, c);
    if ((a = g_next[g_at.at]) >= 0) { to = g_t.node[a].along - g_t.node[g_at.at].along; if (to < 0) to += g_t.length; }
    way = g_t.node[wrap(g_at.at + nodes)].along - g_t.node[g_at.at].along;
    if (way < 0) way += g_t.length;
    far = fmaxf(1000, sqrtf(dot(vel, vel)) * 10 + way), near = to - 300 * g_arrow.shown <= far;
    if (dot(ahead, road) < 0 && dot(vel, road) < -1) kind = GUIDE_BACK, c[0] = 255, c[1] = 0; else if (near) kind = g_kind[g_at.at];
    if (kind && (arrows == GUIDE_CLASSIC || kind == GUIDE_BACK || g_arrow.kind == 0)) g_arrow.kind = kind;
    g_arrow.shown = kind ? fminf(1, g_arrow.shown + 2 * dt) : fmaxf(0, g_arrow.shown - .5f * dt);
    for (a = 0; a < 3; a++) g_arrow.colour[a] = c[a] / 255.f;
    if (arrows != GUIDE_CLASSIC && g_arrow.kind != GUIDE_BACK) g_arrow.kind = 0;
    else if (arrows != GUIDE_CLASSIC && kind != GUIDE_BACK) g_arrow.colour[0] = 1, g_arrow.colour[1] = 0;     /* it fades in its own colour */
    if (g_nbends) boards(arrows == GUIDE_ARCADE, near, haste, dt);
}
void guide_turn(guide_arrow *a) { *a = g_arrow; if (!g_t.n || !a->kind) memset(a, 0, sizeof *a); }

int guide_lights(const float eye[3], guide_light *o, int most)
{
    int i, j, k, r, n = 0;
    for (i = 0; i < g_nbends; i++) for (j = g_bend[i].first; g_light[i].on && j < g_bend[i].first + g_bend[i].count && n < most; j++) {
        const wr2_board *b = &g_board[j]; const light *l = &g_light[i]; const float part = b->wave - floorf(b->wave), size = b->look & 0x10 ? 4.f : 2.f; float x, d[3], bright;
        if (b->wave > l->head || l->tail > part) continue;
        for (x = 0, k = 0; k < 3; k++) d[k] = b->pos[k] - eye[k], x += d[k] * b->m[3 * k];
        if (!((b->look & 1 && x < 0) || (b->look & 2 && x > 0)) || dot(d, d) > 15360.f * 15360) continue;       /* only from the side it is meant for */
        x = l->head - b->wave, x -= floorf(x), bright = x <= .1f ? 10 * x : (1 - x) / .9f;
        for (r = 0; r < 3; r++) { for (k = 0; k < 3; k++) o[n].at[r][k] = b->m[3 * r + k] * size; o[n].at[r][3] = b->pos[r] + (r == 1) * 25; }
        for (k = 0; k < 3; k++) o[n].colour[k] = (uint8_t)(l->colour[k] * l->lit + (k ? 255 : 0) * (1 - l->lit));
        o[n++].colour[3] = (uint8_t)(255 * bright);
    }
    return n;
}
int guide_line(float at[GUIDE_LINE][3][4])
{
    int i, k, r;
    if (!g_t.n || g_at.at < 0) return 0;
    for (i = 0; i < GUIDE_LINE; i++) { const wr2_node *a = &g_t.node[wrap(g_at.at + 1 + i)]; for (r = 0; r < 3; r++) for (at[i][r][3] = a->pos[r] + a->m[3 * r] * a->ideal, k = 0; k < 3; k++) at[i][r][k] = a->m[3 * r + k]; }
    return GUIDE_LINE;
}

/* How fast may each point be passed? From behind to front: a bend by its radius, slope aside and the borders of speed in the file, as the computer drivers reckon; before it as fast as the
 * brakes still manage. A tenth of the grip is kept in hand, for hands are not a computer */
int guide_strip(guide_piece *o, int most, int all)
{
    static float may[2 * GUIDE_STRIP + 2], seen[2 * GUIDE_STRIP + 2], far[2 * GUIDE_STRIP + 2]; const float A = .9f * 9.81f * g_grip, reach = clamp(g_pace * 5, 80, 260); int i, k, n, last, j = 0;
    if (!g_t.n || g_at.at < 0) return 0;
    if (most > GUIDE_STRIP) most = GUIDE_STRIP;
    n = g_t.n - 1 < 2 * GUIDE_STRIP ? g_t.n - 1 : 2 * GUIDE_STRIP;
    for (far[0] = 0, i = 1; i <= n; i++) { float d = g_t.node[wrap(g_at.at + i)].along_ideal - g_t.node[wrap(g_at.at + i - 1)].along_ideal; if (d < 0) d += g_t.length_ideal; far[i] = far[i - 1] + clamp(d * .1f, 0, 200); }
    for (last = 1; last < n && last < most && far[last] < reach; last++) ;
    for (i = n; i >= 0; i--) {
        const wr2_node *a = &g_t.node[wrap(g_at.at + i)]; const float r = g_t.radius[wrap(g_at.at + i)], R = fabsf(r); float v = 1000, side, u;
        if (r) v = sqrtf(R * A / fmaxf(.3f, 1 + (r > 0 ? 1.f : -1.f) * a->m[3] * g_grip));
        if (a->speed[0] && a->speed[0] < 255) v = fminf(v, a->speed[0]);
        if (a->speed[1] && a->speed[1] < 255) v = fmaxf(v, a->speed[1]);
        if (i < n && may[i + 1] < v) {                   /* what the bend takes is not there for the brakes */
            u = may[i + 1], side = r ? clamp(u * u / R / A, 0, .95f) : 0, v = fminf(v, sqrtf(u * u + 2 * A * sqrtf(1 - side * side) * (far[i + 1] - far[i])));
        }
        may[i] = fmaxf(v, 1);
    }
    for (i = 0; i <= last; i++) { const float q = g_pace / may[i]; seen[i] = (all ? 1 : clamp((q - .90f) / .08f, 0, 1)) * clamp((far[last] - far[i]) / 30, 0, 1) * clamp(far[i] / 6, .15f, 1); }
    for (i = 0; i < last && j < most; i++) {
        guide_piece *q = &o[j]; int e;
        if (seen[i] <= 0 && seen[i + 1] <= 0) continue;
        for (e = 0; e < 2; e++) {
            const wr2_node *a = &g_t.node[wrap(g_at.at + i + e)]; const float x = clamp((g_pace / may[i + e] - 1) * 10, -1, 1), at = a->along_ideal * .1f;
            for (k = 0; k < 3; k++) q->at[2 * e][k] = a->pos[k] + a->m[3 * k] * (a->ideal - 6) + a->m[3 * k + 1] * 1.2f, q->at[2 * e + 1][k] = a->pos[k] + a->m[3 * k] * (a->ideal + 6) + a->m[3 * k + 1] * 1.2f;
            q->along[e] = e ? q->along[0] + far[i + 1] - far[i] : at, q->colour[e][0] = (uint8_t)(255 * fminf(1, 1 + x)), q->colour[e][1] = (uint8_t)(230 * fminf(1, 1 - x)), q->colour[e][2] = 0, q->colour[e][3] = (uint8_t)(255 * seen[i + e]);
        }
        j++;
    }
    return j;
}
static float outside(const wr2_node *a, const float *pos, float *high)       /* m from the border of the road at this point */
{
    float d[3], r[3], u[3], x; int k;
    for (column(a, 0, r), column(a, 1, u), k = 0; k < 3; k++) d[k] = pos[k] - a->pos[k];
    return x = dot(d, r), *high = dot(d, u) * .1f, fmaxf(x - a->right * .1f, a->left * .1f - x) * .1f;
}
int guide_off(const float pos[3], guide_astray *o)
{
    float d[3], best = 1e30f, high, apart; int i, k, near = -1;
    memset(o, 0, sizeof *o), o->beyond = -1;
    if (!g_t.n || g_at.at < 0) return 0;
    o->beyond = fmaxf(g_at.offset - g_at.right, g_at.left - g_at.offset) * .1f;
    { const wr2_node *a = &g_t.node[g_at.at]; for (i = g_at.at; (apart = g_t.node[i].along - a->along, apart < 0 ? apart + g_t.length : apart) < 200 && wrap(i + 1) != g_at.at; i = wrap(i + 1)) ; }
    for (k = 0; k < 3; k++) o->to[k] = g_t.node[i].pos[k] + g_t.node[i].m[3 * k] * g_t.node[i].ideal;
    if (o->beyond < 3) return 1;
    for (i = 0; i < g_t.n; i++) { for (k = 0; k < 3; k++) d[k] = pos[k] - g_t.node[i].pos[k]; if (dot(d, d) < best) best = dot(d, d), near = i; }
    apart = fabsf(g_t.node[near].along - g_at.along), apart = fminf(apart, g_t.length - apart);
    o->other = apart > 1000 && outside(&g_t.node[near], pos, &high) < 5 && fabsf(high) < 4;
    return 1;
}

/* ---- the map: 36 dm a pixel */
#define SCALE 36.f
static void on_map(const float *p, float *o) { const float x = p[0] - g_pos[0], z = p[2] - g_pos[2]; o[0] = (x * g_m[0][0] + z * g_m[0][1]) / SCALE, o[1] = -(x * g_m[1][0] + z * g_m[1][1]) / SCALE; }
static void stroke(guide_map *m, const float *p, const float *q, float wide, float dx, float dy, int grey, float solid)       /* cut at the edge */
{
    float a[2] = {p[0] + dx, p[1] + dy}, d[2] = {q[0] - p[0], q[1] - p[1]}, from = 0, to = 1; int k; guide_stroke *s;
    if (m->nstrokes >= (int)(sizeof m->stroke / sizeof *m->stroke) || solid <= 0) return;
    for (k = 0; k < 2; k++) {
        float x = (-GUIDE_MAP - a[k]) / (d[k] ? d[k] : 1e-9f), y = (GUIDE_MAP - a[k]) / (d[k] ? d[k] : 1e-9f);
        from = fmaxf(from, fminf(x, y)), to = fminf(to, fmaxf(x, y));
    }
    if (from >= to) return;
    s = &m->stroke[m->nstrokes++], s->wide = wide, s->colour[0] = s->colour[1] = s->colour[2] = (uint8_t)grey, s->colour[3] = (uint8_t)(255 * fminf(1, solid));
    for (k = 0; k < 2; k++) s->a[k] = a[k] + d[k] * from, s->b[k] = a[k] + d[k] * to;
}
void guide_map_begin(guide_map *m, const float pos[3], const float ahead[3])
{
    const float l = hypotf(ahead[0], ahead[2]), far = 1.5f * GUIDE_MAP * SCALE; int i, j; float p[3], q[2], was[2], along[3], bend[3];
    m->nstrokes = m->nmarks = 0, memcpy(g_pos, pos, 12);
    if (l > .1f) g_m[1][0] = ahead[0] / l, g_m[1][1] = ahead[2] / l; else if (!g_m[1][0] && !g_m[1][1]) g_m[1][1] = 1;
    g_m[0][0] = g_m[1][1], g_m[0][1] = -g_m[1][0];
    if (g_net) for (i = 0; i < g_net->nstreets && m->nstrokes < 2000; i++) {
        const wr2_street *s = &g_net->street[i]; const float *a = g_net->node[s->from].pos, *b = g_net->node[s->to].pos, reach = far + s->length;
        if ((s->other >= 0 && s->other < i) || hypotf(a[0] - pos[0], a[2] - pos[2]) > reach || hypotf(b[0] - pos[0], b[2] - pos[2]) > reach) continue;       /* both ways are one street */
        for (on_map(a, was), j = 1; j <= 8; j++) wr2_street_at(g_net, i, j / 8.f, p, along, bend), on_map(p, q), stroke(m, was, q, 2, 0, 0, 128, g_t.n ? .5f : .75f), memcpy(was, q, 8);
    }
    if (g_t.n && g_at.at >= 0) {
        const int whole = g_t.n <= 520, half = whole ? (g_t.n + 3) / 4 * 2 : 260; int pass;       /* of a long one only what lies ahead and behind, fading */
        for (pass = 0; pass < 2; pass++) for (on_map(g_t.node[wrap(g_at.at - half)].pos, was), i = 2 - half; i <= half; i += 2) {
            on_map(g_t.node[wrap(g_at.at + i)].pos, q), stroke(m, was, q, 3.5f, pass ? 0.f : 1.f, pass ? 0.f : 2.f, pass ? 255 : 0, whole ? 1 : (half - abs(i)) / 128.f), memcpy(was, q, 8);
        }
        on_map(g_t.node[0].pos, q);
        if (fabsf(q[0]) < GUIDE_MAP - 6 && fabsf(q[1]) < GUIDE_MAP - 6) {
            guide_mark *o = &m->mark[m->nmarks++]; float f[3]; column(&g_t.node[0], 2, f);
            o->what = GUIDE_START, o->at[0] = q[0], o->at[1] = q[1], o->size = 12, memset(o->colour, 255, 4), o->turn = atan2f(f[0] * g_m[0][0] + f[2] * g_m[0][1], f[0] * g_m[1][0] + f[2] * g_m[1][1]);
        }
    }
}
void guide_map_spot(guide_map *m, const float pos[3], int what, float size, const uint8_t colour[4])
{
    guide_mark *o = &m->mark[m->nmarks]; float q[2], most;
    if (m->nmarks >= (int)(sizeof m->mark / sizeof *m->mark)) return;
    on_map(pos, q), most = fmaxf(fabsf(q[0]), fabsf(q[1])), o->what = what, o->turn = 0, o->size = size, memcpy(o->colour, colour, 4);
    if (most > 60) { if (what != GUIDE_CROSS) return; o->what = GUIDE_POINTER, o->turn = atan2f(q[0], -q[1]), q[0] *= 60 / most, q[1] *= 60 / most; }
    memcpy(o->at, q, 8), m->nmarks++;
}
