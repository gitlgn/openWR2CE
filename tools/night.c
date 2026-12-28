/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/night.c against an installed game: night <game folder> [folder of N.I.C.E. 2, with N.I.C.E. 1 in it]. Prints what shines in each scenery, without a window. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "night.h"
#include "world.h"
#include "nice1/nice1.h"

static int failed;
#define CHECK(x, ...) ((x) ? 0 : failed++ < 20 ? (printf("FAILED: "), printf(__VA_ARGS__), printf("\n")) : 0)
static const char *const KIND[NIGHT_KINDS] = {"street", "lantern", "flood", "signal", "sign", "city", "post", "tunnel"};

/* the eye moves along a line past the lamps: the sum of all weights of one lamp never jumps */
static void along(const wr2_scenery *s, const night_lamps *a, const float *from, const float *to, int most)
{
    static float was[NIGHT_ALL], is[NIGHT_ALL]; static night_choice c[NIGHT_MOST], d[NIGHT_MOST];
    const float way[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, len = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    float eye[3], fwd[3], worst = 0; int step, i, k, steps = (int)len; double chosen = 0;
    if (!(len > 1)) return;
    if (steps > 20000) steps = 20000;
    for (k = 0; k < 3; k++) fwd[k] = way[k] / len;
    for (step = 0; step <= steps; step++) {
        int n, m;
        for (k = 0; k < 3; k++) eye[k] = from[k] + way[k] * step / steps;
        n = night_pick(a, s, eye, fwd, c, most), m = night_pick(a, s, eye, fwd, d, most);
        CHECK(n == m && !memcmp(c, d, n * sizeof *c), "the same eye gives another choice");
        CHECK(n <= most, "%d chosen, %d allowed", n, most);
        memset(is, 0, sizeof is);
        for (i = 0; i < n; i++) is[c[i].lamp] = c[i].weight, CHECK(c[i].weight > 0 && c[i].weight <= 1 && (!i || c[i].lamp > c[i - 1].lamp), "weight or order");
        if (step) for (i = 0; i < a->n; i++) worst = fmaxf(worst, fabsf(is[i] - was[i]));
        memcpy(was, is, sizeof is), chosen += n;
    }
    /* steps of at most about 1 dm */
    CHECK(worst < .2f, "a weight jumps by %.2f", worst);
    printf("  line of %.0f m, at most %d: %.1f chosen on average, biggest step of a weight %.3f\n", len / 10, most, chosen / (steps + 1), worst);
}

/* N.I.C.E. 1 by day: every place has land in the picture of its sky, but the Sci-Fi city, and lamps or panes in its tunnels, all close to the road */
static void by_day(const char *game, const char *nice2)
{
    static const char *const place[12] = {"Egypt", "Maya", "Arctic", "Chicago", "Cactus", "China", "Greece", "SciFi", "Scotland", "Swiss", "Moscow", "Malta"};
    static wr2_scenery s; night_lamps a; char why[200], name[40]; int m, half, i, k, all;
    nice1_use("", nice2), night_by_day = 1;
    for (m = 0; m < 12; m++) for (all = 0, half = 1; half <= 2; half++) {
        wr2_mesh_part part = {0}; wr2_picture p, q; wr2_node *way; int nway, best = 0, at = 0, land = 0;
        snprintf(name, sizeof name, "n2_N1%s%d", place[m], half);
        if (!world_load(game, nice2, name, 1, 1, &s, why, sizeof why)) { printf("%s: %s\n", name, why), failed++; continue; }
        CHECK(night_nice1(&s), "%s is not known as one of N.I.C.E. 1", name);
        if (!night_load(&s, 1, &a)) { printf("out of memory\n"), failed++; return; }
        snprintf(part.tex, sizeof part.tex, "back");
        if (world_object_picture(&s, &part, &p)) {
            if (night_horizon(&p, &q)) {                 /* in every column the land begins at one height and goes down to the foot */
                int x, y, high = q.h, low = 0;
                for (x = 0; x < q.w; x++) { for (y = 0; y < q.h && q.data[0][4 * (y * q.w + x) + 3] < 200; y++) ; high = y < high ? y : high, low = y > low ? y : low; for (; y < q.h; y++) CHECK(q.data[0][4 * (y * q.w + x) + 3] == 255, "%s: a hole in the land", name); }
                CHECK(high > q.h / 2 && low < q.h, "%s: land from %d to %d of %d", name, high, low, q.h), land = q.h - high, wr2_free_picture(&q);
            }
            wr2_free_picture(&p);
        }
        CHECK((land > 0) == (m != 7), "%s: land %d", name, land);
        way = world_track(&s, 1, 1, &nway), all += a.n;
        for (i = 0; i < a.n; i++) CHECK(a.lamp[i].kind == NIGHT_CITY, "%s: another lamp by day", name);
        for (i = 0; way && i < nway; i++) { int n = 0; for (k = 0; k < a.n; k++) n += hypotf(a.lamp[k].pos[0] - way[i].pos[0], a.lamp[k].pos[2] - way[i].pos[2]) < 300; if (n > best) best = n, at = i; }
        printf("%-10s %d by day: %3d lamps, land %2d high", place[m], half, a.n, land);
        if (best) printf(", most at --at %.0f %.0f %.0f %.2f 0", way[at].pos[0], way[at].pos[1] + 18, way[at].pos[2], atan2f(way[at].m[2], way[at].m[8]));
        printf("\n"), free(way), night_free(&a);
        if (half == 2) CHECK(all > 0, "%s: its tunnels are dark", place[m]);
    }
    night_by_day = 0;
}

/* N.I.C.E. 2: every tunnel with lamp boxes has lamps, over the road or its roof's middle, the same by day and by night and on mirrored ways */
static void lenses(const char *game, const char *nice2)
{
    static const struct { const char *name; int lamps; } T[] = {{"Korse1", 1}, {"Korse2", 1}, {"Korse3", 1}, {"Austria1", 1}, {"Austria2", 1}, {"Austria3", 1}, {"Austria4", 1}, {"Hawaii1", 1}, {"Hawaii2", 1}, {"Hawaii3", 1}, {"Arizona1", 1}, {"Arizona2", 1}, {"Arizona3", 1}, {"Kanada1", 0}, {"Kanada2", 0}, {"Kanada3", 1},
        {"Austral1", 0}, {"Austral2", 0}, {"Austral3", 0}, {"Germany1", 0}, {"Germany2", 0}, {"Germany3", 0}, {"EGYPT2", 0}, {"Italien1", 0}, {"Italien2", 0}, {"Deutschl", 0}, {"AustKang", 0}, {"Belgien", 0}};
    static wr2_scenery s; night_lamps a; char why[200], name[40]; int m, w, i, k, nway;
    for (m = 0; m < (int)(sizeof T / sizeof *T); m++) for (printf("%-9s", T[m].name), w = 1; w <= 3; printf(w == 3 ? "\n" : ";"), w += 2) {
        wr2_node *way; int n[2] = {0}, posts = 0, inside = 0; float low = 1e9f, high = -1e9f;
        snprintf(name, sizeof name, "n2_%s", T[m].name);
        if (!world_load(game, nice2, name, 1, w, &s, why, sizeof why)) { printf("%s\n", why), failed++; continue; }
        for (way = world_track(&s, 1, w, &nway), night_by_day = 0; night_by_day <= 2; night_by_day += 2) {
            if (!night_load(&s, 1, &a)) { printf("out of memory\n"), failed++; return; }
            for (i = 0; i < a.n; i++) if (a.lamp[i].kind == NIGHT_TUNNEL) {
                int best = 0; float far_ = 1e9f; const float *p = a.lamp[i].pos;
                for (n[night_by_day / 2]++, k = 0; way && k < nway; k++) { const float d = hypotf(way[k].pos[0] - p[0], way[k].pos[2] - p[2]); if (d < far_) far_ = d, best = k; }
                CHECK(way && far_ < 120 && p[1] > way[best].pos[1] + 30 && p[1] < way[best].pos[1] + 170, "%s: a lamp %.0f from the road at %.0f %.0f %.0f", name, far_, p[0], p[1], p[2]);
                if (way) inside += way[best].tunnel, low = fminf(low, p[1] - way[best].pos[1]), high = fmaxf(high, p[1] - way[best].pos[1]);
            } else if (a.lamp[i].kind == NIGHT_POST) posts++; else CHECK(0, "%s: a lamp of another kind", name);
            night_free(&a);
        }
        night_by_day = 0;
        CHECK(n[0] == n[1] && !n[0] == !T[m].lamps, "%s: %d lamps by night, %d by day", name, n[0], n[1]);
        printf(" way %d: %d lamps in tunnels (%d where the track says so), %.0f..%.0f dm up, %d posts", w, n[0], inside / 2, n[0] ? low : 0, n[0] ? high : 0, posts);
        free(way);
    }
}

int main(int argc, char **argv)
{
    static const char *const name[6] = {"Egypten", "HHeimRing", "Hawaii", "Italien", "Miami", "Testcenter"};
    static wr2_scenery s; night_lamps a; char why[200]; int m, w, i, k;
    if (argc < 2 || !wr2_is_game(argv[1])) { printf("night <game folder>\n"); return 2; }
    for (m = 0; m < 6; m++) for (w = 1; w <= 3; w++) {
        int count[NIGHT_KINDS] = {0}, windows = 0, unfounded = 0; float low[NIGHT_KINDS], high[NIGHT_KINDS];
        if (!wr2_load_scenery(argv[1], name[m], w, &s, why, sizeof why)) { printf("%s V%d: %s\n", name[m], w, why), failed++; continue; }
        if (!night_load(&s, w, &a)) { printf("out of memory\n"); return 1; }
        for (k = 0; k < NIGHT_KINDS; k++) low[k] = 1e9f, high[k] = -1e9f;
        for (i = 0; i < a.n; i++) {
            const night_lamp *l = &a.lamp[i]; const float h = (l->pos[1] - l->foot) / 10;
            count[l->kind]++;
            CHECK(fabsf(l->dir[0] * l->dir[0] + l->dir[1] * l->dir[1] + l->dir[2] * l->dir[2] - 1) < .01f, "direction not a unit");
            CHECK(l->object >= -1 && l->object < s.nobjs && l->reach > 0 && l->size > 0 && !night_down(&s, l), "lamp %d", i);
            if (h == 0) { unfounded++; continue; }
            low[l->kind] = fminf(low[l->kind], h), high[l->kind] = fmaxf(high[l->kind], h);
            if (l->kind != NIGHT_SIGN) CHECK(h >= 2 && h <= 40, "%s %s at %.0f %.0f %.0f is %.1f m up", name[m], KIND[l->kind], l->pos[0], l->pos[1], l->pos[2], h);
        }
        for (i = 0; i < s.nparts; i++) if ((s.mat[s.part[i].mat].mode & 0xf0) == 112) windows += s.part[i].npoly;
        printf("%-10s V%d: %4d lamps", name[m], w, a.n);
        for (k = 0; k < NIGHT_KINDS; k++) if (count[k]) printf(", %d %s (%.1f..%.1f m)", count[k], KIND[k], low[k], high[k]);
        printf(", no ground under %d, %d triangles of windows\n", unfounded, windows);
        if (w == 1 && a.n > 1) {                         /* from the first lamp to the last, and past the middle one */
            along(&s, &a, a.lamp[0].pos, a.lamp[a.n / 2].pos, 16), along(&s, &a, a.lamp[a.n / 2].pos, a.lamp[a.n - 1].pos, 64);
        }
        for (i = 0; i < a.n; i++) if (a.lamp[i].object >= 0) {      /* knocked over: it goes out */
            wr2_object *o = &s.obj[a.lamp[i].object]; night_choice c[4]; int n, j;
            o->pos[0] += 30;
            CHECK(night_down(&s, &a.lamp[i]), "object lamp stays lit");
            n = night_pick(&a, &s, a.lamp[i].pos, NULL, c, 4);
            for (j = 0; j < n; j++) CHECK(c[j].lamp != i, "a fallen lamp is chosen");
            o->pos[0] -= 30;
        }
        night_free(&a);
    }
    {
        night_heaven n, e; int h;
        night_sky(12, 40, .5f, &n), CHECK(n.sun[1] > .8f && n.dark == 0, "noon");
        night_sky(0, 40, .5f, &n), CHECK(n.sun[1] < -.4f && n.dark == 1 && n.moon[1] > .4f && n.moonlight > .9f, "midnight, full moon");
        night_sky(0, 40, 0, &n), CHECK(n.moonlight < .01f, "new moon");
        night_sky(6, 40, .5f, &e), CHECK(e.sun[0] > .8f, "the sun rises in the east");
        for (h = 0; h <= 24; h++) {
            night_sky((float)h, 40, .25f, &n);
            for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) {
                const float d = n.stars[i][0] * n.stars[k][0] + n.stars[i][1] * n.stars[k][1] + n.stars[i][2] * n.stars[k][2];
                CHECK(fabsf(d - (i == k)) < 1e-4f, "stars not square at %d h", h);
            }
        }
    }
    if (argc > 2) by_day(argv[1], argv[2]), lenses(argv[1], argv[2]);
    printf(failed ? "%d checks failed\n" : "all checks passed\n", failed);
    return failed != 0;
}
