/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - viewer for the sceneries of World Racing 2.
 *   openwr2ce [game folder] [--scenery Italien] [--weather 1..3] [--sky 1..] [--track 1..32] [--node n]
 *             [--at x y z yaw pitch] [--size WxH] [--reach metres] [--shot file.bmp] */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"

static int g_wheel, g_look, g_dx, g_dy, g_quit, g_w = 1600, g_h = 900; static char g_key[256]; static POINT g_hold; static int g_ready;
static const char *const g_names[] = {"Italien", "Egypten", "Hawaii", "Miami", "HHeimRing", "Testcenter"};

static LRESULT CALLBACK window(HWND w, UINT m, WPARAM a, LPARAM b)
{
    switch (m) {
    case WM_DESTROY: g_quit = 1, PostQuitMessage(0); return 0;
    case WM_SIZE: g_w = LOWORD(b), g_h = HIWORD(b); if (g_ready && a != SIZE_MINIMIZED) draw_resize(g_w, g_h); return 0;
    case WM_KEYDOWN: if (!(b & 1 << 30)) g_key[a & 255] = 1; return 0;
    case WM_MOUSEWHEEL: g_wheel += GET_WHEEL_DELTA_WPARAM(a) / WHEEL_DELTA; return 0;
    case WM_RBUTTONDOWN: case WM_LBUTTONDOWN: g_look = 1, GetCursorPos(&g_hold), SetCapture(w), ShowCursor(FALSE); return 0;
    case WM_RBUTTONUP: case WM_LBUTTONUP: ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: if (g_look) g_look = 0, ShowCursor(TRUE); return 0;
    case WM_MOUSEMOVE: if (g_look) { POINT p; GetCursorPos(&p); if (p.x != g_hold.x || p.y != g_hold.y) g_dx += p.x - g_hold.x, g_dy += p.y - g_hold.y, SetCursorPos(g_hold.x, g_hold.y); } return 0;
    }
    return DefWindowProcA(w, m, a, b);
}
static void view_from(draw_view *v, float yaw, float pitch)
{
    v->fwd[0] = sinf(yaw) * cosf(pitch), v->fwd[1] = sinf(pitch), v->fwd[2] = cosf(yaw) * cosf(pitch);
    v->right[0] = cosf(yaw), v->right[1] = 0, v->right[2] = -sinf(yaw);
    v->up[0] = -sinf(yaw) * sinf(pitch), v->up[1] = cosf(pitch), v->up[2] = -cosf(yaw) * sinf(pitch);
}
/* behind a point of the track, looking along it */
static int stand(const wr2_scenery *s, int weather, int track, int node, draw_view *v, float *yaw, float *pitch)
{
    int n; wr2_node *t = wr2_load_track(s, weather, track, &n); const float *a, *b;
    if (!t) return 0;
    node = ((node % n) + n) % n, a = t[node].pos, b = t[(node + 3) % n].pos;
    v->eye[0] = a[0], v->eye[1] = a[1] + 25, v->eye[2] = a[2], *yaw = atan2f(b[0] - a[0], b[2] - a[2]), *pitch = -.04f;
    free(t);
    return 1;
}
static int is_game(const char *p) { char b[MAX_PATH + 20]; snprintf(b, sizeof b, "%s/Scenarios", p); return GetFileAttributesA(b) != INVALID_FILE_ATTRIBUTES; }
static int ask(char *folder)                              /* once; kept in openwr2ce.ini beside the program */
{
    BROWSEINFOA b = {0}; LPITEMIDLIST l;
    b.lpszTitle = "Folder of World Racing 2 (with Scenarios in it)", b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    OleInitialize(NULL);
    while ((l = SHBrowseForFolderA(&b))) { SHGetPathFromIDListA(l, folder), CoTaskMemFree(l); if (is_game(folder)) return 1; MessageBoxA(NULL, "There is no folder Scenarios in it.", "openWR2CE", MB_ICONWARNING); }
    return 0;
}
/* quiet: tests must never open a window or a dialog, whatever else goes wrong */
static int stop(int quiet, const char *why) { fprintf(stderr, "%s\n", why); if (!quiet) MessageBoxA(NULL, why, "openWR2CE", MB_ICONERROR); return 1; }

int main(int argc, char **argv)
{
    static wr2_scenery s; char folder[MAX_PATH] = "", ini[MAX_PATH], why[300] = "", *scen = "Italien", *shot = NULL, title[300]; int quiet = getenv("OPENWR2CE_QUIET") != NULL, i, weather = 1, sky = 1, track = 1, node = 0, placed = 0, missing, next = -1;
    float yaw = 0, pitch = 0, speed = 300, seconds = 0, told = 0; draw_view v = {0}; draw_count c; HWND w = NULL; LARGE_INTEGER t0, t1, tf; int frames = 0;
    v.tan_y = .52f, v.reach = 14000;
    GetModuleFileNameA(NULL, ini, sizeof ini - 20), strcpy(strrchr(ini, '\\') + 1, "openwr2ce.ini"), GetPrivateProfileStringA("openwr2ce", "folder", "", folder, sizeof folder, ini);
    for (i = 1; i < argc; i++) quiet |= !strcmp(argv[i], "--shot");
    for (i = 1; i < argc; i++) {
        const char *a = argv[i]; int left = argc - 1 - i;
        if (a[0] != '-') snprintf(folder, sizeof folder, "%s", a);
        else if (!strcmp(a, "--scenery") && left) scen = argv[++i];
        else if (!strcmp(a, "--weather") && left) weather = atoi(argv[++i]);
        else if (!strcmp(a, "--sky") && left) sky = atoi(argv[++i]);
        else if (!strcmp(a, "--track") && left) track = atoi(argv[++i]);
        else if (!strcmp(a, "--node") && left) node = atoi(argv[++i]);
        else if (!strcmp(a, "--reach") && left) v.reach = (float)atof(argv[++i]) * 10, v.reach = max(v.reach, 10);
        else if (!strcmp(a, "--shot") && left) shot = argv[++i];
        else if (!strcmp(a, "--size") && left) { if (sscanf(argv[++i], "%dx%d", &g_w, &g_h) != 2 || g_w < 16 || g_h < 16 || g_w > 8192 || g_h > 8192) return stop(quiet, "--size WxH"); }
        else if (!strcmp(a, "--at") && left >= 5) { int k; for (k = 0; k < 3; k++) v.eye[k] = (float)atof(argv[++i]); yaw = (float)atof(argv[++i]), pitch = (float)atof(argv[++i]), placed = 1; }
        else { snprintf(why, sizeof why, "unknown: %s", a); return stop(quiet, why); }
    }
    if (!is_game(folder)) { if (quiet || !ask(folder)) return stop(1, "folder of World Racing 2 not found"); WritePrivateProfileStringA("openwr2ce", "folder", folder, ini); }
    if (quiet && !shot) return stop(1, "quiet: --shot is missing");
    QueryPerformanceFrequency(&tf), QueryPerformanceCounter(&t0);
    if (!wr2_load_scenery(folder, scen, weather, &s, why, sizeof why)) return stop(quiet, why);
    if (!shot) {
        WNDCLASSA k = {0}; RECT r = {0, 0, g_w, g_h};
        SetProcessDPIAware();
        k.lpfnWndProc = window, k.lpszClassName = "openwr2ce", k.hCursor = LoadCursor(NULL, IDC_ARROW), k.hInstance = GetModuleHandle(NULL), RegisterClassA(&k);
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        w = CreateWindowA("openwr2ce", "openWR2CE", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, k.hInstance, NULL);
    }
    if (!draw_init(w, g_w, g_h, why, sizeof why)) return stop(quiet, why);
    if (!draw_scenery(folder, &s, &missing)) return stop(quiet, "the scenery does not fit into the graphics card");
    free(s.vert), free(s.index), g_ready = 1;
    if (!s.nskies) return stop(quiet, "the scenery has no sky");
    sky = min(max(sky, 1), s.nskies) - 1;
    QueryPerformanceCounter(&t1), printf("%s V%d: %d triangles, %d objects, %d files missing, loaded in %.0f ms\n", s.name, weather, s.npolys, s.nobjs, missing, (t1.QuadPart - t0.QuadPart) * 1000. / tf.QuadPart);
    if (!placed) for (i = 0; i < 32 && !stand(&s, weather, track, node, &v, &yaw, &pitch); i++) track = track % 32 + 1;
    if (shot) {
        view_from(&v, yaw, pitch), draw_frame(&v, sky, &c), printf("at %.0f %.0f %.0f %.3f %.3f: %d triangles, %d objects, %d calls\n", v.eye[0], v.eye[1], v.eye[2], yaw, pitch, c.triangles, c.objects, c.calls);
        return draw_picture(shot) ? 0 : stop(1, "picture not written");
    }
    QueryPerformanceCounter(&t0);
    while (!g_quit) {
        MSG m; float dt, go; int k, sign;
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) TranslateMessage(&m), DispatchMessageA(&m);
        QueryPerformanceCounter(&t1), dt = min((float)((t1.QuadPart - t0.QuadPart) / (double)tf.QuadPart), .1f), t0 = t1, v.time += dt;
        if (g_look) yaw += g_dx * .0025f, pitch = min(max(pitch - g_dy * .0025f, -1.55f), 1.55f);
        g_dx = g_dy = 0;
        if (g_wheel) speed = min(max(speed * powf(1.25f, (float)g_wheel), 10), 20000), g_wheel = 0;
        view_from(&v, yaw, pitch);
        if (GetForegroundWindow() == w) {
            go = speed * dt * (GetKeyState(VK_SHIFT) < 0 ? 5 : 1);
            for (sign = -1; sign < 2; sign += 2) for (k = 0; k < 3; k++) {
                if (GetKeyState(sign > 0 ? 'W' : 'S') < 0) v.eye[k] += sign * go * v.fwd[k];
                if (GetKeyState(sign > 0 ? 'D' : 'A') < 0) v.eye[k] += sign * go * v.right[k];
                if (GetKeyState(sign > 0 ? 'E' : 'Q') < 0 && k == 1) v.eye[k] += sign * go;
            }
        }
        if (g_key[VK_ESCAPE]) DestroyWindow(w);
        for (i = 0; i < 6; i++) if (g_key['1' + i]) next = i;
        if (g_key['V']) weather = weather % 3 + 1, next = 9;
        if (g_key['H']) sky = (sky + 1) % s.nskies;
        if (g_key['T']) { node = 0; for (i = 0; i < 32; i++) { track = track % 32 + 1; if (stand(&s, weather, track, node, &v, &yaw, &pitch)) break; } }
        if (next >= 0) {                                 /* another scenery: the program starts anew */
            char me[MAX_PATH], cmd[900], at[100] = ""; STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi;
            GetModuleFileNameA(NULL, me, sizeof me);
            if (next == 9) snprintf(at, sizeof at, " --at %.1f %.1f %.1f %.4f %.4f", v.eye[0], v.eye[1], v.eye[2], yaw, pitch);
            snprintf(cmd, sizeof cmd, "\"%s\" \"%s\" --scenery %s --weather %d --size %dx%d%s", me, folder, next == 9 ? s.name : g_names[next], next == 9 ? weather : 1, g_w, g_h, at);
            if (CreateProcessA(me, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) CloseHandle(pi.hProcess), CloseHandle(pi.hThread), DestroyWindow(w);
            next = -1;
        }
        if (g_key['P']) { char p[64]; SYSTEMTIME st; GetLocalTime(&st), snprintf(p, sizeof p, "shot-%02d%02d%02d.bmp", st.wHour, st.wMinute, st.wSecond), draw_picture(p); }
        memset(g_key, 0, sizeof g_key);
        if (IsIconic(w)) { Sleep(50); continue; }
        view_from(&v, yaw, pitch), draw_frame(&v, sky, &c), draw_show(1), frames++, seconds += dt;
        if (seconds - told > .5f) {
            snprintf(title, sizeof title, "openWR2CE - %s V%d, sky %d - %.0f fps, %d triangles, %d objects - WASD QE fly, mouse button look, wheel speed (%.0f m/s), Shift fast, 1-6 scenery, V weather, H sky, T track, P picture",
                     s.name, weather, sky + 1, frames / (seconds - told), c.triangles, c.objects, speed / 10);
            SetWindowTextA(w, title), told = seconds, frames = 0;
        }
    }
    return 0;
}
