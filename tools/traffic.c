/* SPDX-License-Identifier: GPL-3.0-or-later
 * Checks the traffic of World Racing 2 without a window: reads the streets and cars of all sceneries and lets the traffic drive around a player
 * who follows a track at a steady speed.
 * cc -O2 -Isrc tools/traffic.c src/wr2drive/traffic.c src/wr2streets.c src/wr2drive/physics.c src/wr2drive/damage.c src/wr2car.c src/nice2.c src/finer.c src/wr2.c src/ground.c src/loose.c src/setup.c src/world.c src/n2track.c src/nice1/*.c src/nice2drive/*.c -lm
 * traffic <game folder> [seconds] [km/h] [scenery] [how wet the road is, 0 .. 1] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/traffic.h"

int main(int argc, char **argv)
{
    static const char *const all[] = {"Egypten", "Hawaii", "Italien", "Miami", "HHeimRing", "Testcenter"}; int i, j, k, n, bad = 0; const float seconds = argc > 2 ? (float)atof(argv[2]) : 60, speed = argc > 3 ? (float)atof(argv[3]) / 3.6f : 20;
    if (argc > 5) traffic_wet((float)atof(argv[5]));
    if (argc < 2) return 1;
    wr2_streets_rings(1);
    for (i = 0; i < 6; i++) {
        wr2_scenery s; char why[600]; ground *g; wr2_node *way; traffic_racer r = {{0}}; int cars, at = 0, steps, slept = 0, flipped = 0, off = 0, count = 0, passed = 0, waits = 0, beams = 0, hits = 0, signs[4] = {0}, sirens = 0; int seen[TRAFFIC_MOST] = {0}; float before[TRAFFIC_MOST] = {0}, gone = 0, v = 0, worst = 0, sum_side = 0, over = 0;
        if (argc > 4 && strcmp(argv[4], all[i])) continue;
        if (!(cars = traffic_open(argv[1], all[i], 100, why, sizeof why))) { printf("%s: no traffic (%s)\n", all[i], why); continue; }
        if (why[0]) printf("%s: %s\n", all[i], why), bad = 1;
        if (!wr2_load_scenery(argv[1], all[i], 1, &s, why, sizeof why) || !(g = ground_make(&s))) { printf("%s\n", why); return 1; }
        for (k = 1; !(way = wr2_load_track(&s, 1, k, &n)) && k < 20; k++) {}
        if (!way) return 1;
        r.front = r.rear = 22, memcpy(r.pos, way[0].pos, 12), traffic_start(g, k, &r, 1);
        for (steps = 0; steps < seconds * DRIVE_RATE; steps++) {
            float l = 0, d[3];
            for (gone += speed * 10 / DRIVE_RATE; ; gone -= l, at = (at + 1) % n) { for (l = 0, j = 0; j < 3; j++) d[j] = way[(at + 1) % n].pos[j] - way[at].pos[j], l += d[j] * d[j]; l = sqrtf(l); if (gone < l || l > 5000) break; }
            for (j = 0; j < 3; j++) r.pos[j] = way[at].pos[j] + d[j] * fminf(1, gone / fmaxf(1, l)), r.ahead[j] = d[j] / fmaxf(1, l), r.vel[j] = r.ahead[j] * speed;
            r.pos[1] += 5, traffic_step(&r, 1);
            for (j = 0; j < cars; j++) { traffic_view w; traffic_look(j, &w); if (w.there) signs[w.signs]++; }
            for (j = 0; j < cars; j++) { traffic_state q; traffic_check(j, &q); if (!q.there) { before[j] = 0; continue; } if (q.resets == seen[j] && before[j] - q.speed > 2) { hits++; if (argc > 5) printf("car %d hits something: street %d, from %.0f to %.0f km/h, %.1f dm aside\n", j, q.street, before[j] * 3.6f, q.speed * 3.6f, q.aside); } before[j] = q.speed, seen[j] = q.resets, count++, slept += q.asleep, flipped += q.up < .5f, waits += q.waits, passed += q.lane, off += fabsf(q.aside) > 15, sum_side += fabsf(q.aside), worst = fmaxf(worst, fabsf(q.aside)), v += q.speed, over += q.speed > q.allowed + 5; }
            if (argc > 5 && steps % DRIVE_RATE == 0) for (j = 0; j < cars; j++) { traffic_state q; traffic_check(j, &q); if (q.there) printf("%3d s car %d: street %d lane %d, %.0f of %.0f km/h, %.1f dm aside, %.0f m away%s%s\n", steps / DRIVE_RATE, j, q.street, q.lane, q.speed * 3.6f, q.allowed * 3.6f, q.aside, q.far / 10, q.waits ? ", waits" : "", q.asleep ? ", asleep" : ""); }
        }
        for (j = 0; j < cars; j++) { traffic_state q; traffic_check(j, &q); beams += q.resets; }
        for (j = 0; j < cars; j++) {                     /* a heavy box flies into each: who has a siren must turn it on */
            const wr2_street_car *m; traffic_view w; loose_car b; float at_[3], hard; memset(&b, 0, sizeof b), traffic_facts(j, &m), traffic_look(j, &w);
            if (!w.there) continue;
            for (b.mass = 1500, k = 0; k < 3; k++) b.inertia[k] = 1500 * 100, b.pos[k] = w.pose.pos[k] + w.pose.axis[2][k] * 5 + (k == 1) * 8, b.vel[k] = -w.pose.axis[2][k] * 30, b.lo[k] = -8, b.hi[k] = 8, b.axis[k][k] = 1;
            traffic_strangers.bump(&b, at_, &hard), traffic_look(j, &w), sirens += w.siren > 0;
            if ((w.siren > 0) != (m->siren_for > 0) && hard > 1) printf("%s: siren %.0f s, should be %.0f\n", m->name, w.siren, m->siren_for), bad = 1;
        }
        if (!count) count = 1;
        printf("%-10s %d cars, %.1f on the streets, %.0f km/h, aside %.1f dm (most %.0f), wide of the lane %.2f %%, too fast %.2f %%, wait %.1f %%, in the second lane %.1f %%, asleep %.1f %%, on the roof %.2f %%, placed %d times, %d hard hits, indicators lit: left %.1f right %.1f all %.1f %%, sirens %d\n",
               all[i], cars, (float)count / steps, v / count * 3.6f, sum_side / count, worst, 100.f * off / count, 100.f * over / count, 100.f * waits / count, 100.f * passed / count, 100.f * slept / count, 100.f * flipped / count, beams, hits, 100.f * signs[1] / count, 100.f * signs[2] / count, 100.f * signs[3] / count, sirens);
        free(way), traffic_close(), ground_free(g);     /* the scenery itself stays, the program ends soon */
    }
    return bad;
}
