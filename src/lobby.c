/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see lobby.h. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "lan.h"
#include "lobby.h"
#include "menu.h"
#include "setup.h"

static char g_at[24]; static int g_in /* in the lobby, or on the way into it */, g_ready, g_wrong; static Uint64 g_tried;
static lan_game g_game[8]; static int g_ngames;
static const menu_leaf g_lobby;
enum { L_OPEN, L_ADDRESS, L_NAME, L_GAMES = 4 };
enum { K_TRACK, K_RACE, K_RULES, K_CAR, K_PAINT, K_PLAYERS = 6 };

static const char *why(void)
{
    static const char *const t[] = {"", "That game is full.", "That race has begun already. It lets you in when it is over.", "That computer has another version of openWR2CE.", "No answer. The host's firewall has to let openWR2CE through.", "The host has left.", "This computer has no network."};
    return t[SDL_clamp(lan_why(), 0, LAN_NO_NET)];
}
static const char *my_name(void) { const profile *p = menu_now()->who; return p && p->name[0] ? p->name : "Player"; }
static void go_in(void) { g_in = 1, g_ready = 0, pages_open(&g_lobby); }

/* ---- which games are there */
static void games_fill(menu_sheet *s, int row)
{
    int i; char t[64];
    (void)row, pages_say(s->head, sizeof s->head, "%s", menu_text(466)), s->n = L_GAMES;
    if (lan_phase() == LAN_OFF && SDL_GetTicks() - g_tried > 1000) g_tried = SDL_GetTicks(), lan_look();
    pages_say(s->r[L_OPEN].left, 72, "Open a game"), s->r[L_OPEN].can = ROW_OK;
    pages_say(s->r[L_ADDRESS].left, 72, "Address"), pages_say(s->r[L_ADDRESS].right, 56, "%s%s", g_at, row == L_ADDRESS && SDL_GetTicks() / 500 & 1 ? "_" : ""), s->r[L_ADDRESS].can = ROW_OK, s->r[L_ADDRESS].dim = !g_at[0];
    pages_say(s->r[L_NAME].left, 72, "%s", menu_text(25)), pages_say(s->r[L_NAME].right, 56, "%s", my_name()), s->r[L_NAME].can = ROW_OK;
    g_ngames = lan_games(g_game, 8);
    pages_say(s->r[L_GAMES - 1].left, 72, g_ngames ? "Games in this network" : "Looking for games ...");
    for (i = 0; i < g_ngames; i++, s->n++) {
        const lan_game *g = &g_game[i]; sheet_row *r = &s->r[s->n];
        r->can = ROW_OK, r->dim = g->phase != LAN_LOBBY || g->players == LAN_SEATS, r->mark = !r->dim;
        if (g->phase == LAN_OFF) pages_say(r->left, 72, "%s", g->at), pages_say(r->right, 56, "other version"); else pages_say(r->left, 72, "%s", g->name[0] ? g->name : g->at), pages_say(r->right, 56, g->phase == LAN_LOBBY ? "%d/%d" : "racing", g->players, LAN_SEATS);
    }
    if (row >= L_GAMES && row - L_GAMES < g_ngames && g_game[row - L_GAMES].scenery[0]) {
        const lan_game *g = &g_game[row - L_GAMES];
        pages_say(s->scenery, sizeof s->scenery, "%s", g->scenery), s->track = g->track, s->nfacts = 3;
        pages_say(s->fact[0][0], 48, "%s", menu_text(12)), pages_say(s->fact[0][1], 48, "%s", menu_track_title(g->scenery, g->track, t, sizeof t));
        pages_say(s->fact[1][0], 48, "%s", menu_text(81)), pages_say(s->fact[1][1], 48, "%d", g->laps), pages_say(s->fact[2][0], 48, "%s", menu_text(1013)), pages_say(s->fact[2][1], 48, "%s", g->at);
        return;
    }
    pages_say(s->note, sizeof s->note, "%s", g_wrong ? "That is no address of a computer in this house: 192.168.1.20, for example." : row == L_ADDRESS ? "For a host that is not found by itself: type its address, for example 192.168.1.20. Also over a VPN." : row == L_OPEN ? "The others find it by themselves. Windows may ask whether openWR2CE may use the network: the host needs that." : "Races for two to eight, computer drivers among them.");
}
static int games_act(int row, int by)
{
    if (by) return MENU_STAY;
    g_wrong = 0;
    if (row == L_NAME) { menu_visit(MENU_PLAYER); return MENU_STAY; }
    if (row == L_OPEN) { if (lan_host(0)) go_in(); }
    else if (row == L_ADDRESS) { if (g_at[0]) { if (lan_join(g_at, 0, 0)) go_in(); else g_wrong = 1; } }
    else if (row >= L_GAMES && row - L_GAMES < g_ngames && g_game[row - L_GAMES].phase != LAN_OFF && lan_join(g_game[row - L_GAMES].at, 0, 0)) go_in();
    return MENU_STAY;
}
static void games_close(void) { lan_leave(0); }
static int games_key(int key)                            /* the address */
{
    const size_t n = strlen(g_at);
    if (*pages_row() != L_ADDRESS) return 0;
    if (key == SDLK_BACKSPACE) { if (!n) return 0; g_at[n - 1] = 0; return 1; }
    if (key >= SDLK_KP_1 && key <= SDLK_KP_9) key = '1' + key - SDLK_KP_1; else if (key == SDLK_KP_0) key = '0'; else if (key == SDLK_KP_PERIOD || key == SDLK_COMMA || key == SDLK_KP_COMMA) key = '.';
    if (!((key >= '0' && key <= '9') || key == '.' || key == ':') || n + 1 >= sizeof g_at) return 0;
    g_at[n] = (char)key, g_at[n + 1] = 0, g_wrong = 0;
    return 1;
}
static const menu_leaf g_games = {"lan", games_fill, games_act, games_close, games_key};

/* ---- the lobby. The host's rows first, then the players; whoever is no host sees what was chosen on the left */
static int first_player(void) { return lan_hosts() ? K_PLAYERS : 3; }
static int seats(void) { int i, n = 0; for (i = 0; i < LAN_SEATS; i++) n += lan_seats()[i].here; return n; }
static void lobby_fill(menu_sheet *s, int row)
{
    const menu_choice *c = menu_now(); const lan_rules *q = lan_race(); const int host = lan_hosts(); int i, k; char t[64];
    static const char *const lights[] = {"Morning", "Day", "Evening", "Night"}, *const rains[] = {"Dry", "Light", "Heavy", "Changing", "Coming", "Clearing", "Snow"}, *const hurts[] = {"Off", "Original", "Strong"};
    pages_say(s->head, sizeof s->head, "%s", menu_text(466));
    if (lan_phase() < LAN_LOBBY) {
        s->n = 1, pages_say(s->r[0].left, 72, lan_phase() == LAN_JOINS ? "Asking the host ..." : "Back"), s->r[0].can = ROW_OK, pages_say(s->note, sizeof s->note, "%s", lan_phase() == LAN_JOINS ? "After a race this takes until the host is back in the lobby." : why());
        return;
    }
    k = 0;
    if (host) {
        pages_say(s->r[k].left, 72, "%s", menu_text(12)), pages_say(s->r[k].right, 56, "%s", c->way ? "-" : menu_track_title(c->scenery, c->track, t, sizeof t)), s->r[k++].can = ROW_OK;
        pages_say(s->r[k].left, 72, "%s", menu_text(57)), pages_say(s->r[k].right, 56, "%d %s", q->laps, menu_text(81)), s->r[k++].can = ROW_OK;
        pages_say(s->r[k].left, 72, "%s", menu_text(5)), s->r[k++].can = ROW_OK;
    }
    pages_say(s->r[k].left, 72, "%s", menu_text(13)), pages_say(s->r[k].right, 56, "%s", menu_car_title(c->car)), s->r[k++].can = ROW_OK;
    pages_say(s->r[k].left, 72, "Colour"), pages_say(s->r[k].right, 56, "%d", c->paint + 1), s->r[k++].can = ROW_TURN;
    k = first_player(), pages_say(s->r[k - 1].left, 72, "%s", "");
    for (i = 0; i < LAN_SEATS; i++) if (lan_seats()[i].here) {
        const lan_seat *p = &lan_seats()[i]; sheet_row *r = &s->r[k++];
        pages_say(r->left, 72, "%s", p->name), pages_say(r->right, 56, "%s", p->lacks ? "lacks the track" : i == 0 ? menu_text(1013) : p->ready ? "Ready" : "..."), r->mark = p->ready && !p->lacks;
    }
    k++, s->n = k + 1;
    if (host) pages_say(s->r[k].left, 72, "%s", lan_can_start() && !c->way ? menu_text(14) : seats() < 2 ? "Waiting for players ..." : "Not all are ready"), s->r[k].dim = !lan_can_start() || c->way;
    else pages_say(s->r[k].left, 72, "Ready"), pages_say(s->r[k].right, 56, "%s", g_ready ? "Yes" : "No");
    s->r[k].can = host ? ROW_OK : ROW_TURN, s->r[k].mark = 1;
    i = host ? row - K_CAR : row;
    if (i == 0 || i == 1) { pages_say(s->car, sizeof s->car, "%s", c->car), s->paint = c->paint; return; }
    pages_say(s->scenery, sizeof s->scenery, "%s", q->scenery), s->track = q->track;
#define FACT(label, ...) (pages_say(s->fact[s->nfacts][0], 48, "%s", label), pages_say(s->fact[s->nfacts++][1], 48, __VA_ARGS__))
    if (!host) FACT(menu_text(12), "%s", menu_track_title(q->scenery, q->track, t, sizeof t)), FACT(menu_text(81), "%d", q->laps);
    FACT("Light, rain", "%s, %s", lights[SDL_clamp(q->weather, 1, 4) - 1], rains[SDL_clamp(q->rain, 0, 6)]);
    if (q->rivals && q->strength) FACT(menu_text(26), "%d, %d %%", q->rivals, q->strength); else FACT(menu_text(26), "%d", q->rivals);
    FACT("Damage", "%s", hurts[SDL_clamp(q->damage, 0, 2)]), FACT("Nitro", "%d %%", q->nitro), FACT("Driving", "%s", q->ease < 25 ? "Simulation" : q->ease < 75 ? "Middle" : "Arcade");
#undef FACT
    if (!host && lan_ping() >= 1) pages_say(s->note, sizeof s->note, "%.0f ms to the host.", lan_ping());
}
static int lobby_act(int row, int by)
{
    menu_choice *c = menu_now(); const int host = lan_hosts(), mine = host ? row - K_CAR : row;
    if (lan_phase() < LAN_LOBBY) { pages_back(); return MENU_STAY; }
    if (mine == 0) menu_visit(MENU_CAR);
    else if (mine == 1) menu_paint(by ? by : 1);
    else if (host && row == K_TRACK) menu_visit(MENU_TRACK);
    else if (host && row == K_RACE) menu_visit(MENU_RACE);
    else if (host && row == K_RULES) menu_visit(MENU_OPTIONS);
    else if (row > first_player()) { if (!host) g_ready = !g_ready; else if (!c->way && lan_start()) { c->lan = 1; return MENU_GO; } }
    return MENU_STAY;
}
static void lobby_close(void) { g_in = 0, lan_leave(0), g_tried = 0, menu_now()->lan = 0; }
static const menu_leaf g_lobby = {"lobby", lobby_fill, lobby_act, lobby_close, NULL};

void lobby_pages(void) { pages_add(&g_games), pages_add(&g_lobby); }
void lobby_step(void)
{
    menu_choice *c = menu_now(); lan_rules q = {{0}}; setup own;
    if (!c) return;
    if (g_in) {
        memset(&own, 0, sizeof own);
        if (c->book) own = setup_of(c->book, c->car);
        lan_mine(my_name(), c->car, c->paint, setup_bits(&own), lan_hosts() || g_ready, !lan_hosts() && lan_phase() >= LAN_LOBBY && !menu_has_track(lan_race()->scenery, lan_race()->track));
        if (lan_hosts()) {
            if (!c->laps) c->laps = 3;
            c->knock = 0;
            snprintf(q.scenery, sizeof q.scenery, "%s", c->scenery), q.track = c->track, q.weather = c->weather, q.laps = c->laps, q.rivals = c->rivals, q.strength = c->strength, q.damage = c->damage, q.nitro = c->nitro, q.ease = c->ease, q.rain = c->rain, q.slick = c->slick, q.frail = c->frail, q.things = c->things, lan_rule(&q);
        }
    }
    lan_poll();
}
int lobby_starts(void) { return g_in && !lan_hosts() && lan_phase() == LAN_LOADS ? menu_now()->lan = 1 : 0; }
int lobby_test(int players) { lobby_step(); if (!lan_hosts()) { g_ready = 1; return lobby_starts(); } return seats() >= players && lan_can_start() && lan_start() ? menu_now()->lan = 1 : 0; }
int lobby_again(const char *way)
{
    unsigned session = 0; unsigned long long key = 0; char at[24] = "";
    lobby_pages();
    if (sscanf(way, "host:%u", &session) == 1) { if (!lan_host(session)) return 0; }
    else if (sscanf(way, "%23[0-9.]:%u:%llu", at, &session, &key) == 3 ? !lan_join(at, session, key) : !lan_join(way, 0, 0)) return 0;
    pages_open(&g_games), go_in();
    return 1;
}
