/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see noise.h */
#define _CRT_SECURE_NO_WARNINGS
#include <SDL3/SDL_stdinc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdlib.h>
#include <string.h>
#include "arms.h"
#include "drive.h"
#include "n2ambient.h"
#include "noise.h"
#include "sound.h"
#include "traffic.h"
#include "weather.h"
#define NICE_LOUD 2.4f                                   /* those samples, measured beside World Racing 2's: there an engine and an exhaust sound together ... */
#define NICE_OTHERS .55f                                 /* ... but of the opponents only one, and quieter */
#define NEAR 75.f                                        /* m */
enum { ENGINE, EXHAUST = 3, INTAKE = 6, LOAD, SKID, ROLL = 11, FLAP = 14, WIND, EACH, STREET = EACH * DRIVE_CARS, SHOWER = STREET + 3 * TRAFFIC_MOST, HISS, HORN, N1_KEPT, AMBIENT = N1_KEPT + 8 };
static struct { float ground, load, tyres, own, other, things, bounces, walls, cars, load_from, load_curve, exhaust, intake_from, intake_curve, intake; } g_loud = {.4f, .5f, 1, .3f, .25f, 1, 1, 1, 1, .3f, .3f, 1.5f, .5f, 2, 1};
static struct { int id[4], n[8], gear, stage, boost; float wait; char its[80]; int own, horn, turbine; } g_car[DRIVE_CARS];
static int g_skid[3], g_roll[3], g_flap, g_pop = -1, g_bang = -1, g_wind, g_shift[3], g_out, g_wall[3][2], g_wood, g_hit[2][2], g_cone, g_burn, g_ready, g_shower = -1, g_hiss = -1, g_splash = -1, g_glass = -1, g_horn = -1, g_horning;
static int g_engines = 1, g_overrun = -1; static int g_dry; static const wr2_scenery *g_s; static struct { int sample, on; float wait; } *g_around;
static float chance(void) { static unsigned x = 2463534242u; x ^= x << 13, x ^= x >> 17, x ^= x << 5; return (x >> 8) / 16777216.f; }
static float limit(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* the game has no rain to be heard, so it is made here: noise for what falls far away, single drops nearby; a softer noise for wet tyres; a burst for a puddle */
static void make_water(void)
{
    enum { LONG = SOUND_RATE * 4, SHORT = SOUND_RATE / 2, OVER = SOUND_RATE / 4 }; float *b = calloc(LONG + OVER, sizeof *b), a = 0, c = 0, e = 0; int i, k, n;
    if (!b) return;
    for (i = 0; i < LONG + OVER; i++) { const float x = chance() * 2 - 1; a += (x - a) * .42f, c += (x - c) * .035f, b[i] = (a - c) * .16f; }
    for (n = 0; n < 1500; n++) { const float f = .10f + .28f * chance(), l = .05f + .16f * chance() * chance(); const int at = (int)(chance() * (LONG + OVER - 900)); for (k = 0; k < 800; k++) b[at + k] += sinf(k * f * (1 + k * .0004f)) * expf(-k * .009f) * l * fminf(1, k / 12.f); }
    for (i = 0; i < OVER; i++) { const float t = (float)i / OVER; b[i] = b[i] * sqrtf(t) + b[LONG + i] * sqrtf(1 - t); }       /* its end runs into its start */
    g_shower = sound_make("own rain", b, LONG);
    for (a = c = e = 0, i = 0; i < LONG + OVER; i++) { const float x = chance() * 2 - 1; a += (x - a) * .22f, c += (a - c) * .30f, e += (c - e) * .03f, b[i] = (c - e) * .55f; }
    for (i = 0; i < OVER; i++) { const float t = (float)i / OVER; b[i] = b[i] * sqrtf(t) + b[LONG + i] * sqrtf(1 - t); }
    g_hiss = sound_make("own wet tyres", b, LONG);
    for (a = c = 0, i = 0; i < SHORT; i++) { const float t = (float)i / SHORT, x = chance() * 2 - 1; a += (x - a) * (.35f - .28f * t), c += (a - c) * .02f, b[i] = (a - c) * 1.1f * fminf(1, i / 300.f) * powf(1 - t, 2.5f); }
    g_splash = sound_make("own splash", b, SHORT), free(b);
}
static void volumes(const char *game)                    /* SampleVolumes.ini, % */
{
    static const struct { const char *part, *name; float *to; } what[] = {
        {"[Volumes]", "FahrGeraeusch", &g_loud.ground}, {"[Volumes]", "LastGeraeusch", &g_loud.load}, {"[Volumes]", "ReifenQuietschen", &g_loud.tyres}, {"[Volumes]", "SpielerMotor", &g_loud.own}, {"[Volumes]", "GegnerMotor", &g_loud.other},
        {"[Volumes]", "PyloneKicksound", &g_loud.things}, {"[Volumes]", "PyloneBouncing", &g_loud.bounces}, {"[Volumes]", "KollAutoLandschaft", &g_loud.walls}, {"[Volumes]", "KollAutoAuto", &g_loud.cars},
        {"[LastGer]", "Threshold", &g_loud.load_from}, {"[LastGer]", "Curve", &g_loud.load_curve}, {"[LastGer]", "ApVol", &g_loud.exhaust}, {"[Saug]", "Threshold", &g_loud.intake_from}, {"[Saug]", "Curve", &g_loud.intake_curve}, {"[Saug]", "Vol", &g_loud.intake}};
    char path[420], *t, *p, *q; int i, n; float x;
    snprintf(path, sizeof path, "%s/SampleVolumes.ini", game);
    if (!(t = (char *)wr2_load_file(path, &n))) return;
    for (i = 0; i < (int)(sizeof what / sizeof *what); i++) {
        if (!(p = strstr(t, what[i].part))) continue;
        for (p++, q = strchr(p, '['); (p = strstr(p, what[i].name)) && (!q || p < q); p++) if (p[-1] == '\n' && p[strlen(what[i].name)] == '=') { x = (float)atof(p + strlen(what[i].name) + 1) * .01f; if (x >= 0 && x <= 10) *what[i].to = x; break; }
    }
    g_loud.load_from = fminf(g_loud.load_from, .99f), g_loud.intake_from = fminf(g_loud.intake_from, .99f), free(t);
}
void noise_ready(const char *game, const wr2_scenery *s)
{
    static const char *const wall[3][2] = {{"Sounds/ko_stein_l", "Sounds/ko_stein_h"}, {"Sounds/ko_metal_l", "Sounds/ko_metal_h"}, {"Sounds/ko_dirt_l", "Sounds/ko_dirt_h"}}, *const shift[3] = {"Motoren2/ge_schd", "Motoren2/ge_scht", "Motoren2/ge_schr"};
    int i; char name[60];
    if (g_ready) return;
    g_ready = 1, g_s = s, volumes(game), make_water();
    g_skid[0] = sound_load("Sounds/rb_asph"), g_skid[1] = sound_load("Sounds/rb_gras"), g_skid[2] = sound_load("Sounds/rb_schot"), g_roll[0] = sound_load("Sounds/ru_asph"), g_roll[1] = sound_load("Sounds/ru_gras"), g_roll[2] = sound_load("Sounds/ru_scho");
    g_flap = sound_load("Sounds/rd_eier"), g_pop = sound_load("Sounds/rd_platz"), g_bang = sound_load("Sounds/fg_motor"), g_wind = sound_load("Sounds/fa_wind"), g_out = sound_load("Motoren2/ge_ausf"), g_wood = sound_load("Sounds/ko_holz"), g_cone = sound_load("Sounds/ko_pylon"), g_burn = sound_load("Sounds/nb_einse");
    for (i = 0; i < 3; i++) g_shift[i] = sound_load(shift[i]), g_wall[i][0] = sound_load(wall[i][0]), g_wall[i][1] = sound_load(wall[i][1]);
    g_glass = sound_load("Sounds/ko_glas"), g_horn = sound_load("Sounds/fz_hup2");
    for (i = 0; i < 4; i++) snprintf(name, sizeof name, "Sounds/ko_carcar_%d_%c", 1 + i / 2, i & 1 ? 'h' : 'l'), g_hit[i & 1][i / 2] = sound_load(name);
    if (!(g_around = calloc((size_t)s->nsounds + 1, sizeof *g_around))) return;
    for (i = 0; i < s->nsounds; i++) snprintf(name, sizeof name, "Sounds/%s", s->sound[i].name), g_around[i].sample = s->sound[i].name[0] ? sound_load(name) : -1;
}

/* N.I.C.E. 2's rule: one sample, its pitch goes with the revs, its loudness is 0.5 + 0.4 throttle; on the overrun above 3000 revs it crackles. No sound of changing gears */
static int nice_engine(int i, const drive_noise *q, const float *at)
{
    const int first = i * EACH; int k;
    if (!g_engines || !q->folder) return 0;
    if (strcmp(g_car[i].its, q->engine)) snprintf(g_car[i].its, sizeof g_car[i].its, "%s", q->engine), g_car[i].own = sound_load_from(q->folder, q->engine), g_car[i].horn = i ? -1 : sound_load_from(q->folder, q->horn), g_car[i].turbine = -1, memset(g_car[i].id, 0, sizeof g_car[i].id);
    if (g_car[i].own < 0 || !(q->tuned > 0)) return 0;
    for (k = 1; k < 7 + (i > 0); k++) sound_keep(first + k, 0, 0, 1, NULL, NULL, 0);
    if (q->turbine && g_car[i].turbine < 0) g_car[i].turbine = sound_load_from(q->folder, "SOUNDS/turbine");
    if (q->turbine && g_car[i].turbine >= 0) {           /* N.I.C.E. 1's Hellcat: its turbine's own loop instead of the engine */
        sound_keep(first, g_car[i].turbine, i ? g_loud.other * NICE_OTHERS : g_loud.own * NICE_LOUD, 1, at, q->vel, NEAR);
        if (!i) sound_keep(LOAD, 0, 0, 1, NULL, NULL, 0);
        return 1;
    }
    sound_keep(first, g_car[i].own, q->runs ? (.5f + .4f * q->gas) * (i ? g_loud.other * NICE_OTHERS : g_loud.own * NICE_LOUD) : 0, q->revs / q->tuned * 22050 / sound_rate(g_car[i].own), at, q->vel, NEAR);
    if (!i) {
        if (g_overrun < 0 && q->drags > 0 && q->revs > 3000 && strncmp(q->engine, "Traffic/", 8)) g_overrun = sound_load_from(q->folder, "Sounds/fzund2");
        sound_keep(LOAD, g_overrun, q->runs && q->revs > 3000 ? q->drags * g_loud.own * NICE_LOUD : 0, 22050.f / sound_rate(g_overrun), at, q->vel, NEAR);
    }
    g_car[i].gear = q->gear, g_car[i].stage = 0;
    return 1;
}
/* what else that game has of its own for driving, when the player sits in one of its cars: tyres that slide, blows, a tyre that bursts. -1 = as in World Racing 2 */
static struct { char folder[300]; int of1 /* of N.I.C.E. 1 */, skid, wall, car, burst; } g_nice = {"", 0, -1, -1, -1, -1};
static void n1_load(const char *of);
static void nice_sounds(int cars)
{
    drive_noise q; const char *of = g_engines && cars > 0 && drive_sounds(0, &q) && q.folder && strncmp(q.engine, "Traffic/", 8) ? q.folder : "";
    if (!strcmp(of, g_nice.folder)) return;
    snprintf(g_nice.folder, sizeof g_nice.folder, "%s", of), g_nice.of1 = of[0] && !strncmp(q.engine, "SOUNDS", 6), g_nice.skid = g_nice.wall = g_nice.car = g_nice.burst = -1;
    if (of[0]) g_nice.skid = sound_load_from(of, "Sounds/Brems"), g_nice.wall = sound_load_from(of, !g_nice.of1 ? "Sounds/krach1" : "Sounds/Rempler" /* N.I.C.E. 1 */), g_nice.car = sound_load_from(of, "Sounds/Rempler2"), g_nice.burst = sound_load_from(of, "Sounds/Platzer");
    if (g_nice.of1) n1_load(of);
}
/* ---- N.I.C.E. 1's sounds, for its cars: when which plays is that game's (table 0x465b78; docs/formats.md) */
enum { N1_QUIETSCH, N1_SCHLEIF, N1_AUFSETZ1, N1_AUFSETZ2, N1_SAUG, N1_HMGUN, N1_TAB, N1_KAPUTT, N1_KAPUTT2, N1_GUNTREFF, N1_GTREFFIN, N1_ERSTAUNT, N1_MOTORT, N1_BREMST, N1_ANLASS, N1_ORGEL, N1_OEL, N1_GSUCKER,
    N1_RAKETE, N1_SCHLITZE, N1_SUCKTEIL, N1_NAGEL, N1_EXPLO, N1_PLATTEN, N1_LPMODUL, N1_LEER, N1_EMP, N1_REPAIR, N1_SOUNDS };
static const char *const n1_file[N1_SOUNDS] = {"Quietsch", "Schleif", "Aufsetz1", "Aufsetz2", "Saug1", "Hmgun", "Tab", "Kaputt", "Kaputt2", "Guntreff", "Gtreffin", "Erstaunt", "Motor2t", "Bremst", "Anlass", "Orgel", "Oel", "Gsucker",
    "Rakete2", "Schlitze", "Suckteil", "Nagel", "Explo1", "Platten", "Lpmodul", "Leer", "Empmisn", "Repair"};
static int g_n1s[N1_SOUNDS]; static const char *g_log;
static int n1_has(int s) { return g_nice.of1 && g_n1s[s] >= 0; }
static void n1_say(int s) { if (g_log) printf("n1 sound: %s\n", n1_file[s]); }
static float g_n1time, g_n1until[N1_SOUNDS];             /* that game has one of each: what still plays is not begun again */
static void n1_once(int s, float loud, const float *at, float near) { if (n1_has(s) && loud > 0 && (g_n1time >= g_n1until[s] || g_n1until[s] - g_n1time > 20)) g_n1until[s] = g_n1time + sound_seconds(g_n1s[s]), n1_say(s), sound_once(g_n1s[s], loud, 1, at, near); }
static void n1_keep(int n, int s, float loud)             /* a loop of the player's car, in slot n */
{
    static int on[8]; const int now = n1_has(s) && loud > 0;
    if (now && on[n] != s + 1) n1_say(s);
    on[n] = now ? s + 1 : 0, sound_keep(N1_KEPT + n, now ? g_n1s[s] : 0, now ? loud : 0, 1, NULL, NULL, 0);
}
static void n1_load(const char *of)
{
    char name[40]; int i; g_log = getenv("OPENWR2CE_SOUNDLOG");
    for (i = 0; i < N1_SOUNDS; i++) snprintf(name, sizeof name, "Sounds/%s", n1_file[i]), g_n1s[i] = sound_load_from(of, name);
}
void noise_hit(int what, int by_me, int at_me) { if (what == ARM_GATLING) { if (at_me) n1_once(N1_GTREFFIN, .6f * g_loud.cars, NULL, 1); else if (by_me) n1_once(N1_GUNTREFF, .6f * g_loud.cars, NULL, 1); } }
void noise_n1(const noise_race *r, float dt)
{
    static int arm = -1, gear, airs, told, place; static float since, flown, fell; drive_noise q; int i, air = 0; float at[3];
    if (!g_ready || !g_nice.of1 || !drive_sounds(0, &q)) { for (i = 0; i < 8; i++) n1_keep(i, 0, 0); arm = -1, gear = 0, told = 0, place = 0, since = 0, airs = 0; return; }
    g_n1time += dt;
    const wr2_damage *h = drive_damage(0); const float hurt = h && h->on ? h->total : 0, v = q.pace * 256;     /* v in that game's units */
    for (i = 0; i < 4; i++) air += q.ground[i] < 0;
    for (i = 0; i < 3; i++) at[i] = q.pos[i] * .1f;
    if (r->arm >= 0 && arm >= 0 && r->arm != arm) n1_once(N1_TAB, .5f, NULL, 1);
    arm = r->arm;
    if (q.gear != gear && q.gear > 0 && gear > 0) n1_once(N1_SAUG, g_loud.own, at, NEAR);
    gear = q.gear;
    /* down again with two wheels, after a real flight (the game: .05 s, on its smooth roads; here that is every other bump) */
    if (air >= 3) flown += dt; else { if (flown > .5f) n1_once(N1_ERSTAUNT, .7f, NULL, 1); flown = 0; }
    /* it comes down faster than 1000 units a second: on a slope one sound, on the flat one as loud as the fall */
    if (airs >= 3 && air < 3 && fell * 256 < -1000) {
        drive_wheel w[4]; drive_scrape s[4]; float slope = 0;
        if (drive_wheels(0, w, s) >= 0) for (i = 0; i < 4; i++) if (w[i].touches) slope = fmaxf(slope, hypotf(w[i].normal[0], w[i].normal[2]));
        if (slope > .1f) n1_once(N1_AUFSETZ1, g_loud.walls, at, NEAR); else n1_once(N1_AUFSETZ2, powf(10, fminf(0, (-fell * 256 - 1000) / 7 - 600) / 2000), at, NEAR);
    }
    airs = air, fell = q.vel[1];
    if (hurt < 1) told = 0;                                /* each once: over 85 %, over 92 % */
    if (hurt > 92 && !(told & 2)) told |= 3, n1_once(N1_KAPUTT, .8f, NULL, 1);
    else if (hurt > 85 && !(told & 1)) told |= 1, n1_once(N1_KAPUTT2, .8f, NULL, 1);
    since = r->waiting || since > 0 ? since + dt : 0;
    if (since > 2 && since - dt <= 2) n1_once(N1_ANLASS, g_loud.own, at, NEAR);
    if (since > 60) since = 0;
    if (r->place && !place && r->place <= 3) n1_once(N1_ORGEL, .6f, NULL, 1);
    place = r->place;
    n1_keep(0, N1_HMGUN, r->gun ? .5f * g_loud.cars : 0);
    n1_keep(1, N1_SCHLITZE, r->knife ? .6f : 0);
    n1_keep(2, N1_GSUCKER, r->sucker ? .5f : 0);
    n1_keep(3, N1_REPAIR, r->mending ? .7f : 0);
    n1_keep(4, N1_PLATTEN, q.burst && v > 1000 && air < 4 ? fminf(1, q.pace / 25) * .7f * g_loud.tyres : 0);
    n1_keep(5, N1_MOTORT, g_dry && q.runs ? .5f * g_loud.own : 0);        /* under a roof; there the game goes by a mark of its road */
    n1_keep(6, N1_BREMST, 0);
    n1_keep(7, N1_SCHLEIF, drive_clear(0, BANG_WALL) < .1f && q.pace > 3 ? fminf(1, q.pace / 30) * g_loud.walls : 0);      /* ours: these cars' physics tells of no scrape but of the wall */
    {   /* brakes at speed: Brems, under a roof Bremst */
        const float x = q.brake * 255 > 200 && air < 4 && q.pace > 4 && q.gear >= 0 ? .7f * g_loud.tyres : 0;
        if (g_dry) n1_keep(6, N1_BREMST, x);
        else { static int on; if (g_log && x > 0 && !on) printf("n1 sound: Brems\n"); on = x > 0, sound_keep(N1_KEPT + 6, x > 0 && g_nice.skid >= 0 ? g_nice.skid : 0, g_nice.skid >= 0 ? x : 0, 1, NULL, NULL, 0); }
    }
}
/* an engine: samples of three speeds, always the two around its own at a time; the exhaust likewise; intake with the throttle closed, load with it open */
static void engine(int i, const drive_noise *q, float dt, const float *at)
{
    static const char *const form[4] = {"Motoren2/m_ms_%d_%d", "Motoren2/m_ap_%d_%d", "Motoren2/m_saug_%d", "Motoren2/m_last_%d"};
    const int first = i * EACH, own = !i; const float of = q->top > 0 ? q->revs / q->top : 0, pitch = q->sample_revs > 0 ? q->revs / (2 * q->sample_revs) : 1; float loud, x, f, a; int k, b; char name[60];
    if (nice_engine(i, q, at)) return;
    if (memcmp(g_car[i].id, q->sound, sizeof q->sound)) {
        for (memcpy(g_car[i].id, q->sound, sizeof q->sound), k = 0; k < 8; k++) { b = k < 6 ? k / 3 : k - 4; snprintf(name, sizeof name, form[b], q->sound[b], 2000 + k % 3 * 2000); g_car[i].n[k] = q->sound[b] > 0 && (own || k == 2) ? sound_load(name) : -1; }
        g_car[i].gear = q->gear, g_car[i].stage = 0;
    }
    if (q->gear != g_car[i].gear) g_car[i].wait = (q->gear > 1 || (q->gear == 1 && g_car[i].gear > 1)) ? .5f : 0, g_car[i].stage = g_car[i].wait > 0 ? 2 : 1, k = q->gear < 0 ? 2 : q->gear > g_car[i].gear, g_car[i].gear = q->gear, g_car[i].stage += 4 * k;
    if ((g_car[i].stage & 3) == 2) sound_once(g_out, g_loud.own, .8f + .4f * chance(), at, NEAR), g_car[i].stage--;
    else if (g_car[i].stage & 3 && (g_car[i].wait -= dt) <= 0) sound_once(g_shift[g_car[i].stage >> 2], g_loud.own, 1, at, NEAR), g_car[i].stage = 0;
    loud = (.5f * q->gas + .5f) * q->loud * (q->runs ? 1 : .001f);
    if (!own) { sound_keep(first + 2, g_car[i].n[2], loud * g_loud.other, pitch / 3, at, q->vel, NEAR); return; }
    loud *= g_loud.own, x = limit(q->revs / 2000, 0, 2.9999f), b = (int)x, f = x - (float)b;
    for (k = 0; k < 3; k++) {
        a = b == 2 ? (float)(k == 2) : k == b ? 1 - f : k == b + 1 ? f : 0;           /* over 4000 only the last one */
        if (!b) a = (float)(k == 0);                                                  /* under 2000 only the first */
        else if (b == 1) a = k == 0 ? 0 : a;
        sound_keep(first + ENGINE + k, g_car[i].n[k], a * loud, pitch / (k + 1), at, q->vel, NEAR), sound_keep(first + EXHAUST + k, g_car[i].n[3 + k], a * loud * g_loud.exhaust, pitch / (k + 1), at, q->vel, NEAR);
    }
    x = limit(((1 - q->gas) * of - g_loud.intake_from) / (1 - g_loud.intake_from), 0, 1), x = powf(x, g_loud.intake_curve) * g_loud.intake;
    sound_keep(first + INTAKE, g_car[i].n[6], x > .01f && q->runs ? x * g_loud.own : 0, (of + 1) * .5f, at, q->vel, NEAR);
    x = limit((of - g_loud.load_from) / (1 - g_loud.load_from), 0, 1) * limit(q->load, 0, 1), x = x > 0 ? powf(x, g_loud.load_curve) : 0;
    sound_keep(first + LOAD, g_car[i].n[7], q->runs ? x * g_loud.load * g_loud.own : 0, (of + 1) * .6f, at, q->vel, NEAR);
}
/* a tyre bursts, the engine dies: once each, for every car */
static void breaking(int cars)
{
    static int burst[DRIVE_CARS], dead[DRIVE_CARS]; int i, k; float at[3]; drive_noise q;
    for (i = 0; i < DRIVE_CARS; i++) {
        const wr2_damage *h = i < cars ? drive_damage(i) : NULL; const int now = h && h->on ? h->burst : 0, gone = h && h->on && h->motor >= 100;
        if ((now & ~burst[i] || gone > dead[i]) && drive_sounds(i, &q)) {
            for (k = 0; k < 3; k++) at[k] = q.pos[k] * .1f;
            if (now & ~burst[i]) sound_once(!i && g_nice.burst >= 0 ? g_nice.burst : g_pop, 1, 1, at, NEAR);
            if (gone > dead[i]) sound_once(g_bang, 1, 1, at, NEAR);
        }
        burst[i] = now, dead[i] = gone;
    }
}
static void tyres(const drive_noise *q)                  /* only of the car one sits in */
{
    float skid[3] = {0}, roll[3] = {0}, most = 0, x; const float pitch = .75f + .5f * sqrtf(q->pace / 30); int k;
    for (k = 0; k < 4; k++) if (q->ground[k] >= 0 && q->ground[k] < 3) skid[q->ground[k]] += .25f * q->slide[k], roll[q->ground[k]] += fminf(1, q->pace / (q->ground[k] ? 12.f : 32.f)) * q->weight[k];
    for (k = 0; k < 3; k++) {
        x = fminf(1, skid[k]) * .75f * (k ? 1 : 1 - weather_now()->wet - .7f * weather_now()->white), sound_keep(SKID + k, !k && n1_has(N1_QUIETSCH) ? g_n1s[N1_QUIETSCH] : !k && g_nice.skid >= 0 ? g_nice.skid : g_skid[k], x > .01f ? x * g_loud.tyres : 0, 1, NULL, NULL, 0);
        if (!k && g_log && n1_has(N1_QUIETSCH)) { static int on; if (x > .01f && !on) n1_say(N1_QUIETSCH); on = x > .01f; }
        x = fminf(1, roll[k]) * .66f, most = fmaxf(most, x), sound_keep(ROLL + k, g_roll[k], x > .01f ? x * g_loud.tyres : 0, pitch, NULL, NULL, 0);
    }
    sound_keep(FLAP, g_flap, q->burst ? 3 * most * g_loud.tyres : 0, pitch, NULL, NULL, 0);
    x = q->pace / 80, sound_keep(WIND, g_wind, fminf(.5f, x * x) * g_loud.ground * g_loud.own, 1, NULL, NULL, 0);
}
static void wet(int cars, const float *eye, float dt)
{
    static float in[DRIVE_CARS], under; const weather *w = weather_now(); drive_wheel o[4]; drive_scrape s[4]; drive_noise q; int i, k; float hiss = 0, at[3];
    (void)eye, under += ((g_dry ? .25f : 1) - under) * fminf(1, dt * 3);
    sound_keep(SHOWER, g_shower, w->rain > 0 ? sqrtf(w->rain) * .8f * under : 0, .85f + .15f * w->rain, NULL, NULL, 0);
    for (i = 0; i < cars; i++) {
        float pool = 0;
        if (w->wet <= 0 || drive_wheels(i, o, s) < 0 || !drive_sounds(i, &q)) { in[i] = 0; continue; }
        for (k = 0; k < 4; k++) if (o[k].touches && o[k].hard) { if (!i) hiss += .25f * w->wet * fminf(1, q.pace / 38); if (o[k].normal[1] > .98f) pool = fmaxf(pool, weather_puddle(o[k].at[0], o[k].at[2])); }
        if (pool > .3f && in[i] <= 0 && q.pace > 4) { for (k = 0; k < 3; k++) at[k] = q.pos[k] * .1f; sound_once(g_splash, fminf(1, q.pace / 30) * pool * .8f * g_loud.tyres, .8f + .4f * chance(), at, NEAR), in[i] = .28f; }
        in[i] -= dt;
    }
    sound_keep(HISS, g_hiss, hiss * .95f * g_loud.tyres, .8f + .4f * fminf(1, hiss), NULL, NULL, 0);
}
static void blows(void)
{
    drive_bang b[32]; int n = drive_bangs(b, 32), i, k; float at[3], x; char name[40];
    for (i = 0; i < n; i++) {
        const float v = b[i].hard;
        for (k = 0; k < 3; k++) at[k] = b[i].at[k] * .1f;
        if (b[i].what == BANG_WALL && g_nice.wall >= 0) sound_once(g_nice.wall, fminf(1, (v - 3.5f) / 30) * g_loud.walls, 1, at, NEAR);
        else if (b[i].what == BANG_CAR && g_nice.car >= 0) { if (v > .6f) sound_once(g_nice.car, fminf(1, v / 30) * g_loud.cars, 1, at, NEAR); }
        else if (b[i].what == BANG_WALL) { if (v > 4) k = b[i].kind < 0 || b[i].kind > 3 ? 0 : b[i].kind, sound_once(k == 3 ? g_wood : g_wall[k][v >= 16], fminf(1, (v - 3.5f) / 30) * g_loud.walls, 1, at, NEAR); }
        else if (b[i].what == BANG_CAR) { if (v > .6f) sound_once(g_hit[v >= 12][chance() < .5f], fminf(.5f, v / 30) * g_loud.cars, 1, at, NEAR); }
        else if (b[i].what == BANG_PART) sound_once(g_hit[v >= 8][chance() < .5f], fminf(.35f, v / 40) * g_loud.cars, 1.25f + .5f * chance(), at, NEAR);
        else if (b[i].what == BANG_TREE) sound_once(g_wood, fminf(1, v / 22) * g_loud.walls, .55f + .25f * chance(), at, NEAR);
        else if (b[i].what == BANG_WATER) sound_once(g_splash, fminf(1.2f, .25f + v / 22) * g_loud.tyres, .75f - fminf(.3f, v / 90), at, 2 * NEAR);
        else if (b[i].what == BANG_GLASS) sound_once(g_glass, fminf(.8f, .2f + v / 40) * g_loud.walls, .9f + .3f * chance(), at, NEAR);
        else if (b[i].kind >= 0 && b[i].kind < g_s->nkinds && (b[i].what == BANG_KICK ? v > 6 : v > 9)) {
            const char *own = (const char *)&g_s->prop[b[i].kind][b[i].what == BANG_KICK ? 10 : 34]; const int give = g_s->prop[b[i].kind][1];
            snprintf(name, sizeof name, "Sounds/%.20s", give == 2 ? b[i].what == BANG_KICK ? "ko_barke1" : "ko_barke2" : own), k = give == 1 ? b[i].what == BANG_KICK ? g_cone : -1 : own[0] || give == 2 ? sound_load(name) : -1;
            x = b[i].what == BANG_KICK ? (v - 5) / 50 : (v - 6) / 100, sound_once(k, sqrtf(fminf(1, x)) * (b[i].what == BANG_KICK ? g_loud.things : g_loud.bounces), 1, at, NEAR);
        }
    }
}
static void street(void)                                 /* the traffic: an engine and a horn each */
{
    static struct { const wr2_traffic_data *d; int engine, horn, siren; } g_street[TRAFFIC_MOST]; int i, k; char name[80]; float at[3];
    for (i = 0; i < TRAFFIC_MOST; i++) {
        const wr2_street_car *m; const wr2_traffic_data *d; traffic_view v;
        if (i >= traffic_cars() || (traffic_look(i, &v), !v.there)) { sound_keep(STREET + 3 * i, 0, 0, 1, NULL, NULL, 0), sound_keep(STREET + 3 * i + 1, 0, 0, 1, NULL, NULL, 0), sound_keep(STREET + 3 * i + 2, 0, 0, 1, NULL, NULL, 0); continue; }
        if ((d = traffic_facts(i, &m)) != g_street[i].d) g_street[i].d = d, snprintf(name, sizeof name, "Traffic/TRmotoren/%s", d->sound), g_street[i].engine = d->sound[0] ? sound_load(name) : -1, snprintf(name, sizeof name, "Traffic/TRmotoren/%s", m->horn), g_street[i].horn = m->horn[0] ? sound_load(name) : -1, snprintf(name, sizeof name, "Traffic/TRmotoren/%s", m->siren), g_street[i].siren = m->siren[0] ? sound_load(name) : -1;
        for (k = 0; k < 3; k++) at[k] = v.pose.pos[k] * .1f;
        sound_keep(STREET + 3 * i, g_street[i].engine, (.5f * v.gas + .5f) * g_loud.other, d->sound_revs > 0 ? v.revs / d->sound_revs : 1, at, v.vel, NEAR), sound_keep(STREET + 3 * i + 1, g_street[i].horn, v.horn * .5f, 1, at, v.vel, NEAR), sound_keep(STREET + 3 * i + 2, g_street[i].siren, v.siren > 0 ? .6f * g_loud.other : 0, 1, at, v.vel, 2 * NEAR);
    }
}
static float g_place = 1;
void noise_around(int percent) { g_place = limit(percent / 100.f, 0, 1); }
/* springs, crickets, a town: some go on, others come again and again somewhere around their place */
static void around(float dt, const float *ear)
{
    int i, k;
    for (i = 0; g_around && i < g_s->nsounds; i++) {
        const wr2_sound *s = &g_s->sound[i]; float at[3], l = 0, x;
        if (g_around[i].sample < 0) continue;
        for (k = 0; k < 3; k++) at[k] = s->pos[k] * .1f, l += (at[k] - ear[k]) * (at[k] - ear[k]);
        x = 4 * s->radius / (sqrtf(l) + 4 * s->radius + 1e-3f), x = fminf(1, x * x * s->loud);
        if (!(s->how & 1)) { if (AMBIENT + i < SOUND_KEPT) sound_keep(AMBIENT + i, g_around[i].sample, limit((x - .05f) * 100, 0, 1) * s->loud * .8f * g_place, s->pitch, at, NULL, 15 * s->radius); continue; }
        if (g_around[i].wait > 0) g_around[i].wait -= dt;
        if (x <= .05f || g_around[i].wait > 0 || !(s->pause[1] > 0)) continue;
        for (k = 0; k < 3; k++) at[k] += (chance() * 2 - 1) * s->radius * .1f;
        sound_once(g_around[i].sample, s->loud * .8f * g_place, s->pitch * (s->how & 2 ? .95f + .1f * chance() : 1), at, 15 * s->radius), g_around[i].wait = s->pause[0] + (s->pause[1] - s->pause[0]) * chance();
    }
}
/* the same of N.I.C.E. 2, which has its own rules */
static n2ambient *g_far; static int g_heard[N2AMBIENT_MOST];
void noise_track(const char *nice2, const char *level, int track)
{
    char name[96]; int i;
    for (i = 0; g_far && i < N2AMBIENT_CHANNELS && AMBIENT + i < SOUND_KEPT; i++) sound_keep(AMBIENT + i, 0, 0, 1, NULL, NULL, 0);
    n2ambient_free(g_far), g_far = NULL;
    if (SDL_getenv("OPENWR2CE_NO_AMBIENT")) return;      /* for tests: what is missing then is what it says */
    if (!g_ready || !level || !nice2 || !nice2[0] || !(g_far = n2ambient_load(nice2, level, track))) return;
    for (i = 0; i < g_far->nwaves; i++) snprintf(name, sizeof name, "nice2/%s", g_far->wave[i].file), g_heard[i] = g_far->wave[i].n > 0 ? sound_make(name, g_far->wave[i].data, g_far->wave[i].n) : -1;
}
static void far_away(float dt, const float *eye, const float *right)
{
    static n2ambient_heard h[N2AMBIENT_CHANNELS]; int i, k, n;
    if (!g_far) return;
    for (n = n2ambient_step(g_far, eye, right, dt, h, N2AMBIENT_CHANNELS, NULL), i = 0; i < n; i++) {
        float at[3]; const int s = h[i].wave >= 0 ? g_heard[h[i].wave] : -1;
        if (s < 0) continue;
        for (k = 0; k < 3; k++) at[k] = h[i].placed ? h[i].at[k] * .1f : eye[k] * .1f + right[k] * h[i].pan;
        if (h[i].once) sound_once(s, h[i].loud * .8f * g_place, h[i].pitch, at, 1e6f);         /* the distance is reckoned in already */
        else if (AMBIENT + h[i].channel < SOUND_KEPT) sound_keep(AMBIENT + h[i].channel, s, h[i].loud * .8f * g_place, h[i].pitch, at, NULL, 1e6f);
    }
}
static int g_arm[12] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
void noise_arms(const char *nice2)
{
    static const char *const file[12] = {"", "Explo1", "GUNTREFF", "Plumps", "Emp", "klock", "Schlitz", "MissCont", "Rocket2", "Granat", "OEL", "NAGEL"}; static int done; static float b[SOUND_RATE * 3 / 2]; int i, k; char t[60];
    if (done) return;
    for (done = 1, i = 0; i < 12; i++) {
        const int boom = i == 1, n = boom ? SOUND_RATE * 3 / 2 : i == 7 ? SOUND_RATE / 5 : i == 8 ? SOUND_RATE * 4 / 5 : SOUND_RATE / 7; float low = 0;
        if (snprintf(t, sizeof t, "Sounds/%s", file[i]), i && nice2 && nice2[0] && (g_arm[i] = sound_load_from(nice2, t)) >= 0) continue;
        for (k = 0; k < n; k++) {                        /* a bang, a hiss or a tone that dies away */
            const float x = (float)k / n, r = chance() * 2 - 1, s = (float)k / SOUND_RATE; low += (r - low) * (boom ? .035f - .025f * x : i == 0 ? .45f : i == 8 ? .25f : .12f);
            b[k] = i == 4 || i == 5 || i == 7 ? .4f * sinf(6.2831853f * (i == 4 ? 1400 - 5000 * s : i == 5 ? 240 : 950) * s) * (1 - x) : low * (boom ? 3.2f : i == 8 ? 1.2f : 1.7f) * powf(1 - x, i == 0 ? 5.f : 2.5f);
        }
        snprintf(t, sizeof t, "own/arm%d", i), g_arm[i] = sound_make(t, b, n);
    }
}
void noise_arm(int what, int kind, const float at_[3], int mine)
{
    enum { FIRE, BOOM, SPARK, BOUNCE, ZAP, TICK, CUT, WARN }; const float at[3] = {at_[0] * .1f, at_[1] * .1f, at_[2] * .1f}; int s = what;          /* as ARMS_ in arms.h */
    if (what == TICK && !mine) return;
    if (g_nice.of1) {                                    /* N.I.C.E. 1's */
        const int n = what == FIRE ? kind == ARM_OIL ? N1_OEL : kind == ARM_NAILS || kind == ARM_BALLS ? N1_NAGEL : kind == ARM_MISSILE || kind == ARM_EMP ? N1_RAKETE : kind == ARM_GATLING && !mine ? N1_HMGUN : -1
            : what == BOOM ? N1_EXPLO : what == TICK ? N1_LEER : what == CUT ? N1_SUCKTEIL : what == ZAP && kind == ARM_EMP ? N1_EMP : what == SPARK && kind == ARM_DEFLECTOR ? N1_LPMODUL : -1;
        if (n >= 0 && n1_has(n)) { n1_once(n, (what == BOOM ? 1 : .6f) * g_loud.cars, what == TICK ? NULL : at, what == BOOM ? 30.f : 12.f); return; }
        if (what == FIRE && ((kind == ARM_GATLING && n1_has(N1_HMGUN)) || kind == ARM_SLICER || kind == ARM_GROUND || kind == ARM_REPAIR)) return;          /* they are loops */
    }
    if (what == FIRE) s = kind == 0 || kind == 3 ? 0 : kind == 6 || kind == 7 ? 8 : kind == 8 ? 9 : kind == 1 ? 10 : kind == 2 || kind == 5 || kind == 22 ? 11 : 5;
    sound_once(g_arm[s], (s == 0 ? .35f : s == BOOM ? 1 : .6f) * g_loud.cars, s ? 1 : .95f + .1f * chance(), what == TICK ? NULL : at, s == BOOM ? 30.f : 12.f);
}
void noise_chased(int on, float dt) { static float left; if (!on) left = 0; else if ((left -= dt) <= 0) left = .5f, sound_once(g_arm[7], .5f * g_loud.cars, 1, NULL, 1); }
void noise_engines(int own) { if (own != g_engines) memset(g_car, 0, sizeof g_car); g_engines = own; }
void noise_radio(int place, int cars, float hurt, int wreck, float dt)
{
    static float first, last, told; float *t[2] = {&first, &last}; static const char *const file[2][2] = {{"FunkFX/funkfx09", "FunkFX/funkfx10"}, {"FunkFX/funkfx07", "FunkFX/funkfx08"}}; const char *say = NULL; int i;
    if (dt < 0) { first = last = told = 0; return; }
    if (!g_nice.folder[0] || g_nice.of1) return;
    for (i = 0; i < 2; i++) {                            /* in front or behind all others for 10 and for 30 s */
        const float was = *t[i];
        if (i ? cars <= 2 || place != cars : place != 1) { *t[i] = 0; continue; }
        *t[i] += dt;
        if (was < 10 && *t[i] >= 10) say = file[i][0]; else if (was < 30 && *t[i] >= 30) say = file[i][1];
    }
    if (wreck) { if (told < 1) say = "FunkFX/funkfx03", told = 1; }
    else if (hurt >= .95f) { if (told < .95f) say = "FunkFX/funkfx02", told = .95f; }
    else if (hurt >= .8f) { if (told < .8f) say = "FunkFX/funkfx06", told = .8f; }
    else told = 0;                                       /* repaired */
    if (say) printf("radio: %s\n", say), sound_once(sound_load_from(g_nice.folder, say), .8f, 1, NULL, 1);
}
void noise_horn(int on) { g_horning = on; }
void noise_sheltered(int on) { g_dry = on; }
void noise_follow(float dt, int cars, const float eye[3], const float right[3])
{
    static float was[3], vel[3]; float ear[3], at[3], v[3], l = 0; drive_noise q; int i, k;
    if (!g_ready || !(dt > 0)) return;
    for (k = 0; k < 3; k++) ear[k] = eye[k] * .1f, v[k] = (ear[k] - was[k]) / dt, l += v[k] * v[k], was[k] = ear[k];
    for (k = 0; k < 3; k++) vel[k] = l < 150 * 150 ? vel[k] + (v[k] - vel[k]) * fminf(1, dt * 10) : 0;       /* a jump is no speed */
    sound_ear(ear, right, vel), nice_sounds(cars);
    for (i = 0; i < DRIVE_CARS; i++) {
        if (i >= cars || !drive_sounds(i, &q)) { for (k = 0; k < EACH; k++) sound_keep(i * EACH + k, 0, 0, 1, NULL, NULL, 0); continue; }
        for (k = 0; k < 3; k++) at[k] = q.pos[k] * .1f;
        engine(i, &q, dt, at);
        if (q.boost && !q.turbine && !g_car[i].boost) sound_once(g_burn, (i ? .25f : .3f) * .8f, 1, at, NEAR);
        g_car[i].boost = q.boost;
        if (!i) {
            const int own = g_engines && q.folder && g_car[0].horn >= 0; static int was_on;       /* that game's horns sound once each time */
            if (own && g_horning && !was_on) sound_once(g_car[0].horn, .8f, 22050.f / sound_rate(g_car[0].horn), at, 30);
            was_on = g_horning, tyres(&q), sound_keep(HORN, g_horn, g_horning && !own && g_horn >= 0 ? .8f : 0, 1, at, q.vel, 30);
        }
    }
    if (cars < 1) sound_keep(HORN, 0, 0, 1, NULL, NULL, 0);
    breaking(cars), street(), blows(), around(dt, ear), far_away(dt, eye, right), wet(cars, eye, dt);
}
