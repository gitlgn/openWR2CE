/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - races between computers in the same house (docs/formats.md, "Races in the LAN"): finds games, keeps the lobby and carries where the cars are.
 * Knows no graphics, no driving and no menu. One computer is the host; everybody talks to it only, and it tells the others.
 * Every message repeats what is the case, so nothing that gets lost has to be sent again. */
#ifndef LAN_H
#define LAN_H
#include <stdint.h>
#define LAN_SEATS 8
#define LAN_PORT  52120                                  /* the host answers there, or at one of the three after it */
#define LAN_NAME  24
#define LAN_RATE  60                                     /* steps a second */
enum { LAN_OFF, LAN_LOOKS, LAN_JOINS /* asked, no answer yet */, LAN_LOBBY, LAN_LOADS, LAN_RACES };
enum { LAN_NO_NOTHING, LAN_NO_FULL, LAN_NO_RACING, LAN_NO_VERSION, LAN_NO_ANSWER, LAN_NO_HOST /* it has gone */, LAN_NO_NET };
typedef struct {                                         /* what the host has chosen, for all */
    char scenery[32]; int track, weather /* 1 .. 4 */, laps, rivals /* computer drivers */, strength, damage, nitro, ease, rain, slick, frail, things, seed;
} lan_rules;
typedef struct {
    int here, human, ready, loaded /* the round it has loaded */, lacks /* it does not have the track */, paint, tune /* setup_bits */, place /* on the grid, from 1 on */; char name[LAN_NAME], car[32];
} lan_seat;
typedef struct {                                         /* a car as its own computer has it. Axes as in drive.h */
    float pos[3], axis[3][3], vel[3], spin[3] /* world */, steer, gas, brake, nitro, safe, along /* m of this lap */, part[6], tyre[4];
    float time, last, best; int laps /* so many lines crossed, may be < 0 */, done /* complete ones */, there, out, hand, boost, gear, burst, dead, resets, signs /* 1 horn, 2 flash, 4 left, 8 right */;
} lan_car;
typedef struct { char name[LAN_NAME], scenery[32]; int track, laps, players, phase; char at[32] /* address */; } lan_game;

/* 0 = no network. session: 0 = a new one, else the same game goes on in another run of the program */
int  lan_host(uint32_t session);
int  lan_look(void);                                     /* for games in this network, until lan_join or lan_leave */
int  lan_join(const char *address /* a.b.c.d or a.b.c.d:port */, uint32_t session, uint64_t key /* 0 = new here */);      /* 0 = that is no address in a private network */
void lan_leave(int back /* host: it will be there again at once */);
void lan_poll(void);                                     /* often: sends, receives */

int  lan_phase(void);
int  lan_hosts(void);                                    /* this computer is the host */
int  lan_why(void);                                      /* LAN_NO_...: why it went back to LAN_OFF or cannot get in */
int  lan_games(lan_game *g, int most);
int  lan_me(void);                                       /* this computer's seat; -1 = none yet */
int  lan_round(void);
const lan_seat *lan_seats(void);                         /* LAN_SEATS of them */
const lan_rules *lan_race(void);
void lan_way_back(char *t, int size);                    /* for the next run of the program: what --lan takes */

void lan_mine(const char *name, const char *car, int paint, int tune, int ready, int lacks);
void lan_rule(const lan_rules *r);                       /* host */
int  lan_can_start(void);                                /* host: two at least, all of them ready */
int  lan_start(void);                                    /* host: LAN_LOADS. The seats close up, so the players have the first ones */
void lan_others(const lan_seat *s, int n);               /* host, once: the computer drivers, behind the players */
int  lan_all_known(void);                                /* everybody knows all cars */
int  lan_cars(void);
void lan_loaded(void);                                   /* this one is ready to race */
int  lan_missing(void);                                  /* a bit for each player who still loads */
double lan_clock(void);                                  /* steps since the start of the race, the same for all; < 0 = not yet */
void lan_tell(int seat, const lan_car *c, int step);     /* a car that is reckoned here */
int  lan_hear(int seat, lan_car *c, int *step);          /* 1 = there is news of this one since the last call */
int  lan_lost(int seat);                                 /* a player who is gone for good (the host's word) */
float lan_ping(void);                                    /* ms to the host and back */

/* for tools/lan.c */
int  lan_pack_car(const lan_car *c, uint8_t *to);
int  lan_unpack_car(const uint8_t *from, int n, lan_car *c);
void lan_take(const uint8_t *b, int n, uint32_t ip, uint16_t port);
#endif
