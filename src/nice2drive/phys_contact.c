/* SPDX-License-Identifier: GPL-3.0-or-later
 * opennice - physics step: terrain ray, contact list, body points, impulses,
 * damage, sparks and car-car hits (C port of tools/physics.py).
 * openWR2CE: without the ray against the track and the list of things nearby; those are in setup.c, on World Racing 2's ground.
 */
#include <math.h>
#include "physics.h"

#define ROAD_BASE   0x4b2fb0u
#define ROAD_COUNT  0x4b2e70u
#define ROAD_SIZE   0x68u
#define OBJ_BASE    0x4b2e6cu
#define OBJ_COUNT   0x4b2f9cu
#define OBJ_SIZE    0x38u
#define OBJ_TYPES   0x4af550u
#define CONTACTS    0x4a3a88u
#define CONTACT_COUNT 0x4a7308u
#define CONTACT_SIZE 0x38u
#define CONTACT_MAX 256
#define CONTACT_TEMPLATE 0x46e388u
#define CONTACT_TYPE 0x4b2dc4u
#define G_HIT_NX    0x4a7310u
#define G_HIT_NY    0x4a7318u
#define G_HIT_NZ    0x4a7314u
#define G_HIT_OBJ   0x4a730cu
#define G_TRI       0x4a7288u
#define OBJ_VBUF    0x485710u
#define ROAD_VERTS  0x4b2dd0u
#define ROAD_POLYS  0x4b2d90u
#define POLY_SIZE   0x4cu
#define MESHES      0x4af548u
#define G_CAR_HIT   0x4ab884u
#define SPARKS      0x499310u
#define SPARK_SIZE  0x34u
#define SPARK_COUNT 0x4a3a78u
#define SPARK_MAX   256
#define G_PARTICLES_ON 0x4e2cf8u
#define G_FF_ON     0x4d4ae0u

static const double F32_08 = (double)0.8f, F32_02 = (double)0.2f;

#define R(i) D(ROT + (i))

/* 0x439880 */
void n2_point_vel(uint32_t car, double x, double y, double z, double out[3])
{
    double Rm[9], w0 = D(0x48), w1 = D(0x49), w2 = D(0x4a), ly, lx, lz, c0, c1, c2, t1, t2;
    int i;
    for (i = 0; i < 9; i++)
        Rm[i] = R(i);
    ly = F(F((((x * Rm[1]) + (z * Rm[7])) + (y * Rm[4])) * 0.8) * 0.1);
    lx = F((((z * Rm[6]) + (y * Rm[3])) + (x * Rm[0])) * 0.1);
    lz = F((((x * Rm[2]) + (z * Rm[8])) + (y * Rm[5])) * 0.1);
    c0 = F(ly * w2 + lz * w1);
    c1 = F(-(lx * w2) - lz * w0);
    c2 = F(ly * w0 - lx * w1);
    t1 = F(((c0 * Rm[3]) + (c1 * Rm[4])) + (c2 * Rm[5]));
    t2 = F(((c0 * Rm[6]) + (c1 * Rm[7])) + (c2 * Rm[8]));
    out[0] = F(D(VEL) - (((c1 * Rm[1]) + (c2 * Rm[2])) + (c0 * Rm[0])) * -0.5);
    out[1] = F(D(VEL + 1) - t1 * -0.5);
    out[2] = F(D(VEL + 2) - t2 * -0.5);
}

/* ------------------------------------------------------------ sparks, impulses, damage */
/* 0x410f70 */
static void spawn_spark(double x, double y, double z, double vx, double vy, double vz, double a, double b)
{
    uint32_t p = 0;
    int i;
    float v[6];
    if (!n2_u32(G_PARTICLES_ON) || n2_i32(SPARK_COUNT) == SPARK_MAX)
        return;
    for (i = 0; i < SPARK_MAX; i++) {
        p = SPARKS + SPARK_SIZE * (uint32_t)i;
        if (n2_u16(p) == 0)
            break;
    }
    if (i == SPARK_MAX)
        return;
    n2_put_u32(SPARK_COUNT, n2_u32(SPARK_COUNT) + 1);
    n2_put_i16(p, 1);
    v[0] = (float)x; v[1] = (float)y; v[2] = (float)z; v[3] = (float)x; v[4] = (float)y; v[5] = (float)z;
    n2_wr(p + 4, v, 24);
    v[0] = (float)vx; v[1] = (float)vy; v[2] = (float)vz; v[3] = (float)a; v[4] = (float)b; v[5] = (float)b;
    n2_wr(p + 0x1c, v, 24);
}

static double rnd20(void) { return F((double)(n2_rand() % 20 - 10)); }

static void spark_ab(double *a, double *b)
{
    *a = F(F(F((double)(n2_rand() & 0x3f)) * 0.015) - -0.3);
    *b = F(F(F((double)(n2_rand() & 0x20)) * 0.01) - -0.2);
    if (*b > 0.5)
        *b = 0.5;
}

/* 0x434eaf..0x43512e */
static void sparks(const double hit[3], double tx, double ty, double tz, double tan, const double n[3])
{
    double bx = -tx * 0.1, by = -ty * 0.1, bz = -tz * 0.1;
    int i;
    for (i = 0; i < 12; i++) {
        double sx = F(bx - (rnd20() * tan) * -0.01);
        double sy = F(by - (rnd20() * tan) * -0.01);
        double sz = F(bz - (rnd20() * tan) * -0.01);
        double d = F(((sx * n[0]) + (sy * n[1])) + (sz * n[2])), a, b;
        if (d < 0.0) {
            sx = F(sx - d * n[0]);
            sy = F(sy - d * n[1]);
            sz = F(sz - d * n[2]);
        }
        sx = F(sx - (tan * n[0]) * -0.05);
        sy = F(sy - (tan * n[1]) * -0.05);
        sz = F(sz - (tan * n[2]) * -0.05);
        spark_ab(&a, &b);
        spawn_spark(hit[0], hit[1], hit[2], sx, sy, sz, a, b);
    }
}

/* 0x439a30 */
void n2_car_impulse(uint32_t car, double wx, double wy, double wz, double fx, double fy, double fz)
{
    int32_t ci = I4(0);
    double mag = F(sqrt(((fx * fx) + (fy * fy)) + (fz * fz))), Rm[9], k, n2, ln, t, px, py, pz, tx, ty, tz, a, b;
    int i;
    if (mag > 4.0) {
        static const int idx[5] = {0x145, 0x14c, 0x147, 0x146, 0x14d}, mod[5] = {30, 50, 10, 10, 40};
        int armour = n2_i16(0x4c5b7eu + (uint32_t)ci * DRIVER);
        double v = F((mag * mag) / 100.0), h = F((double)armour * 0.2), dmg = F(v * 0.003);
        h = F(h - -1.0);
        dmg = F(dmg / h);
        SET(0x149, dmg + D(0x149));
        for (i = 0; i < 5; i++) {
            double r = F((double)(n2_rand() % mod[i]) * 0.01);
            SET(idx[i], (dmg * r) + D(idx[i]));
        }
    }
    for (i = 0; i < 9; i++)
        Rm[i] = R(i);
    k = F((((wz * Rm[7]) + (wy * Rm[4])) + (wx * Rm[1])) * 0.8);
    wx = F(wx - k * Rm[1]); wy = F(wy - k * Rm[4]); wz = F(wz - k * Rm[7]);
    n2 = F(((wx * wx) + (wy * wy)) + (wz * wz));
    ln = F(sqrt(n2));
    t = F(n2_div(((fy * wy) + (fx * wx)) + (fz * wz), n2));
    px = F(fx - t * wx); py = F(fy - t * wy); pz = F(fz - t * wz);
    wx = F(wx * 0.1); wy = F(wy * 0.1); wz = F(wz * 0.1);
    px = F(px * F32_02); py = F(py * F32_02); pz = F(pz * F32_02);
    fx = F(fx - px); fy = F(fy - py); fz = F(fz - pz);
    SET(VEL, fx + D(VEL));
    SET(VEL + 1, fy + D(VEL + 1));
    SET(VEL + 2, fz + D(VEL + 2));
    if (n2_u32(G_FF_ON) && ci == n2_i32(0x4ab8c0)) {
        double val[2];
        int fi[2] = {0xab, 0xac};
        val[0] = F((((fx * Rm[0]) + (Rm[3] * fy)) + (Rm[6] * fz)) / -30.0);
        val[1] = F((((Rm[8] * fz) + (Rm[2] * fx)) + (Rm[5] * fy)) / 30.0);
        for (i = 0; i < 2; i++) {
            double v = val[i], old;
            v = (-1.0 > v) ? -1.0 : v;
            v = (1.0 < v) ? 1.0 : v;
            old = D(fi[i]);
            if ((v > 0.0 && v > old) || (!(v > 0.0) && v < old))
                SET(fi[i], v);
        }
    }
    tx = F(pz * wy - py * wz);
    ty = F(px * wz - pz * wx);
    tz = F(py * wx - px * wy);
    a = F(((tx * Rm[1]) + (ty * Rm[4])) + (tz * Rm[7]));
    b = F(((Rm[8] * tz) + (Rm[2] * tx)) + Rm[5] * ty);
    ln = F(ln * 0.1);
    SET(0x49, n2_div(a, ln) + D(0x49));
    SET(0x4a, D(0x4a) - n2_div(b, ln));
    SET(0x48, n2_div(((tx * Rm[0]) + (Rm[6] * tz)) + (Rm[3] * ty), ln) + D(0x48));
}

/* openWR2CE: no dents yet */
void n2_car_damage(uint32_t car, double wx, double wy, double wz, double fx, double fy, double fz) { (void)car, (void)wx, (void)wy, (void)wz, (void)fx, (void)fy, (void)fz; }

/* 0x4391c0: car-car hit at world point H; o = the other car's record */
static void car_hit(uint32_t car, uint32_t o, const double H[3])
{
    double d[3], ln, n[3], pv[3], v1, v2, m1, m2, T, Dd, MS, dv1, dv2, i1[3], i2[3], mag, Sx, A, B, C, bx, by, bz;
    double rs[3], ro[3];
    int k;
    for (k = 0; k < 3; k++)
        d[k] = F(D(VEL + k) - n2_f32(o + 4u * (VEL + k)));
    ln = F(sqrt(((d[0] * d[0]) + (d[1] * d[1])) + (d[2] * d[2])));
    if (ln == 0.0) {
        n[0] = D(ROT + 2); n[1] = D(ROT + 5); n[2] = D(ROT + 8);
    } else {
        for (k = 0; k < 3; k++)
            n[k] = F(d[k] / ln);
    }
    n2_put_f32(G_CAR_HIT, H[0]);
    n2_put_f32(G_CAR_HIT + 4, H[2]);
    n2_put_f32(G_CAR_HIT + 0xc, H[1]);
    for (k = 0; k < 3; k++) {
        rs[k] = F(H[k] - D(POS + k));
        ro[k] = F(H[k] - n2_f32(o + 4u * (POS + k)));
    }
    n2_point_vel(car, rs[0], rs[1], rs[2], pv);
    v1 = F(((pv[1] * n[1]) + (pv[0] * n[0])) + (pv[2] * n[2]));
    n2_point_vel(o, ro[0], ro[1], ro[2], pv);
    m1 = D(0x5c);
    m2 = n2_f32(o + 4 * 0x5c);
    v2 = F(((pv[1] * n[1]) + (pv[0] * n[0])) + (pv[2] * n[2]));
    if (v1 <= v2)
        return;
    T = F(m2 * v2);
    Dd = F((v1 - v2) * F32_08);
    MS = F(m2 + m1);
    dv1 = F((((m1 * v1) + T) - m2 * Dd) / MS - v1);
    dv2 = F((((v1 + Dd) * m1) + T) / MS - v2);
    for (k = 0; k < 3; k++) {
        i1[k] = F(dv1 * n[k]);
        i2[k] = F(dv2 * n[k]);
    }
    n2_car_impulse(car, rs[0], rs[1], rs[2], i1[0], i1[1], i1[2]);
    n2_car_impulse(o, ro[0], ro[1], ro[2], i2[0], i2[1], i2[2]);
    n2_car_damage(car, rs[0], rs[1], rs[2], i1[0], i1[1], i1[2]);
    n2_car_damage(o, ro[0], ro[1], ro[2], i2[0], i2[1], i2[2]);
    mag = F(fabs(dv1 - dv2));
    if (mag <= 7.0) {
        n2_fx_car_hit(car, o, dv1, dv2);
        return;
    }
    Sx = F(((dv2 + dv1) + v2) + v1);
    A = F((n[0] * Sx) * 0.5); B = F((n[1] * Sx) * 0.5); C = F((n[2] * Sx) * 0.5);
    bx = -A * 0.1; by = -B * 0.1; bz = -C * 0.1;
    for (k = 0; k < 12; k++) {
        double sx = F(bx - (rnd20() * mag) * -0.01);
        double sy = F(by - (rnd20() * mag) * -0.01);
        double sz = F(bz - (rnd20() * mag) * -0.01);
        double a, b;
        spark_ab(&a, &b);
        spawn_spark(H[0], H[1], H[2], sx, sy, sz, a, b);
    }
    n2_fx_car_hit(car, o, dv1, dv2);
}

/* ------------------------------------------------------------ body points */
static void body_contact(uint32_t car, n2_c *c, const n2_ctx *ctx)
{
    double *cs = c->corr_sum, ln, k;
    int i, j;
    SETU(FLAGS, U(FLAGS) | 0x800);
    ln = F(sqrt(((cs[0] * cs[0]) + (cs[1] * cs[1])) + (cs[2] * cs[2])));
    if (ln > 0.0) {
        double best = 0.0;
        for (i = 0; i < 3; i++)
            cs[i] = F(cs[i] / ln);
        for (i = 0; i < 5; i++) {
            double *pc = c->pt_corr[i];
            double dpt = F(((pc[0] * cs[0]) + (pc[1] * cs[1])) + (pc[2] * cs[2]));
            if (dpt > best)
                best = dpt;
        }
        for (i = 0; i < 3; i++)
            SET(POS + i, cs[i] * best + D(POS + i));
    }
    k = F(1.0 / F((double)c->n_contacts));
    for (i = 0; i < 6; i++) {
        double Rm[9], px, py, pz, wx, wy, wz, Fv[3], *fr = c->pt_fric[i];
        for (j = 0; j < 9; j++)
            Rm[j] = R(j);
        px = D(POINTS - 1 + 3 * i); py = D(POINTS + 3 * i); pz = D(POINTS + 1 + 3 * i);
        py = F((py + D(WHEEL_RADIUS)) - -1.0);
        wx = F(((py * Rm[1]) + (pz * Rm[2])) + (px * Rm[0]));
        wy = F(((px * Rm[3]) + (pz * Rm[5])) + (py * Rm[4]));
        wz = F(((px * Rm[6]) + (py * Rm[7])) + (pz * Rm[8]));
        Fv[0] = F(fr[0] * k); Fv[1] = F(k * fr[1]); Fv[2] = F(fr[2] * k);
        n2_car_impulse(car, wx, wy, wz, Fv[0], Fv[1], Fv[2]);
        n2_car_damage(car, wx, wy, wz, Fv[0], Fv[1], Fv[2]);
    }
    if (c->n_contacts == 1) {
        double dt = ctx->dt;
        for (j = 0; j < 3; j++) {
            double v = D(0x48 + j);
            SET(0x48 + j, v - (((c->n_abs[j] * v) * dt) + ((c->n_abs[j] * v) * dt)));
        }
    }
    for (j = 0; j < 8; j++) {
        int cnt = c->car_hits[j];
        double cf;
        if (cnt <= 0)
            continue;
        cf = F((double)cnt);
        if (cf > 1.0)
            for (i = 0; i < 3; i++)
                c->car_hit_sum[j][i] = F(c->car_hit_sum[j][i] / cf);
        car_hit(car, CARS + CAR_SIZE * (uint32_t)j, c->car_hit_sum[j]);
    }
}

/* 0x434a59..0x435b8c */
void n2_points(uint32_t car, n2_c *c, const n2_ctx *ctx)
{
    double dt = ctx->dt, Rm[9];
    int i, k;
    for (i = 0; i < 9; i++)
        Rm[i] = R(i);
    memset(c->car_hits, 0, sizeof c->car_hits);
    memset(c->car_hit_sum, 0, sizeof c->car_hit_sum);
    memset(c->n_abs, 0, sizeof c->n_abs);
    memset(c->corr_sum, 0, sizeof c->corr_sum);
    c->n_contacts = 0;
    for (i = 0; i < 6; i++) {
        double px = D(POINTS - 1 + 3 * i), py = D(POINTS + 3 * i), pz = D(POINTS + 1 + 3 * i);
        double wx, wy, wz, W[3], pv[3], rp, a[3], bpt[3], *out = c->pt_hit[i], nx, ny, nz, depth, cx, cy, cz;
        double vn, nvx, nvy, nvz, tx, ty, tz, tan, imp, rx, ry, rz, l0, l1, l2, inv, lim, fx, fy, fz;
        int r, j;
        py = F((py + D(WHEEL_RADIUS)) - -1.0);
        wx = F(((py * Rm[1]) + (pz * Rm[2])) + (px * Rm[0]));
        wy = F(((px * Rm[3]) + (pz * Rm[5])) + (py * Rm[4]));
        wz = F(((px * Rm[6]) + (py * Rm[7])) + (pz * Rm[8]));
        W[0] = F(wx + D(POS)); W[1] = F(wy + D(POS + 1)); W[2] = F(wz + D(POS + 2));
        for (k = 0; k < 3; k++)
            c->pt_world[i][k] = W[k];
        n2_point_vel(car, wx, wy, wz, pv);
        rp = F(D(WHEEL_RADIUS) - -1.0);
        a[0] = rp * Rm[1] + ctx->pos0[0];
        a[1] = rp * Rm[4] + ctx->pos0[1];
        a[2] = rp * Rm[7] + ctx->pos0[2];
        bpt[0] = wx + D(POS); bpt[1] = wy + D(POS + 1); bpt[2] = wz + D(POS + 2);
        out[0] = out[1] = out[2] = 0.0;
        r = n2_terrain_ray(a, bpt, out, I4(0x3b), 0);
        if (r < 0) {
            memset(c->pt_corr[i], 0, sizeof c->pt_corr[i]);
            memset(c->pt_fric[i], 0, sizeof c->pt_fric[i]);
            n2_put_u8(car + 0x284 + i, 0);
            continue;
        }
        nx = n2_f32(G_HIT_NX); nz = n2_f32(G_HIT_NZ); ny = n2_f32(G_HIT_NY);
        depth = F(((out[0] - W[0]) * nx + (out[2] - W[2]) * nz) + (out[1] - W[1]) * ny);
        cx = F(nx * depth); cy = F(ny * depth); cz = F(nz * depth);
        j = n2_i32(G_HIT_OBJ);
        if (j >= 0) {
            uint32_t q = CARS + CAR_SIZE * (uint32_t)j;
            SETU(FLAGS, U(FLAGS) | 0x4000);
            n2_put_u32(q + 4 * FLAGS, n2_u32(q + 4 * FLAGS) | 0x4000);
            if (S(0xb) != 0.0f || n2_f32(q + 4 * 0xb) != 0.0) {
                memset(c->pt_corr[i], 0, sizeof c->pt_corr[i]);
                memset(c->pt_fric[i], 0, sizeof c->pt_fric[i]);
                continue;
            }
            c->n_contacts += 1;
            c->corr_sum[0] = F(c->corr_sum[0] + cx);
            c->corr_sum[1] = F(c->corr_sum[1] + cy);
            c->corr_sum[2] = F(c->corr_sum[2] + cz);
            c->pt_corr[i][0] = cx; c->pt_corr[i][1] = cy; c->pt_corr[i][2] = cz;
            memset(c->pt_fric[i], 0, sizeof c->pt_fric[i]);
            if (j < 8) {
                c->car_hits[j] += 1;
                for (k = 0; k < 3; k++)
                    c->car_hit_sum[j][k] = F(out[k] + c->car_hit_sum[j][k]);
            }
            continue;
        }
        c->n_contacts += 1;
        c->pt_corr[i][0] = cx; c->pt_corr[i][1] = cy; c->pt_corr[i][2] = cz;
        c->corr_sum[0] = F(c->corr_sum[0] + cx);
        c->corr_sum[1] = F(c->corr_sum[1] + cy);
        c->corr_sum[2] = F(c->corr_sum[2] + cz);
        vn = F(((pv[1] * ny) + (pv[0] * nx)) + (pv[2] * nz));
        nvx = F(nx * vn); nvy = F(ny * vn); nvz = F(nz * vn);
        tx = F(pv[0] - nvx); ty = F(pv[1] - nvy); tz = F(pv[2] - nvz);
        tan = F(sqrt(((tx * tx) + (ty * ty)) + (tz * tz)));
        if (vn >= 0.0) {
            memset(c->pt_fric[i], 0, sizeof c->pt_fric[i]);
            n2_put_u8(car + 0x284 + i, 1);
            continue;
        }
        imp = F(-vn);
        if (tan > 7.0) {
            double nn[3];
            nn[0] = nx; nn[1] = ny; nn[2] = nz;
            sparks(out, tx, ty, tz, tan, nn);
        }
        rx = F(out[0] - D(POS)); ry = F(out[1] - D(POS + 1)); rz = F(out[2] - D(POS + 2));
        l0 = F(((ry * Rm[3]) + (rz * Rm[6])) + (rx * Rm[0]));
        l1 = F(((rz * Rm[7]) + (rx * Rm[1])) + (ry * Rm[4]));
        l2 = F(((rx * Rm[2]) + (ry * Rm[5])) + (rz * Rm[8]));
        inv = F(1.0 / sqrt(((l0 * l0) + (l1 * l1)) + (l2 * l2)));
        c->n_abs[0] = F(fabs(inv * l0));
        c->n_abs[1] = F(fabs(inv * l1));
        c->n_abs[2] = F(fabs(inv * l2));
        lim = F((imp * dt) * 20.0);
        fx = fy = fz = 0.0;
        if (i < 4) {
            if (tan > 0.0) {
                double dx = F(tx / tan), dy = F(ty / tan), dz = F(tz / tan);
                if (lim > tan)
                    lim = tan;
                fx = F(-(lim * dx)); fy = F(-(lim * dy)); fz = F(-(lim * dz));
            }
            fx = F(fx - nvx * 0.7); fy = F(fy - nvy * 0.7); fz = F(fz - nvz * 0.7);
        } else {
            if (tan > 0.0) {
                double dx = F(tx / tan), dy = F(ty / tan), dz = F(tz / tan);
                if (n2_div(tan, lim) < 0.8 || lim > tan)
                    lim = tan;
                fx = F(-(lim * dx)); fy = F(-(lim * dy)); fz = F(-(lim * dz));
            }
            fx = F(fx - nvx); fy = F(fy - nvy); fz = F(fz - nvz);
        }
        if (I4(0) == n2_i32(0x4af498) && n2_u8(car + 0x284 + i) == 0) {
            double mag = F(sqrt(((fx * fx) + (fy * fy)) + (fz * fz)));
            if (mag > 4.0) {
                double vol = F(F(mag - 4.5) / 10.0);
                n2_fx_impact(out, vol > 1.0 ? 1.0 : vol);
            }
        }
        c->pt_fric[i][0] = fx; c->pt_fric[i][1] = fy; c->pt_fric[i][2] = fz;
        n2_put_u8(car + 0x284 + i, 1);
    }
    if (c->n_contacts > 0)
        body_contact(car, c, ctx);
    else
        SETU(FLAGS, U(FLAGS) & ~0x800u);
}
