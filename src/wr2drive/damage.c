/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see damage.h. What a car wears down while it drives is in physics.c, wr2_phys_wear. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "damage.h"

static const wr2_damage_rules given = {.04f, .02f, 5, 4, 100, 130, 1, .25f, .2f, .1f / 300, .5f, .5f, 20, 15, 1.5f, .01f, .5f, .1f, .6f, .3f, .3f, 1.2f, .25f, .75f, .05f};
wr2_damage_rules wr2_rules = {.04f, .02f, 5, 4, 100, 130, 1, .25f, .2f, .1f / 300, .5f, .5f, 20, 15, 1.5f, .01f, .5f, .1f, .6f, .3f, .3f, 1.2f, .25f, .75f, .05f};

int wr2_damage_read(const char *text)
{
    /* the original mixes up the last two of the crash: what the file calls ANIM is the gearbox, GEAR the flaps. Kept */
    static const char *const name[25] = {"TEMP_COOL", "TEMP_HEAT", "TEMP_GEAR", "TEMP_NITRO", "TEMP_MIN", "TEMP_MAX", "TEMP_MOTOR", "TIRE_DRIFT", "TIRE_2WHEEL", "TIRE_DIST", "TIRE_TEMP", "TIRE_GRIP", "TIRE_SCHLUPF",
        "BRAKE_HEAT", "BRAKE_COOL", "BRAKE_TEMP", "SHOCK_FACTOR", "SHOCK_OFFROAD", "CRASH_HULL", "CRASH_BRAKE", "CRASH_CHASS", "CRASH_MOTOR", "CRASH_ANIM", "CRASH_GEAR", "GEAR_SCHALT"};
    float *to = &wr2_rules.cool; int found = 0, i; const char *p; char *end;
    for (wr2_rules = given, p = text; p && (p = strstr(p, "DAM_")); ) {
        size_t l; double v;
        for (p += 4, l = strcspn(p, " \t\r\n"), i = 0; i < 25 && (strlen(name[i]) != l || strncmp(p, name[i], l)); i++) ;
        v = strtod(p += l, &end);
        if (i == 25 || end == p || !(v >= 0 && v <= 1e4)) continue;
        if (i == 9) { if (v <= 0) continue; v = .1 / v; }
        to[i] = (float)v, found++;
    }
    return found;
}

void wr2_damage_new(wr2_damage *h, int on, int offroad, uint32_t chance) { memset(h, 0, sizeof *h), h->on = on, h->offroad = offroad, h->chance = chance * 2654435761u + 1, h->runs = 1; }
float wr2_damage_chance(wr2_damage *h) { h->chance = h->chance * 1664525u + 1013904223u; return (float)(h->chance >> 16) / 65536; }
float wr2_damage_felt(float part) { float x = fminf(1, fmaxf(0, (part - 50) / 50)); return x * x; }
void wr2_damage_hit(wr2_damage *h, const float at[3], const float dv[3], const float along[3])
{
    float hard = sqrtf(dv[0] * dv[0] + dv[1] * dv[1] + dv[2] * dv[2]), slide = sqrtf(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]), x; wr2_blow *b; int k;
    if (!h->on || !(hard < 1e5f) || (hard <= 40 && (hard + .5f) * .2f * slide <= 5)) return;
    if (hard > 40) {
        x = (hard - 40) / 80, h->body += x * wr2_rules.hull, h->brakes += x * wr2_rules.brake;
        h->motor += fabsf(dv[2] / hard) * x * wr2_rules.motor, h->gearbox += fabsf(dv[2] / hard) * x * wr2_rules.gearbox;
        h->springs += fabsf(dv[1] / hard) * x * (h->offroad ? wr2_rules.offroad : 1) * wr2_rules.springs;
    }
    if (hard < 40) return;                               /* the body keeps its shape, and without a dent the original makes no scratch either */
    for (b = &h->blow[h->blows++ % WR2_BLOWS], b->hard = hard, k = 0; k < 3; k++) b->at[k] = at[k], b->dir[k] = dv[k] / hard, b->along[k] = along[k];
}
void wr2_damage_mend(wr2_damage *h, float much)
{
    float *part[9] = {&h->motor, &h->gearbox, &h->springs, &h->body, &h->brakes, &h->tyre[0], &h->tyre[1], &h->tyre[2], &h->tyre[3]}, most = .1f; int i, worst = -1, next = -1;
    if (!h->on) return;
    for (i = 8; i >= 0; i--) if (*part[i] > most) most = *part[i], next = worst, worst = i;       /* the second is the last that was the worst until then, as in the original */
    if (worst >= 0) *part[worst] = fmaxf(0, *part[worst] - much);
    if (next >= 0) *part[next] = fmaxf(0, *part[next] - much);
    if (worst < 0) { const float time = h->time, high = h->high; const uint32_t chance = h->chance; wr2_damage_new(h, 1, h->offroad, 0), h->time = time, h->high = high, h->chance = chance; }
}
void wr2_damage_sum(wr2_damage *h)
{
    double left; int i, all = 15;
    for (h->worst_tyre = 0, i = 0; i < 4; i++) {
        if (h->tyre[i] >= 100) h->burst |= 1 << i, h->tyre[i] = 100;
        h->worst_tyre = fmaxf(h->worst_tyre, h->tyre[i]);
    }
    if (h->worst_tyre == 100 && h->burst != all) h->worst_tyre = 99;     /* only when all four are flat is there no tyre left */
    h->brakes = fminf(100, h->brakes), h->springs = fminf(100, h->springs), h->body = fminf(100, h->body), h->gearbox = fminf(100, h->gearbox);
    if (h->motor >= 100) h->motor = 100, h->dead = 1;
    h->bad_motor = wr2_damage_felt(h->motor), h->bad_gearbox = wr2_damage_felt(h->gearbox), h->bad_springs = wr2_damage_felt(h->springs), h->bad_body = wr2_damage_felt(h->body), h->bad_brakes = wr2_damage_felt(h->brakes);
    left = (1 - h->motor * .01) * (1 - h->gearbox * .0098) * (1 - h->springs * .0098) * (1 - h->body * .0098) * (1 - h->brakes * .0098) * (1 - h->worst_tyre * .01);
    h->total = h->motor >= 100 || left <= 0 ? 100.f : floorf((1 - (float)pow((float)left, 1 / 6.)) * 100);
}
