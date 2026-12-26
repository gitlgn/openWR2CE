/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/lan.c without the game: a car survives its message, damaged and made-up messages do no harm, and a host and players (each its own process) go
 * from the search over the lobby to the race and back. Linux: gcc -g -fsanitize=address,undefined -Isrc tools/lan.c -lSDL3 -lm. Stays inside this computer. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/lan.c"                                  /* to have real messages to damage */
#ifndef _WIN32
#include <sys/wait.h>
#endif
static int g_wrong;
static void check_(const char *what, int ok, int line) { if (!ok) printf("WRONG: %s (line %d)\n", what, line), g_wrong++; }
#define CHECK(what, ok) check_(what, (ok) != 0, __LINE__)
static float some(float most) { return (SDL_randf() * 2 - 1) * most; }
static void car(lan_car *c)
{
    float a = some(3), b = some(3), d = some(3), l; int i, k;
    memset(c, 0, sizeof *c);
    for (l = 0, k = 0; k < 3; k++) c->axis[2][k] = k == 0 ? sinf(a) * cosf(b) : k == 1 ? sinf(b) : cosf(a) * cosf(b);
    { const float u[3] = {cosf(d), sinf(d), .3f}; float *f = c->axis[2], x = u[0] * f[0] + u[1] * f[1] + u[2] * f[2]; for (k = 0; k < 3; k++) c->axis[1][k] = u[k] - x * f[k], l += c->axis[1][k] * c->axis[1][k]; for (k = 0; k < 3; k++) c->axis[1][k] /= sqrtf(l); }
    for (k = 0; k < 3; k++) c->axis[0][k] = c->axis[1][(k + 1) % 3] * c->axis[2][(k + 2) % 3] - c->axis[1][(k + 2) % 3] * c->axis[2][(k + 1) % 3];
    for (k = 0; k < 3; k++) c->pos[k] = some(30000), c->vel[k] = some(80), c->spin[k] = some(10);
    c->steer = some(1), c->gas = SDL_randf(), c->brake = SDL_randf(), c->nitro = SDL_randf(), c->safe = SDL_randf() * 5, c->gear = SDL_rand(9) - 1, c->laps = SDL_rand(20) - 1, c->done = SDL_rand(20), c->there = SDL_rand(2), c->out = SDL_rand(2), c->hand = SDL_rand(2), c->boost = SDL_rand(2), c->dead = SDL_rand(2), c->burst = SDL_rand(16), c->signs = SDL_rand(16), c->resets = SDL_rand(256), c->along = SDL_randf() * 9000, c->time = 100 * SDL_randf();
    for (i = 0; i < 6; i++) c->part[i] = 100 * SDL_randf();
}
static void check_cars(void)
{
    uint8_t b[300]; lan_car c, d; int i, k, j, n = 0;
    for (i = 0; i < 20000; i++) {
        car(&c), n = lan_pack_car(&c, b);
        CHECK("a car can be read", lan_unpack_car(b, n, &d));
        for (k = 0; k < 3; k++) { CHECK("place", c.pos[k] == d.pos[k]); CHECK("speed", fabsf(c.vel[k] - d.vel[k]) < .011f); CHECK("spin", fabsf(c.spin[k] - d.spin[k]) < .003f); for (j = 0; j < 3; j++) CHECK("turn", fabsf(c.axis[k][j] - d.axis[k][j]) < .0006f); }
        CHECK("wants", fabsf(c.steer - d.steer) < .0002f && fabsf(c.gas - d.gas) < .003f && c.gear == d.gear && c.hand == d.hand && c.boost == d.boost && c.signs == d.signs);
        CHECK("race", c.laps == d.laps && c.done == d.done && c.there == d.there && c.out == d.out && c.time == d.time && c.resets == d.resets);
        CHECK("too short", !lan_unpack_car(b, SDL_rand(n), &d));
        for (k = 0; k < 4; k++) b[SDL_rand(n)] = (uint8_t)SDL_rand(256);
        if (lan_unpack_car(b, n, &d)) for (k = 0; k < 3; k++) CHECK("finite", isfinite(d.pos[k]) && isfinite(d.axis[k][0]) && isfinite(d.along) && isfinite(d.time));
    }
    printf("cars: 20000, %d bytes each\n", n);
}
static void sane(void)
{
    const lan_seat *s = lan_seats(); const lan_rules *q = lan_race(); int i;
    for (i = 0; i < LAN_SEATS; i++) CHECK("names end", memchr(s[i].name, 0, LAN_NAME) && memchr(s[i].car, 0, 32) && !strpbrk(s[i].car, "/\\:.") && s[i].place >= 0 && s[i].place <= LAN_SEATS);
    CHECK("scenery ends", memchr(q->scenery, 0, 32) && !strpbrk(q->scenery, "/\\:.")), CHECK("cars", lan_cars() >= 0 && lan_cars() <= LAN_SEATS && lan_me() >= -1 && lan_me() < LAN_SEATS);
}
#ifndef _WIN32
static lan_rules rules(void) { lan_rules q = {"Italien", 1, 2, 3, 2, 80, 2, 50, 50, 0, 1, 1, 1, 0}; return q; }
/* damaged messages of every kind, thrown at a host and at a player */
static void rubbish(int host)
{
    static uint8_t b[1400]; int i, k, n; const uint32_t home = htonl(0x7f000001); lan_rules q = rules();
    lan_mine("A", "@300sl", 0, 0, 1, 0);
    if (host) CHECK("host", lan_host(77)), lan_rule(&q); else CHECK("join", lan_join("127.0.0.1", 77, 5));
    for (i = 0; i < 300000; i++) {
        n = SDL_rand(4) ? 800 + SDL_rand(400) : SDL_rand(1400);
        for (k = 0; k < n; k++) b[k] = SDL_rand(3) ? 0 : (uint8_t)SDL_rand(SDL_rand(2) ? 256 : 4);
        if (n >= 10 && SDL_rand(20)) memcpy(b, "W2WL", 4), b[0] = 0x57, b[1] = 0x32, b[2] = 0x52, b[3] = 0x4c, b[4] = 1, b[5] = (uint8_t)(1 + SDL_rand(8)), b[6] = 77, b[7] = b[8] = b[9] = 0;
        if (n > 700 && b[5] == 5 && SDL_rand(2)) { memcpy(b + 10, (uint8_t[]){(uint8_t)(3 + SDL_rand(3)), 1, 1, 0}, 4); }
        lan_take(b, n, SDL_rand(50) ? home : (uint32_t)SDL_rand_bits(), (uint16_t)SDL_rand_bits());
        if (i % 1000 == 0) sane();
        if (i % 20000 == 0) lan_poll();
        if (lan_phase() == LAN_OFF) { if (host) CHECK("a host stays", 0); lan_join("127.0.0.1", 77, 5); }
    }
    printf("rubbish at a %s: %d messages, phase %d\n", host ? "host" : "player", i, lan_phase()), lan_leave(0);
}
/* real messages with a few bytes changed: they come much further in */
static block real(void) { block m = g_late[0].m; int i; for (i = 0; i < 256; i++) g_late[i].at = 0; return m; }
static void damaged(void)
{
    block kind[4]; lan_rules q = rules(); lan_seat o[2]; lan_car c; int i, k, n = 0, taken[4] = {0}; const where_ from = {htonl(0x7f000001), htons(5000)};
    lan_mine("A", "@300sl", 0, 0, 1, 0), CHECK("host", lan_host(77)), lan_rule(&q), g_bad[0] = 60000;
    for (i = 1; i < 4; i++) g_seat[i] = g_own, g_peer[i].at = from, g_peer[i].key = (uint64_t)i, g_peer[i].heard = now();
    tell_lobby(1), kind[0] = real();                     /* the lobby */
    memset(o, 0, sizeof o), strcpy(o[0].car, "eagle"), strcpy(o[1].car, "@300sl"), CHECK("start", lan_start()), real(), lan_others(o, 2), real(), g_phase = LAN_RACES, g_went = 1, g_go = now();
    tell_lobby(1), kind[1] = real();
    for (i = 0; i < 6; i++) car(&c), lan_tell(i, &c, 100);
    g_sent = 0, send_cars(), kind[2] = real(), lan_leave(0), real();
    lan_mine("B", "@300sl", 0, 0, 1, 0), lan_join("127.0.0.1:5000", 77, 5), g_bad[0] = 60000, g_phase = LAN_LOBBY, tell_me(), kind[3] = real();
    for (i = 0; i < 400000; i++) {                       /* at a player, in every state */
        const int which = SDL_rand(3); block m = kind[which]; int before;
        if (i % 50 == 0) g_phase = LAN_JOINS + SDL_rand(4), g_anew = 0, g_heard = now(); if (g_phase < LAN_JOINS) g_phase = LAN_JOINS;
        if (i % 7 == 0) g_round = SDL_rand(2), g_ncars = SDL_rand(9), memset(g_car, 0, sizeof g_car);
        for (k = SDL_rand(4); k > 0; k--) m.b[10 + SDL_rand(m.n - 10)] = (uint8_t)SDL_rand(256);
        if (!SDL_rand(20)) m.n = 10 + SDL_rand(m.n - 10);
        g_known = -1, before = g_car[2].step, lan_take(m.b, m.n, from.ip, from.port), taken[which] += which < 2 ? g_known >= 0 : g_car[2].step != before; if (g_known < 0) g_known = 0; real(), sane(), n++;
    }
    lan_leave(0), lan_host(77), lan_rule(&q), g_bad[0] = 60000;
    for (i = 0; i < 200000; i++) {                       /* and the player's at the host */
        block m = kind[3];
        if (i % 5 == 0) lan_leave(0), g_phase = LAN_LOBBY, g_host = 1, g_me = 0, memset(g_seat + 1, 0, sizeof *g_seat * 7), memset(g_peer, 0, sizeof g_peer);
        for (k = SDL_rand(4); k > 0; k--) m.b[10 + SDL_rand(SDL_rand(2) ? 110 : m.n - 10)] = (uint8_t)SDL_rand(256);
        lan_take(m.b, m.n, from.ip, from.port), taken[3] += g_seat[1].here, real(), sane(), n++;
    }
    g_bad[0] = 0, lan_leave(0);
    printf("damaged: %d messages; accepted %d lobbies, %d races, %d cars, %d players\n", n, taken[0], taken[1], taken[2], taken[3]);
    for (i = 0; i < 4; i++) CHECK("some get through", taken[i] > 1000);
}
static void rest(double s) { const Uint64 t = SDL_GetTicks(); while (SDL_GetTicks() - t < s * 1000) lan_poll(), SDL_Delay(4); }
#define UNTIL(what, cond, s) do { const Uint64 t_ = SDL_GetTicks(); while (!(cond) && SDL_GetTicks() - t_ < (s) * 1000) lan_poll(), SDL_Delay(4); CHECK(what, cond); } while (0)
static void driven(int cars_)                            /* four seconds of a race */
{
    double was = -1; int i, step = 0, heard = 0; float late = 0; lan_car c; memset(&c, 0, sizeof c), c.axis[0][0] = c.axis[1][1] = c.axis[2][2] = 1;
    UNTIL("the race starts", lan_phase() == LAN_RACES && lan_clock() >= 0, 8);
    while (lan_clock() < 240 && lan_phase() == LAN_RACES) {
        const double t = lan_clock(); CHECK("the clock goes on", t >= was - .5), was = t;
        for (; step < t; step++) for (i = 0; i < cars_; i++) if (i == lan_me() || (lan_hosts() && !lan_seats()[i].human)) c.pos[0] = (float)step, c.pos[1] = (float)i, lan_tell(i, &c, step);
        lan_poll();
        for (i = 0; i < cars_; i++) { int at; if (lan_hear(i, &c, &at)) { CHECK("the right car", c.pos[1] == i && c.pos[0] == at && i != lan_me()); if (t > 120) heard++, late = SDL_max(late, (float)(t - at)); } }
        SDL_Delay(4);
    }
    CHECK("the others were heard", heard > 30), CHECK("not long ago", late < 30);
    printf("  seat %d: %d messages of others, the oldest %.0f ms old, ping %.0f ms\n", lan_me(), heard, late * 1000 / 60, lan_ping());
}
static int player(int which)                             /* a process of its own */
{
    lan_game g[4]; char way[96] = ""; unsigned session = 0; unsigned long long key = 0; char at[32];
    SDL_srand(100 + which), lan_mine(which ? "Zwei" : "Eins", "@300sl", which, 5, 0, 0);
    CHECK("look", lan_look()); UNTIL("the game is found", lan_games(g, 4) == 1 && g[0].phase == LAN_LOBBY, 4);
    CHECK("what is said of it", !strcmp(g[0].name, "Host") && !strcmp(g[0].scenery, "Italien") && g[0].laps == 3);
    CHECK("join", lan_join(g[0].at, 0, 0)); UNTIL("in the lobby", lan_phase() == LAN_LOBBY && lan_me() > 0, 4);
    rest(.3 + which * .2), lan_mine(which ? "Zwei" : "Eins", "@300sl", which, 5, 1, 0);
    UNTIL("the start", lan_phase() >= LAN_LOADS && lan_all_known(), 6);
    CHECK("the cars", lan_cars() == 5 && !strcmp(lan_seats()[3].car, "eagle") && lan_seats()[lan_me()].human && lan_race()->laps == 3);
    rest(.3), lan_loaded(), driven(5), lan_way_back(way, sizeof way), lan_leave(1);
    CHECK("the way back", sscanf(way, "%31[0-9.]:%u:%llu", at, &session, &key) == 3);
    CHECK("again", lan_join(at, session, key)); UNTIL("back in the lobby", lan_phase() == LAN_LOBBY, 8);
    rest(.5); UNTIL("the host says good-bye", lan_phase() == LAN_OFF && lan_why() == LAN_NO_HOST, 6);
    return g_wrong;
}
static void together(const char *bad)
{
    pid_t p[2]; int i, st; lan_rules q = rules(); lan_seat o[2]; char way[96]; unsigned session = 0;
    printf("a host and two players, line %s\n", bad), fflush(stdout), SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "OPENWR2CE_LAN_BAD", bad, true);
    for (i = 0; i < 2; i++) if (!(p[i] = fork())) { st = player(i), fflush(stdout), _exit(st != 0); }
    lan_mine("Host", "@300sl", 0, 0, 1, 0); CHECK("host", lan_host(0)); lan_rule(&q);
    UNTIL("two came", lan_seats()[1].here && lan_seats()[2].here, 5); CHECK("not yet", !lan_can_start() || (lan_seats()[1].ready && lan_seats()[2].ready));
    UNTIL("all ready", lan_can_start(), 5); CHECK("start", lan_start());
    memset(o, 0, sizeof o), strcpy(o[0].car, "eagle"), strcpy(o[0].name, "C1"), strcpy(o[1].car, "@300sl"), strcpy(o[1].name, "C2"), rest(.2), lan_others(o, 2);
    CHECK("not before all have loaded", lan_phase() == LAN_LOADS && lan_missing() == 7), rest(.2), lan_loaded(), driven(5);
    lan_way_back(way, sizeof way), lan_leave(1); CHECK("the way back", sscanf(way, "host:%u", &session) == 1);
    CHECK("host again", lan_host(session)), lan_rule(&q); UNTIL("they come back", lan_seats()[1].here && lan_seats()[2].here, 8);
    rest(.5), lan_leave(0);
    for (i = 0; i < 2; i++) waitpid(p[i], &st, 0), CHECK("the player's own checks", WIFEXITED(st) && !WEXITSTATUS(st));
}
#endif
int main(int argc, char **argv)
{
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "OPENWR2CE_QUIET", "1", true);
    CHECK("no public address", !lan_join("8.8.8.8", 0, 0) && !lan_join("172.32.0.1", 0, 0) && !lan_join("1.2.3", 0, 0) && !lan_join("300.1.1.1", 0, 0));
#ifndef _WIN32
    if (argc > 1) together(argv[1]); else { check_cars(), rubbish(1), rubbish(0), damaged(); }
#else
    check_cars(), (void)argc, (void)argv, sane();
#endif
    printf(g_wrong ? "%d WRONG\n" : "all right\n", g_wrong);
    return g_wrong != 0;
}
