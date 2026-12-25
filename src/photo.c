/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see photo.h. All of it is ours: the original has nothing like it. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "photo.h"
enum { SET_ZOOM, SET_BLUR, SET_FOCUS, SET_LIGHT, SET_TILT, SETTINGS };
photo g_photo;
static int g_set, g_wide = 3, g_light;                   /* the lens and the light stay from one photo to the next */
static const float g_lens[] = {0, .3f, .6f, 1.2f, 2.5f, 5};

void photo_begin(const float eye[3], float yaw, float pitch, float tan_y)
{
    memset(&g_photo, 0, sizeof g_photo), memcpy(g_photo.eye, eye, 12);
    g_photo.on = 1, g_photo.yaw = yaw, g_photo.pitch = pitch, g_photo.tan_y = SDL_clamp(tan_y, .06f, 1.2f), g_photo.wide = g_lens[g_wide], g_photo.gain = exp2f(g_light * .25f), g_set = SET_ZOOM;
}
static float g_seen = 60;                                /* what the lens was set to last */
static void change(int by)
{
    if (g_set == SET_ZOOM) g_photo.tan_y *= by > 0 ? .93f : 1 / .93f, g_photo.tan_y = SDL_clamp(g_photo.tan_y, .06f, 1.2f);
    else if (g_set == SET_BLUR) g_wide += by, g_wide = SDL_clamp(g_wide, 0, (int)SDL_arraysize(g_lens) - 1), g_photo.wide = g_lens[g_wide];
    else if (g_set == SET_FOCUS) g_photo.focus = g_seen * (by > 0 ? 1.1f : 1 / 1.1f), g_photo.focus = SDL_clamp(g_photo.focus, 3, 20000);
    else if (g_set == SET_LIGHT) g_light += by, g_light = SDL_clamp(g_light, -8, 8), g_photo.gain = exp2f(g_light * .25f);
    else g_photo.tilt = SDL_clamp(g_photo.tilt + by * .0349066f, -1.5707964f, 1.5707964f);
}
int photo_event(const SDL_Event *e)
{
    SDL_Keycode k = e->type == SDL_EVENT_KEY_DOWN ? e->key.key : 0;
    if (e->type == SDL_EVENT_MOUSE_WHEEL) { const int was = g_set; if (e->wheel.y == 0) return PHOTO_USED; g_set = SET_ZOOM, change(e->wheel.y > 0 ? 1 : -1), g_set = was; return PHOTO_USED; }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_SOUTH: k = SDLK_RETURN; break; case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_START: k = SDLK_ESCAPE; break; case SDL_GAMEPAD_BUTTON_WEST: k = SDLK_F; break; case SDL_GAMEPAD_BUTTON_NORTH: k = SDLK_H; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: k = SDLK_LEFT; break; case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: k = SDLK_RIGHT; break; case SDL_GAMEPAD_BUTTON_DPAD_UP: k = SDLK_UP; break; case SDL_GAMEPAD_BUTTON_DPAD_DOWN: k = SDLK_DOWN; break; }
    if (!k) return PHOTO_NOT;
    if (k == SDLK_UP || k == SDLK_DOWN) { change(k == SDLK_UP ? 1 : -1); return PHOTO_USED; }        /* held down it goes on */
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.repeat) return PHOTO_USED;
    switch (k) {
    case SDLK_ESCAPE: case SDLK_F8: return PHOTO_END;
    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: case SDLK_P: return PHOTO_TAKE;
    case SDLK_LEFT: g_set = (g_set + SETTINGS - 1) % SETTINGS; break;
    case SDLK_RIGHT: case SDLK_TAB: g_set = (g_set + 1) % SETTINGS; break;
    case SDLK_F: g_photo.focus = 0; break;
    case SDLK_H: g_photo.bare = !g_photo.bare; break;
    }
    return PHOTO_USED;
}
void photo_turn(float aside, float down)
{
    const float c = cosf(g_photo.tilt), s = sinf(g_photo.tilt), k = SDL_min(g_photo.tan_y / .52f, 1.5f);          /* zoomed in, it turns more slowly */
    g_photo.yaw = remainderf(g_photo.yaw + (aside * c - down * s) * k, 6.2831853f), g_photo.pitch = SDL_clamp(g_photo.pitch - (down * c + aside * s) * k, -1.55f, 1.55f);
}
static void axes(camera_look *o)
{
    const float c = cosf(g_photo.tilt), s = sinf(g_photo.tilt); float r[3]; int k;
    camera_axes(g_photo.yaw, g_photo.pitch, o), memcpy(r, o->right, 12);
    for (k = 0; k < 3; k++) o->right[k] = r[k] * c - o->up[k] * s, o->up[k] = o->up[k] * c + r[k] * s;
}
void photo_move(const float go[3], int fast, float dt, const ground *g)
{
    camera_look o; float way[3], to[3], l = 0; ground_hit h; int k;
    axes(&o);
    for (k = 0; k < 3; k++) way[k] = (o.fwd[k] * go[0] + o.right[k] * go[1] + (k == 1) * go[2]) * dt * (fast ? 400 : 60), l += way[k] * way[k];
    if (!(l > 1e-8f)) return;
    for (l = sqrtf(l), k = 0; k < 3; k++) to[k] = g_photo.eye[k] + way[k] * (1 + 2.5f / l);            /* it stays so far from what stops it */
    if (g && ground_ray(g, g_photo.eye, to, &h)) return;
    for (k = 0; k < 3; k++) g_photo.eye[k] += way[k];
}
float photo_see(const float car[3], camera_look *o)
{
    float d = 0; int k;
    axes(o), memcpy(o->eye, g_photo.eye, 12), o->tan_y = g_photo.tan_y;
    for (k = 0; k < 3; k++) d += (car[k] + (k == 1) * 6 - o->eye[k]) * o->fwd[k];
    return g_seen = g_photo.focus > 0 ? g_photo.focus : SDL_max(d - 16, 6);      /* its near side, not its middle */
}
const char *photo_line(float focus)
{
    static char t[240]; char part[SETTINGS][40]; int i, n = 0;
    snprintf(part[SET_ZOOM], 40, "Zoom %.0f mm", 12 / g_photo.tan_y);          /* as on a camera for 24 x 36 mm */
    if (g_photo.wide > 0) snprintf(part[SET_BLUR], 40, "Blur %d", g_wide); else snprintf(part[SET_BLUR], 40, "Blur off");
    snprintf(part[SET_FOCUS], 40, g_photo.focus > 0 ? "Focus %.1f m" : "Focus car", focus / 10), snprintf(part[SET_LIGHT], 40, "Light %+.2f", g_light * .25f), snprintf(part[SET_TILT], 40, "Tilt %.0f", g_photo.tilt * 57.29578f);
    for (i = 0; i < SETTINGS; i++) n += snprintf(t + n, sizeof t - n, i == g_set ? "%s[ %s ]" : "%s%s", i ? "    " : "", part[i]);
    return t;
}
const char *photo_help(void) { return "W A S D Q E move   Mouse button look   Left, Right choose   Up, Down change   F focus on car   Enter photo   H hide   Esc end"; }
