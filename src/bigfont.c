/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see bigfont.h. File: "FCEV", letters, corners, triangles; then for each letter from the space on its first corner, first triangle, how many of both (u16),
 * the space before it, its width, the space behind it (float, 1 = the size of the letters); the corners (x to the right, y down, 0 = the line); the triangles (three u16, counted through the file) */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "bigfont.h"

#define EM 640                                           /* the original shows them up to 262 lines high of 600 */
#define WIDE 512
#define BASE 520                                         /* the line in a cell */
#define ROWS ((BIGFONT_SIGNS + 3) / 4)
static const char g_sign[BIGFONT_SIGNS + 1] = "0123456789GO!";

static float number(const uint8_t *b) { float f; memcpy(&f, b, 4); return f; }
static int word(const uint8_t *b) { return b[0] | b[1] << 8; }
/* adds how much of each pixel the triangle covers: exact along a line, eight lines to a pixel; neighbours so add up to a whole */
static void fill(float *to, const float p[3][2])
{
    int y, x, i; float lo = fminf(p[0][1], fminf(p[1][1], p[2][1])), hi = fmaxf(p[0][1], fmaxf(p[1][1], p[2][1]));
    for (y = (int)fmaxf(0, floorf(lo * 8)); y < EM * 8 && y < hi * 8; y++) {
        const float at = (y + .5f) / 8; float a = 1e9f, b = -1e9f;
        for (i = 0; i < 3; i++) {
            const float *u = p[i], *v = p[(i + 1) % 3]; float cut;
            if ((u[1] <= at) == (v[1] <= at)) continue;
            cut = u[0] + (v[0] - u[0]) * (at - u[1]) / (v[1] - u[1]), a = fminf(a, cut), b = fmaxf(b, cut);
        }
        a = fmaxf(a, 0), b = fminf(b, WIDE);
        for (x = (int)a; x < WIDE && x < b; x++) { const float part = fminf(b, x + 1.f) - fmaxf(a, (float)x); if (part > 0) to[y / 8 * WIDE + x] += part / 8; }
    }
}
int bigfont_load(const char *path, bigfont *f, wr2_picture *p)
{
    int n, letters, corners, faces, i, k, j, x, y; uint8_t *b = wr2_load_file(path, &n), *d = NULL; float *cell = NULL; const uint8_t *corner, *face;
    memset(f, 0, sizeof *f), memset(p, 0, sizeof *p);
    if (!b) return 0;
    if (n < 16 || memcmp(b, "FCEV", 4)) goto bad;
    letters = word(b + 4), corners = word(b + 8), faces = word(b + 12);
    if (b[6] | b[7] | b[10] | b[11] | b[14] | b[15] || letters < 96 || n < 16 + 20 * letters + 8 * corners + 6 * faces) goto bad;
    corner = b + 16 + 20 * letters, face = corner + 8 * corners;
    d = calloc(4 * WIDE * EM, 4 * ROWS), cell = malloc(WIDE * EM * sizeof *cell);
    if (!d || !cell) goto bad;
    for (i = 0; i < BIGFONT_SIGNS; i++) {
        const uint8_t *g = b + 16 + 20 * (g_sign[i] - 32); const int first = word(g + 2), count = word(g + 6); const float left = number(g + 8), wide = number(g + 12), right = number(g + 16);
        if (first + count > faces || !(fabsf(left) < 1) || !(wide > 0 && wide < .78f) || !(fabsf(right) < 1)) goto bad;
        memset(cell, 0, WIDE * EM * sizeof *cell);
        for (k = 0; k < count; k++) {
            float t[3][2];
            for (j = 0; j < 3; j++) {
                const int c = word(face + 6 * (first + k) + 2 * j);
                if (c >= corners) goto bad;
                t[j][0] = number(corner + 8 * c) * EM + 4 - left * EM, t[j][1] = number(corner + 8 * c + 4) * EM + BASE;
                if (!(fabsf(t[j][0]) < 4096) || !(fabsf(t[j][1]) < 4096)) goto bad;
            }
            fill(cell, t);
        }
        for (y = 0; y < EM; y++) for (x = 0; x < WIDE; x++) {
            uint8_t *q = d + ((i / 4 * EM + y) * 4 * WIDE + i % 4 * WIDE + x) * 4;
            q[0] = q[1] = q[2] = 255, q[3] = (uint8_t)(fminf(cell[y * WIDE + x], 1) * 255 + .5f);
        }
        f->left[i] = left, f->step[i] = left + wide + right;
    }
    free(cell), free(b), p->w = 4 * WIDE, p->h = ROWS * EM, p->kind = 4, p->levels = 1, p->data[0] = d, p->size[0] = p->w * p->h * 4;
    return 1;
bad:
    free(cell), free(d), free(b); return 0;
}
int bigfont_sign(const bigfont *f, int c, bigfont_cut *q)
{
    const char *at = c ? strchr(g_sign, c) : NULL; const int i = at ? (int)(at - g_sign) : -1;
    if (i < 0) return 0;
    q->x = f->left[i] - 4.f / EM, q->y = -(float)BASE / EM, q->w = (float)WIDE / EM, q->h = 1, q->step = f->step[i];
    q->u0 = i % 4 / 4.f, q->v0 = i / 4 / (float)ROWS, q->u1 = q->u0 + .25f, q->v1 = q->v0 + 1.f / ROWS;
    return 1;
}
