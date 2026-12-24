/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/water.c: water <game folder>. First in a made pool, then against every scenery and track of the game, without a window.
 * cc -Isrc -o water tools/water.c src/water.c src/ground.c src/loose.c src/wr2.c src/wr2car.c src/nice2.c src/finer.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "water.h"

static int failed;
#define CHECK(x, ...) ((x) ? 0 : failed++ < 20 ? (printf("FAILED: "), printf(__VA_ARGS__), printf("\n")) : 0)
#define DT (1.f / 60)

/* ---- a made scenery: a basin 2000 dm wide with water at y 0, its bottom flat at -depth; with roof also a dry lid under the water */
static void pool(wr2_scenery *s, float depth, int roof)
{
    static wr2_vertex v[12]; static uint32_t x[18]; static wr2_part part[3]; static wr2_material mat[2]; static wr2_surface kind[1]; int q, c;
    const float y[3] = {0, -depth, -depth / 2};
    memset(s, 0, sizeof *s), memset(v, 0, sizeof v);
    for (q = 0; q < 3; q++) {
        static const int corner[6] = {0, 1, 2, 0, 2, 3};
        for (c = 0; c < 4; c++) v[4 * q + c].pos[0] = c == 1 || c == 2 ? 1000.f : -1000.f, v[4 * q + c].pos[1] = y[q], v[4 * q + c].pos[2] = c > 1 ? 1000.f : -1000.f;
        for (c = 0; c < 6; c++) x[6 * q + c] = 4 * q + corner[c];
        part[q].poly = 2 * q, part[q].npoly = 2, part[q].mat = q ? 1 : 0;
    }
    mat[0].mode = 224, mat[1].mode = 16;
    s->nverts = roof ? 12 : 8, s->npolys = s->nparts = 0, s->npolys = roof ? 6 : 4, s->nparts = roof ? 3 : 2, s->nmats = 2;
    s->vert = v, s->index = x, s->part = part, s->mat = mat, s->surface = kind;
}
static void body(loose_car *c, float w, float below, float above, float len, float mass, float x, float y, float z)
{
    const float h = (below + above) / 10, a = w / 10, b = len / 10;
    memset(c, 0, sizeof *c);
    c->axis[0][0] = c->axis[1][1] = c->axis[2][2] = 1, c->pos[0] = x, c->pos[1] = y, c->pos[2] = z, c->mass = mass;
    c->lo[0] = -w / 2, c->hi[0] = w / 2, c->lo[1] = -below, c->hi[1] = above, c->lo[2] = -len / 2, c->hi[2] = len / 2;
    c->inertia[0] = mass * (h * h + b * b) / 12, c->inertia[1] = mass * (a * a + b * b) / 12, c->inertia[2] = mass * (a * a + h * h) / 12;
}
/* a car of 1500 kg, box 4.5 x 1.8 x 1.3 m, its weight 5 dm over its floor */
static void car(loose_car *c, float x, float y, float z) { body(c, 18, 5, 8, 45, 1500, x, y, z); }
#define FALLS 19.62f /* our cars fall twice as fast as in the world */

/* gravity, the way it has gone, and a plain bottom: the lowest corner is put on the ground */
static void fly(const ground *g, loose_car *c, float dt)
{
    float len, up = 0; int i, k; ground_hit h;
    c->vel[1] -= FALLS * dt;
    for (k = 0; k < 3; k++) c->pos[k] += c->vel[k] * dt * 10;
    if ((len = sqrtf(c->spin[0] * c->spin[0] + c->spin[1] * c->spin[1] + c->spin[2] * c->spin[2])) > 1e-6f) for (i = 0; i < 3; i++) {
        const float s = sinf(len * dt) / len, q = (1 - cosf(len * dt)) / len / len; float d[3], e[3], l = 0;
        for (k = 0; k < 3; k++) d[k] = c->spin[(k + 1) % 3] * c->axis[i][(k + 2) % 3] - c->spin[(k + 2) % 3] * c->axis[i][(k + 1) % 3];
        for (k = 0; k < 3; k++) e[k] = c->spin[(k + 1) % 3] * d[(k + 2) % 3] - c->spin[(k + 2) % 3] * d[(k + 1) % 3];
        for (k = 0; k < 3; k++) c->axis[i][k] += s * d[k] + q * e[k], l += c->axis[i][k] * c->axis[i][k];
        for (k = 0; k < 3; k++) c->axis[i][k] /= sqrtf(l);
    }
    for (i = 0; i < 8; i++) {
        float p[3], top[3];
        for (k = 0; k < 3; k++) p[k] = c->pos[k] + c->axis[0][k] * (i & 1 ? c->hi[0] : c->lo[0]) + c->axis[1][k] * (i & 2 ? c->hi[1] : c->lo[1]) + c->axis[2][k] * (i & 4 ? c->hi[2] : c->lo[2]);
        memcpy(top, p, 12), top[1] += 40;
        if (ground_ray(g, top, p, &h) && h.normal[1] > .3f) up = fmaxf(up, (1 - h.t) * 40);
    }
    if (up > 0) { c->pos[1] += fminf(up, 3); if (c->vel[1] < 0) c->vel[1] = 0; for (k = 0; k < 3; k++) c->vel[k] *= .92f, c->spin[k] *= .92f; }
}

typedef struct { float sinks /* s from the first touch until its middle stays 1 m under */, three /* 3 m under */, highest /* dm over the level after 3 s */, dive /* dm */, hard, deep; int strikes, cuts; } fall;
static void drop(const water *w, const ground *g, loose_car *c, float faster, float seconds, float dt, water_swim *s, fall *f)
{
    int i, k, r; float touch = -1, one = -1, three = -1, level = 0; water_splash o;
    memset(s, 0, sizeof *s), memset(f, 0, sizeof *f), f->sinks = f->three = -1, f->highest = -1e9f;
    for (i = 0; i < (int)(seconds / dt); i++) {
        const float t = i * dt; float y;
        if ((r = water_float(w, s, c, FALLS, faster, dt, &o)) != 0) {
            f->cuts++, f->hard = fmaxf(f->hard, o.hard), f->strikes += r == 2;
            CHECK(o.size > 0 && o.at[1] == s->level && o.n >= 0 && o.n <= 16, "splash");
            for (k = 0; k < o.n; k++) CHECK(fabsf(o.line[k][0] - c->pos[0]) < 40 && fabsf(o.line[k][1] - c->pos[2]) < 40, "cut line far off");
        }
        fly(g, c, dt);
        for (k = 0; k < 3; k++) CHECK(fabsf(c->pos[k]) < 1e6f && fabsf(c->vel[k]) < 200 && fabsf(c->spin[k]) < 50, "not finite or wild at %.2f s: pos %g vel %g spin %g", t, c->pos[k], c->vel[k], c->spin[k]);
        if (s->in && touch < 0) touch = t, level = s->level;
        if (touch < 0) continue;
        y = c->pos[1] - level, f->dive = fmaxf(f->dive, -y), f->deep = fmaxf(f->deep, s->deep);
        if (t > touch + 3) f->highest = fmaxf(f->highest, y);
        if (y < -10) { if (one < 0) one = t; } else one = -1;
        if (y < -30) { if (three < 0) three = t; } else three = -1;
    }
    if (one >= 0) f->sinks = one - touch;
    if (three >= 0) f->three = three - touch;
}

static void made(void)
{
    static wr2_scenery s; water *w; ground *g; loose_car c; water_swim m; fall f; float level, p[3] = {0, -20, 0}; int i, k; water_splash o;
    pool(&s, 60, 0), w = water_make(&s), g = ground_make(&s);
    CHECK(w && g, "pool not made"); if (!w || !g) return;
    CHECK(water_over(w, g, p, &level) && level == 0, "under the surface");
    p[1] = 5, CHECK(!water_over(w, g, p, &level), "above the surface");
    p[0] = 1200, p[1] = -20, CHECK(!water_over(w, g, p, &level), "beside the water");
    CHECK(water_top(w, 0, 0, 500, &level) && level == 0 && !water_top(w, 1200, 0, 0, &level), "water_top");
    CHECK(!water_over(NULL, g, p, &level) && !water_top(NULL, 0, 0, 0, &level), "no water");

    for (i = 0; i < 3; i++) {
        static const float dt[3] = {1.f / 60, 1.f / 30, 1.f / 240};
        car(&c, 0, 30, 0), c.vel[1] = -20, drop(w, g, &c, 0, 60, dt[i], &m, &f);
        printf("car falling at 20 m/s, %3.0f steps/s: dives %.1f m, 1 m under after %.1f s, 3 m under after %.1f s, ends %.1f m under, splash %.1f in %d steps\n", 1 / dt[i], f.dive / 10, f.sinks, f.three, -c.pos[1] / 10, f.hard, f.cuts);
        CHECK(f.sinks > 17 && f.sinks < 32 && f.three > 20 && f.three < 45 && f.strikes >= 1, "floats %.1f s, 3 m under at %.1f s, strikes %d", f.sinks, f.three, f.strikes);
    }
    car(&c, 0, 30, 0), c.vel[1] = -20, drop(w, g, &c, 2, 60, DT, &m, &f);
    printf("the same as a wreck (faster 2): 1 m under after %.1f s, 3 m under after %.1f s\n", f.sinks, f.three);
    CHECK(f.sinks > 4 && f.sinks < 14, "wreck floats %.1f s", f.sinks);
    for (k = 0; k < 4; k++) {
        static const float speed[4] = {50, 80, 50, 80}, from[4] = {10, 10, 60, 120};
        car(&c, 0, from[k], -900), c.vel[2] = speed[k];
        if (k > 1) c.vel[0] = speed[k] * .3f, c.spin[0] = 3, c.spin[1] = 4, c.spin[2] = 6;
        drop(w, g, &c, 0, 60, k & 1 ? 1.f / 30 : DT, &m, &f);
        printf("car shot in at %.0f m/s from %.0f m%s: %.0f m on, 1 m under after %.1f s, ends %.1f m under\n", speed[k], from[k] / 10, k > 1 ? " tumbling" : "", (c.pos[2] + 900) / 10, f.sinks, -c.pos[1] / 10);
    }
    /* the reserve comes back out of the water, at a quarter of the pace */
    memset(&m, 0, sizeof m), m.used = 8, car(&c, 0, 100, 0);
    for (i = 0; i < 16 * 60; i++) water_float(w, &m, &c, FALLS, 0, DT, NULL), memset(c.vel, 0, 12);
    CHECK(fabsf(m.used - 4) < .05f, "reserve used %.2f", m.used);
    /* placed under water: nothing happens */
    memset(&m, 0, sizeof m), car(&c, 0, -30, 0);
    for (i = 0; i < 60; i++) water_float(w, &m, &c, FALLS, 0, DT, NULL);
    CHECK(!m.in && c.vel[1] == 0, "placed under water");
    water_free(w), ground_free(g);

    /* fords: the car on its wheels, one second through the water */
    for (i = 2; i <= 4; i++) for (k = 1; k <= 3; k++) {
        float lift = 0, v; int n, r = 0;
        pool(&s, (float)i, 0), w = water_make(&s);
        car(&c, 0, -i + 5.f, -500), c.vel[2] = 10.f * k, memset(&m, 0, sizeof m);
        for (n = 0; n < 60; n++) r = water_float(w, &m, &c, FALLS, 0, DT, &o), lift += c.vel[1], c.vel[1] = 0, c.pos[2] += c.vel[2] * DT * 10;
        v = 10.f * k - c.vel[2];
        if (i == 4) printf("ford of 4 dm at %d m/s: loses %.1f m/s in 1 s, up and down %.2f m/s, splash %.1f, %d points round the hull\n", 10 * k, v, lift, o.hard, o.n);
        CHECK(v < .15f * 10 * k && fabsf(lift) < .2f && r == 1 && o.n == 16 && m.used == 0 && m.deep > i - .1f && m.deep < i + .1f, "ford of %d dm at %d m/s: loses %.1f, deep %.1f, r %d", i, 10 * k, v, m.deep, r);
        water_free(w);
    }
    /* a road under the water with a lid over it, a tunnel: dry */
    pool(&s, 60, 1), w = water_make(&s), g = ground_make(&s), p[0] = 0, p[1] = -45;
    CHECK(!water_over(w, g, p, &level), "wet under a roof");
    p[1] = -15, CHECK(water_over(w, g, p, &level), "dry over a roof");
    memset(&m, 0, sizeof m), car(&c, 0, -55, -500), c.vel[2] = 30;
    for (i = 0, k = 0; i < 180; i++) k |= water_float(w, &m, &c, FALLS, 0, DT, NULL), c.pos[2] += 5;
    CHECK(!k && !m.in && c.vel[1] == 0 && c.vel[2] == 30, "wet in a tunnel");
    water_free(w), ground_free(g);
}

static int by_value(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static float chance(void) { static uint32_t r = 12345; r = r * 1664525u + 1013904223u; return (r >> 8) / 16777216.f; }

/* depth from the surface to the bottom at places spread over all water by area; the deepest one with room around it */
static void depths(const wr2_scenery *s, const water *w, const ground *g, float best[3])
{
    static float d[400000]; int n = 0, none = 0, ford = 0, i, k, j; float most = 0;
    best[0] = best[1] = best[2] = 0;
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i];
        if ((s->mat[p->mat].mode & 0xf0) != 224) continue;
        for (k = p->poly; k < p->poly + p->npoly; k++) {
            const float *a = s->vert[s->index[3 * k]].pos, *b = s->vert[s->index[3 * k + 1]].pos, *c = s->vert[s->index[3 * k + 2]].pos;
            const float area = fabsf((b[0] - a[0]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[0] - a[0])) / 2;
            int m = (int)(area / 2000 + chance());
            for (j = 0; j < m && n < 400000; j++) {
                float u = chance(), v = chance(), at[3], to[3], level, deep; int q; ground_hit h;
                if (u + v > 1) u = 1 - u, v = 1 - v;
                for (q = 0; q < 3; q++) at[q] = a[q] + u * (b[q] - a[q]) + v * (c[q] - a[q]);
                at[1] -= .05f, memcpy(to, at, 12), to[1] -= 3000;
                if (!water_over(w, g, at, &level)) continue;             /* the ground lies over the water here */
                if (!ground_ray(g, at, to, &h)) { none++; continue; }
                d[n++] = deep = h.t * 3000, ford += deep < 4;
                if (deep > 30 && deep < 400 && deep > most) {
                    int ok = 1;
                    for (q = 0; q < 8 && ok; q++) {
                        float o[3] = {at[0] + 150 * cosf(q * .785f), at[1], at[2] + 150 * sinf(q * .785f)}, e[3]; ground_hit i2;
                        memcpy(e, o, 12), e[1] -= 3000;
                        ok = water_over(w, g, o, &level) && ground_ray(g, o, e, &i2) && i2.t * 3000 > 25 && !ground_ray(g, at, o, &i2);
                    }
                    if (ok) most = deep, memcpy(best, at, 12);
                }
            }
        }
    }
    qsort(d, n, sizeof *d, by_value);
    if (n) printf("  depth at %d places (m): 10%% %.1f, 25%% %.1f, half %.1f, 75%% %.1f, 90%% %.1f, most %.1f; %.0f%% under 4 dm; %d with no bottom\n", n, d[n / 10] / 10, d[n / 4] / 10, d[n / 2] / 10, d[n * 3 / 4] / 10, d[n * 9 / 10] / 10, d[n - 1] / 10, 100.f * ford / n, none);
}

int main(int argc, char **argv)
{
    static const char *const name[] = {"Egypten", "Hawaii", "HHeimRing", "Italien", "Miami", "Testcenter"};
    static wr2_scenery s; char why[300]; int i, t, k, exceptions = 0, touching = 0, tracks = 0, nodes = 0;
    if (argc < 2 || !wr2_is_game(argv[1])) { printf("water <game folder>\n"); return 2; }
    made();
    for (i = 0; i < 6; i++) {
        water *w; ground *g; float best[3], x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, z0 = 1e9f, z1 = -1e9f; int tris = 0;
        if (!wr2_load_scenery(argv[1], name[i], 1, &s, why, sizeof why)) { printf("%s: %s\n", name[i], why), failed++; continue; }
        w = water_make(&s), g = ground_make(&s);
        for (k = 0; k < s.nparts; k++) if ((s.mat[s.part[k].mat].mode & 0xf0) == 224) {
            int j; tris += s.part[k].npoly;
            for (j = 3 * s.part[k].poly; j < 3 * (s.part[k].poly + s.part[k].npoly); j++) { const float *p = s.vert[s.index[j]].pos; x0 = fminf(x0, p[0]), x1 = fmaxf(x1, p[0]), y0 = fminf(y0, p[1]), y1 = fmaxf(y1, p[1]), z0 = fminf(z0, p[2]), z1 = fmaxf(z1, p[2]); }
        }
        printf("== %s: %d triangles of water%s", name[i], tris, w ? "" : ", none\n");
        if (w) printf(", levels %.0f .. %.0f\n", y0, y1);
        CHECK(!!w == (i != 2 && i != 5 ? 1 : i == 5 ? !!w : 0), "%s: water %s", name[i], w ? "found" : "missing");
        if (!g) { printf("no ground\n"); return 1; }
        if (w) {
            float level; const int calls = 2000000; int under = 0; clock_t c0; static float p[4096][3];
            depths(&s, w, g, best);
            for (k = 0; k < 4096; k++) p[k][0] = x0 + chance() * (x1 - x0), p[k][1] = y0 - 30 + chance() * (y1 - y0 + 40), p[k][2] = z0 + chance() * (z1 - z0);
            for (c0 = clock(), k = 0; k < calls; k++) under += water_over(w, g, p[k & 4095], &level);
            printf("  water_over: %.0f ns a call (random places in the water's box, %.0f%% under)", (double)(clock() - c0) / CLOCKS_PER_SEC / calls * 1e9, 100.f * under / calls);
            if (best[0] || best[2]) {
                loose_car c; water_swim m; fall f; int shot; float surf = 0; water_splash o;
                for (k = 0; k < 4096; k++) p[k][0] = best[0] + chance() * 100 - 50, p[k][1] = best[1] - chance() * 30, p[k][2] = best[2] + chance() * 100 - 50;
                for (c0 = clock(), k = 0; k < calls; k++) under += water_over(w, g, p[k & 4095], &level);
                printf(", %.0f ns under water", (double)(clock() - c0) / CLOCKS_PER_SEC / calls * 1e9);
                memset(&m, 0, sizeof m), car(&c, best[0], best[1] - 8, best[2]);
                for (c0 = clock(), k = 0; k < 100000; k++) water_float(w, &m, &c, FALLS, 0, DT, &o), memset(c.vel, 0, 12), memset(c.spin, 0, 12), c.pos[1] = best[1];
                printf("; water_float %.2f us\n", (double)(clock() - c0) / CLOCKS_PER_SEC / 100000 * 1e6);
                water_top(w, best[0], best[2], best[1], &surf);
                for (shot = 0; shot < 2; shot++) {
                    car(&c, best[0], surf + (shot ? 10.f : 55.f), best[2] - (shot ? 120 : 0)), c.vel[2] = shot ? 50.f : 0;
                    drop(w, g, &c, 0, 60, DT, &m, &f);
                    printf("  car %s at %.0f %.0f %.0f: 1 m under after %.1f s, ends %.1f m under\n", shot ? "shot in at 50 m/s" : "from 5 m", best[0], surf, best[2], f.sinks, (surf - c.pos[1]) / 10);
                    if (!shot) CHECK(f.sinks > 10 && f.sinks < 45, "%s: sinks after %.1f s", name[i], f.sinks);
                }
            } else printf("\n  no wide deep place\n");
        }
        for (t = 1; t <= 32; t++) {
            int n, bad = 0, wet = 0; float worst = 0, where = 0, deepest = -1e9f, far = 0, at[3] = {0}; wr2_node *way = wr2_load_track(&s, 1, t, &n);
            if (!way) continue;
            tracks++, nodes += n;
            for (k = 0; k < n; k++) {
                float p[3], level; loose_car c; water_swim m = {0}; int j;
                memcpy(p, way[k].pos, 12), p[1] += 2;          /* over the road, not in it */
                /* a car standing there: does a surface touch it? */
                car(&c, way[k].pos[0], way[k].pos[1], way[k].pos[2]);
                for (j = 0; j < 9; j++) c.axis[j % 3][j / 3] = way[k].m[j];
                for (j = 0; j < 3; j++) c.pos[j] += c.axis[1][j] * 5;
                water_float(w, &m, &c, FALLS, 0, DT, NULL);
                if (m.in) { wet++; if (m.level - way[k].pos[1] > deepest) deepest = m.level - way[k].pos[1], far = way[k].along / 10; }
                if (!water_over(w, g, p, &level) || level - way[k].pos[1] <= 4) continue;
                bad++;
                if (level - way[k].pos[1] > worst) worst = level - way[k].pos[1], where = way[k].along / 10, memcpy(at, way[k].pos, 12);
            }
            if (wet) printf("  CAR IN WATER: %s track %d: %d of %d nodes, at most %.1f dm over the road, at %.0f m\n", name[i], t, wet, n, deepest, far), touching++;
            if (bad) printf("  UNDER WATER: %s track %d: %d of %d nodes, at most %.1f dm, at %.0f m (%.0f %.0f %.0f)\n", name[i], t, bad, n, worst, where, at[0], at[1], at[2]), exceptions++;
            free(way);
        }
        water_free(w), ground_free(g);
    }
    printf("%d tracks, %d nodes, %d tracks with nodes under water, %d with a car in water on the road\n", tracks, nodes, exceptions, touching);
    CHECK(tracks > 100, "only %d tracks", tracks);
    printf(failed ? "%d checks failed\n" : "all checks passed\n", failed);
    return failed != 0;
}
