/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the modern look: linear light in HDR, shadow maps, ambient occlusion, light in the haze, reflections, grass blades.
 * Order: shadow maps, depth, effects (half size), opaque things and sky, water, bloom, final. */
#include "scene.hlsli"
#define SHADOWS 1
#define OCCLUSION 2
#define HAZE 4
#define REFLECTIONS 8
#define SURFACE 32
#define BLOOM 64
#define BEACH 256
#define ON(x) ((look & (x)) != 0)

[[vk::binding(0, 1)]] Texture2DArray<float> shadow_map;
[[vk::binding(1, 1)]] SamplerComparisonState shadow_smp;
[[vk::binding(2, 1)]] SamplerState clamp_smp;
[[vk::binding(3, 1)]] Texture2D<float> depth_map;
[[vk::binding(4, 1)]] Texture2D<float4> effects;         /* half size: occlusion, share of the sight line in the sun, distance */
[[vk::binding(5, 1)]] Texture2D<float4> behind;          /* the opaque picture, for water */
struct tuft { float3 p; uint w; };
[[vk::binding(6, 1)]] StructuredBuffer<tuft> tufts;
[[vk::binding(7, 1)]] Texture2D<float4> bloom;
[[vk::binding(8, 1)]] Texture2DMS<float4> hdr;
[[vk::binding(9, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> raw_out;
[[vk::binding(10, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> effects_out;
[[vk::binding(11, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> bloom_out[6];
[[vk::binding(14, 1)]] TextureCube<float4> around;       /* what a car mirrors */
[[vk::binding(12, 1)]] Texture2D<float4> picture;        /* the finished picture before bloom, one sample */

float3 lin(float3 c) { return pow(max(c, 0), 2.2); }
float luma(float3 c) { return dot(c, float3(.2126, .7152, .0722)); }
static const float3 S = sun_dir.xyz;
static const float3 SUN = lerp(luma(lin(2 * sun_col.rgb)), lin(2 * sun_col.rgb), .45) * 1.85;    /* the original adds light in display values: 2 x picture x light */
static const float3 AIR = lin(fog_col.rgb);

/* ---- sky */
float3 sky_mix(float3 d, float4 cloud)
{
    float h = saturate(d.y), s = saturate(dot(d, S)); float warm = saturate(sun_col.r - sun_col.b);
    float3 c = lerp(AIR * 1.15, lerp(float3(.06, .19, .56), float3(.09, .125, .17), saturate(warm * 2)), pow(h, .55));
    float3 k = lin(cloud.rgb) * lin(cloud.rgb) * (2.1 + 1.6 * pow(s, 6)) * lerp(1, SUN / max(luma(SUN), .01), .25);
    c = lerp(c, k, cloud.a * smoothstep(.0, .25, d.y));
    return c + SUN * (pow(s, 6) * .035 + pow(s, 60) * .14);            /* without the sun itself: mirrors bring their own glint, which knows the shadow */
}
float2 cloud_at(float3 d) { return d.xz / (saturate(d.y) + .12) * .16 + .5; }
float3 sky_seen(float3 d, float lod) { d.y = max(d.y, .01); return min(sky_mix(d, pictures[sky_picture].SampleLevel(smp, cloud_at(d), lod)), 6); }     /* in a mirror */
float3 sky_light(float3 n) { return lerp(AIR * .5 * (.4 + .6 * luma(SUN) / 3), lerp(AIR, float3(.16, .27, .50), .45) * .95, n.y * .5 + .5); }           /* on something without baked light */

/* ---- shadows */
float shadow_tap(float2 uv, int c, float z) { return shadow_map.SampleCmpLevelZero(shadow_smp, float3(uv, c), z); }
float in_cascade(float3 p, float3 n, int c)
{
    float4 q = mul(float4(p + n * cascade_texel[c] * 1.5, 1), cascade[c]); float2 uv = float2(.5 + .5 * q.x, .5 - .5 * q.y); float r = 0, t = 1. / 2048; int x, y;
    for (y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) r += shadow_tap(uv + float2(x, y) * t * 1.2, c, q.z);
    return r / 9;
}
/* 1 = in the sun; baked = what the original's makers calculated, used far away */
float sunlit(float3 p, float3 n, float baked)
{
    float z = dot(p - eye.xyz, fwd.xyz), r, f; int c = 0;
    if (!ON(SHADOWS)) return baked;
    while (c < 4 && z > cascade_end[c]) c++;
    if (c == 4) return baked;
    r = in_cascade(p, n, c), f = saturate((z / cascade_end[c] - .85) / .15);
    if (f > 0) r = lerp(r, c == 3 ? baked : in_cascade(p, n, c + 1), f);
    return r;
}

/* ---- effects at a pixel, taken from the half size with regard to the distance */
float2 effect(float4 pos, float z)
{
    float2 at = pos.xy * .5 - .5, f = frac(at); int2 b = int2(at), top = int2(screen.xy) / 2 - 1; float3 sum = 0; int k;
    for (k = 0; k < 4; k++) {
        int2 o = int2(k & 1, k >> 1); float4 e = effects[clamp(b + o, 0, top)];
        float w = (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) / (.02 + abs(e.z - z) / z) + 1e-5;
        sum += float3(e.xy, 1) * w;
    }
    return sum.xy / sum.z;
}
/* haze: thicker near the ground, shining towards the sun where the sun gets into it */
float3 haze(float3 c, float3 p, float sun)
{
    float3 v = p - eye.xyz; float d = length(v), s = saturate(dot(v / d, S)), low, t; float3 air;
    if (!ON(HAZE)) { d *= eye.w; return lerp(AIR, c, exp(-d * d)); }
    low = saturate(exp(-max(max(p.y, eye.y) - sun_dir.w, 0) / 900));
    t = exp(-d * eye.w * (.10 + .22 * low) - pow(d * eye.w * .7, 2));
    air = AIR * (.62 + .2 * sun) + SUN * (.045 + .10 * pow(s, 4) + .22 * pow(s, 24)) * lerp(.15, 1, sun);
    c = c * t + air * (1 - t);
    return c + SUN * (.002 + .035 * pow(s, 5)) * saturate(d / 2500) * sun * sun;                    /* beams between trees and houses */
}

/* ---- surfaces */
float ggx(float3 n, float3 v, float rough, float f0)      /* sun's mirror image, already with n.l */
{
    float3 h = normalize(S - v); float a = rough * rough, nh = saturate(dot(n, h)), nl = saturate(dot(n, S)), nv = saturate(-dot(n, v)) + 1e-3, d = nh * nh * (a * a - 1) + 1, k = a * .5;
    return a * a / (3.14 * d * d) * (f0 + (1 - f0) * pow(1 - saturate(dot(h, S)), 5)) / (4 * (nl * (1 - k) + k) * (nv * (1 - k) + k)) * nl;
}
/* relief out of the picture's brightness: dark = deep */
float3 relief(float3 p, float3 n, float h, float strength)
{
    float3 x = ddx(p), y = ddy(p), a = cross(y, n), b = cross(n, x); float det = dot(x, a), size = max(length(x), length(y));
    float2 g = float2(ddx_fine(h), ddy_fine(h)) * strength * saturate(1.2 - size * 1.5);
    return normalize(abs(det) * n - sign(det) * (g.x * a + g.y * b));
}

struct gout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 blend : BLEND; float3 light : L; };
float4 seen(float3 p) { return draw.pass ? mul(float4(p, 1), cascade[draw.pass - 1]) : mul(float4(p, 1), view_proj); }
gout ground2_vs(gin i)
{
    gout o; o.p = i.p, o.pos = seen(i.p), o.n = i.n.zyx * 2 - 1, o.uv = i.uv, o.blend = i.blend, o.light = i.light.zyx;
    return o;
}
void hole_ps(gout i) { clip(pictures[M.t1].Sample(smp, i.uv).a - .5); }
/* The game's dark sand is almost black and ends as if cut out. Here: wet sand, its colour taken from the dry one, that dries gradually. */
float4 beach_mix(float3 p, float4 blend)
{
    float4 w = float4(p, 1);
    float3 x = pictures[M.t1].Sample(smp, float2(dot(w, M.u1), dot(w, M.v1))).rgb, y = pictures[M.t2].Sample(smp, float2(dot(w, M.u2), dot(w, M.v2))).rgb, z = pictures[M.t3].Sample(smp, float2(dot(w, M.u3), dot(w, M.v3))).rgb;
    float rough = (sin(p.x * .021 + sin(p.z * .033) * 1.7) + sin(p.z * .027 + sin(p.x * .041) * 1.3)) * .06 + (luma(z) - .6) * .3;      /* no border is a straight line */
    x = float3(.50, .42, .31) * (.6 + .4 * min(x / float3(.161, .122, .090), 2.5));
    return float4(lerp(lerp(x, y, smoothstep(.05, .85, blend.z + rough * saturate(blend.z * 4) * saturate(4 - blend.z * 4))), z, smoothstep(.05, .85, blend.x + rough * saturate(blend.x * 4) * saturate(4 - blend.x * 4))), 1);
}
float4 ground2_ps(gout i) : SV_Target
{
    float3 v = i.p - eye.xyz, n = normalize(i.n), g = n, c, l; float z = dot(v, fwd.xyz), alpha = 1, sun, h, rough = .9, f0 = .03; float4 r = ON(BEACH) && M.damp ? beach_mix(i.p, i.blend) : ground_mix(i.p, i.uv, i.blend); float2 e = effect(i.pos, z);
    v = normalize(v);
    if (M.mode == 208) { alpha = saturate((r.a - .5) / max(fwidth(r.a), .001) + .5); if (alpha <= 0) discard; }
    if (M.mode == 240) alpha = r.a;
    if (dot(g, v) > .2) g = -g;                          /* seen from behind */
    h = luma(r.rgb);
    if (ON(SURFACE) && M.mode != 208 && M.mode != 112) {
        float2 at = M.mode == 0 ? float2(dot(float4(i.p, 1), M.u1), dot(float4(i.p, 1), M.v1)) : i.uv;                /* a picture that is blown up has no relief to give */
        n = relief(i.p, n, h, (M.mode == 0 ? .7 : .32) * saturate(pictures[M.t1].CalculateLevelOfDetailUnclamped(smp, at) * .6 + 1));
    }
    sun = sunlit(i.p, g, 1 - edge(i.blend.w));
    c = lin(r.rgb), l = lin(2 * i.light) * (ON(OCCLUSION) ? e.x : 1) * (1 + .12 * dot(n - g, float3(0, 1, 0)));
    l = l * 1.15 + sky_light(n) * .10 * e.x;
    if (M.mode == 16 || M.mode == 32) rough = lerp(.85, .68, h), f0 = .035;
    if (M.mode == 128 || M.mode == 192 || M.mode == 144) rough = lerp(.85, .35, r.a);
    c = c * (SUN * saturate(dot(n, S)) * sun + l);
    if (ON(SURFACE)) c += SUN * sun * min(ggx(n, v, rough, f0), .35);
    if (ON(REFLECTIONS)) {
        float3 m = reflect(v, n); float f = pow(1 - saturate(abs(dot(v, n))), 5);
        if (M.mode == 112) c = lerp(c, sky_seen(normalize(m), 2) * (.35 + .65 * saturate(luma(l) * 2)), r.a * (.12 + .75 * f));
        else c += sky_seen(normalize(m), 6) * f * (1 - rough) * .35 * e.x;
    }
    return float4(haze(c, i.p, e.y), alpha);
}

/* ---- objects */
struct oout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 col : COLOR; float size : SIZE; };
oout object_placed(oin i, float3 from, bool sun)       /* seen from there, or from the sun */
{
    oout o; float3 at = float3(i.m0.w, i.m1.w, i.m2.w), p, n; o.size = 0;
    if (M.leaves) {                                      /* across the sight, or across the sun's rays in the shadow map */
        float3 c = float3(dot(i.centre, i.m0.xyz), dot(i.centre, i.m1.xyz), dot(i.centre, i.m2.xyz)) + at, f = sun ? -S : normalize(c - from), r = normalize(cross(float3(0, 1, 0), f)), u = cross(f, r);
        float s = length(float3(i.m0.x, i.m1.x, i.m2.x)), wind = sin(right.w * 1.7 + i.centre.x * .2 + at.x) * .03;
        p = c + ((r + u * wind) * i.p.x + (u - r * wind) * i.p.y + f * i.p.z) * s;
        o.size = length(i.p.xy) * s;
        n = normalize(normalize(c - at - float3(0, i.centre.y * s * .6, 0)) + (r * i.p.x + u * i.p.y) * s * .05 + float3(0, .35, 0));       /* round like the crown */
    } else {
        p = float3(dot(i.p, i.m0.xyz), dot(i.p, i.m1.xyz), dot(i.p, i.m2.xyz)) + at;
        n = float3(dot(i.n, i.m0.xyz), dot(i.n, i.m1.xyz), dot(i.n, i.m2.xyz));
    }
    o.p = p, o.pos = 0, o.n = n, o.uv = i.uv, o.col = float4(i.col.rgb, i.shade);
    return o;
}
oout object2_vs(oin i) { oout o = object_placed(i, eye.xyz, draw.pass != 0); o.pos = seen(o.p); return o; }
void object_hole_ps(oout i) { if (M.cut) clip(pictures[M.t1].Sample(smp, i.uv).a - .5); }
float4 object2_ps(oout i) : SV_Target
{
    float4 x = pictures[M.t1].Sample(smp, i.uv); float a = 1, d, sun; float3 v = i.p - eye.xyz, n = normalize(i.n), c, l; float2 e = effect(i.pos, dot(v, fwd.xyz));
    if (M.cut) { a = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (a <= 0) discard; }
    v = normalize(v);
    if (!M.leaves && dot(n, v) > .2) n = -n;
    sun = M.leaves ? sunlit(i.p + S * (i.size * 1.2 + 3), 0, 1 - i.col.w)          /* a bunch must not shade itself */ * .92 + .08 * (1 - i.col.w) : sunlit(i.p, n, 1 - i.col.w), c = lin(x.rgb * M.diffuse.rgb * 2 * min(M.gain, 1.25)), l = sky_light(n) * (ON(OCCLUSION) ? e.x : 1);
    if (M.leaves) {
        c *= pow(i.col.rgb, 2.6) * .92;                  /* the tree's own light and dark bunches */
        float through = pow(saturate(dot(v, S)), 3) * .75 + .06;                                    /* sun shining through the leaves */
        c = c * (SUN * (saturate(dot(n, S) * .5 + .5) * .75) * sun + l * 1.1) + c * float3(1.05, 1.05, .5) * SUN * through * sun * .8;
    } else {
        d = saturate(dot(n, S)), c = c * (SUN * d * sun + l);
        if (ON(SURFACE) && M.gain == 1 && !M.cut) c += SUN * sun * ggx(n, v, .5, .04);
        if (ON(REFLECTIONS) && M.gain == 1 && !M.cut) c += sky_seen(reflect(v, n), 4) * (.02 + .3 * pow(1 - saturate(-dot(v, n)), 5)) * e.x;
    }
    return float4(haze(c, i.p, e.y), a);
}

/* ---- the surroundings of a car: all six sides of a cube in one go, simple light, no effects */
static const float3 SIDE[6] = {float3(1, 0, 0), float3(-1, 0, 0), float3(0, 1, 0), float3(0, -1, 0), float3(0, 0, 1), float3(0, 0, -1)};
static const float3 SIDE_R[6] = {float3(0, 0, -1), float3(0, 0, 1), float3(1, 0, 0), float3(1, 0, 0), float3(1, 0, 0), float3(-1, 0, 0)};
static const float3 SIDE_U[6] = {float3(0, 1, 0), float3(0, 1, 0), float3(0, 0, -1), float3(0, 0, 1), float3(0, 1, 0), float3(0, 1, 0)};
float4 on_side(float3 p, uint k) { p -= around_at.xyz; return float4(dot(p, SIDE_R[k]), dot(p, SIDE_U[k]), 1, dot(p, SIDE[k])); }
float3 far_haze(float3 c, float3 p) { float d = length(p - around_at.xyz) * eye.w; return lerp(AIR, c, exp(-d * .2 - d * d * .5)); }
gout around_ground_vs(gin i, uint k : SV_ViewID)
{
    gout o; o.p = i.p, o.pos = on_side(i.p, k), o.n = i.n.zyx * 2 - 1, o.uv = i.uv, o.blend = i.blend, o.light = i.light.zyx;
    return o;
}
float4 around_ground_ps(gout i) : SV_Target
{
    float4 r = ON(BEACH) && M.damp ? beach_mix(i.p, i.blend) : ground_mix(i.p, i.uv, i.blend); float3 n = normalize(i.n), v = normalize(i.p - around_at.xyz), c; float sun = 1 - edge(i.blend.w);
    if (M.mode == 208) clip(r.a - .5);
    if (M.mode == 224) { clip(edge(i.blend.z) - .5); c = lerp(float3(.012, .045, .05) * (SUN * .5 * sun + .5), sky_seen(reflect(v, float3(0, 1, 0)), 2), .02 + .98 * pow(1 - saturate(-v.y), 5)); }
    else c = lin(r.rgb) * (SUN * saturate(dot(n, S)) * sun + lin(2 * i.light) * 1.15);
    return float4(far_haze(c, i.p), 1);
}
oout around_object_vs(oin i, uint k : SV_ViewID) { oout o = object_placed(i, around_at.xyz, false); o.pos = on_side(o.p, k); return o; }
float4 around_object_ps(oout i) : SV_Target
{
    float4 x = pictures[M.t1].Sample(smp, i.uv); float3 n = normalize(i.n), c = lin(x.rgb * M.diffuse.rgb * 2 * min(M.gain, 1.25)); float sun = 1 - i.col.w;
    if (M.cut) clip(x.a - .5);
    if (M.leaves) c *= pow(i.col.rgb, 2.6) * (SUN * .5 * sun + sky_light(n)); else c *= SUN * saturate(abs(dot(n, S))) * sun + sky_light(n);
    return float4(far_haze(c, i.p), 1);
}
struct aout { float4 pos : SV_Position; float3 d : D; };
aout around_sky_vs(uint id : SV_VertexID, uint k : SV_ViewID)
{
    aout o; float2 c = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1);
    o.pos = float4(c, 0, 1), o.d = SIDE[k] + SIDE_R[k] * c.x + SIDE_U[k] * c.y;
    return o;
}
float4 around_sky_ps(aout i) : SV_Target { float3 d = normalize(i.d); float4 cloud = pictures[sky_picture].SampleLevel(smp, cloud_at(d), 1); return float4(min(d.y > 0 ? sky_mix(d, cloud) : AIR, 40), 1); }

/* ---- cars. The material's mode is the surface (car.h) */
#define PAINT 2
#define GLASS 3
#define LAMP 4
#define TYRE 5
float4 car_ps(oout i) : SV_Target
{
    float4 x = pictures[M.t1].Sample(smp, i.uv); float a = 1, bare = 0;
    if (M.t2) { float4 q = pictures[M.t2].Sample(smp, i.uv); bare = q.a * saturate(i.col.r), x.rgb = lerp(x.rgb, q.rgb, bare); }       /* scratches: there is less coat to mirror anything */
    float3 v = normalize(i.p - eye.xyz), n = normalize(i.n), c = lin(x.rgb * M.diffuse.rgb), m, l; float2 e = effect(i.pos, dot(i.p - eye.xyz, fwd.xyz)); int s = M.mode;
    if (M.cut) { a = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (a <= 0) discard; }
    { float back = dot(n, v); if (back > .25) n = -n; else if (back > 0) n = normalize(n - v * back * 1.02); }          /* seen from behind; or only just turned away by the smooth normals */
    float sun = sunlit(i.p, n, 0), nl = saturate(dot(n, S)), bend = pow(1 - saturate(-dot(n, v)), 5), low = saturate(n.y * .5 + .75), open = min(e.x, low), f, lod;
    l = around.SampleLevel(clamp_smp, n, 7).rgb * .5 + around.SampleLevel(clamp_smp, normalize(n + float3(0, .4, 0)), 5).rgb * .5;
    m = reflect(v, n);
    /* a picture grows coarser where the surface bends quickly, or the mirror image would glitter */
    lod = clamp(log2(length(fwidth(m)) * 300 + 1e-3), .6, 5);
    if (s == GLASS) c = float3(.004, .007, .008), a = saturate(M.diffuse.a + bend);
    if (s == LAMP) c *= 1.3;
    if (s == TYRE) c *= .8;
    c = c * (SUN * nl * sun + l * open);
    if (s == PAINT) c += (SUN * sun * min(ggx(n, v, .42, .05), 1) * .35) * (.4 + .6 * lin(x.rgb));                       /* flakes under the coat */
    if (s == LAMP && !M.t1) c = c * .3 + around.SampleLevel(clamp_smp, normalize(n * .7 - v), 3).rgb * .35 + around.SampleLevel(clamp_smp, normalize(m + n * .6), 1).rgb * .15;      /* a headlight: clear glass before a bright bowl */
    if (s >= PAINT && s <= LAMP) {
        f = (s == GLASS ? .07 + .93 * bend : .045 + .75 * bend) * (1 - .8 * bare);
        c = c * (1 - f) + around.SampleLevel(clamp_smp, m, lod).rgb * f * saturate(open * 1.4 - .1) + SUN * sun * min(ggx(n, v, .13, .045), 25) * (1 - .9 * bare);
    } else {
        f = s == 1 ? .04 + .3 * bend : .01 + .08 * bend;
        c = c * (1 - f) + around.SampleLevel(clamp_smp, m, 4.5).rgb * f * open + SUN * sun * min(ggx(n, v, s == 1 ? .4 : .7, .03), 1);
    }
    return float4(haze(c, i.p, e.y), a);
}

/* ---- grass: every tuft the game has placed becomes a bunch of blades; draw.a = blades, draw.b = pieces of a blade */
struct bout { float4 pos : SV_Position; float3 p : P; float3 n : N; float3 col : COL; float up : UP; float3 ground : G; };
uint mixed(uint x) { x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b; return x ^ x >> 16; }
bout grass_vs(uint vid : SV_VertexID, uint id : SV_InstanceID)
{
    static const uint corner[6] = {0, 1, 2, 2, 1, 3};
    tuft t = tufts[id]; uint blade = vid / (6 * draw.b), k = vid % (6 * draw.b), q = corner[k % 6], h = mixed(id * 64 + blade), h2 = mixed(h), kind = t.w & 3; bout o;
    float r0 = (h & 1023) / 1023., r1 = (h >> 10 & 1023) / 1023., r2 = (h >> 20) / 4095., r3 = (h2 & 1023) / 1023., r4 = (h2 >> 10 & 1023) / 1023.;
    float3 g = float3((t.w >> 18 & 127) / 63. - 1, 0, (t.w >> 25 & 127) / 63. - 1); g.y = sqrt(saturate(1 - dot(g, g))) + .05;
    float d = distance(t.p, eye.xyz), many = clamp(40 * 160 / max(d, 160), 3, 40), alive = saturate(many - blade) * saturate((1150 - d) / 250);
    float up = ((k / 6) + (q >> 1)) / (float)draw.b, side = (q & 1) * 2. - 1, a = r0 * 6.2832, a2 = r3 * 6.2832;
    float tall = (kind == 0 ? 4.2 : kind == 1 ? 3.2 : kind == 2 ? 3.4 : 2.4) * (.45 + .75 * r1) * alive, wide = .085 * sqrt(40 / many) * (1 + r4 * .6);
    float2 off = float2(cos(a), sin(a)) * sqrt(r2) * 7.5, lean = float2(cos(a2), sin(a2)) * (.25 + .5 * r4);
    float3 root = t.p + float3(off.x, -dot(off, g.xz) / g.y, off.y), dir = normalize(float3(lean.x, 1.6, lean.y)), p, n, across;
    float wind = sin(right.w * 1.9 + root.x * .012 + root.z * .02) * .5 + sin(right.w * 4.3 + r0 * 9 + root.x * .1) * .16; bool flower = kind == 2 && blade % 9 == 4;
    if (d > 1150 || alive <= 0) { o = (bout)0; o.pos = float4(0, 0, -1, 0); return o; }
    dir.xz += lean * up * .55 + float2(.35, .2) * wind * up * up;
    p = root + dir * up * tall;
    across = normalize(cross(dir, float3(cos(a), 0, sin(a)))); { float3 f = normalize(p - eye.xyz), b = normalize(cross(dir, f)); across = normalize(lerp(across * sign(dot(across, b) + 1e-4), b, .6)); }
    p += across * side * wide * (flower && up > .8 ? 3 : 1 - up * .9);
    n = normalize(cross(across, dir)); n *= sign(n.y + .001); n = normalize(n * .6 + g * 1.4 + across * side * .35);
    float3 c = float3(t.w >> 14 & 15, t.w >> 10 & 15, t.w >> 6 & 15) / 15.; c = lin(c * 1.45 + .05);
    o.ground = c, c *= .7 + .7 * r4, c = lerp(c, c * float3(1.5, 1.25, .6), r3 * r3 * .8);
    if (flower && up > .8) c = float3(.75, .16, .02);
    o.p = p, o.pos = seen(p), o.n = n, o.col = c, o.up = up;
    return o;
}
float4 grass_ps(bout i) : SV_Target
{
    float3 v = i.p - eye.xyz, n = normalize(i.n), c = lerp(i.ground * .55, i.col, saturate(i.up * 1.3)); float2 e = effect(i.pos, dot(v, fwd.xyz)); float sun = sunlit(i.p, float3(0, 1, 0), 1), dark = lerp(.4, 1, saturate(i.up * 1.5));
    v = normalize(v);
    c = c * (SUN * sun * (saturate(dot(n, S)) * .85 + (.12 + .7 * pow(saturate(dot(v, S)), 3)) * i.up) * dark + sky_light(n) * lerp(1, e.x, .6) * dark);
    return float4(haze(c, i.p, e.y), 1);
}

/* ---- sky and water */
struct sout { float4 pos : SV_Position; float3 d : D; };
sout sky2_vs(uint id : SV_VertexID)
{
    sout o; float2 c = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1);
    o.pos = float4(c, 0, 1), o.d = fwd.xyz + right.xyz * c.x + up.xyz * c.y;
    return o;
}
float4 sky2_ps(sout i) : SV_Target
{
    float3 d = normalize(i.d), c; float2 at = cloud_at(d), e = effect(i.pos, 1e6);
    float4 cloud = pictures[sky_picture].SampleGrad(smp, at, ddx(at), ddy(at));
    c = sky_mix(d, cloud) + SUN * 24 * smoothstep(.99985, .99996, saturate(dot(d, S))) * (1 - .8 * cloud.a);
    c = lerp(c, AIR * 1.1 + SUN * .05, exp(-max(d.y, 0) * 18) * .7);
    if (ON(HAZE)) c += SUN * (.002 + .035 * pow(saturate(dot(d, S)), 5)) * e.y * e.y;
    return float4(c, 1);
}
float reach_of(float2 uv) { return 2 / max(depth_map.SampleLevel(clamp_smp, uv, 0), 1e-7); }                          /* distance along the sight; 2 = near plane */
float4 to_screen(float3 p) { float4 q = mul(float4(p, 1), view_proj); return float4(.5 + .5 * q.x / q.w, .5 - .5 * q.y / q.w, q.w, q.w); }

float4 water_ps(gout i) : SV_Target
{
    float4 w = float4(i.p, 1); float2 a = float2(dot(w, M.u1), dot(w, M.v1)), uv = i.pos.xy * screen.zw; float3 v = i.p - eye.xyz, n, m, c, sky, below; float d = length(v), t = right.w, f, z, sun, thick; int k; float2 e;
    if (M.mode == 240) return ground2_ps(i);
    v /= d, z = dot(i.p - eye.xyz, fwd.xyz), e = effect(i.pos, z);
    m = pictures[M.t1].Sample(smp, a + t * .02).xyz + pictures[M.t1].Sample(smp, a * 1.7 - t * .015).xyz + (pictures[M.t1].Sample(smp, a * .31 + t * .006).xyz - .5) * .5 - 1;
    n = normalize(float3(m.x * .13, 1, m.y * .13));
    sun = sunlit(i.p, float3(0, 1, 0), 1 - edge(i.blend.w)), f = .02 + .98 * pow(1 - saturate(-dot(v, n)), 5);
    m = reflect(v, n), m.y = abs(m.y), sky = sky_seen(m, 0);
    if (ON(REFLECTIONS)) {                               /* follow the mirrored sight through the picture */
        float s = 6 + d * .01, last = 0;
        for (k = 0; k < 40; k++) {
            float4 q = to_screen(i.p + m * s); float r;
            if (q.w < 2 || any(q.xy < 0) || any(q.xy > 1)) break;
            r = reach_of(q.xy);
            if (r < q.z && q.z - r < (s - last) * 1.2 + 10) {
                float lo = last, hi = s; int j; float2 b;
                for (j = 0; j < 5; j++) { float mid = (lo + hi) * .5; q = to_screen(i.p + m * mid); if (reach_of(q.xy) < q.z) hi = mid; else lo = mid; }
                b = abs(q.xy - .5) * 2, sky = lerp(sky, behind.SampleLevel(clamp_smp, q.xy, 0).rgb, saturate((1 - max(b.x, b.y)) * 6));
                break;
            }
            last = s, s *= 1.17;
        }
    }
    { float2 b = uv + n.xz * .02 * saturate(200 / d); if (reach_of(b) < z) b = uv; thick = max(reach_of(b) - z, 0) * d / z, below = behind.SampleLevel(clamp_smp, b, 0).rgb; }
    { float3 left = exp(-thick * float3(.30, .115, .085)); c = below * left + float3(.012, .045, .05) * (SUN * .5 * sun + sky_light(float3(0, 1, 0))) * (1 - left); }      /* water swallows red first */
    c = lerp(c, sky, f) + SUN * sun * min(ggx(n, v, .12, .02), 12);
    return float4(haze(c, i.p, e.y), edge(i.blend.z) * saturate(thick * .4 + .35));
}

/* ---- effects at half size */
float3 place_at(int2 px, out float z)
{
    float2 uv = (px * 2 + 1) * screen.zw; float d = depth_map[min(px * 2, int2(screen.xy) - 1)]; z = 2 / max(d, 1e-6);
    return eye.xyz + (fwd.xyz + right.xyz * (uv.x * 2 - 1) + up.xyz * (1 - uv.y * 2)) * z;
}
[numthreads(8, 8, 1)] void effects_cs(uint3 id : SV_DispatchThreadID)
{
    static const float bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int2 px = id.xy, top = int2(screen.xy) / 2 - 1; float z, za, zb, noise = (bayer[(px.x & 3) + (px.y & 3) * 4] + .5) / 16, ao = 0, sun = 0, rad = 16, size; float3 p, a, b, n; int k;
    if (any(px > top)) return;
    p = place_at(px, z);
    if (ON(OCCLUSION) && z < 6000) {
        a = place_at(min(px + int2(1, 0), top), za) - p, b = p - place_at(max(px - int2(1, 0), 0), zb); a = abs(za - z) < abs(zb - z) ? a : b;
        b = place_at(min(px + int2(0, 1), top), za) - p; { float3 c = p - place_at(max(px - int2(0, 1), 0), zb); b = abs(za - z) < abs(zb - z) ? b : c; }
        n = normalize(cross(a, b)); if (dot(n, p - eye.xyz) > 0) n = -n;
        size = min(rad / z / length(up.xyz) * screen.y * .25, 90);
        for (k = 0; k < 16; k++) {
            float r = (k + noise) / 16, t = k * 2.4 + noise * 6.2832; float3 s = place_at(clamp(px + int2(round(float2(cos(t), sin(t)) * max(r * size, 1.5))), 0, top), za) - p; float q = dot(s, s);
            ao += max(dot(s, n) - .15 - z * .0015, 0) / (q + 1.5) * saturate(1 - q / (rad * rad)) * max(1, sqrt(q));
        }
        ao = pow(saturate(1 - ao * .16), 1.4), ao = lerp(ao, 1, saturate(z / 6000));
    } else ao = 1;
    if (ON(HAZE)) {
        float3 v = p - eye.xyz; float d = length(v), far_ = min(d, 2500); v /= d;
        for (k = 0; k < 20; k++) {
            float s = (k + noise) / 20; float3 q = eye.xyz + v * far_ * s * s; float dz = dot(q - eye.xyz, fwd.xyz); int c = 0;
            while (c < 3 && dz > cascade_end[c]) c++;
            { float4 m = mul(float4(q, 1), cascade[c]); sun += (dz > cascade_end[3] || !ON(SHADOWS) ? 1 : shadow_tap(float2(.5 + .5 * m.x, .5 - .5 * m.y), c, m.z + .0005)) * s; }
        }
        sun /= 10;
    } else sun = 1;
    raw_out[px] = float4(ao, saturate(sun), z, 0);
}
[[vk::binding(13, 1)]] Texture2D<float4> raw;
[numthreads(8, 8, 1)] void smooth_cs(uint3 id : SV_DispatchThreadID)      /* over the 4 x 4 pattern of the noise */
{
    int2 px = id.xy, top = int2(screen.xy) / 2 - 1; float4 m; float3 sum = 0; int x, y;
    if (any(px > top)) return;
    m = raw[px];
    for (y = -2; y < 2; y++) for (x = -2; x < 2; x++) { float4 q = raw[clamp(px + int2(x, y), 0, top)]; float w = exp(-abs(q.z - m.z) / m.z * 40) + 1e-4; sum += float3(q.xy, 1) * w; }
    effects_out[px] = float4(sum.xy / sum.z, m.z, 0);
}

/* ---- bloom: draw.a = step */
[numthreads(8, 8, 1)] void down_cs(uint3 id : SV_DispatchThreadID)
{
    uint w, h; bloom_out[draw.a].GetDimensions(w, h); if (id.x >= w || id.y >= h) return;
    float2 t = 1 / float2(w, h), uv = (id.xy + .5) * t; float4 c = 0; int k;
    for (k = 0; k < 4; k++) { float2 q = uv + (float2(k & 1, k >> 1) - .5) * t; float4 x = draw.a ? bloom.SampleLevel(clamp_smp, q, draw.a - 1) : min(picture.SampleLevel(clamp_smp, q, 0), 12); c += x; }
    bloom_out[draw.a][id.xy] = c / 4;
}
[numthreads(8, 8, 1)] void up_cs(uint3 id : SV_DispatchThreadID)
{
    uint w, h; bloom_out[draw.a].GetDimensions(w, h); if (id.x >= w || id.y >= h) return;
    float2 t = 1 / float2(w, h), uv = (id.xy + .5) * t; float4 c = 0; int x, y;
    for (y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) c += bloom.SampleLevel(clamp_smp, uv + float2(x, y) * t * 2, draw.a + 1) * (2 - abs(x)) * (2 - abs(y)) / 16;
    bloom_out[draw.a][id.xy] = lerp(bloom_out[draw.a][id.xy], c, .6);
}

/* ---- the light of the scene becomes a picture */
float3 film(float3 x) { x *= .72; return saturate(x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14)); }
float4 final_ps(sout i) : SV_Target
{
    int2 px = int2(i.pos.xy); float3 c = 0, b; float w = 0, k; int s;
    for (s = 0; s < 4; s++) { float3 x = hdr.Load(px, s).rgb; k = 1 / (1 + luma(x)), c += x * k, w += k; }        /* bright samples must not outweigh an edge */
    c /= w, b = bloom.SampleLevel(clamp_smp, i.pos.xy * screen.zw, 0).rgb;
    if (ON(BLOOM)) c = lerp(c, b, .06);
    c = film(c), c = lerp(luma(c), c, 1.03), c = pow(saturate(c), 1 / 2.2);
    return float4(c + (frac(52.9829 * frac(dot(i.pos.xy, float2(.06711056, .00583715)))) - .5) / 255, 1);
}

/* ---- smoke, dust, sparks, tyre marks: as in shader.hlsl, but lit, in the shadow or not, and without an edge where smoke meets the ground */
struct xin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] float2 uv : TEXCOORD; [[vk::location(2)]] float4 col : COLOR; };
struct xout { float4 pos : SV_Position; float3 p : P; float2 uv : UV; float4 col : COLOR; };
xout fx2_vs(xin i) { xout o; o.p = i.p, o.pos = mul(float4(i.p, 1), view_proj), o.uv = i.uv, o.col = i.col; return o; }
float4 fx2_ps(xout i) : SV_Target
{
    float4 x = i.col; float3 v = i.p - eye.xyz, c, up = float3(0, 1, 0); float z = dot(v, fwd.xyz), sun; float2 e;
    if (draw.a != 1) x *= pictures[draw.material].Sample(smp, i.uv);
    c = lin(x.rgb);
    if (draw.a >= 4) return float4(c * x.a * (draw.a == 4 ? 14 : 5) * exp(-length(v) * eye.w), 0);
    if (draw.a == 3) x.a *= saturate((reach_of(i.pos.xy * screen.zw) - z) / 6);
    e = effect(i.pos, z), sun = sunlit(i.p, up, 1);
    c *= SUN * sun * (draw.a == 3 ? .5 + .5 * pow(saturate(dot(normalize(v), S)), 4) : saturate(S.y)) + sky_light(up) * (draw.a ? 1 : e.x);
    return float4(haze(c, i.p, e.y) * x.a, x.a);
}
