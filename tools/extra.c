/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks the reader of the track objects and movers (src/wr2extra.c) against every scenery of the game:
 * gcc -Isrc tools/extra.c src/wr2extra.c src/wr2.c -lm && ./a.out <game folder>. Ends with 1 if something does not hold. */
#define _DEFAULT_SOURCE
#include "wr2extra.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_folder(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_folder(p) mkdir(p, 0700)
#endif

static const char *const names[] = {"Egypten", "HHeimRing", "Hawaii", "Italien", "Miami", "Testcenter"};
static int wrong;
static void holds(int ok, int line, const char *what) { if (!ok && wrong++ < 20) printf("  does not hold, line %d: %s\n", line, what); }
#define HOLDS(x) holds((x) != 0, __LINE__, #x)

static int there(const char *path) { FILE *f = fopen(path, "rb"); if (f) fclose(f); return f != NULL; }
static int by_value(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static float part(float *v, int n, float at) { if (!n) return 0; qsort(v, n, sizeof *v, by_value); return v[(int)((n - 1) * at)]; }

static int orthonormal(const float *m)
{
    int i, j; float d;
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) { d = m[3 * i] * m[3 * j] + m[3 * i + 1] * m[3 * j + 1] + m[3 * i + 2] * m[3 * j + 2]; if (fabsf(d - (i == j)) > 1e-3f) return 0; }
    return m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]) > 0;
}

/* a shared thing is in the file of just those layouts its bits name */
typedef struct { float pos[3]; int kind; unsigned said, seen; } shared;
static shared many[20000]; static int nmany;

static void tracks(const wr2_scenery *s, int w)
{
    static float far[40000], high[40000]; int t, i, k, files = 0, things = 0, own = 0, nfar = 0, nhigh = 0, upright = 0, angled = 0, left = 0, lacking = 0, kinds = 0; char path[600];
    static uint8_t used[4096];
    memset(used, 0, sizeof used), nmany = 0;
    for (t = 1; t <= 32; t++) {
        int n, nn, size = 0; uint8_t *b; wr2_track_object *o = wr2_load_track_objects(s, w, t, &n); wr2_node *node = wr2_load_track(s, w, t, &nn);
        snprintf(path, sizeof path, "%s/V%d/Tracks/%s_%02d.tob", s->folder, w, s->name, t);
        if ((b = wr2_load_file(path, &size))) free(b), HOLDS(o != NULL), left += size - 16 - 112 * n, files++;
        for (i = 0; i < n; i++) {
            const wr2_object *g = &o[i].o; float y, up[3], best = 1e18f;
            HOLDS(orthonormal(g->m));
            if (g->m[4] > .999f) upright++, angled += fabsf(cosf(g->angle) - g->m[0]) < 2e-3f && fabsf(sinf(g->angle) - g->m[2]) < 2e-3f;
            HOLDS(o[i].own == -2 || (o[i].own >= 0 && o[i].own % 16 == (t - 1) % 16));
            if (o[i].own == -2) HOLDS(o[i].layouts >> (t - 1) % 16 & 1);
            else HOLDS(o[i].layouts == 0 || o[i].layouts == 1u << o[i].own);
            own += o[i].own >= 0, used[g->kind & 4095] = 1;
            for (k = 0; k < nn; k++) { const float x = node[k].pos[0] - g->pos[0], z = node[k].pos[2] - g->pos[2], d = x * x + z * z; if (d < best) best = d; }
            if (nn && nfar < 40000) far[nfar++] = sqrtf(best) / 10;
            if (w == 1 && wr2_ground(s, g->pos, &y, up) && nhigh < 40000) high[nhigh++] = (g->pos[1] - y) / 10;
            if (o[i].own == -2) {
                for (k = 0; k < nmany; k++) if (many[k].kind == g->kind && !memcmp(many[k].pos, g->pos, 12)) break;
                if (k < 20000) { if (k == nmany) memcpy(many[k].pos, g->pos, 12), many[k].kind = g->kind, many[k].said = o[i].layouts, many[k].seen = 0, nmany++; HOLDS(many[k].said == o[i].layouts); many[k].seen |= 1u << (t - 1) % 16; }
            }
        }
        things += n, free(o), free(node);
    }
    for (k = 0; k < nmany; k++) HOLDS(many[k].seen == many[k].said);
    for (k = 0; k < s->nkinds && k < 4096; k++) if (used[k]) { wr2_mesh m; kinds++; if (wr2_load_object(s, k, &m)) wr2_free_mesh(&m); else lacking++; }
    if (!files) { printf("  tracks: no .tob\n"); return; }
    printf("  tracks: %d files, %d things (%d of one layout, %d shared places), %d bytes left; %d kinds, %d without model\n", files, things, own, nmany, left, kinds, lacking);
    printf("    upright %d, of these the angle fits %d; to the nearest node m: median %.1f, 95 %% %.1f, most %.1f; over the ground m: 5 %% %.2f, median %.2f, 95 %% %.2f (%d over ground, first weather only)\n",
           upright, angled, part(far, nfar, .5f), part(far, nfar, .95f), part(far, nfar, 1), part(high, nhigh, .05f), part(high, nhigh, .5f), part(high, nhigh, .95f), nhigh);
    HOLDS(left == 0);
}

static void movers(const wr2_scenery *s, int w, const char *game)
{
    int n, i, j, size = 0, points = 0, lacking = 0, silent = 0, nosound = 0, count[5] = {0}, nlow = 0; static float low[2000]; char path[700]; uint8_t *b; wr2_mover *m = wr2_load_movers(s, w, &n);
    snprintf(path, sizeof path, "%s/V%d/%s.sni", s->folder, w, s->name);
    if ((b = wr2_load_file(path, &size))) free(b);
    HOLDS(m != NULL);
    for (i = 0; i < n; i++) {
        wr2_mesh mesh; float p[3], q[3], v;
        points += m[i].npoints, count[m[i].how]++;
        if (wr2_load_object(s, m[i].kind, &mesh)) wr2_free_mesh(&mesh); else lacking++;
        snprintf(path, sizeof path, "%s/Sounds/%s.wav", game, m[i].sound);
        if (!m[i].sound[0]) silent++; else nosound += !there(path);
        for (j = 0; j < m[i].npoints; j++) {
            wr2_mover_at(&m[i], (float)j, p, &v, NULL), HOLDS(fabsf(p[0] - m[i].point[j].pos[0]) + fabsf(p[1] - m[i].point[j].pos[1]) + fabsf(p[2] - m[i].point[j].pos[2]) < .1f && v == m[i].point[j].speed);
            wr2_mover_at(&m[i], j + .999f, p, NULL, NULL), wr2_mover_at(&m[i], (float)(j + 1), q, NULL, NULL), HOLDS(hypotf(p[0] - q[0], p[2] - q[2]) < 100);
        }
        if (w == 1 && m[i].how == WR2_LEVEL) for (j = 0; j < 20 * m[i].npoints; j++) { float y, up[3]; wr2_mover_at(&m[i], j / 20.f, p, NULL, NULL); if (wr2_ground(s, p, &y, up) && nlow < 2000) low[nlow++] = (p[1] - y) / 10; }
    }
    printf("  movers: %d (level %d, flying %d, spinning %d, hovering %d), %d points, %d bytes left; without model %d, silent %d, sound file lacking %d\n",
           n, count[0], count[2], count[3], count[4], points, n ? size - 16 - 48 * n - 20 * points : size, lacking, silent, nosound);
    if (nlow) printf("    level ones over the ground m: 5 %% %.1f, median %.1f, 95 %% %.1f (%d places)\n", part(low, nlow, .05f), part(low, nlow, .5f), part(low, nlow, .95f), nlow);
    wr2_free_movers(m, n);
}

/* the readers get a copy that is cut short or has bits turned over; run with sanitizers */
static void damaged(const wr2_scenery *s, int w, int track, const char *file, const char *copy)
{
    int size, round, i, n, taken = 0; uint8_t *b = wr2_load_file(file, &size), *d;
    if (!b) return;
    d = malloc(size);
    for (round = 0; round < 600; round++) {
        FILE *f = fopen(copy, "wb"); int len = size;
        if (!f) { HOLDS(f != NULL); break; }
        memcpy(d, b, size);
        if (round < 200) len = round < 100 ? round % (size + 1) : rand() % (size + 1);
        else for (i = 0; i <= round % 8; i++) { const int at = rand() % (round & 1 || size < 64 ? size : 64); if (round % 5) d[at] ^= 1 << rand() % 8; else d[at] = 0xff; }
        fwrite(d, 1, len, f), fclose(f);
        if (track) { wr2_track_object *o = wr2_load_track_objects(s, w, track, &n); taken += o != NULL; for (i = 0; i < n; i++) HOLDS(o[i].o.kind >= 0 && o[i].o.kind < s->nkinds); free(o); }
        else {
            wr2_mover *m = wr2_load_movers(s, w, &n); float p[3];
            taken += m != NULL;
            for (i = 0; i < n; i++) wr2_mover_at(&m[i], (float)m[i].npoints - .5f, p, NULL, NULL), wr2_mover_at(&m[i], -1e30f, p, NULL, NULL), wr2_mover_at(&m[i], NAN, p, NULL, NULL);
            wr2_free_movers(m, n);
        }
    }
    printf("  damaged %s: 600 copies, %d still taken\n", track ? ".tob" : ".sni", taken);
    free(d), free(b);
}

int main(int argc, char **argv)
{
    static wr2_scenery s, fake; int i, w; char why[300], file[700], copy[700], tmp[200];
    if (argc < 2) return puts("extra <game folder> [scenery]"), 2;
    snprintf(tmp, sizeof tmp, "%s", getenv("TMPDIR") ? getenv("TMPDIR") : ".");
    for (i = 0; i < 6; i++) for (w = 1; w <= 3; w++) {
        if (argc > 2 && strcmp(argv[2], names[i])) continue;
        if (!wr2_load_scenery(argv[1], names[i], w, &s, why, sizeof why)) { printf("%s V%d: %s\n", names[i], w, why), wrong++; continue; }
        printf("%s V%d\n", names[i], w);
        tracks(&s, w), movers(&s, w, argv[1]);
        if (w == 1) {
            fake = s;
            snprintf(fake.folder, sizeof fake.folder, "%s/extra_damaged", tmp), make_folder(fake.folder);
            snprintf(copy, sizeof copy, "%s/V1", fake.folder), make_folder(copy);
            snprintf(copy, sizeof copy, "%s/V1/Tracks", fake.folder), make_folder(copy);
            snprintf(file, sizeof file, "%s/V1/%s.sni", s.folder, s.name), snprintf(copy, sizeof copy, "%s/V1/%s.sni", fake.folder, s.name);
            damaged(&fake, 1, 0, file, copy), remove(copy);
            snprintf(file, sizeof file, "%s/V1/Tracks/%s_01.tob", s.folder, s.name), snprintf(copy, sizeof copy, "%s/V1/Tracks/%s_01.tob", fake.folder, s.name);
            damaged(&fake, 1, 1, file, copy), remove(copy);
        }
        fflush(stdout);
        /* what the scenery took is left to the end of the program: src/wr2.c has no call to free it */
    }
    printf("%d things do not hold\n", wrong);
    return wrong != 0;
}
