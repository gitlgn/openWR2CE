/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see n2valley.h
 * Heights over a grid: a valley that leads away from the dam between ridges, closed by mountains. Near the game's own land it keeps below that and rises from it no faster than STEEP, so that it never stands in the way */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "n2valley.h"
#define STEEP .62f
#define DAM_X 1530.f                                     /* the dam's outer side, dm */
#define DAM_Z -6200.f                                    /* its middle */
#define FOOT 325.f
#define CELL 50.f
enum { NX = 74, NZ = 104, MW = 170, MH = 150 };          /* corners of the grid; cells of the map of the game's own land */
static const float FROM_X = 700, FROM_Z = -10700;        /* of that map */

static float limit(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float smooth(float a, float b, float x) { x = limit((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static float spot(int x, int z) { unsigned h = (unsigned)x * 374761393u + (unsigned)z * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xffff) / 65535; }
static float noise(float x, float z)
{
    const int i = (int)floorf(x), j = (int)floorf(z); const float u = x - i, v = z - j, a = u * u * (3 - 2 * u), b = v * v * (3 - 2 * v);
    return (spot(i, j) * (1 - a) + spot(i + 1, j) * a) * (1 - b) + (spot(i, j + 1) * (1 - a) + spot(i + 1, j + 1) * a) * b;
}
static float ridges(float x, float z) { float sum = 0, much = .55f; int k; for (k = 0; k < 4; k++, much *= .5f, x = x * 2.03f + 17, z = z * 2.03f + 5) sum += much * (1 - fabsf(noise(x, z) * 2 - 1)); return sum; }
static float height(float x, float z)
{
    const float away = x - DAM_X, bend = 420 * sinf(away * .00085f) * smooth(500, 2200, away), side = z - DAM_Z - bend, far_ = fabsf(side);
    const float bed = FOOT - 260 * smooth(0, 1900, away) + 22 * noise(x * .011f, z * .011f), wall = smooth(260 + .06f * away, 1700 + .12f * away, far_ + 320 * (noise(x * .0016f, z * .0016f) - .5f)), end = smooth(3600, 6200, away);
    const float top = 480 + 1050 * ridges(x * .00062f + 3, z * .00062f) + 380 * end; float y = bed + (top - bed) * fmaxf(wall, end * .85f);
    y += 90 * (ridges(x * .0032f, z * .0032f) - .5f) * smooth(.02f, .3f, fmaxf(wall, end));
    return y - 2600 * smooth(-4300, -2700, z) - 2200 * smooth(-8700, -10300, z) - 2400 * smooth(6900, 8200, away);          /* where it ends it goes down */
}
/* one row of the game's own snowy forest, along the slope, seen from the dam */
static int row(wr2_vertex *v, const float *a, const float *b, float high, float from, float turned)
{
    static const int as[2][6] = {{0, 1, 3, 0, 3, 2}, {0, 3, 1, 0, 2, 3}}; float d[3] = {b[2] - a[2], 0, a[0] - b[0]}, l = hypotf(d[0], d[2]) + 1e-6f; int i, k, turn = d[0] * (DAM_X - a[0]) + d[2] * (DAM_Z - a[2]) < 0;
    for (i = 0; i < 6; i++) {
        const int c = as[turn != (turned > 0)][i]; const float *p = c & 1 ? b : a, no[3] = {(turn ? -d[0] : d[0]) / l * .9f, .43f, (turn ? -d[2] : d[2]) / l * .9f};
        memset(&v[i], 0, sizeof *v), v[i].pos[0] = p[0], v[i].pos[1] = p[1] + (c & 2 ? high : 0), v[i].pos[2] = p[2], v[i].uv[0] = from + (c & 1), v[i].uv[1] = c & 2 ? .01f : .90f, v[i].shade = 112;
        for (k = 0; k < 3; k++) v[i].normal[2 - k] = (uint8_t)(no[k] * 127.5f + 127.5f), v[i].light[k] = 30;
    }
    return 6;
}
#define WOODS 5200
int n2valley_add(const wr2_scenery *s, n2sea *o)
{
    float *low = NULL, *y = NULL, turned = 0, side = 0, gx[NX], gz[NZ]; wr2_vertex *v = NULL; int *m = NULL; int i, j, k, l, stone = -1, wood = -1, trees = 0, n = 0, ok = 0;
    if (s->game != 2 || !strstr(s->name, "Austria1") || s->npolys < 1) return 0;
    for (i = 0; i < s->nmats && stone < 0; i++) if (s->mat[i].tex[0] < s->ntex && !strcmp(s->tex[s->mat[i].tex[0]], "BERG1") && (s->mat[i].mode & 0xf0) < 208) stone = i;
    for (i = 0; i < s->nmats && wood < 0; i++) if (s->mat[i].tex[0] < s->ntex && !strcmp(s->tex[s->mat[i].tex[0]], "TANNE") && (s->mat[i].mode & 0xf0) == 208) wood = i;
    if (stone < 0 || !(low = malloc(MW * MH * sizeof *low)) || !(y = malloc(NX * NZ * sizeof *y)) || !(v = malloc((6 * (size_t)NX * NZ + o->nsea + 6 * WOODS) * sizeof *v)) || !(m = malloc(2 * NX * NZ * sizeof *m))) goto done;
    for (i = 0; i < MW * MH; i++) low[i] = 1e6f;
    for (i = 0; i < s->nparts && !side; i++) if (s->mat[s->part[i].mat].tex[0] < s->ntex && !strcmp(s->tex[s->mat[s->part[i].mat].tex[0]], "BETON")) for (j = s->part[i].poly; j < s->part[i].poly + s->part[i].npoly && j < s->npolys && !side; j++) {      /* the dam, all of concrete; on the mirrored ways x is turned round */
        const float *p = s->vert[s->index[3 * j]].pos;
        if (p[2] > -6750 && p[2] < -5560 && fabsf(p[0]) > 1250 && fabsf(p[0]) < 1580) side = p[0] > 0 ? 1.f : -1.f;
    }
    if (!side) goto done;
    for (i = 0; i < s->nparts; i++) for (j = s->part[i].poly; j < s->part[i].poly + s->part[i].npoly && j < s->npolys; j++) {
        float p[3][3], a[3], b[3], no[3], lx, hx, lz, hz, ly;
        if ((s->mat[s->part[i].mat].mode & 0xf0) >= 208) continue;
        for (k = 0; k < 3; k++) memcpy(p[k], s->vert[s->index[3 * j + k]].pos, 12), p[k][0] *= side;
        for (k = 0; k < 3; k++) a[k] = p[1][k] - p[0][k], b[k] = p[2][k] - p[0][k];
        no[0] = a[1] * b[2] - a[2] * b[1], no[1] = a[2] * b[0] - a[0] * b[2], no[2] = a[0] * b[1] - a[1] * b[0];
        if (fabsf(no[1]) < .15f * sqrtf(no[0] * no[0] + no[1] * no[1] + no[2] * no[2]) + 1e-3f) continue;
        turned += no[1] > 0 ? 1.f : -1.f;
        lx = fminf(p[0][0], fminf(p[1][0], p[2][0])), hx = fmaxf(p[0][0], fmaxf(p[1][0], p[2][0])), lz = fminf(p[0][2], fminf(p[1][2], p[2][2])), hz = fmaxf(p[0][2], fmaxf(p[1][2], p[2][2])), ly = fminf(p[0][1], fminf(p[1][1], p[2][1]));
        lx = limit((lx - FROM_X) / CELL, -1, MW), hx = limit((hx - FROM_X) / CELL, -1, MW), lz = limit((lz - FROM_Z) / CELL, -1, MH), hz = limit((hz - FROM_Z) / CELL, -1, MH);
        for (l = (int)floorf(lz); l <= (int)floorf(hz); l++) for (k = (int)floorf(lx); k <= (int)floorf(hx); k++) if (k >= 0 && l >= 0 && k < MW && l < MH && ly - 14 < low[l * MW + k]) low[l * MW + k] = ly - 14;
    }
    for (n = 0; n < 2; n++) {                            /* how high it may be: there and back over the map */
        for (l = 0; l < MH; l++) for (k = 0; k < MW; k++) { float *q = &low[l * MW + k]; if (k) *q = fminf(*q, q[-1] + STEEP * CELL); if (l) *q = fminf(*q, q[-MW] + STEEP * CELL); if (k && l) *q = fminf(*q, q[-MW - 1] + STEEP * CELL * 1.41f); if (l && k < MW - 1) *q = fminf(*q, q[-MW + 1] + STEEP * CELL * 1.41f); }
        for (l = MH - 1; l >= 0; l--) for (k = MW - 1; k >= 0; k--) { float *q = &low[l * MW + k]; if (k < MW - 1) *q = fminf(*q, q[1] + STEEP * CELL); if (l < MH - 1) *q = fminf(*q, q[MW] + STEEP * CELL); if (k < MW - 1 && l < MH - 1) *q = fminf(*q, q[MW + 1] + STEEP * CELL * 1.41f); if (k && l < MH - 1) *q = fminf(*q, q[MW - 1] + STEEP * CELL * 1.41f); }
    }
    for (i = 0; i < NX; i++) gx[i] = DAM_X - 60 + 34 * i + 1.05f * i * i;                                       /* fine near the dam, coarse far away */
    for (j = 0; j < NZ; j++) gz[j] = -10650 + 8000.f * j / (NZ - 1);
    for (j = 0; j < NZ; j++) for (i = 0; i < NX; i++) {
        const float a = (gx[i] - FROM_X) / CELL - .5f, b = (gz[j] - FROM_Z) / CELL - .5f; float most = 1e6f;
        if (a > 0 && b > 0 && a < MW - 1 && b < MH - 1) for (k = 0; k < 4; k++) most = fminf(most, low[((int)b + (k >> 1)) * MW + (int)a + (k & 1)]);
        y[j * NX + i] = fminf(height(gx[i], gz[j]), most);
    }
    for (n = 0, j = 0; j + 1 < NZ; j++) for (i = 0; i + 1 < NX; i++) {
        static const int as[2][6][2] = {{{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}}, {{0, 0}, {1, 1}, {1, 0}, {0, 0}, {0, 1}, {1, 1}}};
        m[n / 3] = m[n / 3 + 1] = stone;
        for (k = 0; k < 6; k++) {                        /* the cross of these is up when turned is less than 0 */
            const int a = i + as[turned > 0][k][0], b = j + as[turned > 0][k][1], l_ = a ? a - 1 : a, r = a < NX - 1 ? a + 1 : a, d = b ? b - 1 : b, u = b < NZ - 1 ? b + 1 : b; wr2_vertex *q = &v[n++];
            float no[3] = {-(y[b * NX + r] - y[b * NX + l_]) / (gx[r] - gx[l_]), 1, -(y[u * NX + a] - y[d * NX + a]) / (gz[u] - gz[d])}; const float len = sqrtf(no[0] * no[0] + 1 + no[2] * no[2]), h = y[b * NX + a];
            memset(q, 0, sizeof *q), q->pos[0] = gx[a], q->pos[1] = h, q->pos[2] = gz[b], q->shade = 112;
            q->uv[0] = (gx[a] + .45f * h) / 430 + .5f * noise(gx[a] * .0019f, gz[b] * .0019f), q->uv[1] = (gz[b] - .6f * h) / 430 + .5f * noise(gx[a] * .0017f + 40, gz[b] * .0017f);
            for (l = 0; l < 3; l++) q->normal[2 - l] = (uint8_t)(no[l] / len * 127.5f + 127.5f), q->light[l] = 34;
        }
    }
    if (o->nsea) memcpy(v + n, o->vert, o->nsea * sizeof *v);
    #define HERE(X, Z, out) { int a_ = 0, b_; float f_, g_; while (a_ < NX - 2 && gx[a_ + 1] < (X)) a_++; b_ = (int)limit(((Z) - gz[0]) / (gz[1] - gz[0]), 0, NZ - 2), f_ = limit(((X) - gx[a_]) / (gx[a_ + 1] - gx[a_]), 0, 1), g_ = limit(((Z) - gz[b_]) / (gz[1] - gz[0]), 0, 1); \
        out = (y[b_ * NX + a_] * (1 - f_) + y[b_ * NX + a_ + 1] * f_) * (1 - g_) + (y[(b_ + 1) * NX + a_] * (1 - f_) + y[(b_ + 1) * NX + a_ + 1] * f_) * g_; }
    for (j = 0; wood >= 0 && j < 108; j++) for (i = 0; i < 86 && trees < WOODS; i++) {
        float x = DAM_X + 560 + 46 * i + .30f * i * i + 40 * spot(i, j + 900), z = -9700 + 66 * (j + .8f * spot(i + 500, j)), h, e, f, a[3], b[3], l, some = noise(x * .0017f + 9, z * .0017f) * .8f + noise(x * .008f, z * .008f + 60) * .2f;
        HERE(x, z, h) HERE(x + 40, z, e) HERE(x, z + 40, f)
        e = (e - h) / 40, f = (f - h) / 40, l = hypotf(e, f);
        if (h < 60 + 40 * some || h > 820 + 300 * some || l > 1.25f || some < .50f - .14f * smooth(.12f, .4f, l) || fabsf(z - DAM_Z - 420 * sinf((x - DAM_X) * .00085f) * smooth(500, 2200, x - DAM_X)) < 330 + 200 * some - .05f * (x - DAM_X)) continue;
        if (l < .03f) e = 1, f = 0, l = 1;
        a[0] = x - f / l * 52, a[2] = z + e / l * 52, b[0] = x + f / l * 52, b[2] = z - e / l * 52;
        HERE(a[0], a[2], a[1]) HERE(b[0], b[2], b[1])
        a[1] -= 13, b[1] -= 13, trees += row(v + n + o->nsea + 6 * trees, a, b, 84 + 34 * spot(i, j), (float)(int)(4 * spot(j, i)) * .25f, turned) / 6;
    }
    for (i = 0; i < n + o->nsea + 6 * trees && side < 0; i++) if (i < n || i >= n + o->nsea) v[i].pos[0] *= -1, v[i].normal[2] = (uint8_t)(255 - v[i].normal[2]);      /* reckoned as if the dam lay on the right */
    free(o->vert), free(o->mat), o->vert = v, o->mat = m, o->nrock = n, o->nwood = 6 * trees, o->wood = wood, v = NULL, m = NULL, ok = 1;
done:
    free(low), free(y), free(v), free(m);
    return ok;
}
