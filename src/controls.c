/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see controls.h. Bindings of a gamepad and a wheel: BUTTON | number, AXIS | number << 2 | WHOLE | DOWN, HAT | number << 4 | one of its bits */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "controls.h"
#include "drive.h"
enum { BUTTON = 0x1000, AXIS = 0x2000, HAT = 0x3000, WHOLE = 2 /* rests at one end, as pedals do */, DOWN = 1 /* counts to the lower end */ };
#define UP(a) (AXIS | (a) << 2)
#define PAD(b) (0x1000 | (int)SDL_GAMEPAD_BUTTON_##b)
controls g_controls; int g_armed;
static SDL_Gamepad *g_pad; static SDL_Joystick *g_wheel; static SDL_Haptic *g_haptic; static int g_effect = -1, g_moved[16] /* an axis says nothing before it has moved */;
static float g_now[DO_COUNT], g_turned, g_shaken[4], g_pulled; static uint8_t g_hit[DO_COUNT]; static int g_listen = -1, g_by; static int16_t g_rest_at[16]; static int g_analog;
static int g_wheeling /* the wheel steers, not the gamepad: whichever was moved last */; static float g_lay /* where the wheel lay when the gamepad took over */;

void controls_standard(void)
{
    static const int key[2][DO_COUNT] = {
        {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_SPACE, SDL_SCANCODE_LCTRL, SDL_SCANCODE_E, SDL_SCANCODE_Q, SDL_SCANCODE_TAB, SDL_SCANCODE_F, SDL_SCANCODE_R, 0, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_U, SDL_SCANCODE_Z /* left of X; Y on a German keyboard */, SDL_SCANCODE_X, SDL_SCANCODE_C},
        {SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S}},
    pad[DO_COUNT] = {UP(SDL_GAMEPAD_AXIS_LEFTX) | DOWN, UP(SDL_GAMEPAD_AXIS_LEFTX), UP(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), UP(SDL_GAMEPAD_AXIS_LEFT_TRIGGER), PAD(SOUTH), PAD(WEST), PAD(RIGHT_SHOULDER), PAD(LEFT_SHOULDER), PAD(BACK), PAD(EAST), PAD(NORTH), PAD(START), 0, 0, 0, 0, 0, PAD(RIGHT_STICK), PAD(DPAD_RIGHT), PAD(DPAD_LEFT)},
    /* as Logitech's G920 and its kin */
    wheel[DO_COUNT] = {UP(0) | DOWN, UP(0), UP(1) | WHOLE | DOWN, UP(2) | WHOLE | DOWN, BUTTON | 0, BUTTON | 2, BUTTON | 4, BUTTON | 5, BUTTON | 3, BUTTON | 1, BUTTON | 7, BUTTON | 6};
    memcpy(g_controls.bind[BY_KEY], key[0], sizeof key[0]), memcpy(g_controls.bind[BY_KEY2], key[1], sizeof key[1]), memcpy(g_controls.bind[BY_PAD], pad, sizeof pad), memcpy(g_controls.bind[BY_WHEEL], wheel, sizeof wheel);
    g_controls.keys = KEYS_MEDIUM, g_controls.stick = g_controls.helped = 0, g_controls.turn = 270, g_controls.rumble = 100, g_controls.force = 60;
}
static const char *const g_line[BY_COUNT] = {"keys", "keys2", "pad", "wheel"};
void controls_write(char *t, int size)
{
    int b, k, n = snprintf(t, size, "steering=%d %d %d %d %d %d\n", g_controls.keys, g_controls.stick, g_controls.turn, g_controls.rumble, g_controls.force, g_controls.helped);
    for (b = 0; b < BY_COUNT; b++) { for (n += snprintf(t + n, SDL_max(size - n, 0), "%s=", g_line[b]), k = 0; k < DO_COUNT && n < size; k++) n += snprintf(t + n, size - n, "%d%s", g_controls.bind[b][k], k < DO_COUNT - 1 ? " " : "\n"); if (n >= size) break; }
}
void controls_read(const char *ini)
{
    char name[16]; int b, k, n, v[6]; const char *p; char *e;
    controls_standard();
    if (!ini) return;
    if ((p = strstr(ini, "\nsteering=")) && (n = sscanf(p + 10, "%d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5)) >= 5) {
        if (n == 5) v[5] = 0, v[1] -= v[1] == 1;         /* an older file: "medium" was the start value, now it is the original's curve */
        g_controls.helped = v[5] != 0, g_controls.keys = SDL_clamp(v[0], 0, KEYS_KINDS - 1), g_controls.stick = SDL_clamp(v[1], 0, 2), g_controls.turn = SDL_clamp(v[2], 45, 540), g_controls.rumble = SDL_clamp(v[3], 0, 100), g_controls.force = SDL_clamp(v[4], -100, 100);
    }
    for (b = 0; b < BY_COUNT; b++) {
        snprintf(name, sizeof name, "\n%s=", g_line[b]);
        if ((p = strstr(ini, name))) for (p += strlen(name), k = 0; k < DO_COUNT; k++, p = e) { const long x = strtol(p, &e, 10); if (e == p || memchr(p, '\n', e - p)) break; g_controls.bind[b][k] = b < BY_PAD ? x > 0 && x < SDL_SCANCODE_COUNT ? (int)x : 0 : x >= BUTTON && x < 0x4000 ? (int)x : 0; }
    }
}

/* ---- the devices: one gamepad, one steering wheel (or any other stick) */
static int is_wheel(SDL_JoystickID id) { return SDL_GetJoystickTypeForID(id) == SDL_JOYSTICK_TYPE_WHEEL || !SDL_IsGamepad(id); }
static void drop_wheel(void) { if (g_haptic) SDL_CloseHaptic(g_haptic); if (g_wheel) SDL_CloseJoystick(g_wheel); g_haptic = NULL, g_wheel = NULL, g_effect = -1; }
static void take_wheel(SDL_JoystickID id)
{
    SDL_HapticEffect f; int k;
    if (g_wheel && SDL_GetJoystickType(g_wheel) == SDL_JOYSTICK_TYPE_WHEEL) return;
    if (g_wheel && SDL_GetJoystickTypeForID(id) != SDL_JOYSTICK_TYPE_WHEEL) return;
    drop_wheel();
    if (!(g_wheel = SDL_OpenJoystick(id))) return;
    for (k = 0; k < 16; k++) if (g_moved[k] = 0, k >= SDL_GetNumJoystickAxes(g_wheel) || !SDL_GetJoystickAxisInitialState(g_wheel, k, &g_rest_at[k])) g_rest_at[k] = 0;
    if (!SDL_IsJoystickHaptic(g_wheel) || !(g_haptic = SDL_OpenHapticFromJoystick(g_wheel))) return;
    SDL_zero(f), f.type = SDL_HAPTIC_CONSTANT, f.constant.direction.type = SDL_HAPTIC_STEERING_AXIS, f.constant.direction.dir[0] = 1, f.constant.length = SDL_HAPTIC_INFINITY;
    if (SDL_GetHapticFeatures(g_haptic) & SDL_HAPTIC_AUTOCENTER) SDL_SetHapticAutocenter(g_haptic, 0);
    if (SDL_GetHapticFeatures(g_haptic) & SDL_HAPTIC_GAIN) SDL_SetHapticGain(g_haptic, 100);
    g_effect = SDL_GetHapticFeatures(g_haptic) & SDL_HAPTIC_CONSTANT ? SDL_CreateHapticEffect(g_haptic, &f) : -1, g_pulled = 0;
    if (g_effect >= 0) SDL_RunHapticEffect(g_haptic, g_effect, 1);
}
int controls_has(int by) { return by < BY_PAD || (by == BY_PAD ? g_pad != NULL : g_wheel != NULL); }
void controls_listen(int what, int by) { g_listen = what, g_by = by; }
int controls_listening(void) { return g_listen + 1; }
static void bound(int b)                                 /* what does two things does neither well: the other loses it */
{
    int k, d;
    for (d = 0; d < BY_COUNT; d++) if (d == g_by || (d < BY_PAD && g_by < BY_PAD)) for (k = 0; k < DO_COUNT; k++) if (g_controls.bind[d][k] == b) g_controls.bind[d][k] = 0;
    g_controls.bind[g_by][g_listen] = b, g_listen = -1;
}
int controls_event(const SDL_Event *e)
{
    const SDL_JoystickID own = g_wheel ? SDL_GetJoystickID(g_wheel) : 0; int n, i; SDL_JoystickID *all;
    switch (e->type) {
    case SDL_EVENT_JOYSTICK_ADDED:
        if (is_wheel(e->jdevice.which)) take_wheel(e->jdevice.which); else if (!g_pad) g_pad = SDL_OpenGamepad(e->jdevice.which);
        return 0;
    case SDL_EVENT_JOYSTICK_REMOVED:
        if (own && e->jdevice.which == own) drop_wheel();
        if (g_pad && e->jdevice.which == SDL_GetGamepadID(g_pad)) SDL_CloseGamepad(g_pad), g_pad = NULL;
        for (all = SDL_GetJoysticks(&n), i = 0; all && i < n; i++) if (is_wheel(all[i])) { if (!g_wheel) take_wheel(all[i]); } else if (!g_pad) g_pad = SDL_OpenGamepad(all[i]);       /* perhaps there is another one */
        SDL_free(all);
        return 0;
    case SDL_EVENT_JOYSTICK_AXIS_MOTION:
        if (own && e->jaxis.which == own && e->jaxis.axis < 16) {
            const int a = e->jaxis.axis;
            if (!g_moved[a] && abs(e->jaxis.value - g_rest_at[a]) > 1500) { g_moved[a] = 1; if (!g_rest_at[a] && abs(e->jaxis.value) > 32000) g_rest_at[a] = e->jaxis.value; }      /* a pedal's first word may be where it rests */
            if (g_listen >= 0 && g_by == BY_WHEEL && abs(e->jaxis.value - g_rest_at[a]) > 14000) { const int d = e->jaxis.value < g_rest_at[a]; bound(UP(a) | (abs(g_rest_at[a]) > 20000 ? WHOLE : 0) | d); return 1; }
        }
        break;
    }
    if (g_listen < 0) {
        if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) for (n = 0; n < BY_PAD; n++) for (i = 0; i < DO_COUNT; i++) if (g_controls.bind[n][i] && g_controls.bind[n][i] == (int)e->key.scancode) g_hit[i] = 1;      /* also if it is let go again before the next frame */
        return 0;
    }
    if (e->type == SDL_EVENT_KEY_DOWN) {
        if (e->key.repeat) return 1;
        if (e->key.key == SDLK_ESCAPE) g_listen = -1;
        else if (e->key.key == SDLK_DELETE || (e->key.key == SDLK_BACKSPACE && g_by >= BY_PAD)) g_controls.bind[g_by][g_listen] = 0, g_listen = -1;
        else if (g_by < BY_PAD) bound(e->key.scancode);
        return 1;
    }
    if (g_by == BY_PAD && e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) { bound(BUTTON | e->gbutton.button); return 1; }
    if (g_by == BY_PAD && e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION) { if (abs(e->gaxis.value) > 20000) bound(UP(e->gaxis.axis) | (e->gaxis.value < 0)); return 1; }
    if (g_by == BY_WHEEL && e->type == SDL_EVENT_JOYSTICK_BUTTON_DOWN && e->jbutton.which == own) { bound(BUTTON | e->jbutton.button); return 1; }
    if (g_by == BY_WHEEL && e->type == SDL_EVENT_JOYSTICK_HAT_MOTION && e->jhat.which == own && e->jhat.value) { bound(HAT | e->jhat.hat << 4 | (e->jhat.value & -e->jhat.value)); return 1; }
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) { g_listen = -1; return 1; }
    return e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
}
const char *controls_name(int what, int by)
{
    static char t[4][32]; static int at; char *o = t[at = (at + 1) & 3]; const int b = g_controls.bind[by][what], n = b & 0xfff;
    static const char *const button[] = {"A", "B", "X", "Y", "Back", "Guide", "Start", "L stick", "R stick", "LB", "RB", "Up", "Down", "Left", "Right"}, *const axis[] = {"L stick left", "L stick right", "L stick up", "L stick down", "R stick left", "R stick right", "R stick up", "R stick down", "LT", "LT", "RT", "RT"};
    if (!b) return "-";
    if (by < BY_PAD) { snprintf(o, sizeof t[0], "%s", SDL_GetScancodeName((SDL_Scancode)b)); return o[0] ? o : "?"; }
    if ((b & 0xf000) == BUTTON) { if (by == BY_PAD && n < (int)SDL_arraysize(button)) return button[n]; snprintf(o, sizeof t[0], "Button %d", n + 1); }
    else if ((b & 0xf000) == HAT) snprintf(o, sizeof t[0], "Hat %s", n & SDL_HAT_UP ? "up" : n & SDL_HAT_DOWN ? "down" : n & SDL_HAT_LEFT ? "left" : "right");
    else if (by == BY_PAD && n >> 2 < (int)SDL_arraysize(axis) / 2) return axis[(n >> 2) * 2 + !(n & DOWN)];
    else snprintf(o, sizeof t[0], "Axis %d%s", (n >> 2) + 1, n & WHOLE ? "" : n & DOWN ? " -" : " +");
    return o;
}

/* ---- once a frame */
static float axis_part(int v, int n, float dead)         /* of an axis its half, or all of it */
{
    float x = v / 32767.f;
    x = n & WHOLE ? (n & DOWN ? 1 - x : 1 + x) * .5f : n & DOWN ? -x : x;
    return SDL_clamp((x - dead) / (1 - (n & WHOLE ? 2 : 1) * dead), 0, 1);
}
static float held(int by, int what, const bool *key)
{
    const int b = g_controls.bind[by][what], n = b & 0xfff;
    if (!b) return 0;
    if (by < BY_PAD) return key[b] ? 1.f : 0.f;
    if (by == BY_PAD) return !g_pad ? 0 : (b & 0xf000) == BUTTON ? n < SDL_GAMEPAD_BUTTON_COUNT && SDL_GetGamepadButton(g_pad, (SDL_GamepadButton)n) : (b & 0xf000) == AXIS && n >> 2 < SDL_GAMEPAD_AXIS_COUNT ? axis_part(SDL_GetGamepadAxis(g_pad, (SDL_GamepadAxis)(n >> 2)), n, .1f) : 0;
    if (!g_wheel) return 0;
    if ((b & 0xf000) == BUTTON) return n < SDL_GetNumJoystickButtons(g_wheel) && SDL_GetJoystickButton(g_wheel, n) ? 1.f : 0.f;
    if ((b & 0xf000) == HAT) return n >> 4 < SDL_GetNumJoystickHats(g_wheel) && SDL_GetJoystickHat(g_wheel, n >> 4) & (n & 15) ? 1.f : 0.f;
    return n >> 2 < 16 && g_moved[n >> 2] ? axis_part(SDL_GetJoystickAxis(g_wheel, n >> 2), n, n & WHOLE ? .03f : 0) : 0;
}
static int smooth_axis(int by, int what) { return (g_controls.bind[by][what] & 0xf000) == AXIS; }
void controls_poll(const bool *key, float speed, float dt)
{
    static float foot[2]; float side[BY_COUNT] = {0}, want = 0, most, x, push; int k, b;
    for (g_analog = k = 0; k < DO_COUNT; k++) {
        for (x = push = 0, b = 0; b < BY_COUNT; b++) { const float v = held(b, k, key); if (k <= DO_RIGHT) side[b] += k == DO_LEFT ? -v : v; if ((k == DO_GAS || k == DO_BRAKE) && (b < BY_PAD || !smooth_axis(b, k))) push = SDL_max(push, v); else x = SDL_max(x, v); }
        if (k == DO_GAS || k == DO_BRAKE) { float *f = &foot[k == DO_BRAKE]; most = dt > 0 ? 8 * dt : 1, *f += SDL_clamp(push - *f, -most, most), x = SDL_max(x, *f); }      /* as in the original: a key presses a pedal within an eighth of a second */
        if (x > .5f && g_now[k] <= .5f) g_hit[k] = 1;
        g_now[k] = x;
    }
    /* keys and buttons turn the steering wheel gradually. As in the original: full lock in an eighth of a second at any speed. Medium: nearly as quick, a little less the faster
       the car goes, and evenly, see controls_steer. Gently: much slower the faster it goes */
    for (b = 0; b < BY_COUNT; b++) if (b < BY_PAD || !smooth_axis(b, DO_LEFT)) want += side[b];
    want = SDL_clamp(want, -1.f, 1.f);
    if (g_controls.keys == KEYS_ORIGINAL) most = 8;
    else if (want == 0 || want * g_turned < 0) most = g_controls.keys == KEYS_GENTLE ? 6.f : 8.f;
    else most = g_controls.keys == KEYS_GENTLE ? 3 / (1 + fabsf(speed) / 28) : 6 / (1 + fabsf(speed) / 60);
    most *= dt, want -= g_turned, g_turned += SDL_clamp(want, -most, most);
}
void controls_forget(void) { memset(g_hit, 0, sizeof g_hit); }
int controls_hit(int what) { const int h = g_hit[what]; g_hit[what] = 0; return h; }
float controls_value(int what) { return g_now[what]; }
float controls_steer(int *hand)
{
    static const float curve[3] = {1, 1.35f, 1.8f}; float x; const bool none[SDL_SCANCODE_COUNT] = {0};
    *hand = HAND_KEYS;
    const float stick = g_pad && smooth_axis(BY_PAD, DO_LEFT) ? held(BY_PAD, DO_RIGHT, none) - held(BY_PAD, DO_LEFT, none) : 0;
    const int wheel = g_wheel && smooth_axis(BY_WHEEL, DO_LEFT); const float lies = wheel ? held(BY_WHEEL, DO_RIGHT, none) - held(BY_WHEEL, DO_LEFT, none) : 0;
    /* both may be connected: a wheel that merely lies there a little aside must not take the steering from the gamepad. 450 degrees = 1, so .03 is 13 degrees */
    if (!wheel) g_wheeling = 0;
    else if (!g_pad) g_wheeling = 1;
    else if (fabsf(stick) > .25f) g_wheeling = 0, g_lay = lies;
    else if (!g_wheeling && fabsf(lies - g_lay) > .03f) g_wheeling = 1;
    if (g_turned != 0) { if (g_controls.keys == KEYS_MEDIUM) *hand = HAND_EVEN; return g_turned; }
    if (g_wheeling) { x = lies * 450 / g_controls.turn, *hand = g_controls.helped ? HAND_EVEN : HAND_WHEEL; return SDL_clamp(x, -1.f, 1.f); }
    x = stick;
    return x < 0 ? -powf(-x, curve[g_controls.stick]) : powf(x, curve[g_controls.stick]);
}
void controls_walk(float go[3])
{
    static const SDL_GamepadAxis a[4] = {SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_GAMEPAD_AXIS_LEFT_TRIGGER}; float v[4]; int k;
    for (k = 0; k < 4; k++) { const float x = g_pad ? SDL_GetGamepadAxis(g_pad, a[k]) / 32767.f : 0, y = SDL_clamp((fabsf(x) - .15f) / .8f, 0.f, 1.f); v[k] = x < 0 ? -y : y; }
    go[0] = -v[0], go[1] = v[1], go[2] = v[2] - v[3];
}
void controls_look(float *aside, float *up)
{
    float a[2]; int k;
    for (k = 0; k < 2; k++) { const float x = g_pad ? SDL_GetGamepadAxis(g_pad, k ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_RIGHTX) / 32767.f : 0, v = SDL_clamp((fabsf(x) - .15f) / .8f, 0.f, 1.f); a[k] = x < 0 ? -v : v; }
    *aside = a[0], *up = a[1];
}
int controls_used(const SDL_Event *e) { int b, k; for (b = 0; b < BY_PAD; b++) for (k = 0; k < (g_armed ? DO_COUNT : DO_FIRE); k++) if (g_controls.bind[b][k] == (int)e->key.scancode) return 1; return 0; }
int controls_as_key(SDL_Event *e)
{
    SDL_Keycode key = 0; int b;
    if (e->type == SDL_EVENT_JOYSTICK_HAT_MOTION && g_wheel && e->jhat.which == SDL_GetJoystickID(g_wheel)) key = e->jhat.value & SDL_HAT_UP ? SDLK_UP : e->jhat.value & SDL_HAT_DOWN ? SDLK_DOWN : e->jhat.value & SDL_HAT_LEFT ? SDLK_LEFT : e->jhat.value & SDL_HAT_RIGHT ? SDLK_RIGHT : 0;
    if (e->type == SDL_EVENT_JOYSTICK_BUTTON_DOWN && g_wheel && e->jbutton.which == SDL_GetJoystickID(g_wheel)) b = BUTTON | e->jbutton.button, key = b == g_controls.bind[BY_WHEEL][DO_HAND] ? SDLK_RETURN : b == g_controls.bind[BY_WHEEL][DO_BEHIND] || b == g_controls.bind[BY_WHEEL][DO_PAUSE] ? SDLK_BACKSPACE : 0;
    if (!key) return 0;
    SDL_zerop(e), e->type = SDL_EVENT_KEY_DOWN, e->key.key = key;
    return 1;
}

/* ---- what the hands feel */
void controls_shake(float low, float high, float left, float right)
{
    const float v[4] = {low, high, left, right}, k = g_controls.rumble * .01f; float now[4]; int i, news = 0; static Uint64 told; const Uint64 t = SDL_GetTicks();
    if (!g_pad) return;
    for (i = 0; i < 4; i++) now[i] = SDL_clamp(v[i] * k, 0.f, 1.f), news |= fabsf(now[i] - g_shaken[i]) > .02f || (now[i] == 0 && g_shaken[i] > 0);
    if (!news && (t - told < 400 || now[0] + now[1] + now[2] + now[3] <= 0)) return;
    SDL_RumbleGamepad(g_pad, (Uint16)(now[0] * 65535), (Uint16)(now[1] * 65535), 600), SDL_RumbleGamepadTriggers(g_pad, (Uint16)(now[2] * 65535), (Uint16)(now[3] * 65535), 600), memcpy(g_shaken, now, sizeof now), told = t;
}
void controls_pull(float force)
{
    SDL_HapticEffect f; float x = g_wheeling ? SDL_clamp(force, -1.f, 1.f) * g_controls.force * .01f : 0;      /* one that nobody holds would turn by itself */
    if (!g_haptic || g_effect < 0 || (fabsf(x - g_pulled) < .004f && x != 0) || x == g_pulled) return;
    /* a direction says where the force comes from: from the right it pushes to the left */
    SDL_zero(f), f.type = SDL_HAPTIC_CONSTANT, f.constant.direction.type = SDL_HAPTIC_STEERING_AXIS, f.constant.direction.dir[0] = 1, f.constant.length = SDL_HAPTIC_INFINITY, f.constant.level = (Sint16)(-x * 32767);
    SDL_UpdateHapticEffect(g_haptic, g_effect, &f), g_pulled = x;
}
void controls_rest(void) { controls_shake(0, 0, 0, 0), controls_pull(0); }
