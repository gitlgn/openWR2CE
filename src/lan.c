/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see lan.h. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
typedef SOCKET sock; typedef int socklen;
#define NONE INVALID_SOCKET
#define shut closesocket
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock; typedef socklen_t socklen;
#define NONE (-1)
#define shut close
#endif
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lan.h"

#define PROTO 4                                          /* goes up whenever a message changes, or how one drives */
#define ROOM  1200                                       /* bytes of a message at most, so it is never cut into pieces on its way */
#define HEAD  10
#define ASKS  800                                        /* a question is at least as long as its answer: nobody can use the host to flood another */
enum { M_LOOK = 1, M_HERE, M_ME, M_NO, M_LOBBY, M_BYE, M_CARS };
#define GONE_LOBBY 8.
#define GONE_LOADS 150.                                  /* a program that loads does not answer */
#define GONE_RACE  10.
#define GONE_HOST  12.
#define WAITS_BACK 90.                                   /* so long a player waits for a host who loads the menu again */

static sock g_sock = NONE; static int g_up, g_phase, g_why, g_host, g_me = -1, g_round, g_known, g_ncars, g_quiet;
static uint32_t g_session; static uint64_t g_key; static lan_rules g_rules; static lan_seat g_seat[LAN_SEATS], g_own;
typedef struct { uint32_t ip; uint16_t port; } where_;  /* as they are, not turned */
static struct { where_ at; uint64_t key; double heard; uint32_t stamp; double stamped; int gone; } g_peer[LAN_SEATS];
static where_ g_to; static double g_heard, g_next, g_go /* when the race starts, s */, g_ping = 0; static int g_went /* the host has set the clock */, g_first; static double g_offset;
static struct { lan_game g; where_ at; double heard; } g_found[16]; static int g_nfound;
static double g_anew; static struct { lan_car c; int step, has, news; } g_car[LAN_SEATS]; static double g_sent;

static double now(void) { return SDL_GetTicksNS() / 1e9; }

/* ---- blocks of bytes: what comes from outside is never trusted. bad = it was too short or out of its limits, then the whole message counts for nothing */
typedef struct { uint8_t b[ROOM]; int n, at, bad; } block;
static void w(block *m, uint32_t v, int n) { for (; n-- && m->n < ROOM; v >>= 8) m->b[m->n++] = (uint8_t)v; }
static void wf(block *m, float f) { uint32_t u; memcpy(&u, &f, 4), w(m, u, 4); }
static void ws(block *m, const char *s, int n) { int i, end = 0; for (i = 0; i < n; i++) end |= !s[end ? 0 : i], w(m, end || i == n - 1 ? 0 : (uint8_t)s[i], 1); }
static void wk(block *m, uint64_t k) { w(m, (uint32_t)k, 4), w(m, (uint32_t)(k >> 32), 4); }
static uint32_t r(block *m, int n) { uint32_t v = 0; int i; if (m->n - m->at < n) { m->bad = 1; return 0; } for (i = 0; i < n; i++) v |= (uint32_t)m->b[m->at++] << 8 * i; return v; }
static uint64_t rk(block *m) { const uint64_t a = r(m, 4); return a | (uint64_t)r(m, 4) << 32; }
static int within(block *m, int n, int min, int max) { int v = (int)r(m, n); if (n == 1 && min < 0) v = (int8_t)v; else if (n == 2 && min < 0) v = (int16_t)v; if (v < min || v > max) m->bad = 1, v = min; return v; }
static float rf(block *m, float most) { const uint32_t u = r(m, 4); float f; memcpy(&f, &u, 4); if (!(fabsf(f) <= most)) m->bad = 1, f = 0; return f; }
/* a name of a file becomes part of a path: only signs that cannot lead out of its folder. Any other text: no control signs */
static void rs(block *m, char *o, int n, int file)
{
    int i, end = 0;
    for (i = 0; i < n; i++) o[i] = (char)r(m, 1);
    if (o[n - 1]) m->bad = 1;
    for (o[n - 1] = 0, i = 0; i < n; i++) {
        const uint8_t c = (uint8_t)o[i];
        if (end) { o[i] = 0; continue; }
        if (!c) end = 1;
        else if (file ? !(SDL_isalnum(c) || c == '_' || c == '-' || c == '+' || (i > 0 && c == ' ') || (i == 0 && (c == '@' || c == '~'))) : c < 32 || c == 127) m->bad = 1, o[i] = 0, end = 1;
    }
}
static void begin(block *m, int kind) { m->n = m->at = m->bad = 0, w(m, 0x4c325257, 4) /* WR2L */, w(m, PROTO, 1), w(m, (uint32_t)kind, 1), w(m, g_session, 4); }
static void fill(block *m, int to) { while (m->n < to) w(m, 0, 1); }

/* ---- a car: 88 bytes */
static int whole(float f, float times, int most) { const float v = f * times; return !(v > -most) ? -most : v > most ? most : (int)floorf(v + .5f); }
static void w_car(block *m, const lan_car *c)
{
    float q[4], t; int i, k, big = 0; const float (*a)[3] = c->axis;      /* a[i] = column i: the turn as a quaternion, its largest part left out */
    const float xx = a[0][0], yy = a[1][1], zz = a[2][2];
    q[0] = 1 + xx + yy + zz, q[1] = 1 + xx - yy - zz, q[2] = 1 - xx + yy - zz, q[3] = 1 - xx - yy + zz;
    for (i = 1; i < 4; i++) if (q[i] > q[big]) big = i;
    t = .5f / sqrtf(SDL_max(q[big], .25f));
    if (!big) q[1] = (a[1][2] - a[2][1]) * t, q[2] = (a[2][0] - a[0][2]) * t, q[3] = (a[0][1] - a[1][0]) * t;
    else if (big == 1) q[0] = (a[1][2] - a[2][1]) * t, q[2] = (a[1][0] + a[0][1]) * t, q[3] = (a[2][0] + a[0][2]) * t;
    else if (big == 2) q[0] = (a[2][0] - a[0][2]) * t, q[1] = (a[1][0] + a[0][1]) * t, q[3] = (a[2][1] + a[1][2]) * t;
    else q[0] = (a[0][1] - a[1][0]) * t, q[1] = (a[2][0] + a[0][2]) * t, q[2] = (a[2][1] + a[1][2]) * t;
    for (k = 0; k < 3; k++) wf(m, c->pos[k]);
    for (w(m, (uint32_t)big, 1), i = 0; i < 4; i++) if (i != big) w(m, (uint32_t)whole(q[i], 40000, 32000), 2);
    for (k = 0; k < 3; k++) w(m, (uint32_t)whole(c->vel[k], 100, 32000), 2);
    for (k = 0; k < 3; k++) w(m, (uint32_t)whole(c->spin[k], 500, 32000), 2);
    w(m, (uint32_t)whole(c->steer, 10000, 20000), 2), w(m, (uint32_t)whole(SDL_clamp(c->gas, 0, 1), 255, 255), 1), w(m, (uint32_t)whole(SDL_clamp(c->brake, 0, 1), 255, 255), 1), w(m, (uint32_t)whole(SDL_clamp(c->nitro, 0, 1), 255, 255), 1), w(m, (uint32_t)whole(SDL_clamp(c->safe, 0, 10), 25, 250), 1);
    w(m, (c->there != 0) | (c->out != 0) << 1 | (c->hand != 0) << 2 | (c->boost != 0) << 3 | (c->dead != 0) << 4, 1), w(m, (uint32_t)c->gear, 1), w(m, c->burst & 15, 1), w(m, c->resets & 255, 1), w(m, c->signs & 15, 1);
    for (i = 0; i < 6; i++) w(m, (uint32_t)whole(SDL_clamp(c->part[i], 0, 100), 2.5f, 250), 1);
    for (i = 0; i < 4; i++) w(m, (uint32_t)whole(SDL_clamp(c->tyre[i], 0, 100), 2.5f, 250), 1);
    w(m, (uint32_t)SDL_clamp(c->laps, -100, 1000), 2), w(m, (uint32_t)SDL_clamp(c->done, 0, 1000), 2), wf(m, c->along), wf(m, c->time), wf(m, c->last), wf(m, c->best);
}
static void r_car(block *m, lan_car *c)
{
    float q[4], l = 0; int i, k, big;
    memset(c, 0, sizeof *c);
    for (k = 0; k < 3; k++) c->pos[k] = rf(m, 9e4f);
    for (big = within(m, 1, 0, 3), q[big] = 0, i = 0; i < 4; i++) if (i != big) q[i] = within(m, 2, -32000, 32000) / 40000.f, l += q[i] * q[i];
    if (l > 1) m->bad = 1, l = 1;
    q[big] = sqrtf(1 - l);
    {   const float W = q[0], x = q[1], y = q[2], z = q[3];
        c->axis[0][0] = 1 - 2 * (y * y + z * z), c->axis[0][1] = 2 * (x * y + W * z), c->axis[0][2] = 2 * (x * z - W * y);
        c->axis[1][0] = 2 * (x * y - W * z), c->axis[1][1] = 1 - 2 * (x * x + z * z), c->axis[1][2] = 2 * (y * z + W * x);
        c->axis[2][0] = 2 * (x * z + W * y), c->axis[2][1] = 2 * (y * z - W * x), c->axis[2][2] = 1 - 2 * (x * x + y * y);
    }
    for (k = 0; k < 3; k++) c->vel[k] = within(m, 2, -32000, 32000) / 100.f;
    for (k = 0; k < 3; k++) c->spin[k] = within(m, 2, -32000, 32000) / 500.f;
    c->steer = within(m, 2, -20000, 20000) / 10000.f, c->gas = r(m, 1) / 255.f, c->brake = r(m, 1) / 255.f, c->nitro = r(m, 1) / 255.f, c->safe = within(m, 1, 0, 250) / 25.f;
    k = within(m, 1, 0, 31), c->there = k & 1, c->out = k >> 1 & 1, c->hand = k >> 2 & 1, c->boost = k >> 3 & 1, c->dead = k >> 4;
    c->gear = within(m, 1, -1, 9), c->burst = within(m, 1, 0, 15), c->resets = (int)r(m, 1), c->signs = within(m, 1, 0, 15);
    for (i = 0; i < 6; i++) c->part[i] = within(m, 1, 0, 250) / 2.5f;
    for (i = 0; i < 4; i++) c->tyre[i] = within(m, 1, 0, 250) / 2.5f;
    c->laps = within(m, 2, -100, 1000), c->done = within(m, 2, 0, 1000), c->along = rf(m, 1e5f), c->time = rf(m, 1e6f), c->last = rf(m, 1e6f), c->best = rf(m, 1e6f);
}
int lan_pack_car(const lan_car *c, uint8_t *to) { block m = {.n = 0}; w_car(&m, c), memcpy(to, m.b, (size_t)m.n); return m.n; }
int lan_unpack_car(const uint8_t *from, int n, lan_car *c) { block m = {.n = SDL_clamp(n, 0, ROOM)}; memcpy(m.b, from, (size_t)m.n), r_car(&m, c); return !m.bad; }

/* ---- the network. Only private ones: 10, 172.16, 192.168, 169.254, this computer itself, and 100.64, which VPNs like Tailscale use */
static int home(uint32_t ip) { ip = ntohl(ip); return ip >> 24 == 10 || ip >> 24 == 127 || ip >> 16 == 0xc0a8 || ip >> 16 == 0xa9fe || ip >> 20 == 0xac1 || ip >> 22 == 0x191; }
static struct { block m; where_ to; double at; } g_late[256]; static int g_bad[3] /* a made-up bad line, for tests: ms, ms more at most, % lost */;
static void out(const uint8_t *b, int n, where_ to)
{
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET, a.sin_addr.s_addr = to.ip, a.sin_port = to.port;
    if (g_sock != NONE && to.port && home(to.ip)) sendto(g_sock, (const char *)b, n, 0, (const struct sockaddr *)&a, sizeof a);
}
static void post(const block *m, where_ to)
{
    int i;
    if (!g_bad[0] && !g_bad[1] && !g_bad[2]) { out(m->b, m->n, to); return; }
    if (SDL_rand(100) < g_bad[2]) return;
    for (i = 0; i < 256 && g_late[i].at; i++) ;
    if (i < 256) g_late[i].m = *m, g_late[i].to = to, g_late[i].at = now() + (g_bad[0] + SDL_rand(g_bad[1] + 1)) / 1000.;
}
static void late_ones(void) { int i; for (i = 0; i < 256; i++) if (g_late[i].at && g_late[i].at <= now()) out(g_late[i].m.b, g_late[i].m.n, g_late[i].to), g_late[i].at = 0; }
static void close_(void) { if (g_sock != NONE) { int i; for (i = 0; i < 256; i++) if (g_late[i].at) out(g_late[i].m.b, g_late[i].m.n, g_late[i].to), g_late[i].at = 0; shut(g_sock); } g_sock = NONE; }
static int open_(int door)                               /* 1 = at one of the known ports */
{
    struct sockaddr_in a = {0}; int i, yes = 1; const char *bad = SDL_getenv("OPENWR2CE_LAN_BAD");
    close_(), g_quiet = SDL_getenv("OPENWR2CE_QUIET") != NULL;       /* a test stays inside this computer: no question of the firewall */
    if (bad) sscanf(bad, "%d:%d:%d", &g_bad[0], &g_bad[1], &g_bad[2]), g_bad[0] = SDL_clamp(g_bad[0], 0, 2000), g_bad[1] = SDL_clamp(g_bad[1], 0, 2000), g_bad[2] = SDL_clamp(g_bad[2], 0, 100);
#ifdef _WIN32
    { WSADATA d; if (!g_up && WSAStartup(MAKEWORD(2, 2), &d)) return 0; }
#endif
    g_up = 1;
    if ((g_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) == NONE) return 0;
#ifdef _WIN32
    { u_long on = 1; BOOL no = FALSE; DWORD got; ioctlsocket(g_sock, FIONBIO, &on), WSAIoctl(g_sock, _WSAIOW(IOC_VENDOR, 12) /* nobody there is no error */, &no, sizeof no, NULL, 0, &got, NULL, NULL); if (door) setsockopt(g_sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&yes, sizeof yes); }
#else
    fcntl(g_sock, F_SETFL, fcntl(g_sock, F_GETFL, 0) | O_NONBLOCK);
#endif
    setsockopt(g_sock, SOL_SOCKET, SO_BROADCAST, (const char *)&yes, sizeof yes);
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(g_quiet ? INADDR_LOOPBACK : INADDR_ANY);
    for (i = 0; i < (door ? 4 : 1); i++) if (a.sin_port = htons((uint16_t)(door ? LAN_PORT + i : 0)), !bind(g_sock, (struct sockaddr *)&a, sizeof a)) return 1;
    close_();
    return 0;
}
static void to_ports(const block *m, uint32_t ip) { int i; for (i = 0; i < 4; i++) { const where_ t = {ip, htons((uint16_t)(LAN_PORT + i))}; post(m, t); } }
static void shout(void)                                  /* who has a game? Into every network of this computer */
{
    block m;
    begin(&m, M_LOOK), fill(&m, 200), to_ports(&m, htonl(INADDR_LOOPBACK));
    if (g_quiet) return;
#ifdef _WIN32
    {
        static char room[32768]; ULONG size = sizeof room; IP_ADAPTER_INFO *a = (IP_ADAPTER_INFO *)room; IP_ADDR_STRING *s;
        if (GetAdaptersInfo(a, &size)) return;
        for (; a; a = a->Next) for (s = &a->IpAddressList; s; s = s->Next) {
            struct in_addr ip, mask;
            if (inet_pton(AF_INET, s->IpAddress.String, &ip) == 1 && inet_pton(AF_INET, s->IpMask.String, &mask) == 1 && ip.s_addr) to_ports(&m, ip.s_addr | ~mask.s_addr);
        }
    }
#else
    {
        struct ifaddrs *all, *a;
        if (getifaddrs(&all)) return;
        for (a = all; a; a = a->ifa_next) if (a->ifa_addr && a->ifa_netmask && a->ifa_addr->sa_family == AF_INET && !(a->ifa_flags & IFF_LOOPBACK)) to_ports(&m, ((struct sockaddr_in *)(void *)a->ifa_addr)->sin_addr.s_addr | ~((struct sockaddr_in *)(void *)a->ifa_netmask)->sin_addr.s_addr);
        freeifaddrs(all);
    }
#endif
}
static uint64_t lot(void) { uint64_t v = 0; int i; for (i = 0; i < 4; i++) v = v << 16 ^ SDL_rand_bits() >> 16; return v ? v : 1; }

/* ---- what the messages say */
static void w_rules(block *m, const lan_rules *q)
{
    ws(m, q->scenery, 32), w(m, (uint32_t)q->track, 2), w(m, (uint32_t)q->weather, 1), w(m, (uint32_t)q->laps, 1), w(m, (uint32_t)q->rivals, 1), w(m, (uint32_t)q->strength, 1), w(m, (uint32_t)q->damage, 1), w(m, (uint32_t)q->nitro, 1), w(m, (uint32_t)q->ease, 1), w(m, (uint32_t)q->rain, 1);
    w(m, (q->slick != 0) | (q->frail != 0) << 1 | (q->things != 0) << 2, 1), w(m, (uint32_t)q->seed, 2);
}
static void r_rules(block *m, lan_rules *q)
{
    int k;
    memset(q, 0, sizeof *q), rs(m, q->scenery, 32, 1), q->track = within(m, 2, 0, 999), q->weather = within(m, 1, 1, 4), q->laps = within(m, 1, 1, 99), q->rivals = within(m, 1, 0, 7), q->strength = within(m, 1, 0, 100), q->damage = within(m, 1, 0, 2), q->nitro = within(m, 1, 0, 100), q->ease = within(m, 1, 0, 100), q->rain = within(m, 1, 0, 6);
    k = within(m, 1, 0, 7), q->slick = k & 1, q->frail = k >> 1 & 1, q->things = k >> 2, q->seed = (int)r(m, 2);
}
static void w_seat(block *m, const lan_seat *s) { ws(m, s->name, LAN_NAME), ws(m, s->car, 32), w(m, (uint32_t)s->paint, 1), w(m, (uint32_t)s->tune, 4), w(m, (s->here != 0) | (s->human != 0) << 1 | (s->ready != 0) << 2 | (s->lacks != 0) << 3, 1), w(m, (uint32_t)s->loaded, 2), w(m, (uint32_t)s->place, 1); }
static void r_seat(block *m, lan_seat *s)
{
    int k;
    memset(s, 0, sizeof *s), rs(m, s->name, LAN_NAME, 0), rs(m, s->car, 32, 1), s->paint = within(m, 1, 0, 255), s->tune = (int)(r(m, 4) & 0x7ffffff), k = within(m, 1, 0, 15), s->here = k & 1, s->human = k >> 1 & 1, s->ready = k >> 2 & 1, s->lacks = k >> 3, s->loaded = (int)r(m, 2), s->place = within(m, 1, 0, LAN_SEATS);
}
static int same_(where_ a, where_ b) { return a.ip == b.ip && a.port == b.port; }
static double since(void) { return (now() - g_go) * LAN_RATE; }
static void forget_cars(void) { memset(g_car, 0, sizeof g_car), g_went = 0, g_first = 1; }

/* ---- the host */
static int players(void) { int i, n = 0; for (i = 0; i < LAN_SEATS; i++) n += g_seat[i].here && g_seat[i].human; return n; }
static void tell_lobby(int i)
{
    block m; int k;
    begin(&m, M_LOBBY), w(&m, (uint32_t)g_phase, 1), w(&m, (uint32_t)i, 1), w(&m, (uint32_t)g_round, 2), w(&m, (uint32_t)g_known, 1), w(&m, (uint32_t)g_ncars, 1);
    w(&m, g_peer[i].stamp, 4), w(&m, (uint32_t)SDL_clamp((now() - g_peer[i].stamped) * 1000, 0, 60000), 2), w(&m, (uint32_t)g_went, 1), w(&m, (uint32_t)(int32_t)(g_went ? since() * 16 : 0), 4);
    for (k = 0, w_rules(&m, &g_rules); k < LAN_SEATS; k++) w_seat(&m, &g_seat[k]);
    post(&m, g_peer[i].at);
}
static void refuse(int why, where_ to) { block m; begin(&m, M_NO), w(&m, (uint32_t)why, 1), post(&m, to); }
static void about_me(block *m, where_ from)              /* a player says who they are; the first time that is the wish to come in */
{
    const uint64_t key = rk(m); const uint32_t stamp = r(m, 4); const int round = (int)r(m, 2); lan_seat s; int i, seat = -1; (void)round;
    r_seat(m, &s);
    if (m->bad || !key || !s.car[0]) return;
    for (i = 1; i < LAN_SEATS; i++) if (g_peer[i].key == key) seat = i;
    if (seat > 0 && g_peer[seat].gone) { refuse(LAN_NO_RACING, from); return; }
    if (seat < 0) {
        if (g_phase != LAN_LOBBY) { refuse(LAN_NO_RACING, from); return; }
        for (i = 1; i < LAN_SEATS && g_seat[i].here; i++) ;
        if (i == LAN_SEATS) { refuse(LAN_NO_FULL, from); return; }
        seat = i, memset(&g_seat[i], 0, sizeof g_seat[i]), memset(&g_peer[i], 0, sizeof g_peer[i]), g_peer[i].key = key;
    }
    g_peer[seat].at = from, g_peer[seat].heard = now(), g_peer[seat].stamp = stamp, g_peer[seat].stamped = now();
    for (i = 0; i < LAN_SEATS; i++) if (i != seat && g_seat[i].here && !strcmp(g_seat[i].name, s.name)) { char t[LAN_NAME]; snprintf(t, sizeof t, "%.20s %d", s.name, seat + 1), memcpy(s.name, t, sizeof t); break; }     /* two of the same name */
    s.here = s.human = 1, s.place = g_seat[seat].place;
    if (g_phase == LAN_LOBBY) s.loaded = 0, g_seat[seat] = s; else g_seat[seat].loaded = s.loaded;        /* from the start on everybody has the car they had then */
    tell_lobby(seat);
}
int lan_can_start(void)
{
    int i;
    if (!g_host || g_phase != LAN_LOBBY || players() < 2) return 0;
    for (i = 0; i < LAN_SEATS; i++) if (g_seat[i].here && (!g_seat[i].ready || g_seat[i].lacks)) return 0;
    return 1;
}
int lan_start(void)
{
    int i, n = 0;
    if (!lan_can_start()) return 0;
    for (i = 0; i < LAN_SEATS; i++) if (g_seat[i].here) { if (i != n) g_seat[n] = g_seat[i], g_peer[n] = g_peer[i], memset(&g_seat[i], 0, sizeof g_seat[i]), memset(&g_peer[i], 0, sizeof g_peer[i]); n++; }
    g_ncars = n, g_known = 0, g_round = g_round % 60000 + 1, g_phase = LAN_LOADS, g_rules.seed = (int)(lot() & 0xffff), forget_cars();
    for (i = 1; i < n; i++) tell_lobby(i);
    return 1;
}
void lan_others(const lan_seat *s, int n)
{
    int i, k, place[LAN_SEATS];
    if (!g_host || g_known) return;
    for (i = 0; i < n && g_ncars < LAN_SEATS; i++) g_seat[g_ncars] = s[i], g_seat[g_ncars].here = 1, g_seat[g_ncars].human = 0, g_seat[g_ncars++].loaded = g_round;
    for (i = 0; i < g_ncars; i++) place[i] = i + 1;
    for (i = g_ncars - 1; i > 0; i--) { const int t = place[k = SDL_rand(i + 1)]; place[k] = place[i], place[i] = t; }        /* the grid by lot */
    for (i = 0; i < g_ncars; i++) g_seat[i].place = place[i];
    g_known = 1;
    for (i = 1; i < LAN_SEATS; i++) if (g_seat[i].human) tell_lobby(i);
}
static void host_round(void)
{
    int i; const double t = now();
    for (i = 1; i < LAN_SEATS; i++) if (g_seat[i].here && g_seat[i].human && !g_peer[i].gone && t - g_peer[i].heard > (g_phase == LAN_LOBBY ? GONE_LOBBY : g_phase == LAN_LOADS && g_seat[i].loaded != g_round ? GONE_LOADS : GONE_RACE)) {
        if (g_phase == LAN_LOBBY) memset(&g_seat[i], 0, sizeof g_seat[i]), memset(&g_peer[i], 0, sizeof g_peer[i]); else g_peer[i].gone = 1;
    }
    if (g_phase == LAN_LOADS && g_known && !lan_missing()) g_phase = LAN_RACES, g_go = t + .5, g_went = 1;
    if (t < g_next) return;
    for (g_next = t + .1, i = 1; i < LAN_SEATS; i++) if (g_seat[i].human && !g_peer[i].gone) tell_lobby(i);
}

/* ---- the others */
static void tell_me(void)
{
    block m; lan_seat s = g_own;
    begin(&m, M_ME), wk(&m, g_key), w(&m, (uint32_t)SDL_GetTicks(), 4), w(&m, (uint32_t)g_round, 2), w_seat(&m, &s), fill(&m, ASKS);
    if (g_phase == LAN_JOINS && !g_to.port) to_ports(&m, g_to.ip); else post(&m, g_to);
}
static void lobby(block *m, where_ from)
{
    lan_seat s[LAN_SEATS]; lan_rules q; int i, phase = within(m, 1, LAN_LOBBY, LAN_RACES), me = within(m, 1, 1, LAN_SEATS - 1), round = (int)r(m, 2), known = within(m, 1, 0, 1), n = within(m, 1, 0, LAN_SEATS), went; uint32_t stamp = r(m, 4), held = r(m, 2); double clock, ms;
    went = within(m, 1, 0, 1), clock = (int32_t)r(m, 4) / 16., r_rules(m, &q);
    for (i = 0; i < LAN_SEATS; i++) r_seat(m, &s[i]);
    if (m->bad || !q.scenery[0] || !s[me].here || (known && me >= n)) return;
    for (i = 0; known && i < n; i++) { int k, twice = !s[i].here || !s[i].car[0] || s[i].place < 1 || s[i].place > n; for (k = 0; k < i; k++) twice |= s[k].place == s[i].place; if (twice) return; }
    if (g_phase == LAN_JOINS && phase != LAN_LOBBY) { g_heard = now(); return; }      /* back from a race that the others still drive */
    if (g_phase == LAN_JOINS) g_to = from, memcpy(&g_session, m->b + 6, 4), g_session = SDL_Swap32LE(g_session), g_round = round;
    else if (phase == LAN_LOBBY && g_phase >= LAN_LOADS) { if (!g_anew) g_anew = now(); else if (now() - g_anew > 1.5) g_phase = LAN_OFF, g_why = LAN_NO_HOST; return; }      /* it has begun anew without us, or an old message is late */
    else if (phase < g_phase) return;
    g_anew = 0;
    if (phase >= LAN_LOADS && g_phase == LAN_LOBBY) forget_cars();
    if (g_phase < LAN_RACES || phase == LAN_RACES) g_phase = phase;
    g_me = me, g_round = round, g_known = known, g_ncars = n, g_rules = q, memcpy(g_seat, s, sizeof g_seat), g_heard = now();
    ms = (double)(uint32_t)((uint32_t)SDL_GetTicks() - stamp) - held;
    if (stamp && ms >= 0 && ms < 5000) g_ping = g_ping <= 0 || ms < g_ping ? (float)ms : g_ping + (ms - g_ping) * .05;
    if (went) {                                          /* the message that was the least late says best what time it is there */
        const double off = clock / LAN_RATE - now() + g_ping / 2000;
        if (!g_went || off > g_offset) g_offset = off; else g_offset += (off - g_offset) * .002;
        g_went = 1;
    }
}
static void ask_round(void)
{
    const double t = now();
    if (g_phase == LAN_LOOKS) { if (t >= g_next) g_next = t + 1, shout(); return; }
    if (t - g_heard > (g_phase == LAN_JOINS ? g_session ? WAITS_BACK : 6. : g_phase == LAN_LOADS ? GONE_LOADS : GONE_HOST)) { g_why = g_phase == LAN_JOINS ? LAN_NO_ANSWER : LAN_NO_HOST, g_phase = LAN_OFF; return; }
    if (t >= g_next) g_next = t + (g_phase == LAN_RACES ? .5 : g_phase == LAN_JOINS ? .5 : .2), tell_me();
}

/* ---- where the cars are. A player sends the own one, the host all */
static void send_cars(void)
{
    block m; int i, k, n = 0;
    if (g_phase != LAN_RACES || g_me < 0 || now() - g_sent < 1. / 32) return;
    for (g_sent = now(), i = 0; i < LAN_SEATS; i++) n += g_car[i].has && (g_host || i == g_me);
    if (!n) return;
    begin(&m, M_CARS), wk(&m, g_host ? 0 : g_key), w(&m, (uint32_t)g_round, 2), w(&m, (uint32_t)n, 1);
    for (i = 0; i < LAN_SEATS; i++) if (g_car[i].has && (g_host || i == g_me)) w(&m, (uint32_t)i, 1), w(&m, (uint32_t)g_car[i].step, 4), w_car(&m, &g_car[i].c);
    if (!g_host) { post(&m, g_to); return; }
    for (k = 1; k < LAN_SEATS; k++) if (g_seat[k].human && !g_peer[k].gone) post(&m, g_peer[k].at);
}
static void cars(block *m, where_ from)
{
    const uint64_t key = rk(m); const int round = (int)r(m, 2), n = within(m, 1, 1, LAN_SEATS); int i, k, of = -1;
    if (m->bad || round != g_round || g_phase != LAN_RACES) return;
    if (g_host) { for (i = 1; i < LAN_SEATS; i++) if (key && g_peer[i].key == key && !g_peer[i].gone) of = i; if (of < 0 || n != 1) return; g_peer[of].at = from, g_peer[of].heard = now(); }
    for (k = 0; k < n; k++) {
        lan_car c; const int seat = within(m, 1, 0, LAN_SEATS - 1), step = (int32_t)r(m, 4);
        r_car(m, &c);
        if (m->bad || seat >= g_ncars || (g_host && seat != of)) return;
        if (seat == g_me) continue;                      /* the host tells of all cars, the own one too */
        if (step < 0 || step > 60 * 60 * 60 * 24 || (g_car[seat].has && step <= g_car[seat].step)) continue;      /* an older one that came later */
        g_car[seat].c = c, g_car[seat].step = step, g_car[seat].has = g_car[seat].news = 1;
    }
    if (!g_host) g_heard = now();
}
void lan_tell(int seat, const lan_car *c, int step) { if (seat >= 0 && seat < LAN_SEATS) g_car[seat].c = *c, g_car[seat].step = step, g_car[seat].has = 1; }
int  lan_hear(int seat, lan_car *c, int *step) { if (seat < 0 || seat >= LAN_SEATS || !g_car[seat].news) return 0; *c = g_car[seat].c, *step = g_car[seat].step, g_car[seat].news = 0; return 1; }

/* ---- one message */
void lan_take(const uint8_t *b, int n, uint32_t ip, uint16_t port)
{
    static block m; const where_ from = {ip, port}; int kind, proto; uint32_t session;
    if (n < HEAD || n > ROOM || !home(ip) || g_phase == LAN_OFF) return;
    memcpy(m.b, b, (size_t)n), m.n = n, m.at = m.bad = 0;
    if (r(&m, 4) != 0x4c325257) return;
    proto = (int)r(&m, 1), kind = (int)r(&m, 1), session = r(&m, 4);
    if (kind == M_LOOK) {
        block a;
        if (!g_host || n < 200) return;
        begin(&a, M_HERE), w(&a, (uint32_t)g_phase, 1), w(&a, (uint32_t)players(), 1), ws(&a, g_seat[0].name, LAN_NAME), ws(&a, g_rules.scenery, 32), w(&a, (uint32_t)g_rules.track, 2), w(&a, (uint32_t)g_rules.laps, 1), post(&a, from);
        return;
    }
    if (kind == M_HERE && g_phase == LAN_LOOKS) {
        lan_game g = {0}; int i; const uint8_t *p = (const uint8_t *)&ip;
        g.phase = within(&m, 1, LAN_LOBBY, LAN_RACES), g.players = within(&m, 1, 0, LAN_SEATS), rs(&m, g.name, LAN_NAME, 0), rs(&m, g.scenery, 32, 1), g.track = within(&m, 2, 0, 999), g.laps = within(&m, 1, 0, 99);
        if (proto != PROTO) memset(&g, 0, sizeof g), g.phase = LAN_OFF; else if (m.bad) return;
        snprintf(g.at, sizeof g.at, "%d.%d.%d.%d:%d", p[0], p[1], p[2], p[3], ntohs(port));
        for (i = 0; i < g_nfound && !(same_(g_found[i].at, from) || (proto == PROTO && session && !memcmp(&g_found[i].g.name, g.name, LAN_NAME) && g_found[i].at.port == port && ip != htonl(INADDR_LOOPBACK) && g_found[i].at.ip == htonl(INADDR_LOOPBACK))); i++) ;
        if (i == g_nfound) { if (i == 16) return; g_nfound++; }
        g_found[i].g = g, g_found[i].at = from, g_found[i].heard = now();
        return;
    }
    if (proto != PROTO) { if (g_host && kind == M_ME) refuse(LAN_NO_VERSION, from); return; }
    if (g_host) {
        if (session != g_session && !(kind == M_ME && !session)) return;
        if (kind == M_ME) { if (n >= ASKS) about_me(&m, from); }
        else if (kind == M_CARS) cars(&m, from);
        else if (kind == M_BYE) { const uint64_t key = rk(&m); int i; for (i = 1; i < LAN_SEATS && key; i++) if (g_peer[i].key == key) { if (g_phase == LAN_LOBBY) memset(&g_seat[i], 0, sizeof g_seat[i]), memset(&g_peer[i], 0, sizeof g_peer[i]); else g_peer[i].gone = 1; } }
        return;
    }
    if (ip != g_to.ip || (g_to.port && port != g_to.port) || g_phase < LAN_JOINS) return;
    if (kind == M_NO) { const int why = within(&m, 1, 1, LAN_NO_VERSION); if (m.bad) return; if (g_phase == LAN_JOINS && g_session && why == LAN_NO_RACING) g_heard = now(); else g_why = why, g_phase = LAN_OFF; return; }       /* the race that this one has left still goes on there: it waits */
    if (g_session && session != g_session) return;
    if (kind == M_LOBBY) lobby(&m, from);
    else if (kind == M_CARS) cars(&m, from);
    else if (kind == M_BYE) { const int back = within(&m, 1, 0, 1); if (m.bad) return; if (g_phase == LAN_LOBBY && back) g_phase = LAN_JOINS, g_heard = now(); else if (g_phase != LAN_JOINS) g_phase = LAN_OFF, g_why = LAN_NO_HOST; }
}
void lan_poll(void)
{
    static uint8_t b[2048]; int i;
    if (g_phase == LAN_OFF || g_sock == NONE) return;
    for (i = 0; i < 500; i++) {
        struct sockaddr_in a; socklen l = sizeof a; const int n = (int)recvfrom(g_sock, (char *)b, sizeof b, 0, (struct sockaddr *)&a, &l);
        if (n < 0) {
#ifdef _WIN32
            if (WSAGetLastError() != WSAEWOULDBLOCK) continue;
#endif
            break;
        }
        if (a.sin_family == AF_INET) lan_take(b, n, a.sin_addr.s_addr, a.sin_port);
    }
    if (g_host) host_round(); else if (g_phase != LAN_OFF) ask_round();
    send_cars(), late_ones();
    for (i = 0; i < g_nfound; i++) if (now() - g_found[i].heard > 4) g_found[i] = g_found[--g_nfound], i--;
}

/* ---- from the inside */
static void fresh(void) { memset(g_seat, 0, sizeof g_seat), memset(g_peer, 0, sizeof g_peer), memset(&g_rules, 0, sizeof g_rules), forget_cars(), g_why = g_known = g_ncars = g_round = g_nfound = g_host = 0, g_ping = 0, g_next = 0, g_me = -1, g_heard = now(); }
int lan_host(uint32_t session)
{
    const double until = now() + (session ? 3 : 0);      /* the run before may still hold the port */
    fresh();
    while (!open_(1)) { if (now() >= until) { g_phase = LAN_OFF, g_why = LAN_NO_NET; return 0; } SDL_Delay(50); }
    while (!session) session = (uint32_t)lot();
    g_session = session, g_host = 1, g_me = 0, g_phase = LAN_LOBBY, g_seat[0] = g_own, g_seat[0].here = g_seat[0].human = 1;
    return 1;
}
int lan_look(void)
{
    fresh();
    if (!open_(0)) { g_phase = LAN_OFF, g_why = LAN_NO_NET; return 0; }
    g_session = 0, g_phase = LAN_LOOKS;
    return 1;
}
int lan_join(const char *address, uint32_t session, uint64_t key)
{
    int a[4], port = 0; const int n = sscanf(address, "%d.%d.%d.%d:%d", &a[0], &a[1], &a[2], &a[3], &port); uint32_t ip;
    if (n < 4 || (a[0] | a[1] | a[2] | a[3]) & ~255 || port < 0 || port > 65535) return 0;
    ip = htonl((uint32_t)a[0] << 24 | (uint32_t)a[1] << 16 | (uint32_t)a[2] << 8 | (uint32_t)a[3]);
    if (!home(ip)) return 0;
    fresh();
    if (!open_(0)) { g_phase = LAN_OFF, g_why = LAN_NO_NET; return 0; }
    g_to.ip = ip, g_to.port = session ? 0 : htons((uint16_t)port), g_session = session, g_key = key ? key : lot(), g_phase = LAN_JOINS;       /* after another run the host may have another one of the four ports */
    return 1;
}
void lan_leave(int back)
{
    block m; int i, k;
    if (g_phase == LAN_OFF && g_sock == NONE) return;
    for (k = 0; k < 3; k++) {                            /* one of three will arrive */
        begin(&m, M_BYE);
        if (g_host) { for (w(&m, back != 0, 1), i = 1; i < LAN_SEATS; i++) if (g_seat[i].human && !g_peer[i].gone) post(&m, g_peer[i].at); }
        else if (g_phase >= LAN_LOBBY) wk(&m, g_key), post(&m, g_to);
    }
    close_(), g_phase = LAN_OFF, g_host = 0;
}
int lan_phase(void) { return g_phase; }
int lan_hosts(void) { return g_host; }
int lan_why(void) { return g_why; }
int lan_me(void) { return g_me; }
int lan_round(void) { return g_round; }
int lan_cars(void) { return g_ncars; }
int lan_all_known(void) { return g_known; }
float lan_ping(void) { return (float)g_ping; }
const lan_seat *lan_seats(void) { return g_seat; }
const lan_rules *lan_race(void) { return &g_rules; }
int lan_games(lan_game *g, int most) { int i; for (i = 0; i < g_nfound && i < most; i++) g[i] = g_found[i].g; return i; }
void lan_mine(const char *name, const char *car, int paint, int tune, int ready, int lacks)
{
    memset(&g_own, 0, sizeof g_own), snprintf(g_own.name, sizeof g_own.name, "%s", name), snprintf(g_own.car, sizeof g_own.car, "%s", car), g_own.paint = SDL_clamp(paint, 0, 255), g_own.tune = tune & 0x7ffffff, g_own.ready = ready, g_own.lacks = lacks, g_own.here = g_own.human = 1;
    { int n = (int)strlen(g_own.name); while (n && (g_own.name[n - 1] & 0xc0) == 0x80 && n >= LAN_NAME - 4) g_own.name[--n] = 0; }
    if (g_phase >= LAN_LOADS) g_own.loaded = g_seat[SDL_max(g_me, 0)].loaded;
    if (g_host && g_phase == LAN_LOBBY) g_seat[0] = g_own;
}
void lan_rule(const lan_rules *q) { if (g_host && g_phase == LAN_LOBBY) g_rules = *q, g_rules.laps = SDL_clamp(g_rules.laps, 1, 99); }
void lan_loaded(void) { g_own.loaded = g_round; if (g_host) g_seat[0].loaded = g_round; else tell_me(); }
int lan_missing(void) { int i, bits = 0; for (i = 0; i < LAN_SEATS; i++) if (g_seat[i].here && g_seat[i].human && !g_peer[i].gone && g_seat[i].loaded != g_round) bits |= 1 << i; return bits; }
double lan_clock(void) { return g_phase != LAN_RACES || !g_went ? -1 : g_host ? since() : (now() + g_offset) * LAN_RATE; }
int lan_lost(int seat) { return g_host && seat > 0 && seat < LAN_SEATS && g_seat[seat].human && g_peer[seat].gone; }
void lan_way_back(char *t, int size)
{
    const uint8_t *p = (const uint8_t *)&g_to.ip;
    if (g_host) snprintf(t, (size_t)size, "host:%u", g_session); else snprintf(t, (size_t)size, "%d.%d.%d.%d:%u:%llu", p[0], p[1], p[2], p[3], g_session, (unsigned long long)g_key);
}
