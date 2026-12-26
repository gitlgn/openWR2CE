/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - how fast does a car answer to the keys? Drives cars of World Racing 2 on flat asphalt with each kind of steering by keys (src/controls.c), without a picture.
 *   steer <World Racing 2> <slider 0 .. 1> <car> [car ..]
 * One line for each speed and kind: s until a held key has turned the front wheels to nine tenths of what they reach in half a second, s until the car is 1 m aside,
 * m aside a second after a tap of .1 s, km/h lost in a second with the key held. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/controls.h"
#include "../src/wr2drive/physics.h"
void car_free(car *c) { (void)c; }
static int flat(void *who, int wheel, const float a[3], const float b[3], wr2_touch *t)
{
    float k; int i; (void)who, (void)wheel;
    if (!(a[1] > 0 && b[1] <= 0)) return 0;
    for (k = a[1] / (a[1] - b[1]), i = 0; i < 3; i++) t->point[i] = a[i] + (b[i] - a[i]) * k, t->normal[i] = i == 1;
    t->grip = 1, t->roll = 0;
    return 1;
}
static bool g_key[SDL_SCANCODE_COUNT];
static void step(wr2_phys *c, int way, float gas)
{
    g_key[SDL_SCANCODE_LEFT] = way < 0, g_key[SDL_SCANCODE_RIGHT] = way > 0;
    controls_poll(g_key, sqrtf(c->vel[0] * c->vel[0] + c->vel[2] * c->vel[2]), 1 / 60.f);
    wr2_phys_driver(c, controls_steer(), gas, 0, 0), wr2_phys_step(c, 1 / 60.f, flat, NULL, NULL);
}
int main(int argc, char **argv)
{
    static const float r[3] = {1, 0, 0}, u[3] = {0, 1, 0}, f[3] = {0, 0, 1}; static const char *const name[KEYS_KINDS] = {"original", "medium", "gentle"}; int i, j, k, kind, bad = 0;
    if (argc < 4) return printf("see the head of steer.c\n"), 2;
    controls_standard();
    for (i = 3; i < argc; i++) for (j = 0; j < 4; j++) for (kind = 0; kind < KEYS_KINDS; kind++) {
        static const float speeds[4] = {60, 100, 150, 200}; wr2_car_data d; wr2_phys c, s; char why[300]; float start[3] = {0}, most = 0, turned[30], t90 = 0, aside = 0, tap, lost, v;
        if (!wr2_car_facts(argv[1], argv[i], &d, why, sizeof why)) { printf("%s: %s\n", argv[i], why), bad++; break; }
        wr2_phys_setup(&s, &d, (float)atof(argv[2])), s.traction = 1, g_controls.keys = kind, start[1] = (d.radius[0] + d.radius[1]) / 2 - d.wheel_y, wr2_phys_stand(&s, start, r, u, f);
        for (k = 0; k < 60; k++) step(&s, 0, 0);
        for (k = 0; k < 60 * 90 && s.vel[2] * 3.6f < speeds[j]; k++) step(&s, 0, 1);
        if (s.vel[2] * 3.6f < speeds[j]) break;
        for (k = 0; k < 30; k++) step(&s, 0, .3f);
        c = s, start[0] = c.pos[0], v = c.vel[2];
        for (k = 0; k < 60; k++) { step(&c, 1, .3f); if (k < 30) turned[k] = c.steer, most = fmaxf(most, c.steer); if (!aside && fabsf(c.pos[0] - start[0]) >= 10) aside = (k + 1) / 60.f; }
        for (k = 0; k < 30 && !t90; k++) if (turned[k] >= .9f * most) t90 = (k + 1) / 60.f;
        lost = 3.6f * (v - sqrtf(c.vel[0] * c.vel[0] + c.vel[2] * c.vel[2]));
        for (k = 0; k < 60; k++) step(&c, 0, 0);
        for (c = s, k = 0; k < 66; k++) step(&c, k < 6, .3f);
        for (tap = (c.pos[0] - start[0]) / 10, k = 0; k < 60; k++) step(&c, 0, 0);
        printf("%-10s %3.0f km/h %-8s wheels %.2f s  1 m aside %.2f s  a tap %5.2f m  loses %4.1f km/h\n", argv[i], speeds[j], name[kind], t90, aside, tap, lost);
    }
    return bad != 0;
}
