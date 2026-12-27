/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - how does a car answer to keys, gamepad and steering wheel? Drives cars of World Racing 2 on flat asphalt with what src/controls.c makes of them, without a picture.
 *   steer <World Racing 2> <slider 0 .. 1> <car> [car ..]
 * First the devices: SDL's virtual gamepad and wheel are moved, and what reaches the front wheels is held against the original's rules (docs/formats.md, Controls); a pedal's key too.
 * Then one line for each speed and kind of steering by keys: s until a held key has turned the front wheels to nine tenths of what they reach in half a second, s until the car is
 * 1 m aside, m aside a second after a tap of .1 s, km/h lost in a second with the key held. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/controls.h"
#include "../src/drive.h"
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
static float even(float x, int hand) { return hand != HAND_EVEN ? x : x < 0 ? -sqrtf(-x) : sqrtf(x); }      /* as drive_wr2.c does it */
static SDL_JoystickID plug(SDL_JoystickType type)
{
    SDL_VirtualJoystickDesc d; SDL_INIT_INTERFACE(&d); d.type = (Uint16)type, d.naxes = 6, d.nbuttons = 15, d.name = "check";
    return SDL_AttachVirtualJoystick(&d);
}
static void heard(void) { SDL_Event e; SDL_UpdateJoysticks(); while (SDL_PollEvent(&e)) controls_event(&e); controls_poll(g_key, 0, 1 / 60.f); }
static void off(const char *what, float at, float is, float should, int *bad) { if (fabsf(is - should) > .004f) printf("%s at %.2f: %.3f, the original %.3f\n", what, at, is, should), ++*bad; }
static int devices(void)
{
    int bad = 0, k, n = 0, hand, type; const float dead = .1f;
    for (type = 0; type < 2; type++) {
        const SDL_JoystickID id = plug(type ? SDL_JOYSTICK_TYPE_WHEEL : SDL_JOYSTICK_TYPE_GAMEPAD); SDL_Joystick *j = id ? SDL_OpenJoystick(id) : NULL; float was = 0;
        if (!j) return printf("no virtual device: %s\n", SDL_GetError()), 1;
        if (type) SDL_SetJoystickVirtualAxis(j, 1, 32767), SDL_SetJoystickVirtualAxis(j, 2, 32767);
        heard();
        if (!controls_has(type ? BY_WHEEL : BY_PAD)) printf("%s was not taken\n", type ? "the wheel" : "the gamepad"), bad++;
        for (g_controls.turn = 450, k = -20; k <= 20; k++, n++) {
            const float s = k / 20.f, a = fmaxf(0, fabsf(s) - dead) / (1 - dead); float x;
            SDL_SetJoystickVirtualAxis(j, 0, (Sint16)(s * 32767)), heard(), x = controls_steer(&hand);
            if (type) off("wheel", s, x, s, &bad); else x = even(x, hand), off("gamepad", s, x * fabsf(x), s < 0 ? -a * a : a * a, &bad);
            if (hand != (type ? HAND_WHEEL : HAND_KEYS)) printf("wrong rule: %d\n", hand), bad++;
            if (x < was && k > -20) printf("not steady at %.2f\n", s), bad++;
            was = x;
        }
        for (k = 0; k <= 20; k++, n++) {                 /* the gas: a trigger from 0 to 1, a pedal of a wheel from 1 to -1 */
            const float s = k / 20.f;
            SDL_SetJoystickVirtualAxis(j, type ? 1 : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, (Sint16)(type ? 32767 - s * 65534 : -32768 + s * 65535)), heard();
            if (!type) off("trigger", s, controls_value(DO_GAS), fmaxf(0, s - dead) / (1 - dead), &bad); else if (k == 0 || k == 20) off("pedal", s, controls_value(DO_GAS), s, &bad);
        }
        SDL_SetJoystickVirtualAxis(j, 0, 0), heard(), SDL_CloseJoystick(j), SDL_DetachVirtualJoystick(id), heard();
        if (controls_has(type ? BY_WHEEL : BY_PAD)) printf("still there after it was pulled out\n"), bad++;
    }
    for (g_key[SDL_SCANCODE_UP] = g_key[SDL_SCANCODE_DOWN] = 1, k = 1; k <= 12; k++, n++) heard(), off("gas by key", k / 60.f, controls_value(DO_GAS), fminf(1, k * 8 / 60.f), &bad), off("brake by key", k / 60.f, controls_value(DO_BRAKE), fminf(1, k * 8 / 60.f), &bad);
    for (g_key[SDL_SCANCODE_UP] = g_key[SDL_SCANCODE_DOWN] = 0, k = 0; k < 12; k++) heard();
    printf("devices: %d places tried, %d not as in the original\n", n, bad);
    return bad;
}
static int both(void)                                    /* gamepad and wheel at once: the one moved last steers */
{
    static const struct { float stick, wheel; int by; } t[] = {{0, 0, -1}, {-.8f, 0, 0}, {-.8f, .02f, 0}, {.8f, .06f, 0}, {0, .06f, 0}, {.15f, .06f, 0}, {1, -.3f, 0}, {0, -.3f, 0}, {0, .1f, 1}, {.05f, .2f, 1}, {0, 0, 1}, {-1, 0, 0}, {0, 0, 0}};
    const SDL_JoystickID a = plug(SDL_JOYSTICK_TYPE_GAMEPAD), b = plug(SDL_JOYSTICK_TYPE_WHEEL); SDL_Joystick *p = SDL_OpenJoystick(a), *w = SDL_OpenJoystick(b); int i, hand, bad = 0;
    if (!p || !w) return printf("no virtual devices: %s\n", SDL_GetError()), 1;
    SDL_SetJoystickVirtualAxis(w, 0, 6000), heard(), SDL_SetJoystickVirtualAxis(w, 0, 0), heard(), controls_steer(&hand), SDL_SetJoystickVirtualAxis(p, 0, 32767), heard(), controls_steer(&hand);      /* the wheel has been touched before */
    for (i = 0; i < (int)SDL_arraysize(t); i++) {
        float x, want;
        SDL_SetJoystickVirtualAxis(p, 0, (Sint16)(t[i].stick * 32767)), SDL_SetJoystickVirtualAxis(w, 0, (Sint16)(t[i].wheel * 32767)), heard(), x = controls_steer(&hand);
        want = t[i].by == 1 ? SDL_clamp(t[i].wheel * 450 / g_controls.turn, -1.f, 1.f) : fabsf(t[i].stick) < .1f ? 0 : (fabsf(t[i].stick) - .1f) / .9f * (t[i].stick < 0 ? -1 : 1);
        if (fabsf(x - want) > .004f || (t[i].by >= 0 && hand != (t[i].by ? HAND_WHEEL : HAND_KEYS))) printf("both: stick %.2f, wheel %.2f: %.3f, should be %.3f\n", t[i].stick, t[i].wheel, x, want), bad++;
    }
    SDL_CloseJoystick(p), SDL_CloseJoystick(w), SDL_DetachVirtualJoystick(a), SDL_DetachVirtualJoystick(b), heard();
    printf("gamepad and wheel together: %d places tried, %d wrong\n", i, bad);
    return bad;
}
static void step(wr2_phys *c, int way, float gas)
{
    g_key[SDL_SCANCODE_LEFT] = way < 0, g_key[SDL_SCANCODE_RIGHT] = way > 0;
    controls_poll(g_key, sqrtf(c->vel[0] * c->vel[0] + c->vel[2] * c->vel[2]), 1 / 60.f);
    { int hand; const float x = controls_steer(&hand); wr2_phys_driver(c, even(x, hand), gas, 0, 0); }
    wr2_phys_step(c, 1 / 60.f, flat, NULL, NULL);
}
int main(int argc, char **argv)
{
    static const float r[3] = {1, 0, 0}, u[3] = {0, 1, 0}, f[3] = {0, 0, 1}; static const char *const name[KEYS_KINDS] = {"original", "medium", "gentle"}; int i, j, k, kind, bad = 0;
    if (argc < 4) return printf("see the head of steer.c\n"), 2;
    /* only the virtual ones: what is really connected may be in use */
    SDL_SetHint("SDL_JOYSTICK_HIDAPI", "0"), SDL_SetHint("SDL_JOYSTICK_RAWINPUT", "0"), SDL_SetHint("SDL_JOYSTICK_WGI", "0"), SDL_SetHint("SDL_JOYSTICK_GAMEINPUT", "0"), SDL_SetHint("SDL_XINPUT_ENABLED", "0"), SDL_SetHint("SDL_JOYSTICK_DIRECTINPUT", "0");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) return printf("%s\n", SDL_GetError()), 2;
    { int n = 0; SDL_free(SDL_GetJoysticks(&n)); if (n) return printf("%d real devices are seen, left alone\n", n), 2; }
    controls_standard(), bad = devices(), controls_standard(), bad += both(), controls_standard();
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
