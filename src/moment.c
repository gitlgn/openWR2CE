/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see moment.h */
#include <math.h>
#include <string.h>
#include "moment.h"

enum { STEPS = MOMENT_KEPT * DRIVE_RATE };
static drive_pose g_kept[STEPS][MOMENT_CARS]; static int g_next, g_n;
void moment_clear(moment *m) { memset(m, 0, sizeof *m), m->last = MOMENT_REST, m->crash = -1, g_next = g_n = 0; }
int moment_drift(int points, int all, int count) { return points >= 40 && count > 0 && points * count >= all; }
int moment_step(moment *m, const moment_in *q, float dt)
{
    int kind = q->great, off, i;
    if (kind) { if (q->much > m->best[kind]) m->best[kind] = q->much; else kind = MOMENT_NONE; }
    if (m->crash >= 0) {
        for (off = i = 0; i < 4; i++) off += !(q->touching >> i & 1);
        if ((m->crash += dt) > .125f) {
            if (off >= 2) m->air += .25f * off * dt;
            m->blows += fmaxf(0, q->hit - 80), m->turned += q->spin * dt;
        }
        if (m->crash > 3.15f) {
            const float x[3] = {2 * m->air, m->blows / 200, m->turned}; int stars = 0;
            for (i = 0; i < 3; i++) stars += (x[i] >= 2) + (x[i] >= 4);
            if (m->crash = -1, stars >= 4 && x[0] + x[1] + x[2] > m->best[MOMENT_CRASH]) kind = MOMENT_CRASH, m->best[MOMENT_CRASH] = x[0] + x[1] + x[2];
        }
    } else if (q->hit > 200) m->crash = m->air = m->blows = m->turned = 0;
    m->last += dt;
    if (kind && !m->kind && m->last >= MOMENT_REST) m->kind = kind, m->wait = 1;
    if (!m->kind || (m->wait -= dt) > 0) return MOMENT_NONE;
    kind = m->kind, m->kind = MOMENT_NONE, m->last = 0;
    return kind;
}
void moment_keep(const drive_pose *const *car, int n)
{
    int i;
    for (i = 0; i < MOMENT_CARS; i++) if (i < n && car[i]) g_kept[g_next][i] = *car[i]; else g_kept[g_next][i].resets = 0;
    g_next = (g_next + 1) % STEPS, g_n += g_n < STEPS;
}
int moment_kept(void) { return g_n; }
const drive_pose *moment_pose(int step, int car) { return &g_kept[(g_next - g_n + step + 2 * STEPS) % STEPS][car]; }
