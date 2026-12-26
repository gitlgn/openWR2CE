/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/fell.c against an installed game: fell <game folder>. Lists what stands fast and what may break, fells 50 things in each
 * scenery and shakes others, without a window. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "fell.h"
#include "loose.h"

static int failed;
#define CHECK(x, ...) ((x) ? 0 : failed++ < 20 ? (printf("FAILED: "), printf(__VA_ARGS__), printf("\n")) : 0)
#define MASS 1300.f

static unsigned dice_at = 1;
static float dice(void) { dice_at = dice_at * 1103515245u + 12345u; return (float)(dice_at >> 16 & 32767) / 32767.f; }

static int triangles(const wr2_scenery *s, int kind)
{
    wr2_mesh m; int i, n = 0;
    if (!wr2_load_object(s, kind, &m)) return -1;
    for (i = 0; i < m.nparts; i++) if (!m.part[i].leaves && !m.part[i].cut && (s->prop[kind][0] == 16 ? m.part[i].lod == 2 : m.part[i].lod <= 0)) n += m.part[i].count / 3;
    wr2_free_mesh(&m);
    return n;
}
static void survey(const wr2_scenery *s, const fell *f)
{
    int k, i;
    printf("  %-20s %4s %6s %6s %6s %13s %13s %5s %5s\n", "kind", "beh", "stand", "shake", "break", "height dm", "width dm", "kg", "tris");
    for (k = 0; k < s->nkinds; k++) {
        int n = 0, moves = 0, breaks = 0; float h0 = 1e9f, h1 = 0, w0 = 1e9f, w1 = 0, h, w;
        if (loose_kind(s, k)) continue;
        for (i = 0; i < s->nobjs; i++) if (s->obj[i].kind == k) {
            n++;
            if (!fell_size(f, i, &h, &w)) continue;
            moves++, breaks += fell_needs(f, i, MASS) > 0;
            h0 = fminf(h0, h), h1 = fmaxf(h1, h), w0 = fminf(w0, w), w1 = fmaxf(w1, w);
        }
        if (!n) continue;
        printf("  %-20.31s %4d %6d %6d %6d ", s->kind[k], s->prop[k][0], n, moves, breaks);
        if (moves) printf("%6.0f..%-5.0f %6.1f..%-5.1f", h0, h1, w0, w1); else printf("%13s %13s", "-", "-");
        printf(" %5d %5d\n", s->prop[k][2], triangles(s, k));
    }
}

static int square(const float *m)
{
    int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) {
        const float d = m[3 * i] * m[3 * k] + m[3 * i + 1] * m[3 * k + 1] + m[3 * i + 2] * m[3 * k + 2];
        if (!(fabsf(d - (i == k)) < 2e-3f)) return 0;
    }
    return 1;
}
/* how high over the ground; 1000 = none below */
static float over(const ground *g, const float *p)
{
    float a[3], b[3]; ground_hit h;
    memcpy(a, p, 12), memcpy(b, p, 12), a[1] += 5, b[1] -= 400;
    if (ground_ray(g, a, b, &h)) return h.t * 405 - 5;
    a[1] += 35, b[1] = p[1];                             /* nothing below: under the ground? */
    if (!ground_ray(g, a, b, &h)) return 1000;
    return h.t * 40 - 40;
}

int main(int argc, char **argv)
{
    static const char *const name[6] = {"Egypten", "HHeimRing", "Hawaii", "Italien", "Miami", "Testcenter"};
    static wr2_scenery s; static int pick[200000]; char why[200]; int m;
    if (argc < 2 || !wr2_is_game(argv[1])) { printf("fell <game folder>\n"); return 2; }
    for (m = 0; m < 6; m++) {
        ground *g; fell *f; int i, k, n = 0, felled = 0, shaken = 0, steps, buried = 0, hanging = 0, flat = 0, leaning = 0, strikes = 0, odd = 0; float worst_under = 0, worst_over = 0, longest = 0;
        if (!wr2_load_scenery(argv[1], name[m], 1, &s, why, sizeof why)) { printf("%s: %s\n", name[m], why), failed++; continue; }
        g = ground_make(&s), f = fell_make(&s);
        if (!g || !f) { printf("out of memory\n"); return 1; }
        printf("== %s\n", name[m]), survey(&s, f);
        for (i = 0; i < s.nobjs && n < 200000; i++) if (fell_needs(f, i, MASS) > 0) pick[n++] = i;

        /* slow hits only shake, and it comes back exactly */
        for (k = 0; k < 40 && k < s.nobjs; k++) {
            float h, w, at[3], vel[3], slows[3], was[9], pos[3]; const float way = dice() * 6.2831853f; int obj = -1, j, moved = 0; fell_bang bang[32];
            for (j = 0; j < 200 && obj < 0; j++) { const int t = (int)(dice() * (s.nobjs - 1)); if (fell_size(f, t, &h, &w) && !fell_down(f, t)) obj = t; }
            if (obj < 0) break;
            const float speed = fell_needs(f, obj, MASS) > 0 ? fell_needs(f, obj, MASS) * .8f : 8;
            memcpy(was, s.obj[obj].m, 36), memcpy(pos, s.obj[obj].pos, 12);
            vel[0] = cosf(way) * speed, vel[1] = 0, vel[2] = sinf(way) * speed, memcpy(at, pos, 12), at[0] -= cosf(way) * w / 2, at[2] -= sinf(way) * w / 2, at[1] += 5;
            CHECK(!fell_hit(f, g, obj, at, vel, MASS, slows) && slows[0] == 0 && slows[2] == 0, "a slow hit breaks object %d", obj);
            for (steps = 0; steps < 480; steps++) {
                if (steps < 30) fell_hit(f, g, obj, at, vel, MASS, slows);        /* leaning on it */
                fell_step(f, g, 1.f / 60), fell_show(f, .5f);
                CHECK(square(s.obj[obj].m), "shaking: matrix of %d", obj);
                const float up = s.obj[obj].m[3] * was[3] + s.obj[obj].m[4] * was[4] + s.obj[obj].m[5] * was[5];
                CHECK(up > cosf(.08f), "swings too far: %d", obj);
                moved |= memcmp(was, s.obj[obj].m, 36) != 0;
            }
            fell_show(f, 1);
            CHECK(moved, "does not swing: %d", obj);
            CHECK(!memcmp(was, s.obj[obj].m, 36) && !memcmp(pos, s.obj[obj].pos, 12), "%s %d is not back where it was", s.kind[s.obj[obj].kind], obj);
            fell_bangs(f, bang, 32), shaken++;
        }

        for (k = 0; k < 50 && n > 0; k++) {
            float h, w, at[3], vel[3], slows[3], mid[3], tip[3]; const float way = dice() * 6.2831853f; int obj, j, q; ground_hit hit; fell_bang bang[32];
            j = (int)(dice() * (n - 1)), obj = pick[j], pick[j] = pick[--n];
            const float fast = fmaxf(25, fell_needs(f, obj, MASS) * 1.2f);
            fell_size(f, obj, &h, &w);
            vel[0] = cosf(way) * fast, vel[1] = 0, vel[2] = sinf(way) * fast;
            memcpy(at, s.obj[obj].pos, 12), at[0] -= cosf(way) * w / 2, at[2] -= sinf(way) * w / 2, at[1] += 5;
            memcpy(mid, at, 12), memcpy(tip, at, 12), mid[0] -= cosf(way) * 8, mid[2] -= sinf(way) * 8, tip[0] += cosf(way) * (8 + w), tip[2] += sinf(way) * (8 + w);
            const int met = ground_ray(g, mid, tip, &hit) && hit.object == obj;
            CHECK(fell_hit(f, g, obj, at, vel, MASS, slows), "%s %d does not break at %.0f m/s", s.kind[s.obj[obj].kind], obj, fast);
            CHECK(slows[0] * vel[0] + slows[2] * vel[2] < 0 && sqrtf(slows[0] * slows[0] + slows[2] * slows[2]) <= 12.6f, "the car's loss %.1f %.1f", slows[0], slows[2]);
            CHECK(fell_down(f, obj), "not down");
            CHECK(!ground_ray(g, mid, tip, &hit) || hit.object != obj, "a felled one is still met");
            if (met) flat++;
            for (steps = 0; steps < 480; steps++) {
                fell_step(f, g, 1.f / 60), fell_show(f, 1);
                CHECK(square(s.obj[obj].m), "falling: matrix of %d", obj);
                for (q = 0; q < 3; q++) CHECK(isfinite(s.obj[obj].pos[q]), "not finite");
                for (q = fell_bangs(f, bang, 32) - 1; q >= 0; q--) if (bang[q].what == 2) strikes++, longest = fmaxf(longest, steps / 60.f);
            }
            {
                float was[9], pos[3]; memcpy(was, s.obj[obj].m, 36), memcpy(pos, s.obj[obj].pos, 12);
                fell_step(f, g, 1.f / 60), fell_show(f, .3f);
                CHECK(!memcmp(was, s.obj[obj].m, 36) && !memcmp(pos, s.obj[obj].pos, 12), "%d does not rest after 8 s", obj);
            }
            /* the line from foot to crown, as it lies: its local up carries it */
            {
                const wr2_object *o = &s.obj[obj]; float up[3], lowest = 1e9f, end; int c;
                for (c = 0; c < 3; c++) up[c] = o->m[3 + c], tip[c] = o->pos[c] + up[c] * h * .85f;
                if (up[1] > .9f) odd++;                  /* leans on something, or stands on a slope */
                end = over(g, tip);
                for (q = 3; q <= 10; q++) { for (c = 0; c < 3; c++) mid[c] = o->pos[c] + up[c] * h * .085f * q; lowest = fminf(lowest, over(g, mid)); }
                if (end < -5) buried++, worst_under = fminf(worst_under, end);
                if (end > 10 && lowest > 10 && end < 999) {      /* high up: it has to lean on a wall or another thing */
                    const float r_ = fminf(w * .5f, 3), down[8] = {r_ + .1f, r_ + .4f, r_ + 1, r_ + 2, 1, 4, 9, 14}; int leans = 0;      /* fine steps: what it leans on may be a thin trunk */
                    for (q = 0; q < 8 && !leans; q++) {
                        float a[3], b[3];
                        for (c = 0; c < 3; c++) a[c] = o->pos[c] + up[c] * h * .2f, b[c] = o->pos[c] + up[c] * h * 1.05f;
                        a[1] -= down[q], b[1] -= down[q], leans = ground_ray(g, a, b, &hit);
                    }
                    if (leans) leaning++; else hanging++, worst_over = fmaxf(worst_over, end);
                }
            }
            felled++;
        }
        printf("  felled %d (%d were met before), %d struck the ground, last strike after %.1f s, %d still upright; %d tips under the ground (%.0f dm), %d lean high on a wall or a thing, %d hang otherwise (%.0f dm); %d shaken\n",
               felled, flat, strikes, longest, odd, buried, worst_under, leaning, hanging, worst_over, shaken);
        CHECK(buried <= felled / 10, "%s: %d buried", name[m], buried);
        CHECK(hanging <= felled / 8, "%s: %d hang", name[m], hanging);
        {
            float at[3] = {0}, vel[3] = {30, 0, 0}, slows[3]; float h, w;
            CHECK(!fell_hit(f, g, -1, at, vel, MASS, slows) && !fell_hit(f, g, s.nobjs, at, vel, MASS, slows) && !fell_down(f, -5) && !fell_size(f, s.nobjs, &h, &w), "numbers out of range");
            ground_drop(g, -1), ground_drop(g, s.nobjs);
        }
        fell_free(f), ground_free(g);
    }
    printf(failed ? "%d checks failed\n" : "all checks passed\n", failed);
    return failed != 0;
}
