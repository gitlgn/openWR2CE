/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - checks src/n2track.c on every track of a N.I.C.E. 2 folder: normal, reversed, mirrored.
 * cc -Isrc -o n2track tools/n2track.c src/n2track.c src/alps4.c src/wr2.c -lm
 * n2track <game folder> [first [count]]           all tracks, or so many of the list from one on
 * n2track <game folder> fuzz <level> <rounds>     with files cut short and bits flipped (build with -fsanitize=address,undefined) */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "alps4.h"
#include "n2track.h"

static int by_value(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }

/* is there a face under a place, -30 .. +10 dm from it; every face is asked */
static int has_ground(const wr2_scenery *s, const float *p)
{
    int i;
    for (i = 0; i < s->npolys; i++) {
        const float *a = s->vert[s->index[3 * i]].pos, *b = s->vert[s->index[3 * i + 1]].pos, *c = s->vert[s->index[3 * i + 2]].pos; float ux, uz, vx, vz, det, u, v, y;
        if ((a[0] < p[0] - .1f && b[0] < p[0] - .1f && c[0] < p[0] - .1f) || (a[0] > p[0] + .1f && b[0] > p[0] + .1f && c[0] > p[0] + .1f)) continue;
        ux = b[0] - a[0], uz = b[2] - a[2], vx = c[0] - a[0], vz = c[2] - a[2], det = ux * vz - uz * vx;
        if (fabsf(det) < 1e-3f) continue;
        u = ((p[0] - a[0]) * vz - (p[2] - a[2]) * vx) / det, v = (ux * (p[2] - a[2]) - uz * (p[0] - a[0])) / det;
        if (u < -.002f || v < -.002f || u + v > 1.004f) continue;
        y = a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1]);
        if (y >= p[1] - 30 && y <= p[1] + 10) return 1;
    }
    return 0;
}
/* indices, counts: what a user of the scenery relies on */
static int ranges(const wr2_scenery *s)
{
    int i, k, n = 0;
    if (s->nverts < 0 || s->npolys < 0 || s->nparts < 0 || s->nmats < 0 || s->nobjs < 0) return 0;
    for (i = 0; i < 3 * s->npolys; i++) if (s->index[i] >= (uint32_t)s->nverts) return 0;
    for (i = 0; i < s->nparts; i++) { if (s->part[i].mat < 0 || s->part[i].mat >= s->nmats || s->part[i].poly != n || s->part[i].npoly < 0) return 0; n += s->part[i].npoly; }
    if (n != s->npolys) return 0;
    for (i = 0; i < s->nmats; i++) for (k = 0; k < 3; k++) if (s->mat[i].tex[k] >= s->ntex) return 0;
    for (i = 0; i < 256; i++) if (s->surface_of[i] >= s->nsurfaces) return 0;
    for (i = 0; i < s->nobjs; i++) if (s->obj[i].kind < 0 || s->obj[i].kind >= s->nkinds) return 0;
    return 1;
}
static int mesh_ranges(const wr2_mesh *m)
{
    int i;
    for (i = 0; i < m->nindex; i++) if (m->index[i] >= (uint32_t)m->nverts) return 0;
    for (i = 0; i < m->nparts; i++) if (m->part[i].first < 0 || m->part[i].count < 0 || m->part[i].first + m->part[i].count > m->nindex) return 0;
    return 1;
}
/* every picture and mesh of a loaded track: how many are not there; -1 = a bad index */
static int fetch(const wr2_scenery *s, int *npictures, int *nmeshes, int *ntris)
{
    int i, k, missing = 0; char (*seen)[66] = calloc(4096, sizeof *seen); int nseen = 0;
    *npictures = *nmeshes = *ntris = 0;
    for (i = 0; i < s->ntex; i++) { wr2_picture p; if (n2track_picture(s, i, &p)) ++*npictures; else missing++, printf("  no picture %s\n", s->tex[i]); wr2_free_picture(&p); }
    for (i = 0; i < s->nkinds; i++) {
        wr2_mesh m;
        if (!n2track_object(s, i, &m)) { missing++, printf("  no mesh %s\n", s->kind[i]); continue; }
        ++*nmeshes, *ntris += m.nindex / 3;
        if (!mesh_ranges(&m)) { wr2_free_mesh(&m), free(seen); return -1; }
        for (k = 0; k < m.nparts; k++) if (m.part[k].tex[0]) {
            char key[66]; int j; wr2_picture p;
            snprintf(key, sizeof key, "%s|%d", m.part[k].tex, m.part[k].cut);
            for (j = 0; j < nseen && strcmp(seen[j], key); j++) ;
            if (j < nseen || nseen == 4096) continue;
            strcpy(seen[nseen++], key);
            if (n2track_object_picture(s, m.part[k].tex, m.part[k].cut, &p)) ++*npictures; else missing++, printf("  no picture %s of %s\n", m.part[k].tex, s->kind[i]);
            wr2_free_picture(&p);
        }
        wr2_free_mesh(&m);
    }
    free(seen);
    return missing;
}

/* faces: wound the way their normals say (as in the sceneries of World Racing 2), those under the road seen from above, walls with their
 * pictures the right way up (v grows downwards), how many have holes */
static void shapes(const wr2_scenery *s)
{
    long with = 0, against = 0, upright = 0, hanging = 0, holes = 0, down = 0; int i, k, p;
    for (p = 0; p < s->nparts; p++) for (i = s->part[p].poly; i < s->part[p].poly + s->part[p].npoly; i++) {
        const wr2_vertex *v[3]; float u[3], w[3], n[3], m[3], d, dy, dv;
        for (k = 0; k < 3; k++) v[k] = &s->vert[s->index[3 * i + k]];
        for (k = 0; k < 3; k++) u[k] = v[1]->pos[k] - v[0]->pos[k], w[k] = v[2]->pos[k] - v[0]->pos[k], m[k] = (v[0]->normal[2 - k] + v[1]->normal[2 - k] + v[2]->normal[2 - k]) / 382.5f - 1;
        n[0] = u[1] * w[2] - u[2] * w[1], n[1] = u[2] * w[0] - u[0] * w[2], n[2] = u[0] * w[1] - u[1] * w[0];
        d = n[0] * m[0] + n[1] * m[1] + n[2] * m[2];
        if (d > 0) with++; else if (d < 0) against++;
        if (s->mat[s->part[p].mat].mode == 208) holes++;
        if (fabsf(m[1]) > .9f && s->tex[s->mat[s->part[p].mat].tex[0]][0] != '#') down += m[1] < 0;
        if (fabsf(m[1]) < .2f) {                         /* a wall: which way v runs with the height */
            for (k = 1; k < 3; k++) {
                dy = v[k]->pos[1] - v[0]->pos[1], dv = v[k]->uv[1] - v[0]->uv[1];
                if (fabsf(dy) > 5 && fabsf(dv) > .1f) { if (dy * dv < 0) upright++; else hanging++; }
            }
        }
    }
    printf("           wound along the normal %.2f %%, walls with v downwards %.0f %%, faces with holes %ld, faces that look down %ld\n",
           100.0 * with / (with + against + 1e-9), 100.0 * upright / (upright + hanging + 1e-9), holes, down);
}
/* the surfaces against TXExtra.txt: grip^2 = theirs (the 5th number) */
static int grips(const char *game, const n2track_entry *e, const wr2_scenery *s)
{
    char path[200]; size_t n; char *b, *l; int wrong = 0, i;
    snprintf(path, sizeof path, "%s/TXExtra.txt", e->folder);
    if (!(b = (char *)n2track_read(game, path, &n))) return -1;
    for (i = 0; i < n; i++) if (b[i] == '"') b[i] = ' ';
    for (l = strtok(b, "\r\n"); l; l = strtok(NULL, "\r\n")) {
        char name[32] = ""; float v[6] = {0, 6, 2.2f, 0, 1, 0}; int j;
        if (sscanf(l, " %31[^, ] ,%f,%f,%f,%f,%f,%f", name, v, v + 1, v + 2, v + 3, v + 4, v + 5) < 1 || *name == ';') continue;
        for (j = 1; j < s->nsurfaces; j++) if (!s->surface[j].air && !strcmp(s->surface[j].name, name)) {
            if (v[4] > 0 && v[4] < 4 && fabsf(s->surface[j].grip * s->surface[j].grip - v[4]) > .001f) wrong++;
        }
    }
    free(b);
    return wrong;
}
/* the road the way it is driven, and a mirrored or reversed track against the normal one */
static void ways(const char *game, const n2track_entry *e, const wr2_scenery *s, const wr2_node *t, int n, int reversed, int mirrored)
{
    wr2_scenery f; wr2_node *o; int nf, i, k, back = 0, left = 0, apart = 0, borders = 0, side = 0, m = n - 1; char why[200]; float start = 1e9f;
    for (i = 0; i < m; i++) {
        const float *c = t[i].m; float ahead = 0;
        for (k = 0; k < 3; k++) ahead += c[3 * k + 2] * (t[i + 1].pos[k] - t[i].pos[k]);
        back += ahead <= 0;
        left += c[0] * (c[4] * c[8] - c[5] * c[7]) - c[1] * (c[3] * c[8] - c[5] * c[6]) + c[2] * (c[3] * c[7] - c[4] * c[6]) < 0;
    }
    for (i = 0; i < s->npolys; i++) {                    /* the nearest face with a picture of start or finish, along the road from node 0 */
        const float *a = s->vert[s->index[3 * i]].pos; int p; const char *name = NULL;
        for (p = 0; p < s->nparts; p++) if (i >= s->part[p].poly && i < s->part[p].poly + s->part[p].npoly) name = s->tex[s->mat[s->part[p].mat].tex[0]];
        if (name && (strstr(name, "START") || strstr(name, "start") || strstr(name, "Start"))) start = fminf(start, hypotf(a[0] - t[0].pos[0], a[2] - t[0].pos[2]));
    }
    printf("           sun %.2f %.2f %.2f, haze %.2f %.2f %.2f; grips off %d; road against its frame %d, left handed frames %d, nearest 'start' picture %.0f m", s->sun[0], s->sun[1], s->sun[2],
           s->sky[0].fog[0], s->sky[0].fog[1], s->sky[0].fog[2], grips(game, e, s), back, left, start < 1e8f ? start / 10 : -1.f);
    if ((reversed || mirrored) && n2track_load(game, e->level, 0, 0, &f, &o, &nf, NULL, why, sizeof why)) {
        if (nf == n) {
            for (i = 0; i < m; i++) {
                const wr2_node *a = &t[i], *b = &o[reversed ? (m - i) % m : i]; const float x = mirrored ? -b->pos[0] : b->pos[0];
                apart += fabsf(a->pos[0] - x) + fabsf(a->pos[1] - b->pos[1]) + fabsf(a->pos[2] - b->pos[2]) > 1;
                borders += abs(a->left + b->right) > 100 || abs(a->right + b->left) > 100;
                side += reversed ? a->ideal * b->ideal > 400 : fabsf(a->ideal + b->ideal) > 1;  /* to the other side of the road, seen the way one drives */
            }
            printf("; against the normal one: places off %d, borders not swapped %d, ideal line on the wrong side %d, sun x %s", apart, borders, side, (mirrored ? -f.sun[0] : f.sun[0]) == s->sun[0] ? "right" : "WRONG");
        } else printf("; OTHER NUMBER OF NODES");
        n2track_free(&f, o);
    }
    printf("\n");
}

static int one(const char *game, const n2track_entry *e, int reversed, int mirrored)
{
    wr2_scenery s; wr2_node *t; n2track_info info; char why[200]; int n, i, k, bad = 0, split = 0, air = 0, flat = 0, pictures, meshes, mtris, missing, tunnels = 0, plants = 0; float sum = 0, *w, wmin, wmed, wmax, turn = 0, tight = 1e9f;
    if (!n2track_load(game, e->level, reversed, mirrored, &s, &t, &n, &info, why, sizeof why)) { printf("%s: %s\n", e->level, why); return 0; }
    if (!ranges(&s)) { printf("%s: BAD INDEX\n", s.name); return 0; }
    w = malloc((size_t)n * sizeof *w);
    for (i = 0; i < n - 1; i++) {
        const float *a = t[i].pos, *b = t[i + 1].pos, *m = t[i].m; float d = 0;
        for (k = 0; k < 3; k++) d += (b[k] - a[k]) * (b[k] - a[k]);
        sum += sqrtf(d);
        for (k = 0; k < 3; k++) { const float l = sqrtf(m[k] * m[k] + m[3 + k] * m[3 + k] + m[6 + k] * m[6 + k]), x = m[k] * m[(k + 1) % 3] + m[3 + k] * m[3 + (k + 1) % 3] + m[6 + k] * m[6 + (k + 1) % 3]; if (fabsf(l - 1) > .01f || fabsf(x) > .02f) bad++; }
        if (t[i].island) split++; else if (!has_ground(&s, a)) air++;      /* in a split road the middle is wall */
        if (t[i].radius) turn += sqrtf(d) / 10 / t[i].radius, tight = fminf(tight, fabsf(t[i].radius));
        if (t[i + 1].along < t[i].along || t[i].left >= 0 || t[i].right <= 0) bad++;
        w[i] = (t[i].right - t[i].left) / 100.f, tunnels += t[i].tunnel;
    }
    qsort(w, n - 1, sizeof *w, by_value), wmin = w[0], wmed = w[(n - 1) / 2], wmax = w[n - 2], free(w);
    for (i = 0; i < s.nmats; i++) flat += s.tex[s.mat[i].tex[0]][0] == '#';
    for (i = 0; i < s.nobjs; i++) plants += s.prop[s.obj[i].kind][0] == 3;
    missing = fetch(&s, &pictures, &meshes, &mtris);
    printf("%-10s v %6d t %6d mat %3d (flat %2d) tex %3d kinds %2d obj %4d (plants %4d) surf %2d nodes %4d left %d skip %d\n", s.name, s.nverts, s.npolys, s.nmats, flat, s.ntex, s.nkinds, s.nobjs, plants, s.nsurfaces, n, info.left, info.skipped);
    printf("           lap %7.1f m, nodes summed %7.1f, file %7.1f (%d off); turns %+.2f, tightest %.0f m; width %4.1f / %4.1f / %4.1f m; no ground %d, no width %d, bad %d, tunnel %d;\n           pictures %d meshes %d (%d t) missing %d nomesh %d\n", t[n - 1].along / 10, sum / 10, info.file_lap / 10, info.bad_dist, turn / 6.2831853f, tight, wmin, wmed, wmax, air, info.no_width, bad, tunnels, pictures, meshes, mtris, missing, info.no_mesh);
    printf("           split road at %d nodes\n", split);
    shapes(&s), ways(game, e, &s, t, n, reversed, mirrored);
    n2track_free(&s, t);
    return missing >= 0;
}

/* ---- damaged files */
static unsigned g_seed;
static unsigned lot(void) { g_seed = g_seed * 1103515245u + 12345u; return g_seed >> 8; }
static int g_often;
static uint8_t *damaged(const char *game, const char *path, size_t *size)
{
    size_t n, i, m; uint8_t *b = alps4_read(game, path, &n), *o;
    if (!b) return NULL;
    if (lot() % (unsigned)g_often) { *size = n; return b; }
    m = lot() % 3 == 0 && n ? lot() % n : n;             /* cut short */
    if (!(o = malloc(m + 1))) { free(b); return NULL; }
    memcpy(o, b, m), o[m] = 0, free(b);
    if (m == n || lot() % 2) for (i = lot() % 64; m && i; i--) {
        const size_t at = lot() % 2 ? lot() % m : lot() % (m < 64 ? m : 64);     /* half of them into the head */
        o[at] ^= lot() % 4 ? (uint8_t)(1 << lot() % 8) : 0xff;
    }
    *size = m;
    return o;
}

int main(int argc, char **argv)
{
    n2track_entry list[64]; int n, i, way, first = 0, count = 64, ok = 1;
    if (argc < 2) return fprintf(stderr, "n2track <game folder> [first [count] | fuzz <level> <rounds>]\n"), 1;
    setvbuf(stdout, NULL, _IOLBF, 0);
    n2track_read = alps4_read, n = n2track_list(argv[1], list, 64);
    printf("%d tracks in the list\n", n);
    if (argc > 4 && !strcmp(argv[2], "fuzz")) {
        const int rounds = atoi(argv[4]); int loaded = 0;
        n2track_read = damaged;
        for (i = 0; i < rounds; i++) {
            wr2_scenery s; wr2_node *t; char why[200]; int nn, pictures, meshes, mtris;
            g_seed = 7919u * (unsigned)i + 1, g_often = i % 2 ? 40 : 2;
            if (!n2track_load(argv[1], argv[3], i / 2 % 2, i / 4 % 2, &s, &t, &nn, NULL, why, sizeof why)) continue;
            loaded++;
            if (!ranges(&s)) return printf("round %d: BAD INDEX\n", i), 1;
            if (i % 4 == 1 && fetch(&s, &pictures, &meshes, &mtris) < 0) return printf("round %d: BAD INDEX in a mesh\n", i), 1;
            n2track_free(&s, t);
        }
        n2track_forget();
        return printf("%d rounds, %d of them loaded, no fault\n", rounds, loaded), 0;
    }
    if (argc > 2) first = atoi(argv[2]);
    if (argc > 3) count = atoi(argv[3]);
    for (i = first; i < n && i < first + count; i++) for (way = 0; way < 3; way++) ok &= one(argv[1], &list[i], way == 1, way == 2);
    n2track_forget();
    return !(ok && n > 0);
}
