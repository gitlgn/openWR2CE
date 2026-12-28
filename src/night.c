/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - see night.h */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "ground.h"
#include "night.h"

#define PI 3.14159265f
#define SUMMER 15.f                                      /* degrees the sun stands north of the equator */

/* ---- lamps in the mesh. Each rule names a picture and says which of its triangles are the lamp and how they make up one */
enum { ANY, DISC /* flat, 1 to 1.6 m wide */, SMALL /* at most 0.8 m: the board at the test centre wears a picture of the same name */, GLASS /* the panes of a lantern, by their place in the picture */ };
typedef struct { const char *tex; int mode /* of the material, -1 = any */, take, kind; float weld /* dm */, join /* dm */, colour[3], reach, cone, down /* added to the way up */; } rule;
static const rule RULE[] = {
    {"POELLER11", 18, DISC, NIGHT_STREET, 1, 4, {1.f, .72f, .42f}, 300, .2f, -1},       /* the lens under the head of a street lamp */
    {"LATERN01", -1, GLASS, NIGHT_LANTERN, 1, 8, {1.f, .70f, .36f}, 120, -1, -1},
    {"LICHT", -1, ANY, NIGHT_FLOOD, 1, 30, {.92f, .96f, 1.f}, 600, .5f, -.8f},
    {"Ampel", 208, SMALL, NIGHT_SIGN, 1, 8, {1.f, .05f, .02f}, 40, -1, 0},                /* red lamps at the Hockenheimring */
    {"Light", 208, ANY, NIGHT_SIGN, .5f, 4, {1.f, .55f, .18f}, 60, -1, 1},              /* under boards */
    {"dontwalkmap", -1, ANY, NIGHT_SIGN, .5f, 3, {1.f, .30f, .03f}, 30, -1, 0},
};
#define RULES (int)(sizeof RULE / sizeof *RULE)

static int same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) if ((*a | 32) != (*b | 32)) return 0;
    return !*a && !*b;
}
static const char *picture_of(const wr2_scenery *s, int mat) { return s->mat[mat].tex[0] < s->ntex ? s->tex[s->mat[mat].tex[0]] : ""; }

static night_lamp *add(night_lamps *o, int kind, const float *pos)
{
    night_lamp *l; int k;
    if (o->n >= NIGHT_ALL) return NULL;
    l = &o->lamp[o->n++], memset(l, 0, sizeof *l), l->kind = kind, l->object = -1, l->cone = -1;
    for (k = 0; k < 3; k++) l->pos[k] = pos[k];
    l->dir[1] = -1;
    return l;
}
static void unit(float *v, float x, float y, float z)
{
    const float n = sqrtf(x * x + y * y + z * z);
    if (n > 1e-4f) v[0] = x / n, v[1] = y / n, v[2] = z / n; else v[0] = 0, v[1] = -1, v[2] = 0;
}

/* triangles that share a corner are one piece */
typedef struct { int32_t at[3], tri; } corner;
static int by_place(const void *a, const void *b)
{
    const corner *x = a, *y = b; int k;
    for (k = 0; k < 3; k++) if (x->at[k] != y->at[k]) return x->at[k] < y->at[k] ? -1 : 1;
    return (x->tri > y->tri) - (x->tri < y->tri);
}
static int root(int *up, int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }

static int taken(const wr2_scenery *s, const uint32_t *x, int take)
{
    float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f; int i;
    if (take != GLASS) return 1;
    for (i = 0; i < 3; i++) { const float *uv = s->vert[x[i]].uv; u0 = fminf(u0, uv[0]), u1 = fmaxf(u1, uv[0]), v0 = fminf(v0, uv[1]), v1 = fmaxf(v1, uv[1]); }
    return v0 > .2f && v1 > .9f && v1 - v0 > .5f && u1 - u0 > .3f;
}

static int from_mesh(const wr2_scenery *s, const rule *r, night_lamps *o)
{
    const uint32_t **tri = NULL; corner *c = NULL; int *up = NULL; float (*box)[9] = NULL /* lowest, highest, sum of normals */;
    int i, t, k, n = 0, m = 0, first = o->n, *many = NULL, ok = 0;
    for (i = 0; i < s->nparts; i++) if (same(picture_of(s, s->part[i].mat), r->tex) && (r->mode < 0 || s->mat[s->part[i].mat].mode == r->mode)) n += s->part[i].npoly;
    if (!n) return 1;
    if (n > 200000) n = 200000;
    tri = malloc((size_t)n * sizeof *tri), c = malloc((size_t)n * 3 * sizeof *c), up = malloc((size_t)n * sizeof *up), box = malloc((size_t)n * sizeof *box), many = calloc((size_t)o->n + n + 1, sizeof *many);
    if (!tri || !c || !up || !box || !many) goto done;
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i];
        if (!same(picture_of(s, p->mat), r->tex) || (r->mode >= 0 && s->mat[p->mat].mode != r->mode)) continue;
        for (t = 0; t < p->npoly && m < n; t++) if (taken(s, s->index + 3 * (p->poly + t), r->take)) tri[m++] = s->index + 3 * (p->poly + t);
    }
    for (i = 0; i < m; i++) for (up[i] = i, t = 0; t < 3; t++) {
        corner *q = &c[3 * i + t];
        for (k = 0; k < 3; k++) { const float v = s->vert[tri[i][t]].pos[k] / r->weld; q->at[k] = fabsf(v) < 1e8f ? (int32_t)floorf(v + .5f) : 0; }
        q->tri = i;
    }
    qsort(c, (size_t)m * 3, sizeof *c, by_place);
    for (i = 1; i < 3 * m; i++) if (!memcmp(c[i].at, c[i - 1].at, sizeof c[i].at)) up[root(up, c[i].tri)] = root(up, c[i - 1].tri);
    for (i = 0; i < m; i++) for (k = 0; k < 3; k++) box[i][k] = 1e9f, box[i][3 + k] = -1e9f, box[i][6 + k] = 0;
    for (i = 0; i < m; i++) {
        float *b = box[root(up, i)];
        for (t = 0; t < 3; t++) {
            const wr2_vertex *v = &s->vert[tri[i][t]];
            for (k = 0; k < 3; k++) b[k] = fminf(b[k], v->pos[k]), b[3 + k] = fmaxf(b[3 + k], v->pos[k]), b[6 + k] += (v->normal[2 - k] - 127.5f) / 127.5f;
        }
    }
    for (i = 0; i < m; i++) {
        const float *b = box[i]; float mid[3], wide, high; night_lamp *l;
        if (root(up, i) != i) continue;
        for (k = 0; k < 3; k++) mid[k] = (b[k] + b[3 + k]) / 2;
        wide = fmaxf(b[3] - b[0], b[5] - b[2]), high = b[4] - b[1];
        if ((r->take == DISC && !(wide >= 10 && wide <= 16 && high <= 4)) || (r->take == SMALL && !(wide <= 8 && high <= 8))) continue;
        for (t = first; t < o->n; t++) if (hypotf(o->lamp[t].pos[0] - mid[0], o->lamp[t].pos[2] - mid[2]) < r->join && fabsf(o->lamp[t].pos[1] - mid[1]) < r->join) break;
        if (t == o->n) {
            if (!(l = add(o, r->kind, mid))) break;
            memcpy(l->colour, r->colour, 12), l->reach = r->reach, l->cone = r->cone, l->size = fminf(fmaxf(wide, high), 30);
            unit(l->dir, 0, 0, 0);
            if (r->down != -1) { float nx = b[6], ny = b[7], nz = b[8], len = sqrtf(nx * nx + ny * ny + nz * nz); if (r->down == 1 || len < 1e-4f) unit(l->dir, 0, r->down == 1 ? 1.f : -1.f, 0); else unit(l->dir, nx / len, ny / len + r->down, nz / len); }
            many[t] = 1;
        } else {
            l = &o->lamp[t];
            for (k = 0; k < 3; k++) l->pos[k] = (l->pos[k] * many[t] + mid[k]) / (many[t] + 1);
            l->size = fminf(fmaxf(l->size, 2 * hypotf(l->pos[0] - mid[0], l->pos[2] - mid[2])), 30), many[t]++;
        }
    }
    ok = 1;
done:
    free((void *)tri), free(c), free(up), free(box), free(many);
    return ok;
}

/* ---- N.I.C.E. 2: lamps on the roofs of its tunnels, boxes whose under side is the glass, known by its place in the picture; and the street lamps
 * of a town in Canada. The game never lights them */
static const struct { const char *tex; int u0, v0, u1, v1 /* of 256; 0 0 0 0 = the picture is one colour */, street; float much, colour[3]; } LENS[] = {
    {"MOBEL", 148, 98, 156, 100, 0, .9f, {1.f, .70f, .34f}},      /* Corsica: amber in the picture */
    {"ASPHALT", 126, 156, 128, 164, 0, .5f, {1.f, .88f, .70f}}, {"ASPHALT", 126, 238, 128, 246, 0, .5f, {1.f, .88f, .70f}},      /* Austria: white */
    {"ASPHALT", 124, 138, 124, 148, 0, .42f, {1.f, .80f, .42f}},   /* Arizona: yellow */
    {"#efcf", 0, 0, 0, 0, 0, 1, {1.f, .95f, .72f}},             /* Hawaii */
    {"#ff90", 0, 0, 0, 0, 0, 1.2f, {1.f, .93f, .66f}},             /* Canada */
    {"LEINKRAM", 236, 10, 242, 38, 1, 1, {1.f, .74f, .30f}}};
int night_lens(const wr2_scenery *s, int mat, const uint32_t *x)
{
    const float *a = s->vert[x[0]].pos, *b = s->vert[x[1]].pos, *c = s->vert[x[2]].pos; float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}, n[3], e[3], f[3], len; const char *tex; int i, k;
    if (s->game != 2 || night_nice1(s) || mat < 0 || mat >= s->nmats || (s->mat[mat].mode & 0xf0) != 32) return 0;
    for (tex = picture_of(s, mat), i = 0; i < (int)(sizeof LENS / sizeof *LENS); i++) if (same(tex, LENS[i].tex)) break;
    if (i == (int)(sizeof LENS / sizeof *LENS)) return 0;
    for (k = 0; k < 3; k++) e[k] = b[k] - a[k], f[k] = c[k] - a[k];
    n[0] = e[1] * f[2] - e[2] * f[1], n[1] = e[2] * f[0] - e[0] * f[2], n[2] = e[0] * f[1] - e[1] * f[0], len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!(len > 20 && len < 1500) || fabsf(n[1]) < .8f * len) return 0;
    for (k = 0; k < 6; k++) { const float v = s->vert[x[k / 2]].uv[k % 2] * 256; lo[k % 2] = fminf(lo[k % 2], v), hi[k % 2] = fmaxf(hi[k % 2], v); }
    for (; i < (int)(sizeof LENS / sizeof *LENS); i++) if (same(tex, LENS[i].tex)) {
        if (!LENS[i].u1 ? s->vert[x[0]].normal[1] < 100 : fabsf(lo[0] - LENS[i].u0) < 1.2f && fabsf(lo[1] - LENS[i].v0) < 1.2f && fabsf(hi[0] - LENS[i].u1) < 1.2f && fabsf(hi[1] - LENS[i].v1) < 1.2f) return i + 1;
    }
    return 0;
}
const float *night_lens_colour(int lens, int *street) { *street = LENS[lens - 1].street; return LENS[lens - 1].colour; }
static int from_lenses(const wr2_scenery *s, night_lamps *o)
{
    int *many, first = o->n, i, j, k, t, lens;
    if (s->game != 2 || night_nice1(s)) return 1;
    if (!(many = calloc(NIGHT_ALL + 1, sizeof *many))) return 0;
    for (i = 0; i < s->nparts; i++) for (j = s->part[i].poly; j < s->part[i].poly + s->part[i].npoly; j++) if ((lens = night_lens(s, s->part[i].mat, s->index + 3 * j)) && !(night_by_day && LENS[lens - 1].street)) {
        const uint32_t *x = s->index + 3 * j; float mid[3]; night_lamp *l;
        for (k = 0; k < 3; k++) mid[k] = (s->vert[x[0]].pos[k] + s->vert[x[1]].pos[k] + s->vert[x[2]].pos[k]) / 3;
        for (t = first; t < o->n; t++) if (hypotf(o->lamp[t].pos[0] - mid[0], o->lamp[t].pos[2] - mid[2]) < 32 && fabsf(o->lamp[t].pos[1] - mid[1]) < 15) break;       /* two boxes side by side are one light */
        if (t == o->n) {
            if (!(l = add(o, LENS[lens - 1].street ? NIGHT_POST : NIGHT_TUNNEL, mid))) break;
            for (k = 0; k < 3; k++) l->colour[k] = LENS[lens - 1].colour[k] * LENS[lens - 1].much;
            if (LENS[lens - 1].street) l->reach = 420, l->cone = .15f, l->size = 6; else l->reach = 420, l->cone = -.55f, l->size = 14;
        } else for (l = &o->lamp[t], k = 0; k < 3; k++) l->pos[k] = (l->pos[k] * many[t] + mid[k]) / (many[t] + 1);
        many[t]++;
    }
    for (t = first; t < o->n; t++) o->lamp[t].pos[1] -= 3;
    free(many);
    return 1;
}

/* ---- the game's own light data: records of 88 bytes in the .qad, laid out like the lamps of a model (wr2_point). Kind 8 flashes; it sits
 * on the amber glass of the traffic lights. The other kind found, 0, has neither size nor colour and is left out. */
static int i32(const uint8_t *p) { int32_t v; memcpy(&v, p, 4); return v; }
static float f32(const uint8_t *p) { float v; memcpy(&v, p, 4); return v; }
static void from_qad(const wr2_scenery *s, int weather, night_lamps *o)
{
    char path[400]; uint8_t *b; int size = 0, i, k, n, colli, bump; int64_t at;
    snprintf(path, sizeof path, "%s/V%d/%s.qad", s->folder, weather, s->name);
    if (!(b = wr2_load_file(path, &size))) return;
    if (size >= 64) {
        bump = b[26] | b[27] << 8, colli = i32(b + 48), n = b[52] | b[53] << 8;
        at = 64 + 32ll * s->ntex + 32ll * bump + 148ll * s->nkinds + 48ll * s->nblocks + colli + 12ll * s->nparts + 116ll * s->nmats + 100ll * s->nobjs;
        if (colli >= 0 && i32(b + 20) == s->nparts && i32(b + 36) == s->nmats && i32(b + 40) == s->nobjs && at >= 64 && at + 88ll * n <= size) for (i = 0; i < n; i++) {
            const uint8_t *q = b + at + 88ll * i; float pos[3], fwd[3], most; night_lamp *l; int ok = i32(q) == 8;
            for (k = 0; k < 3; k++) pos[k] = f32(q + 72 + 4 * k), fwd[k] = f32(q + 56 + 4 * k), ok &= fabsf(pos[k]) < 1e6f && fabsf(fwd[k]) < 2;
            if (!ok || !(l = add(o, NIGHT_SIGNAL, pos))) continue;
            unit(l->dir, fwd[0], fwd[1], fwd[2]), l->cone = .3f, l->reach = 80;
            for (k = 0; k < 3; k++) l->colour[k] = powf(q[18 - k] / 255.f, 2.2f);
            most = fmaxf(1e-3f, fmaxf(l->colour[0], fmaxf(l->colour[1], l->colour[2])));
            for (k = 0; k < 3; k++) l->colour[k] /= most;
            l->size = f32(q + 4), l->phase = f32(q + 8), l->lit = f32(q + 12);
            if (!(l->size > 0 && l->size < 100)) l->size = 4;
            if (!(fabsf(l->phase) < 1e3f)) l->phase = 0;
            if (!(l->lit > 0 && l->lit <= 1)) l->lit = .5f;
        }
    }
    free(b);
}

/* ---- lamps that are objects */
static const struct { const char *name, *tex /* of the parts that are the lamp */; int kind; float colour[3], reach; } THING[] = {
    {"Klampel1", "AMPEL2.tga", NIGHT_SIGNAL, {1.f, .55f, .1f}, 60},
};
static void from_objects(const wr2_scenery *s, night_lamps *o)
{
    int j, i, k, t, v;
    for (j = 0; j < (int)(sizeof THING / sizeof *THING); j++) for (k = 0; k < s->nkinds; k++) {
        wr2_mesh m; float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        if (!same(s->kind[k], THING[j].name) || !world_object(s, k, &m)) continue;
        for (i = 0; i < m.nparts; i++) if (same(m.part[i].tex, THING[j].tex) && m.part[i].lod <= 0 && m.part[i].first >= 0 && m.part[i].count <= m.nindex - m.part[i].first)
            for (t = m.part[i].first; t < m.part[i].first + m.part[i].count; t++) { const float *p = m.vert[m.index[t]].pos; for (v = 0; v < 3; v++) lo[v] = fminf(lo[v], p[v]), hi[v] = fmaxf(hi[v], p[v]); }
        wr2_free_mesh(&m);
        if (!(hi[0] >= lo[0])) continue;
        for (i = 0; i < s->nobjs; i++) {
            const wr2_object *q = &s->obj[i]; float pos[3]; night_lamp *l; int r;
            if (q->kind != k) continue;
            for (v = 0; v < 3; v++) for (pos[v] = q->pos[v], r = 0; r < 3; r++) pos[v] += q->m[3 * r + v] * (lo[r] + hi[r]) / 2 * q->size;
            if (!(l = add(o, THING[j].kind, pos))) return;
            memcpy(l->colour, THING[j].colour, 12), l->reach = THING[j].reach, l->size = 3, l->lit = .5f, l->object = i;
            memcpy(l->home, q->pos, 12), memcpy(l->upright, q->m + 3, 12);
        }
    }
}

/* ---- the ground under each lamp: the highest flat triangle at least 8 dm below, not one of a lamp */
static int by_x(const void *a, const void *b) { const float x = ((const night_lamp *)a)->pos[0], y = ((const night_lamp *)b)->pos[0]; return (x > y) - (x < y); }
static void find_feet(const wr2_scenery *s, night_lamps *o)
{
    static const char *const own[] = {"POELLER11", "PKMETAL", "LATERN01", "Latern02", "LICHT", "Ampel", "Light", "light1", "dontwalkmap", "MAST", "MAST1", "MAST2", "MAST3"};
    int i, t, k;
    qsort(o->lamp, (size_t)o->n, sizeof *o->lamp, by_x);
    for (i = 0; i < o->n; i++) o->lamp[i].foot = -1e9f;
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[i]; const char *tex = picture_of(s, p->mat);
        for (k = 0; k < (int)(sizeof own / sizeof *own) && !same(tex, own[k]); k++) ;
        if (k < (int)(sizeof own / sizeof *own)) continue;
        for (t = 0; t < p->npoly; t++) {
            const uint32_t *x = s->index + 3 * (p->poly + t); const float *a = s->vert[x[0]].pos, *b = s->vert[x[1]].pos, *c = s->vert[x[2]].pos;
            const float x0 = fminf(a[0], fminf(b[0], c[0])), x1 = fmaxf(a[0], fmaxf(b[0], c[0])), d = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2]);
            const float e1 = b[1] - a[1], e2 = c[1] - a[1], nx = e1 * (c[2] - a[2]) - (b[2] - a[2]) * e2, nz = (b[0] - a[0]) * e2 - e1 * (c[0] - a[0]);
            int lo = 0, hi = o->n;
            if (!(fabsf(d) > 1e-3f) || d * d < .25f * (d * d + nx * nx + nz * nz)) continue;    /* steeper than 60 degrees */
            while (lo < hi) { const int mid = (lo + hi) / 2; if (o->lamp[mid].pos[0] < x0) lo = mid + 1; else hi = mid; }
            for (; lo < o->n && o->lamp[lo].pos[0] <= x1; lo++) {
                night_lamp *l = &o->lamp[lo];
                const float u = ((l->pos[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (l->pos[2] - a[2])) / d, v = ((b[0] - a[0]) * (l->pos[2] - a[2]) - (l->pos[0] - a[0]) * (b[2] - a[2])) / d, h = a[1] + u * e1 + v * e2;
                if (u >= -1e-4f && v >= -1e-4f && u + v <= 1.0001f && h < l->pos[1] - 8 && h > l->foot) l->foot = h;
            }
        }
    }
    for (i = 0; i < o->n; i++) if (o->lamp[i].foot == -1e9f) o->lamp[i].foot = o->lamp[i].pos[1];
}

/* ---- N.I.C.E. 1's cities: their houses have a second picture for the night. Where that is bright, something shines: what lies within one
 * cell of 16 m is one lamp, in the mean colour of its lights and as strong as they are many. Only those that reach the road: at most 35 m beside
 * the track that was loaded and 30 m above it */
#define CELL 160.f
int night_by_day;
int night_nice1(const wr2_scenery *s) { const char *n = s->name; if (s->game != 2) return 0; if (n[0] && n[1] && n[2] == '_') n += 3; return (n[0] == 'N' || n[0] == 'n' || n[0] == 'R' || n[0] == 'r') && n[1] == '1'; }
/* the pages of the tunnels: in nine of them lamps burn by day, too, two have panes in the roof and one windows */
static const struct { const char *tex; int from /* % of the height */, side /* % of the width */, kind /* 0 lamps, 1 cold lamps, 2 panes */, low; float much; } DAYS[] = {
    {"tunegypt", 63, 0, 0, 140, 1}, {"tunnel", 0, 51, 0, 135, .8f}, {"tuarktic", 63, 0, 1, 170, 1}, {"ami", 63, 0, 0, 110, 1}, {"Kaktus2", 63, 0, 0, 140, 1}, {"China2", 63, 0, 0, 110, 1}, {"Griche2", 41, 0, 0, 130, 1},
    {"Sifi2", 41, 6, 0, 100, 1}, {"schotte2", 41, 0, 2, 0, 1.2f}, {"schweiz2", 41, 0, 0, 178, 1}, {"Moskau2", 41, 38, 2, 0, 2.2f}, {"Malta2", 41, 38, 2, 0, 1.25f}};
int night_day_page(const char *tex) { int i; for (i = 0; i < (int)(sizeof DAYS / sizeof *DAYS); i++) if (same(tex, DAYS[i].tex)) return DAYS[i].kind == 2 ? 3 : 2; return 0; }
int night_day(const char *tex, const wr2_picture *p, wr2_picture *o)
{
    int x, y, k, i; const int chicago = same(tex, "ami"), moscow = same(tex, "Moskau2");
    memset(o, 0, sizeof *o);
    for (i = 0; i < (int)(sizeof DAYS / sizeof *DAYS) && !same(tex, DAYS[i].tex); i++) ;
    if (i == (int)(sizeof DAYS / sizeof *DAYS) || p->kind != 4 || p->w < 1 || p->h < 1 || !(o->data[0] = calloc((size_t)p->w * p->h, 4))) return 0;
    o->w = p->w, o->h = p->h, o->levels = 1, o->kind = 4, o->size[0] = p->w * p->h * 4;
    for (y = 0; y < p->h; y++) for (x = 0; x < p->w; x++) {
        const uint8_t *a = p->data[0] + 4 * ((size_t)y * p->w + x); uint8_t *b = o->data[0] + 4 * ((size_t)y * p->w + x); float f; const float u = x / (float)p->w, v = y / (float)p->h;
        b[3] = 255;
        if (v * 100 < DAYS[i].from || u * 100 < DAYS[i].side || (a[0] > 245 && a[1] > 245 && a[2] > 245 && DAYS[i].kind != 1)) continue;
        if (DAYS[i].kind == 1 && !((u > .195f && u < .235f) || (u > .60f && u < .80f))) continue;        /* ice is as white as its lamps */
        if (chicago && (u < .04f || (u > .138f && u < .157f) || (u > .257f && u < .276f) || (u > .498f && u < .516f) || (u > .59f && v > .85f))) continue;
        if (DAYS[i].kind == 2) f = a[0] > a[2] * 1.2f && a[0] > 45 && u < .86f ? 1.f : 0;
        else if (DAYS[i].kind == 1) f = (a[1] - (float)DAYS[i].low) / 60 * (a[2] > 110);
        else if (a[0] > 150 && a[1] > 225 && a[2] > 225) f = 1;      /* the middle of a lamp is white */
        else f = a[0] > a[2] * .92f || a[1] < a[2] * .55f ? 0 : ((a[1] + a[2]) / 2.f - DAYS[i].low) / 50;
        f = fminf(1, fmaxf(0, f)) * DAYS[i].much;
        for (k = 0; k < 3; k++) b[k] = (uint8_t)fminf(255, a[k] * f);
        if (f > 0 && moscow) { const float grey = (b[0] + b[1] + b[2]) / 3.f; b[0] = (uint8_t)fminf(255, b[0] * .5f + grey * .56f), b[1] = (uint8_t)(b[1] * .5f + grey * .5f), b[2] = (uint8_t)(b[2] * .5f + grey * .45f); }      /* its glass is very green */
    }
    wr2_smaller(o);
    return 1;
}
/* the land at the foot of a sky ball's picture: from below up to the first sky, which is bluer than all land */
int night_horizon(const wr2_picture *p, wr2_picture *o)
{
    int x, y, k, *top; float blue = 0; int n = 0, need, snow = 0;
    memset(o, 0, sizeof *o);
    if (p->kind != 4 || p->w < 8 || p->h < 8 || !(o->data[0] = calloc((size_t)p->w * p->h, 4)) || !(top = calloc((size_t)p->w, sizeof *top))) return 0;
    o->w = p->w, o->h = p->h, o->levels = 1, o->kind = 4, o->size[0] = p->w * p->h * 4;
    for (y = p->h * 58 / 100; y < p->h * 68 / 100; y++) for (x = 0; x < p->w; x++, n++) { const uint8_t *a = p->data[0] + 4 * ((size_t)y * p->w + x); blue += a[0] - a[2]; }
    blue /= n;
    { double low = 0; int m = 0;       /* where there is snow the land is nearly as blue as the sky */ for (y = p->h * 92 / 100; y < p->h * 97 / 100; y++) for (x = 0; x < p->w; x++, m++) { const uint8_t *a = p->data[0] + 4 * ((size_t)y * p->w + x); low += a[0] - a[2]; } need = (int)(blue * (low / m > 10 ? .8f : .5f)), snow = low / m > 10; }
    if (blue < 5) { free(top), free(o->data[0]), o->data[0] = NULL; return 0; }        /* Sci-Fi: a sky of smog */
    for (x = 0; x < p->w; x++) {
        int run = 0;
        for (y = p->h - 1; y > p->h * 60 / 100 && run < 3; y--) { const uint8_t *a = p->data[0] + 4 * ((size_t)y * p->w + x); const float w = blue < 5 ? 0 : a[0] - a[2]; run = (w > need && a[0] > 60) || (!snow && a[0] > 150 && a[0] > a[2] - 14 && a[1] > 130) ? run + 1 : 0; }
        top[x] = y + run < p->h * 95 / 100 ? y + run : p->h * 95 / 100;        /* haze between towers: no gap */
        if (snow && top[x] < p->h * 76 / 100) {          /* so high up it may be a cloud, as white as the snow: it is smooth and bright down to where the land begins, with a sharp edge */
            const uint8_t *a = p->data[0]; int q = top[x] + 1, bright = 1;
#define LUMA(y) ((a[4 * ((size_t)(y) * p->w + x)] + a[4 * ((size_t)(y) * p->w + x) + 1] + a[4 * ((size_t)(y) * p->w + x) + 2]) / 3)
#define BLUE(y) (a[4 * ((size_t)(y) * p->w + x)] - a[4 * ((size_t)(y) * p->w + x) + 2])
            for (; q < p->h * 92 / 100 && abs(LUMA(q + 1) - LUMA(q)) <= 40 && abs(LUMA(q + 2) - LUMA(q)) <= 40 && BLUE(q) >= 16; q++) bright &= LUMA(q) > 140;
            if (bright && LUMA(q) > 140) { while (q < p->h * 92 / 100 && BLUE(q) > need / 2) q++; top[x] = q - 1; }
#undef LUMA
#undef BLUE
        }
    }
    if (snow) {                                          /* columns that fell out of line */
        int *was = malloc((size_t)p->w * sizeof *was), v[7], j, c;
        if (was) for (memcpy(was, top, (size_t)p->w * sizeof *was), x = 0; x < p->w; x++) {
            for (k = 0; k < 7; k++) { c = was[(x + k - 3 + p->w) % p->w]; for (j = k; j > 0 && v[j - 1] > c; j--) v[j] = v[j - 1]; v[j] = c; }
            top[x] = v[3];
        }
        free(was);
    }
    for (x = 0; x < p->w; x++) for (y = 0; y < p->h; y++) {
        const uint8_t *a = p->data[0] + 4 * ((size_t)y * p->w + x); uint8_t *b = o->data[0] + 4 * ((size_t)y * p->w + x);
        for (k = 0; k < 3; k++) b[k] = a[k];
        b[3] = y > top[x] + 1 ? 255 : y == top[x] + 1 ? 130 : 0;
    }
    free(top), wr2_smaller(o);
    return 1;
}
typedef struct { int32_t at[3] /* lamp heads HEADS higher */; float much, pos[3], out[3], colour[3]; } glint;
#define HEADS 1000000
int night_city(const char *tex)
{
    static const char *const house[] = {"Sifi", "Sifi1", "Malta", "Malta1", "Malta2", "Moskau", "Moskau1", "Moskau2", "China", "China1", "haus1c"}; int i;
    if (same(tex, "Sifi2") || same(tex, "China2") || same(tex, "ami")) return 2;
    for (i = 0; i < (int)(sizeof house / sizeof *house); i++) if (same(tex, house[i])) return 1;
    return 0;
}
int night_tunnel(const char *tex, const wr2_picture *p, wr2_picture *o)
{
    const int scifi = same(tex, "Sifi2"), chicago = same(tex, "ami"); int x, y, k;
    memset(o, 0, sizeof *o);
    if (p->kind != 4 || p->w < 1 || p->h < 1 || !p->data[0] || !(o->data[0] = calloc((size_t)p->w * p->h, 4))) return 0;
    o->w = p->w, o->h = p->h, o->levels = 1, o->kind = 4, o->size[0] = p->w * p->h * 4;
    for (y = 0; y < p->h; y++) for (x = 0; x < p->w; x++) {
        const uint8_t *a = p->data[0] + 4 * ((size_t)y * p->w + x); uint8_t *b = o->data[0] + 4 * ((size_t)y * p->w + x); float f = ((a[1] + a[2]) / 2.f - 100) / 80;
        b[3] = 255;
        if (scifi ? y * 365 < p->h * 149 || x * 512 < p->w * 30 : y * 100 < p->h * 63) continue;        /* the road with its painted glow, and the black and yellow stripes */
        if (chicago) { const float u = x / (float)p->w, v = y / (float)p->h; if (u < .04f || (u > .138f && u < .157f) || (u > .257f && u < .276f) || (u > .498f && u < .516f) || (u > .59f && v > .85f)) continue; }      /* the same, and copper pipes */
        f = a[0] > a[2] * .85f || a[1] < a[2] * .55f ? 0 : fminf(1, fmaxf(0, f));            /* bare metal and copper pipes */
        for (k = 0; k < 3; k++) b[k] = (uint8_t)(a[k] * f);
    }
    wr2_smaller(o);
    return 1;
}
static int by_cell(const void *a, const void *b) { return memcmp(a, b, 12); }
static int by_much(const void *a, const void *b) { const float x = ((const glint *)a)->much, y = ((const glint *)b)->much; return (x < y) - (x > y); }
static void post_light(night_lamp *l) { l->colour[0] = 1, l->colour[1] = .70f, l->colour[2] = .38f, l->reach = 420, l->cone = .15f, l->size = 4; }
/* Ours: Moscow and China have no street lamps at all, Chicago has long gaps between its own. Posts beside the road, from side to side in turn, where the ground is free, off every piece of road
 * and in no tunnel. They stand behind the barrier: nobody drives against them */
#define APART 340.f                                      /* dm along the road */
static int clear(const ground *g, const float *a, const float *b) { ground_hit h; return !ground_ray(g, a, b, &h); }
static void from_posts(const wr2_scenery *s, const wr2_node *way, int nway, night_lamps *o)
{
    ground *g; const int own = o->n; float last = -1e9f; int i, j, k, m, side = 1, turn;
    for (m = 0; m < s->nmats && !same(picture_of(s, m), "Moskau") && !same(picture_of(s, m), "China") && !same(picture_of(s, m), "haus1c"); m++) ;
    if (m == s->nmats || !way || !(g = ground_make(s))) return;
    for (i = 0; i + 1 < nway; i++) {
        const wr2_node *w = &way[i];
        if (w->along - last < APART || w->tunnel || w->m[4] < .97f) continue;
        for (turn = 0; turn < 2; turn++, side = -side) {
            const float edge = side > 0 ? w->right / 10.f : -w->left / 10.f; float in[3] = {-side * w->m[0], 0, -side * w->m[6]}, l = hypotf(in[0], in[2]), foot[3], a[3], b[3]; ground_hit h; night_lamp *q; int ok = edge > 60 && edge < 190 && l > .5f;
            for (k = 0; k < 3 && ok; k++) in[k] /= l, foot[k] = w->pos[k] - in[k] * (edge + 15);
            for (j = 0; j < 5 && ok; j++) {              /* flat ground round the foot, nothing above it */
                static const signed char off[5][2] = {{8, 0}, {-8, 0}, {0, 8}, {0, -5}, {0, 0}};
                memcpy(a, foot, 12), a[0] += in[2] * off[j][0] + in[0] * off[j][1], a[2] += -in[0] * off[j][0] + in[2] * off[j][1], memcpy(b, a, 12), a[1] = w->pos[1] + 110, b[1] = w->pos[1] - 25;
                ok = ground_ray(g, a, b, &h) && a[1] - 135 * h.t < w->pos[1] + 12;
                if (j == 4 && ok) foot[1] = a[1] - 135 * h.t;
            }
            for (j = 0; j < 3 && ok; j++) { memcpy(a, w->pos, 12), memcpy(b, foot, 12), a[1] = b[1] = w->pos[1] + 25 + 30 * j; for (k = 0; k < 3; k++) b[k] -= 6 * in[k]; ok = clear(g, a, b); }
            for (j = 0; j < nway && ok; j++) if (fabsf(way[j].pos[1] - w->pos[1]) < 90) { const float dx = foot[0] - way[j].pos[0], dz = foot[2] - way[j].pos[2], r = dx * way[j].m[0] + dz * way[j].m[6], z = dx * way[j].m[2] + dz * way[j].m[8]; ok = !(fabsf(z) < 20 && r > way[j].left / 10.f - 6 && r < way[j].right / 10.f + 6); }
            for (j = 0; j < o->n && ok; j++) ok = hypotf(o->lamp[j].pos[0] - foot[0], o->lamp[j].pos[2] - foot[2]) > (j < own ? 420 : 200);
            if (!ok) continue;
            for (k = 0; k < 3; k++) a[k] = foot[k] + in[k] * NIGHT_HEAD_OUT;
            a[1] += NIGHT_HEAD_UP - 1.5f;
            if (!(q = add(o, NIGHT_POST, a))) break;
            post_light(q), unit(q->dir, in[0] * .25f, -1, in[2] * .25f), q->object = NIGHT_OURS, memcpy(q->home, foot, 12), memcpy(q->upright, in, 12), last = w->along, side = -side;
            break;
        }
    }
    ground_free(g);
}
static int from_city(const wr2_scenery *s, int weather, night_lamps *o)
{
    glint *g = NULL; wr2_node *way; int nway = 0, n = 0, room = 0, turn, i, m, t, k, x, y;
    if (s->game != 2) return 1;
    for (m = 0; m < s->nmats; m++) {
        wr2_mesh_part part = {0}; wr2_picture p;
        const int chicago = same(picture_of(s, m), "haus1c");
        if (night_by_day ? !night_day_page(picture_of(s, m)) : !night_city(picture_of(s, m))) continue;
        snprintf(part.tex, sizeof part.tex, night_by_day || night_city(picture_of(s, m)) == 2 ? "%.31s" : "%.31sN", picture_of(s, m));
        if (!world_object_picture(s, &part, &p)) continue;
        if (night_by_day || night_city(picture_of(s, m)) == 2) { wr2_picture lit; const int ok = night_by_day ? night_day(picture_of(s, m), &p, &lit) : night_tunnel(picture_of(s, m), &p, &lit); wr2_free_picture(&p); if (!ok) continue; p = lit; }
        for (i = 0; p.kind == 4 && p.w > 0 && p.h > 0 && i < s->nparts; i++) if (s->part[i].mat == m) for (t = 0; t < s->part[i].npoly; t++) {
            const uint32_t *q = s->index + 3 * (s->part[i].poly + t); const wr2_vertex *a = &s->vert[q[0]], *b = &s->vert[q[1]], *c = &s->vert[q[2]];
            float uv[3][2], lo[2], hi[2], d, out[3] = {0};
            for (k = 0; k < 2; k++) uv[0][k] = a->uv[k] * (k ? p.h : p.w), uv[1][k] = b->uv[k] * (k ? p.h : p.w), uv[2][k] = c->uv[k] * (k ? p.h : p.w), lo[k] = fminf(uv[0][k], fminf(uv[1][k], uv[2][k])), hi[k] = fmaxf(uv[0][k], fmaxf(uv[1][k], uv[2][k]));
            d = (uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[2][0] - uv[0][0]) * (uv[1][1] - uv[0][1]);
            if (!(fabsf(d) > 1) || !(lo[0] > -1e5f && lo[1] > -1e5f && hi[0] < 1e5f && hi[1] < 1e5f) || (hi[0] - lo[0]) * (hi[1] - lo[1]) > 4e6f) continue;
            for (k = 0; k < 3; k++) out[k] = (a->normal[2 - k] - 127.5f) / 127.5f;
            for (y = (int)floorf(lo[1] / 3) * 3; y <= hi[1]; y += 3) for (x = (int)floorf(lo[0] / 3) * 3; x <= hi[0]; x += 3) {
                const float e = x + .5f - uv[0][0], f = y + .5f - uv[0][1], u = (e * (uv[2][1] - uv[0][1]) - (uv[2][0] - uv[0][0]) * f) / d, v = ((uv[1][0] - uv[0][0]) * f - e * (uv[1][1] - uv[0][1])) / d;
                const uint8_t *z = p.data[0] + 4 * ((size_t)(((y % p.h) + p.h) % p.h) * p.w + ((x % p.w) + p.w) % p.w); const int most = z[0] > z[1] ? z[0] > z[2] ? z[0] : z[2] : z[1] > z[2] ? z[1] : z[2];
                glint *w; float much;
                if (u < 0 || v < 0 || u + v > 1 || most < 150) continue;
                if (n == room) { glint *more = room < 4000000 ? realloc(g, (size_t)(room = room ? room * 2 : 4096) * sizeof *g) : NULL; if (!more) { free(g), wr2_free_picture(&p); return 0; } g = more; }
                w = &g[n], w->much = much = (most - 130) / 125.f;
                for (k = 0; k < 3; k++) { const float l = z[2 - k] / 255.f; w->pos[k] = a->pos[k] + u * (b->pos[k] - a->pos[k]) + v * (c->pos[k] - a->pos[k]), w->out[k] = out[k] * much, w->colour[k] = l * l * much; }
                if (!(fabsf(w->pos[0]) < 1e7f && fabsf(w->pos[1]) < 1e7f && fabsf(w->pos[2]) < 1e7f)) continue;
                for (k = 0; k < 3; k++) w->at[k] = (int32_t)floorf(w->pos[k] / CELL), w->pos[k] *= much;
                if (chicago) { const float across = x / (float)p.w - floorf(x / (float)p.w), down = y / (float)p.h - floorf(y / (float)p.h); if (across > .69f && across < .765f && down > .275f && down < .325f) w->at[1] += HEADS; }      /* the lit head of a street lamp */
                n++;
            }
        }
        wr2_free_picture(&p);
    }
    if (!n) { free(g); return 1; }
    qsort(g, (size_t)n, sizeof *g, by_cell);
    for (m = 0, i = 1; i < n; i++) {
        if (memcmp(g[i].at, g[m].at, 12)) { g[++m] = g[i]; continue; }
        for (g[m].much += g[i].much, k = 0; k < 3; k++) g[m].pos[k] += g[i].pos[k], g[m].out[k] += g[i].out[k], g[m].colour[k] += g[i].colour[k];
    }
    n = m + 1, qsort(g, (size_t)n, sizeof *g, by_much), way = NULL;
    for (k = 1; k <= WORLD_WAYS && !way; k++) way = world_track(s, weather, k, &nway);        /* only the way that was loaded is there */
    for (turn = 0; turn < 2; turn++, turn == 1 && !night_by_day ? from_posts(s, way, nway, o) : (void)0) for (i = 0; i < n; i++) {      /* the street lamps first */
        const glint *w = &g[i]; const float most = fmaxf(w->colour[0], fmaxf(w->colour[1], w->colour[2])); float at[3]; night_lamp *l; const int head = w->at[1] > HEADS / 2;
        if (!(most > 0) || head == turn || (!head && w->much < 3)) continue;
        for (k = 0; k < 3; k++) at[k] = w->pos[k] / w->much;
        for (k = 0; way && k < nway; k++) { const float *p = way[k].pos; if (hypotf(p[0] - at[0], p[2] - at[2]) < 350 && at[1] > p[1] - 20 && at[1] < p[1] + 300) break; }
        if (way && k >= nway) continue;
        if (head) {
            for (k = 0; k < o->n && !(o->lamp[k].kind == NIGHT_POST && hypotf(o->lamp[k].pos[0] - at[0], o->lamp[k].pos[2] - at[2]) < 40); k++) ;        /* one that lies in two cells */
            if (k < o->n || !(l = add(o, NIGHT_POST, at))) continue;
            post_light(l), l->pos[1] -= 3, l->reach = 600;                          /* they stand farther from the road than ours */
            continue;
        }
        if (!(l = add(o, NIGHT_CITY, at))) break;
        unit(l->dir, w->out[0], w->out[1], w->out[2]), unit(l->dir, l->dir[0], l->dir[1] - .5f, l->dir[2]);
        for (k = 0; k < 3; k++) l->colour[k] = (night_by_day && w->colour[0] > w->colour[2] ? .35f * w->colour[k] / most + .65f * (k == 0 ? 1 : k == 1 ? .84f : .64f) : w->colour[k] / most) * fminf(1, .3f + w->much / 60), l->pos[k] += l->dir[k] * 6;
        l->reach = 360, l->cone = -.05f, l->size = 20;
    }
    free(g), free(way);
    return 1;
}

int night_load(const wr2_scenery *s, int weather, night_lamps *o)
{
    int i;
    o->n = 0, o->without = 0;
    if (!(o->lamp = malloc(NIGHT_ALL * sizeof *o->lamp))) return 0;
    if (!from_lenses(s, o)) { night_free(o); return 0; }
    if (night_by_day == 2) { find_feet(s, o); return 1; }
    if (night_by_day) { if (from_city(s, weather, o)) return 1; night_free(o); return 0; }
    for (i = 0; i < RULES; i++) if (!from_mesh(s, &RULE[i], o)) { night_free(o); return 0; }
    from_qad(s, weather, o), from_objects(s, o);
    if (!from_city(s, weather, o)) { night_free(o); return 0; }
    find_feet(s, o);
    return 1;
}
void night_free(night_lamps *o) { free(o->lamp), o->lamp = NULL, o->n = 0; }

int night_down(const wr2_scenery *s, const night_lamp *l)
{
    const wr2_object *q; int k;
    if (l->object < 0 || l->object >= s->nobjs) return 0;
    q = &s->obj[l->object];
    for (k = 0; k < 3; k++) if (fabsf(q->pos[k] - l->home[k]) > 1 || fabsf(q->m[3 + k] - l->upright[k]) > .1f) return 1;
    return 0;
}
float night_shine(const night_lamp *l, float t) { return l->lit <= 0 || t - l->phase - floorf(t - l->phase) < l->lit ? 1.f : 0.f; }

/* A lamp's rank is its distance, shortened for big lamps, lengthened behind the eye: steady in the eye's place and way. The cut is the rank of
 * the first that does not fit, so whoever leaves or enters the choice does so with weight 0. */
int night_pick(const night_lamps *a, const wr2_scenery *s, const float eye[3], const float fwd[3], night_choice *o, int most)
{
    static const float worth[NIGHT_KINDS] = {1.5f, 1.f, 3.f, .6f, .4f, 1.f, 2.5f, 2.f};
    float best[NIGHT_MOST + 1], rank[NIGHT_ALL], cut = NIGHT_FAR; int i, k, n = 0, got = 0;
    if (most > NIGHT_MOST) most = NIGHT_MOST;
    if (most <= 0) return 0;
    for (i = 0; i < a->n && i < NIGHT_ALL; i++) {
        const night_lamp *l = &a->lamp[i]; const float d[3] = {l->pos[0] - eye[0], l->pos[1] - eye[1], l->pos[2] - eye[2]};
        float r = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (fwd) r += fmaxf(0, -(d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2]));
        rank[i] = r = (a->without >> l->kind & 1) || night_down(s, l) ? 1e30f : r / worth[l->kind];
        if (!(r < NIGHT_FAR) || (n > most && r >= best[most])) continue;
        for (k = n > most ? most : n++; k > 0 && best[k - 1] > r; k--) best[k] = best[k - 1];
        best[k] = r;
    }
    if (n > most) cut = best[most];
    for (i = 0; i < a->n && i < NIGHT_ALL && got < most; i++) if (rank[i] < cut) o[got].lamp = i, o[got++].weight = fminf(1, (cut - rank[i]) / (.25f * cut));
    return got;
}

/* ---- sun, moon, stars */
static void place(float latitude, float angle /* rad past the meridian, to the west */, float decl, float *o)
{
    o[0] = -cosf(decl) * sinf(angle);                                                                  /* east */
    o[1] = sinf(latitude) * sinf(decl) + cosf(latitude) * cosf(decl) * cosf(angle);                    /* up */
    o[2] = cosf(latitude) * sinf(decl) - sinf(latitude) * cosf(decl) * cosf(angle);                    /* north */
}
void night_sky(float hour, float latitude, float phase, night_heaven *o)
{
    const float rad = PI / 180, lat = latitude * rad, h = (hour - 12) * 15 * rad, decl = SUMMER * rad, turn = 2 * PI * (phase - floorf(phase));
    const float sidereal = (hour * 1.0027379f - 12) * 15 * rad + 135 * rad;                            /* which stars are up in August */
    float alt;
    place(lat, h, decl, o->sun);
    place(lat, h - turn, decl * cosf(turn), o->moon);    /* it lags the sun by its phase; full, it stands opposite */
    place(lat, sidereal, 0, o->stars[0]), place(lat, sidereal - PI / 2, 0, o->stars[2]);
    o->stars[1][0] = 0, o->stars[1][1] = sinf(lat), o->stars[1][2] = cosf(lat);
    alt = asinf(fmaxf(-1, fminf(1, o->sun[1]))) / rad;
    o->dark = fmaxf(0, fminf(1, (3 - alt) / 12));
    o->moonlight = (1 - cosf(turn)) / 2 * fmaxf(0, fminf(1, o->moon[1] * 5));
}

/* ---- windows. The game's pictures of houses say in their alpha where the glass is; pieces that hang together are one window */
static int glass_at(const wr2_picture *p, int l, int w, int x, int y)
{
    const uint8_t *d = p->data[l]; int k;
    if (p->kind == 4) return d[(y * w + x) * 4 + 3] > 127;
    if (p->kind == 3) {
        const uint8_t *b = d + ((y / 4) * ((w + 3) / 4) + x / 4) * 16; const int at = 3 * ((y & 3) * 4 + (x & 3)); uint64_t bits = 0; int a = b[0], c = b[1], v;
        for (k = 0; k < 6; k++) bits |= (uint64_t)b[2 + k] << (8 * k);
        v = (int)(bits >> at & 7);
        return (!v ? a : v == 1 ? c : a > c ? ((8 - v) * a + (v - 1) * c) / 7 : v < 6 ? ((6 - v) * a + (v - 1) * c) / 5 : v == 6 ? 0 : 255) > 127;
    }
    return 0;                                            /* BC1 has no glass that shows a little */
}
int night_windows(const wr2_picture *p, wr2_picture *o)
{
    int l = 0, w = p->w, h = p->h, i, n, top, found = 0, *stack; uint8_t *in, *d; size_t need;
    memset(o, 0, sizeof *o);
    while (l + 1 < p->levels && (w > 256 || h > 256)) l++, w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1;
    need = p->kind == 3 ? (size_t)((w + 3) / 4) * ((h + 3) / 4) * 16 : (size_t)w * h * 4;
    if (p->kind < 3 || l >= p->levels || w < 4 || h < 4 || w > 4096 || h > 4096 || (size_t)p->size[l] < need) return 0;
    n = w * h, in = malloc(n), stack = malloc(n * sizeof *stack), d = calloc(n, 4);
    if (!in || !stack || !d) { free(in), free(stack), free(d); return 0; }
    for (i = 0; i < n; i++) in[i] = (uint8_t)glass_at(p, l, w, i % w, i / w);
    for (i = 0; i < n; i++) if (in[i]) {
        int k, a = 0; long long sx = 0, sy = 0;
        for (top = 0, stack[top++] = i, in[i] = 0; a < top; a++) {
            const int q = stack[a], x = q % w, y = q / w; sx += x, sy += y;
            if (x > 0 && in[q - 1]) in[q - 1] = 0, stack[top++] = q - 1;
            if (x < w - 1 && in[q + 1]) in[q + 1] = 0, stack[top++] = q + 1;
            if (y > 0 && in[q - w]) in[q - w] = 0, stack[top++] = q - w;
            if (y < h - 1 && in[q + w]) in[q + w] = 0, stack[top++] = q + w;
        }
        if (top * 2000 < n) continue;                    /* a speck */
        for (found++, k = 0; k < top; k++) {
            const int q = stack[k]; int mx = (int)(sx / top), my = (int)(sy / top);
            if (top * 4 > n) mx = (q % w * 8 / w * 2 + 1) * w / 16, my = (q / w * 8 / h * 2 + 1) * h / 16;     /* a wall of glass: rooms behind it */
            d[4 * q + 2] = (uint8_t)((mx * 2 + 1) * 255 / (2 * w)), d[4 * q + 1] = (uint8_t)((my * 2 + 1) * 255 / (2 * h)), d[4 * q + 3] = 255;
        }
    }
    free(in), free(stack);
    if (!found) { free(d); return 0; }
    o->w = w, o->h = h, o->levels = 1, o->kind = 4, o->data[0] = d, o->size[0] = n * 4;
    return 1;
}
